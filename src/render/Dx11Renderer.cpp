#include <windows.h>

#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <imgui_impl_dx11.h>

#include <cstring>

#include "render/Composition.h"
#include "render/Renderers.h"
#include "render/Scene.h"

namespace render {
namespace {

class Dx11Renderer final : public IRenderer, public IViewport3D {
public:
    ~Dx11Renderer() override {
        if (imguiReady_) ImGui_ImplDX11_Shutdown();
        composition_.detach();
    }

    bool init(HWND hwnd, int width, int height, const assets::ModelData& model, std::string& error) {
        if (!createDevice(error)) return false;

        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory2> factory;
        if (FAILED(device_.as(dxgiDevice)) || FAILED(dxgiDevice->GetAdapter(adapter.put())) ||
            FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), factory.putVoid()))) {
            error = "DXGI-Factory nicht verfügbar";
            return false;
        }
        DXGI_ADAPTER_DESC desc{};
        adapter->GetDesc(&desc);
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapterName_, sizeof(adapterName_), nullptr, nullptr);

        tearing_ = tearingSupported(factory.get());
        DXGI_SWAP_CHAIN_DESC1 sd = swapChainDesc(width, height, tearing_);
        HRESULT hr = factory->CreateSwapChainForComposition(device_.get(), &sd, nullptr, swapChain_.put());
        if (FAILED(hr) && tearing_) {
            tearing_ = false;
            sd = swapChainDesc(width, height, false);
            hr = factory->CreateSwapChainForComposition(device_.get(), &sd, nullptr, swapChain_.put());
        }
        if (FAILED(hr)) {
            error = "Swap-Chain für DirectComposition konnte nicht erzeugt werden";
            return false;
        }
        if (FAILED(composition_.attach(hwnd, device_.get(), swapChain_.get()))) {
            error = "DirectComposition konnte nicht an das Fenster gebunden werden";
            return false;
        }
        if (!createBackBufferView()) {
            error = "Backbuffer nicht verfügbar";
            return false;
        }
        if (!createViewportPipeline(model, error)) return false;

        imguiReady_ = ImGui_ImplDX11_Init(device_.get(), context_.get());
        if (!imguiReady_) error = "ImGui-DX11-Backend konnte nicht initialisiert werden";
        return imguiReady_;
    }

    Backend backend() const override { return Backend::DX11; }
    const char* adapterName() const override { return adapterName_; }
    bool software() const override { return software_; }
    bool deviceLost() const override { return deviceLost_; }
    IViewport3D& viewport() override { return *this; }
    void newFrame() override { ImGui_ImplDX11_NewFrame(); }

    void resize(int width, int height) override {
        if (!swapChain_ || width <= 0 || height <= 0) return;
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        backBufferView_.reset();
        const HRESULT hr = swapChain_->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN,
                                                     tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) deviceLost_ = true;
        createBackBufferView();
    }

    void render(ImDrawData* drawData, const float clear[4]) override {
        if (deviceLost_ || !backBufferView_) return;
        if (viewportSubmitted_) {
            renderViewport();
            viewportSubmitted_ = false;
        }
        ID3D11RenderTargetView* rtv = backBufferView_.get();
        context_->OMSetRenderTargets(1, &rtv, nullptr);
        context_->ClearRenderTargetView(rtv, clear);
        ImGui_ImplDX11_RenderDrawData(drawData);

        HRESULT hr = swapChain_->Present(0, tearing_ ? DXGI_PRESENT_ALLOW_TEARING : 0);
        if (hr == DXGI_ERROR_INVALID_CALL && tearing_) {
            tearing_ = false;
            hr = swapChain_->Present(0, 0);
        }
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) deviceLost_ = true;
    }

    // IViewport3D
    void submit(const ViewportFrame& frame) override {
        if (frame.width <= 0 || frame.height <= 0) return;
        frame_ = frame;
        if (frame.width != targetW_ || frame.height != targetH_) createViewportTargets(frame.width, frame.height);
        viewportSubmitted_ = static_cast<bool>(resolveView_);
    }
    ImTextureID texture() const override { return resolveView_ ? static_cast<ImTextureID>(reinterpret_cast<intptr_t>(resolveView_.get())) : ImTextureID_Invalid; }

private:
    bool createDevice(std::string& error) {
        const D3D_FEATURE_LEVEL wanted[] = {D3D_FEATURE_LEVEL_11_1};
        D3D_FEATURE_LEVEL got{};
        const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, wanted, 1, D3D11_SDK_VERSION, device_.put(), &got, context_.put());
        if (FAILED(hr) || got < D3D_FEATURE_LEVEL_11_1) {
            // Kein Feature-Level 11_1 auf der Hardware: Software-Rasterizer WARP.
            software_ = true;
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, wanted, 1, D3D11_SDK_VERSION, device_.put(), &got, context_.put());
        }
        if (FAILED(hr)) {
            error = "Direct3D-11.1-Gerät konnte nicht erzeugt werden (auch nicht über WARP)";
            return false;
        }
        return true;
    }

    bool createBackBufferView() {
        ComPtr<ID3D11Texture2D> backBuffer;
        if (FAILED(swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D), backBuffer.putVoid()))) return false;
        return SUCCEEDED(device_->CreateRenderTargetView(backBuffer.get(), nullptr, backBufferView_.put()));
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
    bool createVertexBuffer(const std::vector<V>& data, ComPtr<ID3D11Buffer>& out, UINT& count) {
        count = static_cast<UINT>(data.size());
        if (data.empty()) return true;
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = static_cast<UINT>(data.size() * sizeof(V));
        bd.Usage = D3D11_USAGE_IMMUTABLE;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA init{};
        init.pSysMem = data.data();
        return SUCCEEDED(device_->CreateBuffer(&bd, &init, out.put()));
    }

    bool createViewportPipeline(const assets::ModelData& model, std::string& error) {
        ComPtr<ID3DBlob> vsMesh, psMesh, vsLine, psLine, vsFull, psVignette;
        if (!compile("VSMesh", "vs_5_0", vsMesh, error) || !compile("PSMesh", "ps_5_0", psMesh, error) ||
            !compile("VSLine", "vs_5_0", vsLine, error) || !compile("PSLine", "ps_5_0", psLine, error) ||
            !compile("VSFull", "vs_5_0", vsFull, error) || !compile("PSVignette", "ps_5_0", psVignette, error))
            return false;

        const D3D11_INPUT_ELEMENT_DESC meshLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        const D3D11_INPUT_ELEMENT_DESC lineLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"ALPHA", 0, DXGI_FORMAT_R32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        bool ok = SUCCEEDED(device_->CreateVertexShader(vsMesh->GetBufferPointer(), vsMesh->GetBufferSize(), nullptr, vsMesh_.put()));
        ok = ok && SUCCEEDED(device_->CreatePixelShader(psMesh->GetBufferPointer(), psMesh->GetBufferSize(), nullptr, psMesh_.put()));
        ok = ok && SUCCEEDED(device_->CreateVertexShader(vsLine->GetBufferPointer(), vsLine->GetBufferSize(), nullptr, vsLine_.put()));
        ok = ok && SUCCEEDED(device_->CreatePixelShader(psLine->GetBufferPointer(), psLine->GetBufferSize(), nullptr, psLine_.put()));
        ok = ok && SUCCEEDED(device_->CreateVertexShader(vsFull->GetBufferPointer(), vsFull->GetBufferSize(), nullptr, vsFull_.put()));
        ok = ok && SUCCEEDED(device_->CreatePixelShader(psVignette->GetBufferPointer(), psVignette->GetBufferSize(), nullptr, psVignette_.put()));
        ok = ok && SUCCEEDED(device_->CreateInputLayout(meshLayout, 2, vsMesh->GetBufferPointer(), vsMesh->GetBufferSize(), meshLayout_.put()));
        ok = ok && SUCCEEDED(device_->CreateInputLayout(lineLayout, 2, vsLine->GetBufferPointer(), vsLine->GetBufferSize(), lineLayout_.put()));

        const SceneGeometry scene = buildScene(model);
        ok = ok && createVertexBuffer(scene.mesh, meshBuffer_, meshCount_);
        for (int i = 0; i < static_cast<int>(Mesh::Count_); ++i) ranges_[i] = scene.ranges[i];
        ok = ok && createVertexBuffer(scene.grid, gridBuffer_, gridCount_);
        ok = ok && createVertexBuffer(scene.skeleton, skeletonBuffer_, skeletonCount_);

        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth = sizeof(FrameConstants);
        cb.Usage = D3D11_USAGE_DYNAMIC;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ok = ok && SUCCEEDED(device_->CreateBuffer(&cb, nullptr, constants_.put()));

        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthEnable = TRUE;
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        ok = ok && SUCCEEDED(device_->CreateDepthStencilState(&ds, depthOn_.put()));
        ds.DepthEnable = FALSE;
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        ok = ok && SUCCEEDED(device_->CreateDepthStencilState(&ds, depthOff_.put()));

        D3D11_BLEND_DESC bl{};
        bl.RenderTarget[0].BlendEnable = TRUE;
        bl.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        bl.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        bl.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
        bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
        bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        ok = ok && SUCCEEDED(device_->CreateBlendState(&bl, blendAlpha_.put()));

        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode = D3D11_FILL_SOLID;
        rs.CullMode = D3D11_CULL_BACK;
        rs.DepthClipEnable = TRUE;
        rs.MultisampleEnable = TRUE;
        rs.AntialiasedLineEnable = TRUE;
        ok = ok && SUCCEEDED(device_->CreateRasterizerState(&rs, raster_.put()));
        rs.CullMode = D3D11_CULL_NONE;
        ok = ok && SUCCEEDED(device_->CreateRasterizerState(&rs, rasterNoCull_.put()));

        if (!ok) error = "Viewport-Pipeline konnte nicht erzeugt werden";
        return ok;
    }

    void createViewportTargets(int width, int height) {
        msaaView_.reset();
        depthView_.reset();
        resolveView_.reset();
        msaa_.reset();
        depth_.reset();
        resolve_.reset();
        targetW_ = targetH_ = 0;

        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(width);
        td.Height = static_cast<UINT>(height);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = kViewportSamples;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device_->CreateTexture2D(&td, nullptr, msaa_.put())) || FAILED(device_->CreateRenderTargetView(msaa_.get(), nullptr, msaaView_.put()))) return;

        td.Format = DXGI_FORMAT_D32_FLOAT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        if (FAILED(device_->CreateTexture2D(&td, nullptr, depth_.put())) || FAILED(device_->CreateDepthStencilView(depth_.get(), nullptr, depthView_.put()))) return;

        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&td, nullptr, resolve_.put())) || FAILED(device_->CreateShaderResourceView(resolve_.get(), nullptr, resolveView_.put()))) return;
        targetW_ = width;
        targetH_ = height;
    }

    void drawPass(Pass pass, int item = -1) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context_->Map(constants_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
        fillConstants(*static_cast<FrameConstants*>(mapped.pData), frame_, pass, item);
        context_->Unmap(constants_.get(), 0);

        const UINT offset = 0;
        if (pass == Pass::Mesh) {
            const UINT stride = sizeof(assets::ModelVertex);
            ID3D11Buffer* vb = meshBuffer_.get();
            context_->IASetInputLayout(meshLayout_.get());
            context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            context_->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
            context_->VSSetShader(vsMesh_.get(), nullptr, 0);
            context_->PSSetShader(psMesh_.get(), nullptr, 0);
            context_->RSSetState(raster_.get());
            context_->OMSetDepthStencilState(depthOn_.get(), 0);
            context_->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
            const MeshRange range = ranges_[static_cast<int>(frame_.items[item].mesh)];
            context_->Draw(range.count, range.first);
        } else if (pass == Pass::Vignette) {
            context_->IASetInputLayout(nullptr);
            context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            context_->VSSetShader(vsFull_.get(), nullptr, 0);
            context_->PSSetShader(psVignette_.get(), nullptr, 0);
            context_->RSSetState(rasterNoCull_.get());
            context_->OMSetDepthStencilState(depthOff_.get(), 0);
            context_->OMSetBlendState(blendAlpha_.get(), nullptr, 0xFFFFFFFF);
            context_->Draw(3, 0);
        } else {
            const bool grid = pass == Pass::Grid;
            const UINT stride = sizeof(LineVertex);
            const UINT count = grid ? gridCount_ : skeletonCount_;
            if (count == 0) return;
            ID3D11Buffer* vb = grid ? gridBuffer_.get() : skeletonBuffer_.get();
            context_->IASetInputLayout(lineLayout_.get());
            context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
            context_->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
            context_->VSSetShader(vsLine_.get(), nullptr, 0);
            context_->PSSetShader(psLine_.get(), nullptr, 0);
            context_->RSSetState(rasterNoCull_.get());
            context_->OMSetDepthStencilState(grid ? depthOn_.get() : depthOff_.get(), 0);
            context_->OMSetBlendState(blendAlpha_.get(), nullptr, 0xFFFFFFFF);
            context_->Draw(count, 0);
        }
    }

    void renderViewport() {
        ID3D11RenderTargetView* rtv = msaaView_.get();
        context_->OMSetRenderTargets(1, &rtv, depthView_.get());
        context_->ClearRenderTargetView(rtv, frame_.background);
        context_->ClearDepthStencilView(depthView_.get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
        D3D11_VIEWPORT vp{0, 0, static_cast<float>(targetW_), static_cast<float>(targetH_), 0, 1};
        context_->RSSetViewports(1, &vp);
        const D3D11_RECT scissor{0, 0, targetW_, targetH_};
        context_->RSSetScissorRects(1, &scissor);
        ID3D11Buffer* cb = constants_.get();
        context_->VSSetConstantBuffers(0, 1, &cb);
        context_->PSSetConstantBuffers(0, 1, &cb);

        if (frame_.floorGrid) drawPass(Pass::Grid);
        for (int i = 0; i < frame_.itemCount; ++i) drawPass(Pass::Mesh, i);
        if (frame_.skeleton) drawPass(Pass::Skeleton);  // Overlay-Pass ohne Tiefentest
        if (frame_.vignette > 0.0f) drawPass(Pass::Vignette);

        context_->ResolveSubresource(resolve_.get(), 0, msaa_.get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    }

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain1> swapChain_;
    ComPtr<ID3D11RenderTargetView> backBufferView_;
    Composition composition_;
    char adapterName_[256] = "";
    bool tearing_ = false, software_ = false, deviceLost_ = false, imguiReady_ = false;

    ComPtr<ID3D11VertexShader> vsMesh_, vsLine_, vsFull_;
    ComPtr<ID3D11PixelShader> psMesh_, psLine_, psVignette_;
    ComPtr<ID3D11InputLayout> meshLayout_, lineLayout_;
    ComPtr<ID3D11Buffer> meshBuffer_, gridBuffer_, skeletonBuffer_, constants_;
    UINT meshCount_ = 0, gridCount_ = 0, skeletonCount_ = 0;
    MeshRange ranges_[static_cast<int>(Mesh::Count_)];
    ComPtr<ID3D11DepthStencilState> depthOn_, depthOff_;
    ComPtr<ID3D11BlendState> blendAlpha_;
    ComPtr<ID3D11RasterizerState> raster_, rasterNoCull_;
    ComPtr<ID3D11Texture2D> msaa_, depth_, resolve_;
    ComPtr<ID3D11RenderTargetView> msaaView_;
    ComPtr<ID3D11DepthStencilView> depthView_;
    ComPtr<ID3D11ShaderResourceView> resolveView_;
    int targetW_ = 0, targetH_ = 0;
    ViewportFrame frame_;
    bool viewportSubmitted_ = false;
};

}  // namespace

std::unique_ptr<IRenderer> createDx11Renderer(void* hwnd, int width, int height, const assets::ModelData& model, std::string& error) {
    auto r = std::make_unique<Dx11Renderer>();
    if (!r->init(static_cast<HWND>(hwnd), width, height, model, error)) return nullptr;
    return r;
}

}  // namespace render
