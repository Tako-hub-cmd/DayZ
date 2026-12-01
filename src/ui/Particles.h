#pragma once
#include <cstdint>

#include <imgui.h>
#include <imgui_internal.h>

#include "assets/Effects.h"

namespace ui {

// Fester Pool ohne Allokation. Zwei Arten: Glut, die im Hintergrund langsam aufsteigt, und kurze Funken
// (Burst) an einem Auslöseort. Der Zufall hat einen festen Startwert, damit Bilder reproduzierbar bleiben.
class Particles {
public:
    static constexpr int kMax = 128;
    static constexpr int kMaxEmbers = 96;  // der Rest bleibt für Funken frei
    enum class Layer { Ambient, Burst };

    void ambient(const ImRect& area, float dt, ImU32 color);
    void burst(ImVec2 at, ImU32 color, int count);
    void update(float dt);
    void draw(ImDrawList* dl, const assets::Effects& fx, Layer layer, float alpha) const;
    void clear();
    int alive() const { return alive_; }
    void forEach(void (*fn)(ImVec2 pos, void* ctx), void* ctx) const;

private:
    struct Particle {
        ImVec2 pos, vel;
        float age = 0, life = 0;  // life == 0: frei
        float size = 0, phase = 0, peak = 0;
        ImU32 color = 0;
        bool ember = false;
    };
    Particle& spawn();
    float random();  // 0..1

    Particle pool_[kMax];
    ImRect area_;
    int alive_ = 0, embers_ = 0;
    float debt_ = 0;
    std::uint32_t rng_ = 0x9E3779B9u;
};

}  // namespace ui
