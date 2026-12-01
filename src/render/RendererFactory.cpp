#include "render/Renderers.h"

namespace render {

std::unique_ptr<IRenderer> createRenderer(Backend backend, void* hwnd, int width, int height, const assets::ModelData& model, std::string& error) {
    if (backend == Backend::DX12) return createDx12Renderer(hwnd, width, height, model, error);
    return createDx11Renderer(hwnd, width, height, model, error);
}

}  // namespace render
