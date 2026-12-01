#pragma once
#include <cstdint>
#include <string>

struct ImGuiStyle;

namespace theme {

// Farben als 0xAABBGGRR (identisch zu ImU32 / IM_COL32).
using Color = std::uint32_t;

constexpr Color rgb(std::uint32_t hex, std::uint8_t a = 255) {
    return (static_cast<Color>(a) << 24) | ((hex & 0xFFu) << 16) | (hex & 0xFF00u) | ((hex >> 16) & 0xFFu);
}

// Alle Maße in Pixeln bei 100 %. Skalierung geschieht ausschließlich über Ui::px().
struct Tokens {
    Color base = rgb(0x0B0D11);
    Color card = rgb(0x101318);
    Color cardHigh = rgb(0x161A21);
    Color hairline = rgb(0x1F2430);
    Color hairlineActive = rgb(0x2C3444);
    Color text = rgb(0xE4E8EF);
    Color textMuted = rgb(0x78818F);
    Color textDisabled = rgb(0x4A5261);
    Color accent = rgb(0x4C6EF5);
    Color accentMuted = rgb(0x2A3B7A);
    Color warning = rgb(0xE0A458);
    Color success = rgb(0x4FA97A);
    Color focusRing = rgb(0xE4E8EF);  // bewusst nicht der Akzent
    Color onAccent = rgb(0x06070A);
    Color scrim = rgb(0x05060A, 184);

    float grid = 8;
    float radiusOuter = 6;
    float radiusControl = 2;
    float radiusRow = 0;
    float rowHeight = 28;
    float cardPadding = 12;
    float hairlineWidth = 1;
    float gap = 12;

    float fontBody = 13;
    float fontSmall = 11;
    float fontCaps = 10;
    float capsTracking = 0.06f;  // em
    float textGamma = 1.45f;     // Deckungskorrektur der Glyphen für helle Schrift auf dunklem Grund

    float animFast = 120;  // ms
    float animBase = 160;
    float animSlow = 200;

    float grainOpacity = 0.035f;
    float focusRingWidth = 2;
    float focusRingOffset = 2;

    // 3D-Viewport
    Color viewportBg = rgb(0x0E1116);
    Color modelBase = rgb(0x3A4353);
    Color modelRim = rgb(0x9FB1FF);
    Color gridLine = rgb(0x2C3444);
    Color skeleton = rgb(0xE4E8EF);
    float vignette = 0.55f;
};

Tokens defaults();
Tokens highContrast();

// Lädt ein Theme-JSON über die übergebenen Ausgangswerte. Unbekannte Schlüssel sind ein Fehler,
// fehlende behalten den Ausgangswert.
bool loadFromFile(const std::string& path, Tokens& io, std::string& error);
bool saveToFile(const std::string& path, const Tokens& t, std::string& error);

// Einmalig beim Start und nach Theme-/DPI-Wechsel. Schaltet ImGui-Rundungen und -Rahmen ab.
void applyToImGui(const Tokens& t, float scale, ImGuiStyle& style);

// WCAG-Kontrastverhältnis zweier Farben.
float contrast(Color a, Color b);

}  // namespace theme
