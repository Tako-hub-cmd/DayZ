#pragma once
#include <windows.h>

#include <dcomp.h>
#include <dxgi1_5.h>

#include "render/ComPtr.h"

namespace render {

// Bindet eine Swap-Chain per DirectComposition an ein Fenster mit WS_EX_NOREDIRECTIONBITMAP.
// Kein Color-Key: die Alphakanten kommen vormultipliziert aus der Swap-Chain.
class Composition {
public:
    HRESULT attach(HWND hwnd, IUnknown* dxgiDeviceOrNull, IDXGISwapChain1* swapChain);
    void detach();

private:
    ComPtr<IDCompositionDevice> device_;
    ComPtr<IDCompositionTarget> target_;
    ComPtr<IDCompositionVisual> visual_;
};

// Gemeinsame Beschreibung der Swap-Chain beider Backends.
DXGI_SWAP_CHAIN_DESC1 swapChainDesc(int width, int height, bool tearing);
bool tearingSupported(IDXGIFactory2* factory);

}  // namespace render
