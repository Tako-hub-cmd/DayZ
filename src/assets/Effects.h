#pragma once
#include <imgui.h>

// Selbst erzeugte Effekt-Sprites. Sie liegen als Custom-Rects im ImGui-Font-Atlas, also in derselben
// Textur wie Schrift und Flächen: Text, Rahmen und Korn landen im selben Draw-Call.
// Pro DPI-Stufe genau einmal erzeugt (rebuild), nie pro Frame.
namespace assets {

class Effects {
public:
    // radiusOuter/radiusControl in Gerätepixeln.
    void rebuild(ImFontAtlas* atlas, float scale, float radiusOuter, float radiusControl);
    void release();
    bool ready() const { return atlas_ != nullptr; }

    // Korn als eine Kachel, 1:1 in Gerätepixeln gekachelt.
    void grain(ImDrawList* dl, ImVec2 min, ImVec2 max, float opacity) const;

    // 1-px-Hairline-Rahmen mit Außen- bzw. Control-Radius, exakt auf Pixelkanten.
    void frameOuter(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color) const;
    void frameControl(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color) const;

private:
    struct Frame {
        ImFontAtlasRectId id = -1;
        int corner = 0;
    };
    void buildFrame(Frame& f, float radius, int line);
    void drawFrame(const Frame& f, ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color) const;

    ImFontAtlas* atlas_ = nullptr;
    ImFontAtlasRectId grain_ = -1;
    Frame outer_, control_;
    static constexpr int kGrainSize = 128;
};

}  // namespace assets
