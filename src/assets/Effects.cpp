#include "assets/Effects.h"

#include <cmath>
#include <cstdint>
#include <imgui_internal.h>
#include <vector>

namespace assets {
namespace {

void writeAlpha(ImFontAtlas* atlas, ImFontAtlasRectId id, const unsigned char* alpha, int w, int h) {
    ImTextureRect* r = ImFontAtlasPackGetRect(atlas, id);
    ImTextureData* tex = atlas->TexData;
    for (int y = 0; y < h; ++y) {
        unsigned char* dst = static_cast<unsigned char*>(tex->GetPixelsAt(r->x, r->y + y));
        const unsigned char* src = alpha + y * w;
        if (tex->BytesPerPixel == 4) {
            for (int x = 0; x < w; ++x) {
                dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = 255;
                dst[x * 4 + 3] = src[x];
            }
        } else {
            for (int x = 0; x < w; ++x) dst[x] = src[x];
        }
    }
    ImFontAtlasTextureBlockQueueUpload(atlas, tex, r->x, r->y, r->w, r->h);
}

std::uint32_t hash(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

float saturate(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

}  // namespace

void Effects::release() {
    if (!atlas_) return;
    if (grain_ >= 0) atlas_->RemoveCustomRect(grain_);
    if (outer_.id >= 0) atlas_->RemoveCustomRect(outer_.id);
    if (control_.id >= 0) atlas_->RemoveCustomRect(control_.id);
    grain_ = outer_.id = control_.id = -1;
    atlas_ = nullptr;
}

void Effects::buildFrame(Frame& f, float radius, int line) {
    const int c = static_cast<int>(std::ceil(radius)) + line + 1;
    const int n = c * 2 + 1;
    f.corner = c;
    std::vector<unsigned char> px(static_cast<size_t>(n) * n);
    const float half = static_cast<float>(n) * 0.5f;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            // Vorzeichenbehaftete Distanz zum abgerundeten Rechteck, innen negativ.
            const float qx = std::fabs(static_cast<float>(x) + 0.5f - half) - (half - radius);
            const float qy = std::fabs(static_cast<float>(y) + 0.5f - half) - (half - radius);
            const float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
            const float d = std::sqrt(ox * ox + oy * oy) + std::fmin(std::fmax(qx, qy), 0.0f) - radius;
            const float cov = saturate(0.5f - d) * saturate(0.5f + d + static_cast<float>(line));
            px[static_cast<size_t>(y) * n + x] = static_cast<unsigned char>(cov * 255.0f + 0.5f);
        }
    }
    f.id = atlas_->AddCustomRect(n, n);
    if (f.id >= 0) writeAlpha(atlas_, f.id, px.data(), n, n);
}

void Effects::rebuild(ImFontAtlas* atlas, float scale, float radiusOuter, float radiusControl) {
    release();
    atlas_ = atlas;
    const int line = scale >= 2.0f ? 2 : 1;

    std::vector<unsigned char> noise(static_cast<size_t>(kGrainSize) * kGrainSize);
    for (int i = 0; i < kGrainSize * kGrainSize; ++i) noise[static_cast<size_t>(i)] = static_cast<unsigned char>(hash(static_cast<std::uint32_t>(i) * 2654435761u + 0x9E3779B9u) & 0xFF);
    grain_ = atlas_->AddCustomRect(kGrainSize, kGrainSize);
    if (grain_ >= 0) writeAlpha(atlas_, grain_, noise.data(), kGrainSize, kGrainSize);

    buildFrame(outer_, radiusOuter, line);
    buildFrame(control_, radiusControl, line);
}

void Effects::grain(ImDrawList* dl, ImVec2 min, ImVec2 max, float opacity) const {
    ImFontAtlasRect r;
    if (!atlas_ || opacity <= 0.0f || grain_ < 0 || !atlas_->GetCustomRect(grain_, &r)) return;
    const ImU32 col = IM_COL32(255, 255, 255, static_cast<int>(opacity * 255.0f + 0.5f));
    const ImTextureRef tex = atlas_->TexRef;
    const float n = static_cast<float>(kGrainSize);
    for (float y = min.y; y < max.y; y += n) {
        for (float x = min.x; x < max.x; x += n) {
            const float w = ImMin(n, max.x - x), h = ImMin(n, max.y - y);
            const ImVec2 uv1(r.uv0.x + (r.uv1.x - r.uv0.x) * (w / n), r.uv0.y + (r.uv1.y - r.uv0.y) * (h / n));
            dl->AddImage(tex, ImVec2(x, y), ImVec2(x + w, y + h), r.uv0, uv1, col);
        }
    }
}

void Effects::drawFrame(const Frame& f, ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color) const {
    ImFontAtlasRect r;
    if (!atlas_ || f.id < 0 || !atlas_->GetCustomRect(f.id, &r)) return;
    const float c = static_cast<float>(f.corner);
    if (b.x - a.x < c * 2 || b.y - a.y < c * 2) {
        dl->AddRect(a, b, color);
        return;
    }
    const ImTextureRef tex = atlas_->TexRef;
    const float du = (r.uv1.x - r.uv0.x) / static_cast<float>(r.w), dv = (r.uv1.y - r.uv0.y) / static_cast<float>(r.h);
    const float u[4] = {r.uv0.x, r.uv0.x + du * c, r.uv0.x + du * (c + 1), r.uv1.x};
    const float v[4] = {r.uv0.y, r.uv0.y + dv * c, r.uv0.y + dv * (c + 1), r.uv1.y};
    const float x[4] = {a.x, a.x + c, b.x - c, b.x};
    const float y[4] = {a.y, a.y + c, b.y - c, b.y};
    // Mittelstreifen werden über die Mitte eines einzelnen Texels gestreckt, damit nichts verläuft.
    const float um = (u[1] + u[2]) * 0.5f, vm = (v[1] + v[2]) * 0.5f;
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) {
            if (i == 1 && j == 1) continue;
            const ImVec2 uv0(i == 1 ? um : u[i], j == 1 ? vm : v[j]);
            const ImVec2 uv1(i == 1 ? um : u[i + 1], j == 1 ? vm : v[j + 1]);
            dl->AddImage(tex, ImVec2(x[i], y[j]), ImVec2(x[i + 1], y[j + 1]), uv0, uv1, color);
        }
    }
}

void Effects::frameOuter(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color) const { drawFrame(outer_, dl, min, max, color); }
void Effects::frameControl(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color) const { drawFrame(control_, dl, min, max, color); }

}  // namespace assets
