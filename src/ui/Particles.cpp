#include "ui/Particles.h"

#include <cmath>

namespace ui {

float Particles::random() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFFFu) / 16777216.0f;
}

Particles::Particle& Particles::spawn() {
    int pick = 0;
    float oldest = -1.0f;
    for (int i = 0; i < kMax; ++i) {
        const Particle& p = pool_[i];
        if (p.life <= 0.0f) {
            pick = i;
            oldest = 2.0f;
            break;
        }
        const float spent = p.age / p.life;
        if (spent > oldest) {
            oldest = spent;
            pick = i;
        }
    }
    Particle& p = pool_[pick];
    if (p.life <= 0.0f)
        ++alive_;
    else if (p.ember)
        --embers_;
    p = Particle{};
    return p;
}

void Particles::ambient(const ImRect& area, float dt, ImU32 color) {
    area_ = area;
    const float rate = ImMin(12.0f, 0.6f * area.GetWidth() * area.GetHeight() / 100000.0f);  // je Sekunde
    debt_ += rate * ImClamp(dt, 0.0f, 0.1f);
    while (debt_ >= 1.0f) {
        debt_ -= 1.0f;
        if (embers_ >= kMaxEmbers) continue;
        Particle& p = spawn();
        p.ember = true;
        ++embers_;
        p.pos = ImVec2(area.Min.x + random() * area.GetWidth(), area.Min.y + (0.3f + 0.7f * random()) * area.GetHeight());
        p.vel = ImVec2(0.0f, -(12.0f + 18.0f * random()));
        p.life = 4.0f + 4.0f * random();
        p.size = 1.0f + 1.5f * random();
        p.phase = random() * 6.2831853f;
        p.peak = 0.35f * (0.4f + 0.6f * random());
        p.color = color;
    }
}

void Particles::burst(ImVec2 at, ImU32 color, int count) {
    count = ImClamp(count, 0, kMax);
    for (int i = 0; i < count; ++i) {
        Particle& p = spawn();
        const float angle = random() * 6.2831853f, speed = 60.0f + 80.0f * random();
        p.pos = at;
        p.vel = ImVec2(std::cos(angle) * speed, std::sin(angle) * speed);
        p.life = 0.35f + 0.25f * random();
        p.size = 1.5f + 1.5f * random();
        p.peak = 0.9f;
        p.color = color;
    }
}

void Particles::update(float dt) {
    dt = ImClamp(dt, 0.0f, 0.1f);
    alive_ = embers_ = 0;
    for (Particle& p : pool_) {
        if (p.life <= 0.0f) continue;
        p.age += dt;
        if (p.ember) {
            p.pos.x += std::cos(p.phase + p.age * 1.3f) * 7.8f * dt;  // seitliches Pendeln um etwa 6 px
            p.pos.y += p.vel.y * dt;
            if (p.pos.y < area_.Min.y) p.age = p.life;
        } else {
            const float drag = ImMax(0.0f, 1.0f - 3.0f * dt);
            p.vel.x *= drag;
            p.vel.y *= drag;
            p.pos.x += p.vel.x * dt;
            p.pos.y += p.vel.y * dt;
        }
        if (p.age >= p.life) {
            p.life = 0.0f;
            continue;
        }
        ++alive_;
        if (p.ember) ++embers_;
    }
}

void Particles::draw(ImDrawList* dl, const assets::Effects& fx, Layer layer, float alpha) const {
    const bool embers = layer == Layer::Ambient;
    for (const Particle& p : pool_) {
        if (p.life <= 0.0f || p.ember != embers) continue;
        float a = p.peak * alpha, radius = p.size * 2.2f;
        if (p.ember) {
            const float in = ImSaturate(p.age / 0.8f), out = ImSaturate((p.life - p.age) / 1.5f);
            a *= in * out * ImSaturate((p.pos.y - area_.Min.y) / 40.0f);
            radius = p.size * 3.0f;
        } else {
            a *= 1.0f - p.age / p.life;
        }
        const ImU32 av = static_cast<ImU32>(static_cast<float>(p.color >> IM_COL32_A_SHIFT) * ImSaturate(a) + 0.5f);
        if (av == 0) continue;
        fx.dot(dl, p.pos, radius, (p.color & ~IM_COL32_A_MASK) | (av << IM_COL32_A_SHIFT));
    }
}

void Particles::clear() {
    if (alive_ == 0) return;
    for (Particle& p : pool_) p.life = 0.0f;
    alive_ = embers_ = 0;
    debt_ = 0.0f;
}

void Particles::forEach(void (*fn)(ImVec2 pos, void* ctx), void* ctx) const {
    for (const Particle& p : pool_)
        if (p.life > 0.0f) fn(p.pos, ctx);
}

}  // namespace ui
