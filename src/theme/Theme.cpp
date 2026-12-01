#include "theme/Tokens.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>

namespace theme {
namespace {

using json = nlohmann::json;

struct ColorField {
    const char* key;
    Color Tokens::* member;
};
struct FloatField {
    const char* key;
    float Tokens::* member;
    float min, max;
};

const ColorField kColors[] = {
    {"base", &Tokens::base},
    {"card", &Tokens::card},
    {"cardHigh", &Tokens::cardHigh},
    {"hairline", &Tokens::hairline},
    {"hairlineActive", &Tokens::hairlineActive},
    {"text", &Tokens::text},
    {"textMuted", &Tokens::textMuted},
    {"textDisabled", &Tokens::textDisabled},
    {"accent", &Tokens::accent},
    {"accentMuted", &Tokens::accentMuted},
    {"warning", &Tokens::warning},
    {"success", &Tokens::success},
    {"focusRing", &Tokens::focusRing},
    {"onAccent", &Tokens::onAccent},
    {"scrim", &Tokens::scrim},
    {"viewportBg", &Tokens::viewportBg},
    {"modelBase", &Tokens::modelBase},
    {"modelRim", &Tokens::modelRim},
    {"gridLine", &Tokens::gridLine},
    {"skeleton", &Tokens::skeleton},
};

const FloatField kFloats[] = {
    {"grid", &Tokens::grid, 4, 16},
    {"radiusOuter", &Tokens::radiusOuter, 0, 16},
    {"radiusControl", &Tokens::radiusControl, 0, 8},
    {"radiusRow", &Tokens::radiusRow, 0, 8},
    {"rowHeight", &Tokens::rowHeight, 24, 40},
    {"cardPadding", &Tokens::cardPadding, 8, 24},
    {"hairlineWidth", &Tokens::hairlineWidth, 1, 2},
    {"gap", &Tokens::gap, 4, 24},
    {"fontBody", &Tokens::fontBody, 11, 16},
    {"fontSmall", &Tokens::fontSmall, 10, 14},
    {"fontCaps", &Tokens::fontCaps, 9, 12},
    {"capsTracking", &Tokens::capsTracking, 0, 0.2f},
    {"textGamma", &Tokens::textGamma, 1, 2.4f},
    {"animFast", &Tokens::animFast, 0, 400},
    {"animBase", &Tokens::animBase, 0, 400},
    {"animSlow", &Tokens::animSlow, 0, 400},
    {"grainOpacity", &Tokens::grainOpacity, 0, 0.1f},
    {"focusRingWidth", &Tokens::focusRingWidth, 1, 4},
    {"focusRingOffset", &Tokens::focusRingOffset, 0, 4},
    {"vignette", &Tokens::vignette, 0, 1},
};

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parseColor(const std::string& s, Color& out) {
    if ((s.size() != 7 && s.size() != 9) || s[0] != '#') return false;
    std::uint32_t v[4] = {0, 0, 0, 255};
    for (size_t i = 0; i < (s.size() - 1) / 2; ++i) {
        const int hi = hexDigit(s[1 + i * 2]), lo = hexDigit(s[2 + i * 2]);
        if (hi < 0 || lo < 0) return false;
        v[i] = static_cast<std::uint32_t>(hi * 16 + lo);
    }
    out = (v[3] << 24) | (v[2] << 16) | (v[1] << 8) | v[0];
    return true;
}

std::string formatColor(Color c) {
    char buf[16];
    const unsigned r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF, a = (c >> 24) & 0xFF;
    if (a == 255)
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", r, g, b);
    else
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
    return buf;
}

float luminance(Color c) {
    auto lin = [](float u) { return u <= 0.03928f ? u / 12.92f : std::pow((u + 0.055f) / 1.055f, 2.4f); };
    const float r = lin(static_cast<float>(c & 0xFF) / 255.0f);
    const float g = lin(static_cast<float>((c >> 8) & 0xFF) / 255.0f);
    const float b = lin(static_cast<float>((c >> 16) & 0xFF) / 255.0f);
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

}  // namespace

Tokens defaults() { return Tokens{}; }

Tokens highContrast() {
    Tokens t;
    t.base = rgb(0x000000);
    t.card = rgb(0x000000);
    t.cardHigh = rgb(0x1A1A1A);
    t.hairline = rgb(0x8A8A8A);
    t.hairlineActive = rgb(0xFFFFFF);
    t.text = rgb(0xFFFFFF);
    t.textMuted = rgb(0xD0D0D0);
    t.textDisabled = rgb(0x8A8A8A);
    t.accent = rgb(0x8FB4FF);
    t.accentMuted = rgb(0x24407A);
    t.warning = rgb(0xFFD166);
    t.success = rgb(0x7BE0A8);
    t.focusRing = rgb(0xFFFFFF);
    t.onAccent = rgb(0x000000);
    t.scrim = rgb(0x000000, 216);
    t.grainOpacity = 0;
    t.focusRingWidth = 3;
    t.viewportBg = rgb(0x000000);
    t.modelBase = rgb(0x5A5A5A);
    t.modelRim = rgb(0xFFFFFF);
    t.gridLine = rgb(0x6A6A6A);
    t.vignette = 0;
    return t;
}

bool loadFromFile(const std::string& path, Tokens& io, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "Datei nicht lesbar: " + path;
        return false;
    }
    json j = json::parse(in, nullptr, false, true);
    if (j.is_discarded() || !j.is_object()) {
        error = "Kein gültiges JSON-Objekt: " + path;
        return false;
    }
    Tokens t = io;
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string& key = it.key();
        if (key == "name" || key == "$comment") continue;
        if (key == "colors" && it->is_object()) {
            for (auto c = it->begin(); c != it->end(); ++c) {
                bool known = false;
                for (const ColorField& f : kColors) {
                    if (c.key() != f.key) continue;
                    known = true;
                    if (!c->is_string() || !parseColor(c->get<std::string>(), t.*(f.member))) {
                        error = "Farbe '" + c.key() + "' muss #RRGGBB oder #RRGGBBAA sein";
                        return false;
                    }
                }
                if (!known) {
                    error = "Unbekannte Farbe: " + c.key();
                    return false;
                }
            }
            continue;
        }
        if (key == "metrics" && it->is_object()) {
            for (auto m = it->begin(); m != it->end(); ++m) {
                bool known = false;
                for (const FloatField& f : kFloats) {
                    if (m.key() != f.key) continue;
                    known = true;
                    if (!m->is_number()) {
                        error = "Maß '" + m.key() + "' muss eine Zahl sein";
                        return false;
                    }
                    const float v = m->get<float>();
                    if (v < f.min || v > f.max) {
                        error = "Maß '" + m.key() + "' liegt außerhalb des erlaubten Bereichs";
                        return false;
                    }
                    t.*(f.member) = v;
                }
                if (!known) {
                    error = "Unbekanntes Maß: " + m.key();
                    return false;
                }
            }
            continue;
        }
        error = "Unbekannter Schlüssel: " + key;
        return false;
    }
    io = t;
    return true;
}

bool saveToFile(const std::string& path, const Tokens& t, std::string& error) {
    json colors = json::object(), metrics = json::object();
    for (const ColorField& f : kColors) colors[f.key] = formatColor(t.*(f.member));
    for (const FloatField& f : kFloats) metrics[f.key] = t.*(f.member);
    json j = {{"colors", colors}, {"metrics", metrics}};
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "Datei nicht schreibbar: " + path;
        return false;
    }
    out << j.dump(2);
    return true;
}

void applyToImGui(const Tokens& t, float scale, ImGuiStyle& style) {
    style = ImGuiStyle();
    style.WindowRounding = style.ChildRounding = style.FrameRounding = style.PopupRounding = 0;
    style.ScrollbarRounding = style.GrabRounding = style.TabRounding = 0;
    style.WindowBorderSize = style.ChildBorderSize = style.FrameBorderSize = style.PopupBorderSize = 0;
    style.TabBorderSize = 0;
    style.WindowPadding = ImVec2(0, 0);
    style.FramePadding = ImVec2(std::floor(t.grid * scale), std::floor(t.grid * 0.5f * scale));
    style.ItemSpacing = ImVec2(std::floor(t.grid * scale), std::floor(t.grid * scale));
    style.ItemInnerSpacing = ImVec2(std::floor(t.grid * 0.5f * scale), std::floor(t.grid * 0.5f * scale));
    style.WindowMinSize = ImVec2(1, 1);
    style.AntiAliasedLines = true;
    style.AntiAliasedLinesUseTex = false;
    style.AntiAliasedFill = true;
    style.CurveTessellationTol = 0.6f;
    style.CircleTessellationMaxError = 0.2f;

    const ImVec4 clear(0, 0, 0, 0);
    for (int i = 0; i < ImGuiCol_COUNT; ++i) style.Colors[i] = clear;
    style.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(t.text);
    style.Colors[ImGuiCol_TextDisabled] = ImGui::ColorConvertU32ToFloat4(t.textDisabled);
}

float contrast(Color a, Color b) {
    float la = luminance(a), lb = luminance(b);
    if (la < lb) {
        const float tmp = la;
        la = lb;
        lb = tmp;
    }
    return (la + 0.05f) / (lb + 0.05f);
}

}  // namespace theme
