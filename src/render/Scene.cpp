#include "render/Scene.h"

#include <cstring>

namespace render {

const char kSceneShader[] = R"hlsl(
cbuffer Frame : register(b0) {
    row_major float4x4 uViewProj;
    row_major float4x4 uModel;
    float4 uEye;
    float4 uBase;
    float4 uRim;
    float4 uLight;
    float4 uColor;
    float4 uFog;
    float4 uParams;
};

struct MeshIn  { float3 pos : POSITION; float3 nrm : NORMAL; };
struct MeshOut { float4 pos : SV_POSITION; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; };

MeshOut VSMesh(MeshIn i) {
    MeshOut o;
    float4 wp = mul(float4(i.pos, 1.0), uModel);
    o.pos = mul(wp, uViewProj);
    o.wp = wp.xyz;
    o.n = mul(float4(i.nrm, 0.0), uModel).xyz;
    return o;
}

// Flat-Shading über Flächennormalen, dazu ein Rim-Anteil an den Silhouetten.
float4 PSMesh(MeshOut i) : SV_TARGET {
    float3 n = normalize(i.n);
    float3 v = normalize(uEye.xyz - i.wp);
    float shade = (0.42 + 0.58 * saturate(dot(n, -uLight.xyz))) * uParams.w;
    float rim = pow(1.0 - saturate(dot(n, v)), uParams.x) * uRim.a * uParams.w;
    float3 lit = uBase.rgb * shade + uRim.rgb * rim;
    float fog = 1.0 - exp(-length(uEye.xyz - i.wp) * uParams.z);
    return float4(lerp(lit, uFog.rgb, saturate(fog)), 1.0);
}

struct LineIn  { float3 pos : POSITION; float alpha : ALPHA; };
struct LineOut { float4 pos : SV_POSITION; float alpha : TEXCOORD0; };

LineOut VSLine(LineIn i) {
    LineOut o;
    o.pos = mul(mul(float4(i.pos, 1.0), uModel), uViewProj);
    o.alpha = i.alpha;
    return o;
}

float4 PSLine(LineOut i) : SV_TARGET {
    return float4(uColor.rgb, uColor.a * i.alpha);
}

struct FullOut { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };

FullOut VSFull(uint id : SV_VertexID) {
    FullOut o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}

float4 PSVignette(FullOut i) : SV_TARGET {
    float a = smoothstep(0.30, 0.80, length(i.uv - 0.5)) * uParams.y;
    return float4(0.0, 0.0, 0.0, a);
}
)hlsl";

SceneGeometry buildScene(const assets::ModelData& model) {
    SceneGeometry g;
    g.mesh = model.vertices;
    g.ranges[static_cast<int>(Mesh::Humanoid)] = {0, static_cast<unsigned>(g.mesh.size())};

    // Einheitswürfel (Kantenlänge 1, Mitte im Ursprung) und Pyramide (Grundfläche 1 x 1 auf y = 0, Spitze bei y = 1).
    // Beide Körper sind konvex: jedes Dreieck wird nach außen gedreht (im Uhrzeigersinn = vorn, linkshändig).
    core::Vec3 centre{0, 0, 0};
    auto triangle = [&](core::Vec3 a, core::Vec3 b, core::Vec3 c) {
        core::Vec3 n = core::cross(b - a, c - a);
        if (core::dot(n, (a + b + c) * (1.0f / 3.0f) - centre) < 0.0f) {
            const core::Vec3 t = b;
            b = c;
            c = t;
            n = core::cross(b - a, c - a);
        }
        n = core::normalize(n);
        g.mesh.push_back({a, n});
        g.mesh.push_back({b, n});
        g.mesh.push_back({c, n});
    };
    auto quad = [&](core::Vec3 a, core::Vec3 b, core::Vec3 c, core::Vec3 d) {
        triangle(a, b, c);
        triangle(a, c, d);
    };
    unsigned first = static_cast<unsigned>(g.mesh.size());
    const float h = 0.5f;
    quad({-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {h, -h, -h});
    quad({h, -h, h}, {h, h, h}, {-h, h, h}, {-h, -h, h});
    quad({-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-h, -h, -h});
    quad({h, -h, -h}, {h, h, -h}, {h, h, h}, {h, -h, h});
    quad({-h, h, -h}, {-h, h, h}, {h, h, h}, {h, h, -h});
    quad({-h, -h, h}, {-h, -h, -h}, {h, -h, -h}, {h, -h, h});
    g.ranges[static_cast<int>(Mesh::Cube)] = {first, static_cast<unsigned>(g.mesh.size()) - first};
    first = static_cast<unsigned>(g.mesh.size());
    const core::Vec3 apex{0, 1, 0};
    centre = {0, 0.3f, 0};
    triangle({-h, 0, -h}, apex, {h, 0, -h});
    triangle({h, 0, -h}, apex, {h, 0, h});
    triangle({h, 0, h}, apex, {-h, 0, h});
    triangle({-h, 0, h}, apex, {-h, 0, -h});
    quad({-h, 0, h}, {-h, 0, -h}, {h, 0, -h}, {h, 0, h});
    g.ranges[static_cast<int>(Mesh::Pyramid)] = {first, static_cast<unsigned>(g.mesh.size()) - first};

    const float extent = 4.0f, step = 0.5f;
    auto fade = [&](core::Vec3 p) { return core::clampf(1.0f - core::length(p) / (extent * 1.05f), 0.0f, 1.0f); };
    auto segment = [&](core::Vec3 a, core::Vec3 b) {
        g.grid.push_back({a, fade(a)});
        g.grid.push_back({b, fade(b)});
    };
    for (float t = -extent; t <= extent + 1e-3f; t += step) {
        // Jede Linie in zwei Hälften, damit sie zur Mitte hin sichtbar und nach außen ausgeblendet ist.
        segment({t, 0, -extent}, {t, 0, 0});
        segment({t, 0, 0}, {t, 0, extent});
        segment({-extent, 0, t}, {0, 0, t});
        segment({0, 0, t}, {extent, 0, t});
    }

    const float m = 0.025f;
    for (const assets::Joint& j : model.joints) {
        if (j.parent >= 0) {
            g.skeleton.push_back({model.joints[static_cast<size_t>(j.parent)].position, 1.0f});
            g.skeleton.push_back({j.position, 1.0f});
        }
        const core::Vec3 p = j.position;
        const core::Vec3 axes[3] = {{m, 0, 0}, {0, m, 0}, {0, 0, m}};
        for (const core::Vec3& a : axes) {
            g.skeleton.push_back({p - a, 1.0f});
            g.skeleton.push_back({p + a, 1.0f});
        }
    }
    return g;
}

void fillConstants(FrameConstants& out, const ViewportFrame& f, Pass pass, int item) {
    std::memset(&out, 0, sizeof(out));
    const core::Mat4 viewProj = core::mul(f.view, f.proj);
    const core::Mat4 identity;
    const core::Mat4* model = &identity;
    if (pass == Pass::Mesh && item >= 0 && item < f.itemCount) model = &f.items[item].model;
    if (pass == Pass::Skeleton) model = &f.skeletonModel;
    std::memcpy(out.viewProj, viewProj.m, sizeof(out.viewProj));
    std::memcpy(out.model, model->m, sizeof(out.model));
    out.eye[0] = f.eye.x;
    out.eye[1] = f.eye.y;
    out.eye[2] = f.eye.z;
    out.eye[3] = 1;
    if (pass == Pass::Mesh && item >= 0 && item < f.itemCount) std::memcpy(out.base, f.items[item].color, sizeof(out.base));
    std::memcpy(out.rim, f.rim, sizeof(out.rim));
    const core::Vec3 light = core::normalize({0.45f, -0.80f, 0.40f});
    out.light[0] = light.x;
    out.light[1] = light.y;
    out.light[2] = light.z;
    std::memcpy(out.color, pass == Pass::Skeleton ? f.bone : f.grid, sizeof(out.color));
    std::memcpy(out.fog, f.background, sizeof(out.fog));
    out.params[0] = 2.6f;
    out.params[1] = f.vignette;
    out.params[2] = f.fog;
    out.params[3] = f.light;
}

}  // namespace render
