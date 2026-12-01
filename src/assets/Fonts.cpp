#include "assets/Fonts.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <imgui_freetype.h>
#include <imgui_internal.h>
#include <iterator>
#include <vector>

namespace assets {
namespace {

ImFontLoader g_loader;
bool (*g_loadGlyph)(ImFontAtlas*, ImFontConfig*, ImFontBaked*, void*, int, ImFontGlyph*, float*) = nullptr;
unsigned char g_lut[256];

// FreeType liefert lineare Deckung. Auf dunklem Grund wirkt helle Schrift damit zu dünn,
// deshalb wird die Deckung einmalig beim Rastern mit einer Gamma-Kurve angehoben.
bool loadGlyphGamma(ImFontAtlas* atlas, ImFontConfig* src, ImFontBaked* baked, void* data, int glyphIndex, ImFontGlyph* out, float* advance) {
    if (!g_loadGlyph(atlas, src, baked, data, glyphIndex, out, advance)) return false;
    if (advance != nullptr || out == nullptr || !out->Visible || out->Colored) return true;
    ImTextureRect* r = ImFontAtlasPackGetRectSafe(atlas, out->PackId);
    ImTextureData* tex = atlas->TexData;
    if (r == nullptr || tex == nullptr || tex->Pixels == nullptr) return true;
    const int bpp = tex->BytesPerPixel;
    for (int y = 0; y < r->h; ++y) {
        unsigned char* p = static_cast<unsigned char*>(tex->GetPixelsAt(r->x, r->y + y));
        for (int x = 0; x < r->w; ++x) {
            unsigned char& a = p[x * bpp + (bpp - 1)];
            a = g_lut[a];
        }
    }
    return true;
}

// Schriftdaten bleiben für die gesamte Lebensdauer des Atlas im Speicher (Anforderung seit ImGui 1.92).
std::vector<std::vector<unsigned char>>& fontBlobs() {
    static std::vector<std::vector<unsigned char>> blobs;
    return blobs;
}

const std::vector<unsigned char>* readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return nullptr;
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (data.empty()) return nullptr;
    fontBlobs().push_back(std::move(data));
    return &fontBlobs().back();
}

ImFont* addFont(ImFontAtlas* atlas, const std::vector<unsigned char>* blob, bool merge, int faceIndex) {
    if (blob == nullptr) return nullptr;
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.MergeMode = merge;
    cfg.PixelSnapH = true;
    cfg.FontNo = static_cast<ImU32>(faceIndex);
    cfg.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    return atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(blob->data()), static_cast<int>(blob->size()), 13.0f, &cfg);
}

}  // namespace

FontSet loadFonts(ImFontAtlas* atlas, const std::string& assetDir, float textGamma, std::string& log) {
    for (int i = 0; i < 256; ++i) g_lut[i] = static_cast<unsigned char>(std::pow(static_cast<float>(i) / 255.0f, 1.0f / textGamma) * 255.0f + 0.5f);

    const ImFontLoader* ft = ImGuiFreeType::GetFontLoader();
    g_loader = *ft;
    g_loadGlyph = ft->FontBakedLoadGlyph;
    g_loader.FontBakedLoadGlyph = loadGlyphGamma;
    atlas->ClearFonts();
    fontBlobs().clear();
    fontBlobs().reserve(16);
    atlas->SetFontLoader(&g_loader);
    atlas->FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;

    const std::string dir = assetDir + "/fonts/";
    const char* sys = "C:/Windows/Fonts/";
    auto primary = [&](const char* file, const char* fallback) -> const std::vector<unsigned char>* {
        if (const auto* b = readFile(dir + file)) return b;
        log += std::string("Schrift fehlt, Fallback aktiv: ") + file + "\n";
        return readFile(std::string(sys) + fallback);
    };

    const auto* regular = primary("Inter-Regular.otf", "segoeui.ttf");
    const auto* semibold = primary("Inter-SemiBold.otf", "seguisb.ttf");
    const auto* mono = primary("JetBrainsMono-Regular.ttf", "consola.ttf");
    const auto* display = primary("Rajdhani-SemiBold.ttf", "seguisb.ttf");
    const auto* displayBold = primary("Rajdhani-Bold.ttf", "segoeuib.ttf");

    // CJK-Fallback aus dem System: vereinfachtes Chinesisch, Japanisch, Koreanisch, dazu Symbole.
    struct Fallback {
        const char* file;
        int face;
    };
    const Fallback fallbacks[] = {{"msyh.ttc", 0}, {"YuGothR.ttc", 0}, {"meiryo.ttc", 0}, {"malgun.ttf", 0}, {"seguisym.ttf", 0}};
    std::vector<std::pair<const std::vector<unsigned char>*, int>> merged;
    for (const Fallback& f : fallbacks)
        if (const auto* b = readFile(std::string(sys) + f.file)) merged.emplace_back(b, f.face);
    if (merged.empty()) log += "Kein CJK-Fallback im System gefunden\n";

    FontSet set;
    auto build = [&](const std::vector<unsigned char>* base) -> ImFont* {
        ImFont* font = addFont(atlas, base, false, 0);
        if (font == nullptr) font = atlas->AddFontDefault();
        for (const auto& m : merged) addFont(atlas, m.first, true, m.second);
        return font;
    };
    set.regular = build(regular);
    set.semibold = build(semibold);
    set.mono = build(mono);
    set.display = build(display);
    set.displayBold = build(displayBold);
    return set;
}

}  // namespace assets
