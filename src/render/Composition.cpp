#include "render/Composition.h"

namespace render {

HRESULT Composition::attach(HWND hwnd, IUnknown* dxgiDeviceOrNull, IDXGISwapChain1* swapChain) {
    detach();
    ComPtr<IDXGIDevice> dxgiDevice;
    if (dxgiDeviceOrNull) dxgiDeviceOrNull->QueryInterface(__uuidof(IDXGIDevice), dxgiDevice.putVoid());
    HRESULT hr = DCompositionCreateDevice(dxgiDevice.get(), __uuidof(IDCompositionDevice), device_.putVoid());
    if (FAILED(hr)) return hr;
    hr = device_->CreateTargetForHwnd(hwnd, TRUE, target_.put());
    if (FAILED(hr)) return hr;
    hr = device_->CreateVisual(visual_.put());
    if (FAILED(hr)) return hr;
    hr = visual_->SetContent(swapChain);
    if (FAILED(hr)) return hr;
    hr = target_->SetRoot(visual_.get());
    if (FAILED(hr)) return hr;
    return device_->Commit();
}

void Composition::detach() {
    if (target_) target_->SetRoot(nullptr);
    if (device_) device_->Commit();
    visual_.reset();
    target_.reset();
    device_.reset();
}

DXGI_SWAP_CHAIN_DESC1 swapChainDesc(int width, int height, bool tearing) {
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.Width = static_cast<UINT>(width > 0 ? width : 1);
    d.Height = static_cast<UINT>(height > 0 ? height : 1);
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 3;
    d.Scaling = DXGI_SCALING_STRETCH;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    d.Flags = tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    return d;
}

bool tearingSupported(IDXGIFactory2* factory) {
    ComPtr<IDXGIFactory5> f5;
    BOOL allow = FALSE;
    if (factory && SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), f5.putVoid())))
        if (FAILED(f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allow, sizeof(allow)))) allow = FALSE;
    return allow == TRUE;
}

}  // namespace render
