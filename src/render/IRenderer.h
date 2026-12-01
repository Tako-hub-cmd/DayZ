#pragma once
#include <imgui.h>
#include <memory>
#include <string>

#include "core/Math.h"

namespace assets {
struct ModelData;
}

// Renderer-Schnittstelle. Die UI-Schicht kennt nur diese Datei, kein Direct3D.
namespace render {

enum class Backend : int { DX11 = 0, DX12 = 1 };

// Zustand des 3D-Viewports für einen Frame. Farben als RGBA 0..1.
struct ViewportFrame {
    int width = 0, height = 0;  // Gerätepixel
    core::Mat4 view, proj, model;
    core::Vec3 eye;
    bool skeleton = false;
    float background[4] = {0, 0, 0, 1};
    float base[4] = {0, 0, 0, 1};
    float rim[4] = {0, 0, 0, 1};
    float grid[4] = {0, 0, 0, 1};
    float bone[4] = {0, 0, 0, 1};
    float vignette = 0;
};

class IViewport3D {
public:
    virtual ~IViewport3D() = default;
    // Einmal pro Frame vor texture(). Legt bei Bedarf die Zielgröße neu an.
    virtual void submit(const ViewportFrame& frame) = 0;
    virtual ImTextureID texture() const = 0;
};

class IRenderer {
public:
    virtual ~IRenderer() = default;
    virtual Backend backend() const = 0;
    virtual const char* adapterName() const = 0;
    virtual bool software() const = 0;    // WARP aktiv
    virtual bool deviceLost() const = 0;  // Gerät entfernt: Renderer neu erzeugen
    virtual void resize(int width, int height) = 0;
    virtual void newFrame() = 0;
    // Zeichnet zuerst den Viewport, dann die UI, und präsentiert. clear ist vormultipliziert.
    virtual void render(ImDrawData* drawData, const float clear[4]) = 0;
    virtual IViewport3D& viewport() = 0;
};

// Erzeugt den Renderer für das Fenster (HWND als void*). Ohne Feature-Level 11_1 wird auf WARP gewechselt.
std::unique_ptr<IRenderer> createRenderer(Backend backend, void* hwnd, int width, int height, const assets::ModelData& model, std::string& error);

}  // namespace render
