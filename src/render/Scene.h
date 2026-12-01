#pragma once
#include <vector>

#include "assets/Model.h"
#include "render/IRenderer.h"

// Von beiden Backends geteilte Szenendaten und Shader des 3D-Viewports.
namespace render {

struct LineVertex {
    core::Vec3 position;
    float alpha;
};

struct SceneGeometry {
    std::vector<assets::ModelVertex> mesh;
    std::vector<LineVertex> grid;      // Bodenraster auf y = 0
    std::vector<LineVertex> skeleton;  // Knochen und Gelenkmarken
};

SceneGeometry buildScene(const assets::ModelData& model);

// Entspricht dem cbuffer "Frame" in den Shadern (224 Byte).
struct FrameConstants {
    float viewProj[16];
    float model[16];
    float eye[4];
    float base[4];
    float rim[4];
    float light[4];
    float color[4];
    float params[4];  // x: Rim-Exponent, y: Vignettenstärke
};

enum class Pass { Grid, Mesh, Skeleton, Vignette };
void fillConstants(FrameConstants& out, const ViewportFrame& frame, Pass pass);

extern const char kSceneShader[];
inline constexpr int kViewportSamples = 4;

}  // namespace render
