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
    if (dot_ >= 0) atlas_->RemoveCustomRect(dot_);
    grain_ = dot_ = outer_.id = control_.id = -1;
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

    std::vector<unsigned char> soft(static_cast<size_t>(kDotSize) * kDotSize);
    const float dotHalf = static_cast<float>(kDotSize) * 0.5f;
    for (int y = 0; y < kDotSize; ++y) {
        for (int x = 0; x < kDotSize; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - dotHalf, dy = static_cast<float>(y) + 0.5f - dotHalf;
            const float fall = saturate(1.0f - std::sqrt(dx * dx + dy * dy) / (dotHalf - 1.0f));
            soft[static_cast<size_t>(y) * kDotSize + x] = static_cast<unsigned char>(fall * fall * 255.0f + 0.5f);
        }
    }
    dot_ = atlas_->AddCustomRect(kDotSize, kDotSize);
    if (dot_ >= 0) writeAlpha(atlas_, dot_, soft.data(), kDotSize, kDotSize);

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

void Effects::glow(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, float rounding, float spread) const {
    const ImU32 alpha = color >> IM_COL32_A_SHIFT;
    if (alpha == 0 || spread <= 0.0f || b.x <= a.x || b.y <= a.y) return;
    // Ringe um die Kontur; Deckkraft je Ring folgt (1 - x)^2,2 und ist zwischen den Ringen linear.
    constexpr int kArc = 6, kRings = 5, kPoints = 4 * (kArc + 1);
    static const float kAt[kRings] = {0.0f, 0.15f, 0.35f, 0.62f, 1.0f};
    static const float kFall[kRings] = {1.0f, 0.70f, 0.39f, 0.12f, 0.0f};
    static float unit[kArc + 1][2];
    static bool unitReady = false;
    if (!unitReady) {
        for (int i = 0; i <= kArc; ++i) {
            const float ang = static_cast<float>(i) / static_cast<float>(kArc) * 1.57079632679f;
            unit[i][0] = std::cos(ang);
            unit[i][1] = std::sin(ang);
        }
        unitReady = true;
    }
    const float r = ImMax(0.0f, ImMin(rounding, ImMin(b.x - a.x, b.y - a.y) * 0.5f));
    // Viertelkreise ab unten rechts, im Uhrzeigersinn auf dem Bildschirm (y nach unten).
    const ImVec2 centers[4] = {ImVec2(b.x - r, b.y - r), ImVec2(a.x + r, b.y - r), ImVec2(a.x + r, a.y + r), ImVec2(b.x - r, a.y + r)};
    dl->PrimReserve(kPoints * (kRings - 1) * 6, kPoints * kRings);
    const ImVec2 uv = dl->_Data->TexUvWhitePixel;
    const unsigned int first = dl->_VtxCurrentIdx;
    const ImU32 rgb = color & ~IM_COL32_A_MASK;
    for (int i = 0; i < kPoints; ++i) {
        const int corner = i / (kArc + 1), step = i % (kArc + 1);
        float nx = unit[step][0], ny = unit[step][1];
        for (int q = 0; q < corner; ++q) {  // Drehung um 90 Grad je Ecke
            const float tmp = nx;
            nx = -ny;
            ny = tmp;
        }
        for (int k = 0; k < kRings; ++k) {
            const float d = r + spread * kAt[k];
            const ImU32 av = static_cast<ImU32>(static_cast<float>(alpha) * kFall[k] + 0.5f);
            dl->PrimWriteVtx(ImVec2(centers[corner].x + nx * d, centers[corner].y + ny * d), uv, rgb | (av << IM_COL32_A_SHIFT));
        }
    }
    for (int i = 0; i < kPoints; ++i) {
        const unsigned int p = first + static_cast<unsigned int>(i * kRings), q = first + static_cast<unsigned int>(((i + 1) % kPoints) * kRings);
        for (unsigned int k = 0; k + 1 < static_cast<unsigned int>(kRings); ++k) {
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(p + k));
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(p + k + 1));
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(q + k + 1));
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(p + k));
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(q + k + 1));
            dl->PrimWriteIdx(static_cast<ImDrawIdx>(q + k));
        }
    }
}

void Effects::dot(ImDrawList* dl, ImVec2 center, float radius, ImU32 color) const {
    ImFontAtlasRect r;
    if (!atlas_ || radius <= 0.0f || dot_ < 0 || (color >> IM_COL32_A_SHIFT) == 0 || !atlas_->GetCustomRect(dot_, &r)) return;
    dl->AddImage(atlas_->TexRef, ImVec2(center.x - radius, center.y - radius), ImVec2(center.x + radius, center.y + radius), r.uv0, r.uv1, color);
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
