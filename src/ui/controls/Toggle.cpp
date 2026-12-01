#include "ui/controls/Controls.h"

namespace ui {

bool Toggle::draw(const ImRect& r, bool& value) {
    const theme::Tokens& t = ui_.t;
    const Hit h = hit(r);
    bool changed = false;
    if (h.activated) {
        value = !value;
        changed = true;
    }
    if (h.focused && !ui_.typing()) {
        if (ui_.key(ImGuiKey_LeftArrow, false) && value) {
            value = false;
            changed = true;
        }
        if (ui_.key(ImGuiKey_RightArrow, false) && !value) {
            value = true;
            changed = true;
        }
    }

    const float target = mixed_ ? 0.5f : (value ? 1.0f : 0.0f);
    const float p = frozen_ >= 0.0f ? frozen_ : anim(0, target, t.animBase);                       // Farbe: ohne Überschwingen
    const float slide = frozen_ >= 0.0f ? frozen_ : ImClamp(spring(3, target, 7.0f, 0.6f), -0.1f, 1.1f);  // Lage: federt nach
    const float hov = anim(1, h.hovered ? 1.0f : 0.0f, t.animFast);
    const float press = anim(2, h.held ? 1.0f : 0.0f, t.animFast);
    const float rad = r.GetHeight() * 0.5f;

    const ImU32 onFrom = disabled_ ? t.accentMuted : t.accent, onTo = disabled_ ? t.accentMuted : t.accentBright;
    if (!disabled_ && p > 0.01f) ui_.glow(r, t.accent, rad, 0.8f * p);
    ui_.fill(r, disabled_ ? t.card : t.cardHigh, rad);
    if (p > 0.0f) ui_.gradient(r, Ui::withAlpha(onFrom, p), Ui::withAlpha(onTo, p), rad, true);
    if (p < 1.0f) ui_.stroke(r, Ui::withAlpha(disabled_ ? t.hairline : Ui::mix(t.hairlineActive, t.textMuted, hov), 1.0f - p), rad);

    // Runder Knopf; gedrückt wird er zur kurzen Pille. An sitzt ein Akzentpunkt darin, gemischt ein Strich.
    const float pad = ui_.px(3), base = r.GetHeight() - pad * 2, grow = press * ui_.px(3);
    const float travel = r.GetWidth() - pad * 2 - base;
    float x = r.Min.x + pad + travel * slide;
    if (slide > 0.5f) x -= grow;
    const ImRect knobRect(x, r.Min.y + pad, x + base + grow, r.Max.y - pad);
    const ImU32 knob = disabled_ ? t.textDisabled : Ui::mix(Ui::mix(t.textMuted, t.text, hov * 0.5f), t.text, p);
    ui_.fill(knobRect, knob, base * 0.5f);
    const ImVec2 centre((knobRect.Min.x + knobRect.Max.x) * 0.5f, (knobRect.Min.y + knobRect.Max.y) * 0.5f);
    if (mixed_)
        ui_.fill(ImRect(centre.x - ui_.px(3), centre.y - ui_.px(1), centre.x + ui_.px(3), centre.y + ui_.px(1)), onFrom, ui_.px(1));
    else if (p > 0.5f)
        ui_.dl->AddCircleFilled(centre, ui_.px(2), ui_.col(Ui::withAlpha(onFrom, ImSaturate(p * 2.0f - 1.0f))), 12);

    if (changed && value && !disabled_ && ui_.particlesOn && !ui_.reduceMotion)
        ui_.particles.burst(ImVec2(r.Max.x - pad - base * 0.5f, (r.Min.y + r.Max.y) * 0.5f), t.accentBright, 8);
    if (h.ring) ui_.ring(r, rad);
    return changed;
}

bool Checkbox::draw(const ImRect& r, Check& state) {
    const theme::Tokens& t = ui_.t;
    const Hit h = hit(r);
    bool changed = false;
    if (h.activated) {
        state = state == Check::On ? Check::Off : Check::On;
        changed = true;
    }
    const float p = anim(0, state != Check::Off ? 1.0f : 0.0f, t.animBase);
    const float hov = anim(1, h.hovered ? 1.0f : 0.0f, t.animFast);
    const float rad = ui_.px(5);
    const ImU32 on = disabled_ ? t.accentMuted : t.accent;
    ui_.fill(r, Ui::mix(disabled_ ? t.card : t.cardHigh, on, p), rad);
    if (p < 1.0f) ui_.stroke(r, Ui::withAlpha(disabled_ ? t.hairline : Ui::mix(t.hairlineActive, t.textMuted, hov), 1.0f - p), rad);

    const ImU32 mark = ui_.col(Ui::withAlpha(disabled_ ? t.textDisabled : t.onAccent, p));
    const float w = r.GetWidth(), th = ImMax(1.0f, ui_.px(2));
    if (state == Check::Mixed) {
        const float y = ImFloor(r.Min.y + (r.GetHeight() - th) * 0.5f);
        ui_.dl->AddRectFilled(ImVec2(r.Min.x + ui_.px(4), y), ImVec2(r.Max.x - ui_.px(4), y + th), mark);
    } else if (p > 0.01f) {
        // Der Haken wird mit dem Fortschritt gezeichnet: erst der kurze, dann der lange Strich.
        const ImVec2 a(r.Min.x + w * 0.22f, r.Min.y + w * 0.52f), b(r.Min.x + w * 0.42f, r.Min.y + w * 0.72f), c(r.Min.x + w * 0.80f, r.Min.y + w * 0.30f);
        const float k1 = ImSaturate(p / 0.4f), k2 = ImSaturate((p - 0.4f) / 0.6f);
        ui_.dl->PathLineTo(a);
        ui_.dl->PathLineTo(ImLerp(a, b, k1));
        if (k2 > 0.0f) ui_.dl->PathLineTo(ImLerp(b, c, k2));
        ui_.dl->PathStroke(mark, ImDrawFlags_None, th);
    }
    if (h.ring) ui_.ring(r, rad);
    return changed;
}

bool Checkbox::draw(const ImRect& r, bool& value) {
    Check c = value ? Check::On : Check::Off;
    const bool changed = draw(r, c);
    value = c == Check::On;
    return changed;
}

float Chip::width(const Ui& ui, const char* label, const char* count) {
    float w = ui.px(8) + ui.px(8) + ui.px(6) + ui.measure(Font::Small, label).x + ui.px(8);
    if (count && *count) w += ui.px(6) + ui.measure(Font::MonoSmall, count).x;
    return ImFloor(w);
}

bool Chip::draw(const ImRect& r, const char* label, const char* count, bool& on) {
    const theme::Tokens& t = ui_.t;
    const Hit h = hit(r);
    bool changed = false;
    if (h.activated) {
        on = !on;
        changed = true;
    }
    const float p = anim(0, on ? 1.0f : 0.0f, t.animBase);
    const float hov = anim(1, h.hovered ? 1.0f : 0.0f, t.animFast);
    const float rad = ui_.px(t.radiusControl);
    ui_.fill(r, Ui::mix(t.base, t.accentMuted, p), rad);
    ui_.frameCtl(r, Ui::mix(Ui::mix(t.hairline, t.hairlineActive, hov), t.accent, p));

    // Marke links: hohl = aus, gefüllt = an. Der Platz ist immer reserviert, die Breite bleibt gleich.
    const ImU32 ink = disabled_ ? t.textDisabled : Ui::mix(t.textMuted, t.text, ImMax(p, hov));
    const float m = ui_.px(8), my = ImFloor(r.Min.y + (r.GetHeight() - m) * 0.5f);
    const ImRect marker(r.Min.x + ui_.px(8), my, r.Min.x + ui_.px(8) + m, my + m);
    ui_.fill(marker, Ui::withAlpha(ink, p));
    ui_.stroke(marker, ink);

    const float x = marker.Max.x + ui_.px(6);
    const float lw = ui_.measure(Font::Small, label).x;
    ui_.textIn(ImRect(x, r.Min.y, x + lw + 1, r.Max.y), Align::Left, ink, Font::Small, label);
    if (count && *count) ui_.textIn(ImRect(x + lw + ui_.px(6), r.Min.y, r.Max.x - ui_.px(8) + 1, r.Max.y), Align::Left, disabled_ ? t.textDisabled : t.textMuted, Font::MonoSmall, count);
    if (h.ring) ui_.ring(r, rad);
    return changed;
}

bool Swatches::draw(const ImRect& r, std::span<const ImU32> colors, int& index) {
    const theme::Tokens& t = ui_.t;
    const int n = static_cast<int>(colors.size());
    const bool focused = ui_.focus.add(id_, disabled_);
    bool changed = false;
    const float size = ui_.px(16), gap = ui_.px(8);
    const float y = ImFloor(r.Min.y + (r.GetHeight() - size) * 0.5f);
    const float savedAlpha = ui_.alpha;
    if (disabled_) ui_.alpha *= 0.4f;
    for (int i = 0; i < n; ++i) {
        const float x = r.Min.x + static_cast<float>(i) * (size + gap);
        const ImRect box(x, y, x + size, y + size);
        const Hit h = ui_.hit(ui_.id(i, id_), box, disabled_, false);
        if (h.pressed) ui_.focus.set(id_, false);
        if (h.clicked && index != i) {
            index = i;
            changed = true;
        }
        ui_.fill(box, colors[static_cast<size_t>(i)], ui_.px(t.radiusControl));
        if (i == index) {
            // Auswahl über Form: zweiter Rahmen mit Abstand.
            const float o = ui_.px(3);
            ui_.stroke(ImRect(box.Min.x - o, box.Min.y - o, box.Max.x + o, box.Max.y + o), t.text, ui_.px(t.radiusControl) + o);
        } else if (h.hovered) {
            ui_.stroke(box, t.text, ui_.px(t.radiusControl));
        }
    }
    ui_.alpha = savedAlpha;
    if (focused && !ui_.typing() && n > 0) {
        int next = index;
        if (ui_.key(ImGuiKey_LeftArrow)) next = ImMax(0, index - 1);
        if (ui_.key(ImGuiKey_RightArrow)) next = ImMin(n - 1, index + 1);
        if (next != index) {
            index = next;
            changed = true;
        }
        if (ui_.focus.keyboard()) ui_.ring(ImRect(r.Min.x - ui_.px(3), y - ui_.px(3), r.Min.x + width(ui_, n) + ui_.px(3), y + size + ui_.px(3)), ui_.px(t.radiusControl));
    }
    return changed;
}

}  // namespace ui
