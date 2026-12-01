#pragma once
#include "render/IRenderer.h"

namespace render {

std::unique_ptr<IRenderer> createDx11Renderer(void* hwnd, int width, int height, const assets::ModelData& model, std::string& error);
std::unique_ptr<IRenderer> createDx12Renderer(void* hwnd, int width, int height, const assets::ModelData& model, std::string& error);

}  // namespace render
