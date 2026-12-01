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

struct MeshRange {
    unsigned first = 0, count = 0;
};

struct SceneGeometry {
    std::vector<assets::ModelVertex> mesh;  // alle Netze hintereinander
    MeshRange ranges[static_cast<int>(Mesh::Count_)];
    std::vector<LineVertex> grid;      // Bodenraster auf y = 0
    std::vector<LineVertex> skeleton;  // Knochen und Gelenkmarken
};

SceneGeometry buildScene(const assets::ModelData& model);

// Entspricht dem cbuffer "Frame" in den Shadern (240 Byte).
struct FrameConstants {
    float viewProj[16];
    float model[16];
    float eye[4];
    float base[4];
    float rim[4];
    float light[4];
    float color[4];
    float fog[4];
    float params[4];  // x: Rim-Exponent, y: Vignettenstärke, z: Nebeldichte, w: Lichtstärke
};

enum class Pass { Grid, Mesh, Skeleton, Vignette };
// item: Index in frame.items, nur für Pass::Mesh.
void fillConstants(FrameConstants& out, const ViewportFrame& frame, Pass pass, int item);

extern const char kSceneShader[];
inline constexpr int kViewportSamples = 4;

}  // namespace render
