#include <windows.h>

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_5.h>
#include <imgui_impl_dx12.h>

#include <cstring>

#include "render/Composition.h"
#include "render/Renderers.h"
#include "render/Scene.h"

namespace render {
namespace {

constexpr int kFrames = 3;
constexpr int kSrvCount = 64;
constexpr int kSlotsPerFrame = 3 + kMaxViewportItems;  // Raster, Skelett, Vignette und je Objekt einer
constexpr UINT kConstantSlot = 256;  // sizeof(FrameConstants) auf 256 Byte ausgerichtet
static_assert(sizeof(FrameConstants) <= kConstantSlot, "Konstantenblock zu groß");

D3D12_RESOURCE_BARRIER transition(ID3D12Resource* r, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = after;
    return b;
}

D3D12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES h{};
    h.Type = type;
    return h;
}

D3D12_RESOURCE_DESC bufferDesc(UINT64 size) {
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = 1;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return d;
}

D3D12_RESOURCE_DESC textureDesc(int w, int h, DXGI_FORMAT format, int samples, D3D12_RESOURCE_FLAGS flags) {
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = static_cast<UINT64>(w);
    d.Height = static_cast<UINT>(h);
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.Format = format;
    d.SampleDesc.Count = static_cast<UINT>(samples);
    d.Flags = flags;
    return d;
}

class Dx12Renderer final : public IRenderer, public IViewport3D {
public:
    ~Dx12Renderer() override {
        if (queue_ && fence_) waitForGpu();
        if (imguiReady_) ImGui_ImplDX12_Shutdown();
        composition_.detach();
        if (fenceEvent_) CloseHandle(fenceEvent_);
    }

    bool init(HWND hwnd, int width, int height, const assets::ModelData& model, std::string& error) {
        ComPtr<IDXGIFactory4> factory;
        if (FAILED(CreateDXGIFactory2(0, __uuidof(IDXGIFactory4), factory.putVoid()))) {
            error = "DXGI-Factory nicht verfügbar";
            return false;
        }
        if (!createDevice(factory.get(), error)) return false;

        D3D12_COMMAND_QUEUE_DESC qd{};
        qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        bool ok = SUCCEEDED(device_->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), queue_.putVoid()));
        for (int i = 0; ok && i < kFrames; ++i)
            ok = SUCCEEDED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), frames_[i].allocator.putVoid()));
        ok = ok && SUCCEEDED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames_[0].allocator.get(), nullptr,
                                                        __uuidof(ID3D12GraphicsCommandList), list_.putVoid()));
        ok = ok && SUCCEEDED(list_->Close());
        ok = ok && SUCCEEDED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), fence_.putVoid()));
        fenceEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!ok || !fenceEvent_) {
            error = "Direct3D-12-Befehlsobjekte konnten nicht erzeugt werden";
            return false;
        }

        ComPtr<IDXGIFactory2> factory2;
        factory.as(factory2);
        tearing_ = tearingSupported(factory2.get());
        DXGI_SWAP_CHAIN_DESC1 sd = swapChainDesc(width, height, tearing_);
        ComPtr<IDXGISwapChain1> swap1;
        HRESULT hr = factory->CreateSwapChainForComposition(queue_.get(), &sd, nullptr, swap1.put());
        if (FAILED(hr) && tearing_) {
            tearing_ = false;
            sd = swapChainDesc(width, height, false);
            hr = factory->CreateSwapChainForComposition(queue_.get(), &sd, nullptr, swap1.put());
        }
        if (FAILED(hr) || FAILED(swap1.as(swapChain_))) {
            error = "Swap-Chain für DirectComposition konnte nicht erzeugt werden";
            return false;
        }
        if (FAILED(composition_.attach(hwnd, nullptr, swap1.get()))) {
            error = "DirectComposition konnte nicht an das Fenster gebunden werden";
            return false;
        }

        if (!createHeaps() || !createBackBuffers()) {
            error = "Deskriptor-Heaps oder Backbuffer konnten nicht erzeugt werden";
            return false;
        }
        if (!createViewportPipeline(model, error)) return false;

        ImGui_ImplDX12_InitInfo info;
        info.Device = device_.get();
        info.CommandQueue = queue_.get();
        info.NumFramesInFlight = kFrames;
        info.RTVFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
        info.DSVFormat = DXGI_FORMAT_UNKNOWN;
        info.UserData = this;
        info.SrvDescriptorHeap = srvHeap_.get();
        info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo* i, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu) {
            static_cast<Dx12Renderer*>(i->UserData)->allocSrv(*cpu, *gpu);
        };
        info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo* i, D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE) {
            static_cast<Dx12Renderer*>(i->UserData)->freeSrv(cpu);
        };
        imguiReady_ = ImGui_ImplDX12_Init(&info);
        if (!imguiReady_) error = "ImGui-DX12-Backend konnte nicht initialisiert werden";
        return imguiReady_;
    }

    Backend backend() const override { return Backend::DX12; }
    const char* adapterName() const override { return adapterName_; }
    bool software() const override { return software_; }
    bool deviceLost() const override { return deviceLost_; }
    IViewport3D& viewport() override { return *this; }
    void newFrame() override { ImGui_ImplDX12_NewFrame(); }

    void resize(int width, int height) override {
        if (!swapChain_ || width <= 0 || height <= 0) return;
        waitForGpu();
        for (auto& b : backBuffers_) b.reset();
        const HRESULT hr = swapChain_->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN,
                                                     tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) deviceLost_ = true;
        createBackBuffers();
    }

    void render(ImDrawData* drawData, const float clear[4]) override {
        if (deviceLost_ || !backBuffers_[0]) return;
        const UINT index = swapChain_->GetCurrentBackBufferIndex();
        Frame& frame = frames_[index];
        waitForFence(frame.fenceValue);
        frame.allocator->Reset();
        list_->Reset(frame.allocator.get(), nullptr);

        if (viewportSubmitted_) {
            recordViewport(index);
            viewportSubmitted_ = false;
        }

        ID3D12Resource* target = backBuffers_[index].get();
        D3D12_RESOURCE_BARRIER toTarget = transition(target, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
        list_->ResourceBarrier(1, &toTarget);
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHandle(index);
        list_->ClearRenderTargetView(rtv, clear, 0, nullptr);
        list_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
        ID3D12DescriptorHeap* heaps[] = {srvHeap_.get()};
        list_->SetDescriptorHeaps(1, heaps);
        ImGui_ImplDX12_RenderDrawData(drawData, list_.get());
        D3D12_RESOURCE_BARRIER toPresent = transition(target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
        list_->ResourceBarrier(1, &toPresent);
        list_->Close();

        ID3D12CommandList* lists[] = {list_.get()};
        queue_->ExecuteCommandLists(1, lists);
        HRESULT hr = swapChain_->Present(0, tearing_ ? DXGI_PRESENT_ALLOW_TEARING : 0);
        if (hr == DXGI_ERROR_INVALID_CALL && tearing_) {
            tearing_ = false;
            hr = swapChain_->Present(0, 0);
        }
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) deviceLost_ = true;
        frame.fenceValue = ++fenceCounter_;
        queue_->Signal(fence_.get(), frame.fenceValue);
    }

    // IViewport3D
    void submit(const ViewportFrame& frame) override {
        if (frame.width <= 0 || frame.height <= 0) return;
        frame_ = frame;
        if (frame.width != targetW_ || frame.height != targetH_) createViewportTargets(frame.width, frame.height);
        viewportSubmitted_ = static_cast<bool>(resolve_);
    }
    ImTextureID texture() const override { return resolve_ ? static_cast<ImTextureID>(resolveGpu_.ptr) : ImTextureID_Invalid; }

private:
    struct Frame {
        ComPtr<ID3D12CommandAllocator> allocator;
        UINT64 fenceValue = 0;
    };

    bool createDevice(IDXGIFactory4* factory, std::string& error) {
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; factory->EnumAdapters1(i, adapter.put()) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            if (SUCCEEDED(D3D12CreateDevice(adapter.get(), D3D_FEATURE_LEVEL_11_1, __uuidof(ID3D12Device), device_.putVoid()))) break;
        }
        if (!device_) {
            // Keine Hardware mit Feature-Level 11_1: Software-Rasterizer WARP.
            software_ = true;
            if (FAILED(factory->EnumWarpAdapter(__uuidof(IDXGIAdapter1), adapter.putVoid())) ||
                FAILED(D3D12CreateDevice(adapter.get(), D3D_FEATURE_LEVEL_11_1, __uuidof(ID3D12Device), device_.putVoid()))) {
                error = "Direct3D-12-Gerät konnte nicht erzeugt werden (auch nicht über WARP)";
                return false;
            }
        }
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapterName_, sizeof(adapterName_), nullptr, nullptr);
        return true;
    }

    bool createHeaps() {
        D3D12_DESCRIPTOR_HEAP_DESC hd{};
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        hd.NumDescriptors = kFrames + 1;
        if (FAILED(device_->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), rtvHeap_.putVoid()))) return false;
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        hd.NumDescriptors = 1;
        if (FAILED(device_->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), dsvHeap_.putVoid()))) return false;
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        hd.NumDescriptors = kSrvCount;
        hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (FAILED(device_->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), srvHeap_.putVoid()))) return false;
        rtvStep_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        srvStep_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        srvCpuStart_ = srvHeap_->GetCPUDescriptorHandleForHeapStart();
        srvGpuStart_ = srvHeap_->GetGPUDescriptorHandleForHeapStart();
        for (int i = 0; i < kSrvCount; ++i) srvFree_[i] = kSrvCount - 1 - i;
        srvFreeCount_ = kSrvCount;
        allocSrv(resolveCpu_, resolveGpu_);
        return true;
    }

    void allocSrv(D3D12_CPU_DESCRIPTOR_HANDLE& cpu, D3D12_GPU_DESCRIPTOR_HANDLE& gpu) {
        const int slot = srvFreeCount_ > 0 ? srvFree_[--srvFreeCount_] : 0;
        cpu.ptr = srvCpuStart_.ptr + static_cast<SIZE_T>(slot) * srvStep_;
        gpu.ptr = srvGpuStart_.ptr + static_cast<UINT64>(slot) * srvStep_;
    }
    void freeSrv(D3D12_CPU_DESCRIPTOR_HANDLE cpu) {
        const int slot = static_cast<int>((cpu.ptr - srvCpuStart_.ptr) / srvStep_);
        if (srvFreeCount_ < kSrvCount) srvFree_[srvFreeCount_++] = slot;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle(UINT index) const {
        D3D12_CPU_DESCRIPTOR_HANDLE h = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
        h.ptr += static_cast<SIZE_T>(index) * rtvStep_;
        return h;
    }

    bool createBackBuffers() {
        for (UINT i = 0; i < kFrames; ++i) {
            if (FAILED(swapChain_->GetBuffer(i, __uuidof(ID3D12Resource), backBuffers_[i].putVoid()))) return false;
            device_->CreateRenderTargetView(backBuffers_[i].get(), nullptr, rtvHandle(i));
        }
        return true;
    }

    void waitForFence(UINT64 value) {
        if (value == 0 || fence_->GetCompletedValue() >= value) return;
        fence_->SetEventOnCompletion(value, fenceEvent_);
        WaitForSingleObject(fenceEvent_, INFINITE);
    }

    void waitForGpu() {
        const UINT64 value = ++fenceCounter_;
        if (SUCCEEDED(queue_->Signal(fence_.get(), value))) waitForFence(value);
    }

    bool compile(const char* entry, const char* target, ComPtr<ID3DBlob>& blob, std::string& error) {
        ComPtr<ID3DBlob> messages;
        const HRESULT hr = D3DCompile(kSceneShader, std::strlen(kSceneShader), "scene.hlsl", nullptr, nullptr, entry, target,
                                      D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, blob.put(), messages.put());
        if (FAILED(hr)) {
            error = std::string("Shader-Fehler in ") + entry;
            if (messages) error += std::string(": ") + static_cast<const char*>(messages->GetBufferPointer());
            return false;
        }
        return true;
    }

    template <class V>
    bool createVertexBuffer(const std::vector<V>& data, ComPtr<ID3D12Resource>& out, D3D12_VERTEX_BUFFER_VIEW& view) {
        view = {};
        if (data.empty()) return true;
        const UINT64 size = data.size() * sizeof(V);
        const D3D12_HEAP_PROPERTIES hp = heap(D3D12_HEAP_TYPE_UPLOAD);
        const D3D12_RESOURCE_DESC rd = bufferDesc(size);
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                    __uuidof(ID3D12Resource), out.putVoid())))
            return false;
        void* mapped = nullptr;
        const D3D12_RANGE none{0, 0};
        if (FAILED(out->Map(0, &none, &mapped))) return false;
        std::memcpy(mapped, data.data(), static_cast<size_t>(size));
        out->Unmap(0, nullptr);
        view.BufferLocation = out->GetGPUVirtualAddress();
        view.SizeInBytes = static_cast<UINT>(size);
        view.StrideInBytes = sizeof(V);
        return true;
    }

    bool createPipeline(ID3DBlob* vs, ID3DBlob* ps, const D3D12_INPUT_ELEMENT_DESC* layout, UINT layoutCount, D3D12_PRIMITIVE_TOPOLOGY_TYPE topology,
                        bool depth, bool blend, bool cull, ComPtr<ID3D12PipelineState>& out) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = rootSignature_.get();
        d.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
        d.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
        d.SampleMask = 0xFFFFFFFF;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        d.RasterizerState.CullMode = cull ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_NONE;
        d.RasterizerState.DepthClipEnable = TRUE;
        d.RasterizerState.MultisampleEnable = TRUE;
        d.RasterizerState.AntialiasedLineEnable = topology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE ? TRUE : FALSE;
        auto& rt = d.BlendState.RenderTarget[0];
        rt.BlendEnable = blend ? TRUE : FALSE;
        rt.SrcBlend = D3D12_BLEND_SRC_ALPHA;
        rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        rt.BlendOp = D3D12_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D12_BLEND_ZERO;
        rt.DestBlendAlpha = D3D12_BLEND_ONE;
        rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        d.DepthStencilState.DepthEnable = depth ? TRUE : FALSE;
        d.DepthStencilState.DepthWriteMask = depth ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        d.InputLayout = {layout, layoutCount};
        d.PrimitiveTopologyType = topology;
        d.NumRenderTargets = 1;
        d.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        d.SampleDesc.Count = kViewportSamples;
        return SUCCEEDED(device_->CreateGraphicsPipelineState(&d, __uuidof(ID3D12PipelineState), out.putVoid()));
    }

    bool createViewportPipeline(const assets::ModelData& model, std::string& error) {
        D3D12_ROOT_PARAMETER param{};
        param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        param.Descriptor.ShaderRegister = 0;
        param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        D3D12_ROOT_SIGNATURE_DESC rsd{};
        rsd.NumParameters = 1;
        rsd.pParameters = &param;
        rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
        ComPtr<ID3DBlob> rsBlob, rsError;
        if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, rsBlob.put(), rsError.put())) ||
            FAILED(device_->CreateRootSignature(0, rsBlob->GetBufferPointer(), rsBlob->GetBufferSize(), __uuidof(ID3D12RootSignature), rootSignature_.putVoid()))) {
            error = "Root-Signatur konnte nicht erzeugt werden";
            return false;
        }

        ComPtr<ID3DBlob> vsMesh, psMesh, vsLine, psLine, vsFull, psVignette;
        if (!compile("VSMesh", "vs_5_0", vsMesh, error) || !compile("PSMesh", "ps_5_0", psMesh, error) ||
            !compile("VSLine", "vs_5_0", vsLine, error) || !compile("PSLine", "ps_5_0", psLine, error) ||
            !compile("VSFull", "vs_5_0", vsFull, error) || !compile("PSVignette", "ps_5_0", psVignette, error))
            return false;

        const D3D12_INPUT_ELEMENT_DESC meshLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        };
        const D3D12_INPUT_ELEMENT_DESC lineLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"ALPHA", 0, DXGI_FORMAT_R32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        };
        bool ok = createPipeline(vsMesh.get(), psMesh.get(), meshLayout, 2, D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, true, false, true, meshPipeline_);
        ok = ok && createPipeline(vsLine.get(), psLine.get(), lineLayout, 2, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE, true, true, false, gridPipeline_);
        ok = ok && createPipeline(vsLine.get(), psLine.get(), lineLayout, 2, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE, false, true, false, skeletonPipeline_);
        ok = ok && createPipeline(vsFull.get(), psVignette.get(), nullptr, 0, D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, false, true, false, vignettePipeline_);

        const SceneGeometry scene = buildScene(model);
        ok = ok && createVertexBuffer(scene.mesh, meshBuffer_, meshView_);
        for (int i = 0; i < static_cast<int>(Mesh::Count_); ++i) ranges_[i] = scene.ranges[i];
        ok = ok && createVertexBuffer(scene.grid, gridBuffer_, gridView_);
        ok = ok && createVertexBuffer(scene.skeleton, skeletonBuffer_, skeletonView_);

        const D3D12_HEAP_PROPERTIES hp = heap(D3D12_HEAP_TYPE_UPLOAD);
        const D3D12_RESOURCE_DESC rd = bufferDesc(static_cast<UINT64>(kConstantSlot) * kSlotsPerFrame * kFrames);
        ok = ok && SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                              __uuidof(ID3D12Resource), constants_.putVoid()));
        const D3D12_RANGE none{0, 0};
        ok = ok && SUCCEEDED(constants_->Map(0, &none, reinterpret_cast<void**>(&constantsMapped_)));
        if (!ok) error = "Viewport-Pipeline konnte nicht erzeugt werden";
        return ok;
    }

    void createViewportTargets(int width, int height) {
        waitForGpu();
        msaa_.reset();
        depth_.reset();
        resolve_.reset();
        targetW_ = targetH_ = 0;

        const D3D12_HEAP_PROPERTIES hp = heap(D3D12_HEAP_TYPE_DEFAULT);
        D3D12_CLEAR_VALUE colorClear{};
        colorClear.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        std::memcpy(colorClear.Color, frame_.background, sizeof(colorClear.Color));
        D3D12_RESOURCE_DESC rd = textureDesc(width, height, DXGI_FORMAT_R8G8B8A8_UNORM, kViewportSamples, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_RENDER_TARGET, &colorClear,
                                                    __uuidof(ID3D12Resource), msaa_.putVoid())))
            return;

        D3D12_CLEAR_VALUE depthClear{};
        depthClear.Format = DXGI_FORMAT_D32_FLOAT;
        depthClear.DepthStencil.Depth = 1.0f;
        rd = textureDesc(width, height, DXGI_FORMAT_D32_FLOAT, kViewportSamples, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_DEPTH_WRITE, &depthClear,
                                                    __uuidof(ID3D12Resource), depth_.putVoid())))
            return;

        rd = textureDesc(width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 1, D3D12_RESOURCE_FLAG_NONE);
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                                                    __uuidof(ID3D12Resource), resolve_.putVoid())))
            return;

        device_->CreateRenderTargetView(msaa_.get(), nullptr, rtvHandle(kFrames));
        device_->CreateDepthStencilView(depth_.get(), nullptr, dsvHeap_->GetCPUDescriptorHandleForHeapStart());
        device_->CreateShaderResourceView(resolve_.get(), nullptr, resolveCpu_);
        targetW_ = width;
        targetH_ = height;
    }

    void drawPass(UINT frameIndex, Pass pass, int item = -1) {
        const UINT local = pass == Pass::Mesh ? 3u + static_cast<UINT>(item) : (pass == Pass::Grid ? 0u : (pass == Pass::Skeleton ? 1u : 2u));
        const UINT slot = frameIndex * kSlotsPerFrame + local;
        fillConstants(*reinterpret_cast<FrameConstants*>(constantsMapped_ + static_cast<size_t>(slot) * kConstantSlot), frame_, pass, item);
        list_->SetGraphicsRootConstantBufferView(0, constants_->GetGPUVirtualAddress() + static_cast<UINT64>(slot) * kConstantSlot);
        switch (pass) {
            case Pass::Mesh:
                list_->SetPipelineState(meshPipeline_.get());
                list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                list_->IASetVertexBuffers(0, 1, &meshView_);
                if (meshView_.StrideInBytes == 0) break;
                list_->DrawInstanced(ranges_[static_cast<int>(frame_.items[item].mesh)].count, 1, ranges_[static_cast<int>(frame_.items[item].mesh)].first, 0);
                break;
            case Pass::Grid:
            case Pass::Skeleton: {
                const D3D12_VERTEX_BUFFER_VIEW& view = pass == Pass::Grid ? gridView_ : skeletonView_;
                if (view.SizeInBytes == 0) break;
                list_->SetPipelineState(pass == Pass::Grid ? gridPipeline_.get() : skeletonPipeline_.get());
                list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
                list_->IASetVertexBuffers(0, 1, &view);
                list_->DrawInstanced(view.SizeInBytes / view.StrideInBytes, 1, 0, 0);
                break;
            }
            case Pass::Vignette:
                list_->SetPipelineState(vignettePipeline_.get());
                list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                list_->IASetVertexBuffers(0, 0, nullptr);
                list_->DrawInstanced(3, 1, 0, 0);
                break;
        }
    }

    void recordViewport(UINT frameIndex) {
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHandle(kFrames);
        const D3D12_CPU_DESCRIPTOR_HANDLE dsv = dsvHeap_->GetCPUDescriptorHandleForHeapStart();
        list_->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
        list_->ClearRenderTargetView(rtv, frame_.background, 0, nullptr);
        list_->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
        const D3D12_VIEWPORT vp{0, 0, static_cast<float>(targetW_), static_cast<float>(targetH_), 0, 1};
        const D3D12_RECT scissor{0, 0, targetW_, targetH_};
        list_->RSSetViewports(1, &vp);
        list_->RSSetScissorRects(1, &scissor);
        list_->SetGraphicsRootSignature(rootSignature_.get());

        if (frame_.floorGrid) drawPass(frameIndex, Pass::Grid);
        for (int i = 0; i < frame_.itemCount; ++i) drawPass(frameIndex, Pass::Mesh, i);
        if (frame_.skeleton) drawPass(frameIndex, Pass::Skeleton);  // Overlay-Pass ohne Tiefentest
        if (frame_.vignette > 0.0f) drawPass(frameIndex, Pass::Vignette);

        D3D12_RESOURCE_BARRIER before[] = {
            transition(msaa_.get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE),
            transition(resolve_.get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RESOLVE_DEST),
        };
        list_->ResourceBarrier(2, before);
        list_->ResolveSubresource(resolve_.get(), 0, msaa_.get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
        D3D12_RESOURCE_BARRIER after[] = {
            transition(msaa_.get(), D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
            transition(resolve_.get(), D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        };
        list_->ResourceBarrier(2, after);
    }

    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> queue_;
    ComPtr<ID3D12GraphicsCommandList> list_;
    ComPtr<ID3D12Fence> fence_;
    HANDLE fenceEvent_ = nullptr;
    UINT64 fenceCounter_ = 0;
    Frame frames_[kFrames];
    ComPtr<IDXGISwapChain3> swapChain_;
    ComPtr<ID3D12Resource> backBuffers_[kFrames];
    ComPtr<ID3D12DescriptorHeap> rtvHeap_, dsvHeap_, srvHeap_;
    UINT rtvStep_ = 0, srvStep_ = 0;
    D3D12_CPU_DESCRIPTOR_HANDLE srvCpuStart_{};
    D3D12_GPU_DESCRIPTOR_HANDLE srvGpuStart_{};
    int srvFree_[kSrvCount] = {};
    int srvFreeCount_ = 0;
    Composition composition_;
    char adapterName_[256] = "";
    bool tearing_ = false, software_ = false, deviceLost_ = false, imguiReady_ = false;

    ComPtr<ID3D12RootSignature> rootSignature_;
    ComPtr<ID3D12PipelineState> meshPipeline_, gridPipeline_, skeletonPipeline_, vignettePipeline_;
    ComPtr<ID3D12Resource> meshBuffer_, gridBuffer_, skeletonBuffer_, constants_;
    D3D12_VERTEX_BUFFER_VIEW meshView_{}, gridView_{}, skeletonView_{};
    MeshRange ranges_[static_cast<int>(Mesh::Count_)];
    unsigned char* constantsMapped_ = nullptr;
    ComPtr<ID3D12Resource> msaa_, depth_, resolve_;
    D3D12_CPU_DESCRIPTOR_HANDLE resolveCpu_{};
    D3D12_GPU_DESCRIPTOR_HANDLE resolveGpu_{};
    int targetW_ = 0, targetH_ = 0;
    ViewportFrame frame_;
    bool viewportSubmitted_ = false;
};

}  // namespace

std::unique_ptr<IRenderer> createDx12Renderer(void* hwnd, int width, int height, const assets::ModelData& model, std::string& error) {
    auto r = std::make_unique<Dx12Renderer>();
    if (!r->init(static_cast<HWND>(hwnd), width, height, model, error)) return nullptr;
    return r;
}

}  // namespace render
