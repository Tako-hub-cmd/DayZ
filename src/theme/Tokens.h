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
    Color base = rgb(0x08080B);
    Color card = rgb(0x0E0E12);
    Color cardHigh = rgb(0x15151B);
    Color hairline = rgb(0x23232C);
    Color hairlineActive = rgb(0x34343F);
    Color text = rgb(0xECEDF2);
    Color textMuted = rgb(0x868694);
    Color textDisabled = rgb(0x4E4E5A);
    Color accent = rgb(0xFF3355);        // einstellbar, siehe withAccent()
    Color accentMuted = rgb(0x4D1420);   // abgeleitet
    Color accentBright = rgb(0xFF6680);  // abgeleitet
    Color warning = rgb(0xFFB347);
    Color success = rgb(0x3DDC97);
    Color focusRing = rgb(0xECEDF2);  // bewusst nicht der Akzent
    Color onAccent = rgb(0x07070A);
    Color scrim = rgb(0x040406, 200);

    float grid = 8;
    float radiusOuter = 12;
    float radiusControl = 8;
    float radiusRow = 6;
    float rowHeight = 30;
    float cardPadding = 14;
    float hairlineWidth = 1;
    float gap = 14;

    float fontBody = 13;
    float fontSmall = 11;
    float fontCaps = 12;         // Kartenköpfe in der Display-Schrift
    float capsTracking = 0.10f;  // em
    float textGamma = 1.45f;     // Deckungskorrektur der Glyphen für helle Schrift auf dunklem Grund

    float animFast = 140;  // ms
    float animBase = 220;
    float animSlow = 320;
    float staggerMs = 28;  // Versatz zwischen Karten beim Tabwechsel

    float grainOpacity = 0.035f;
    float glowSpread = 16;       // Reichweite des Glow-Sprites
    float glowStrength = 0.55f;  // 0 schaltet jeden Glow ab
    float focusRingWidth = 2;
    float focusRingOffset = 2;

    // 3D-Viewport
    Color viewportBg = rgb(0x0A0A0E);
    Color modelBase = rgb(0x2A2A33);
    Color modelRim = rgb(0xFF5C77);  // abgeleitet
    Color gridLine = rgb(0x1C1C24);
    Color skeleton = rgb(0xECEDF2);
    float vignette = 0.55f;
};

Tokens defaults();
Tokens highContrast();

// Akzent-Presets in Anzeigereihenfolge: Neon Rot, Blutrot, Logo-Rot, Magenta, Violett, Cyan, Toxic, Amber.
inline constexpr Color kAccentPresets[8] = {rgb(0xFF3355), rgb(0xE8263F), rgb(0xCE422B), rgb(0xFF2BD6),
                                            rgb(0x9D6BFF), rgb(0x00E5FF), rgb(0x7CFF3A), rgb(0xFFB020)};

Color mix(Color a, Color b, float k);

// Setzt den Akzent und leitet accentMuted, accentBright, onAccent und modelRim daraus ab. Ein zu dunkler
// Akzent wird aufgehellt, bis er auf der Karte 3:1 erreicht; die Schrift darauf erreicht immer 4,5:1.
Tokens withAccent(const Tokens& t, Color accent);

// Lädt ein Theme-JSON über die übergebenen Ausgangswerte. Unbekannte Schlüssel sind ein Fehler,
// fehlende behalten den Ausgangswert.
bool loadFromFile(const std::string& path, Tokens& io, std::string& error);
bool saveToFile(const std::string& path, const Tokens& t, std::string& error);

// Einmalig beim Start und nach Theme-/DPI-Wechsel. Schaltet ImGui-Rundungen und -Rahmen ab.
void applyToImGui(const Tokens& t, float scale, ImGuiStyle& style);

// WCAG-Kontrastverhältnis zweier Farben.
float contrast(Color a, Color b);

}  // namespace theme
