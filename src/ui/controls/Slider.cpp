#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "ui/controls/Controls.h"

namespace ui {
namespace {

float snapValue(float v, float min, float max, float step) {
    if (step > 0.0f) v = min + std::round((v - min) / step) * step;
    return ImClamp(v, min, max);
}

}  // namespace

bool Slider::draw(const ImRect& r, float& value) {
    const theme::Tokens& t = ui_.t;
    const ImGuiIO& io = ImGui::GetIO();
    const float inset = ui_.px(6);
    const float x0 = r.Min.x + inset, x1 = r.Max.x - inset, span = ImMax(1.0f, x1 - x0);
    const float cy = r.Min.y + ui_.px(compact_ ? 8 : 10);
    const Hit h = hit(compact_ ? r : ImRect(r.Min.x, r.Min.y, r.Max.x, r.Min.y + ui_.px(20)));
    held_ = h.held;

    float next = value;
    if (h.held) {
        next = min_ + ImSaturate((io.MousePos.x - x0) / span) * (max_ - min_);
        // Rastpunkte: in der Nähe einer Hauptkerbe springt der Wert auf die Kerbe.
        if (major_ > 0.0f && !io.KeyAlt) {
            const float nearest = std::round(next / major_) * major_;
            if (nearest >= min_ && nearest <= max_ && ImFabs(nearest - next) / (max_ - min_) * span < ui_.px(6)) next = nearest;
        }
        next = snapValue(next, min_, max_, step_);
    }
    if (h.focused && !ui_.typing()) {
        const float big = step_ * 10.0f, small = io.KeyShift ? big : step_;
        if (ui_.key(ImGuiKey_LeftArrow) || ui_.key(ImGuiKey_DownArrow)) next = snapValue(value - small, min_, max_, step_);
        if (ui_.key(ImGuiKey_RightArrow) || ui_.key(ImGuiKey_UpArrow)) next = snapValue(value + small, min_, max_, step_);
        if (ui_.key(ImGuiKey_PageDown)) next = snapValue(value - big, min_, max_, step_);
        if (ui_.key(ImGuiKey_PageUp)) next = snapValue(value + big, min_, max_, step_);
        if (ui_.key(ImGuiKey_Home, false)) next = min_;
        if (ui_.key(ImGuiKey_End, false)) next = max_;
    }
    const bool changed = next != value;
    value = next;

    const bool grabbed = h.held || forceGrab_;
    const float hov = anim(0, h.hovered ? 1.0f : 0.0f, t.animFast);
    const float grab = anim(1, grabbed ? 1.0f : 0.0f, t.animFast);
    const float k = (ImClamp(value, min_, max_) - min_) / (max_ - min_);
    const float tx = ImFloor(x0 + k * span);
    const ImU32 active = disabled_ ? t.accentMuted : t.accent;
    const ImU32 muted = disabled_ ? t.textDisabled : t.textMuted;

    // Spur: 2 px, links vom Griff im Akzent (Wert).
    const float th = ImMax(2.0f, ui_.px(2));
    ui_.fill(ImRect(x0, cy - th * 0.5f, x1, cy + th * 0.5f), t.hairlineActive);
    ui_.fill(ImRect(x0, cy - th * 0.5f, tx, cy + th * 0.5f), active);

    // Kerben und Beschriftung der Hauptkerben.
    const float tickY = r.Min.y + ui_.px(compact_ ? 16 : 22), labelY = r.Min.y + ui_.px(31);
    const float tickW = ImMax(1.0f, ui_.px(1));
    auto tick = [&](float v, bool isMajor) {
        const float x = ImFloor(x0 + (v - min_) / (max_ - min_) * span);
        ui_.fill(ImRect(x, tickY, x + tickW, tickY + ui_.px(compact_ ? (isMajor ? 5 : 3) : (isMajor ? 7 : 4))), isMajor ? muted : t.hairlineActive);
        if (!isMajor || compact_) return;
        char label[16];
        std::snprintf(label, sizeof(label), "%.0f", v);
        const float lw = ui_.measure(Font::MonoSmall, label).x;
        const float lx = ImClamp(x - lw * 0.5f, r.Min.x, r.Max.x - lw);
        ui_.text(ImVec2(lx, labelY), muted, Font::MonoSmall, label);
    };
    if (minor_ > 0.0f) {
        for (float v = std::ceil(min_ / minor_) * minor_; v <= max_ + 1e-3f; v += minor_) {
            const bool isMajor = major_ > 0.0f && ImFabs(std::remainder(v, major_)) < 1e-3f;
            if (ImFabs(v - min_) > 1e-3f && ImFabs(v - max_) > 1e-3f) tick(v, isMajor);
        }
    }
    tick(min_, true);
    tick(max_, true);

    // Griff: wächst beim Greifen und trägt dann zwei Rillen, damit der Zustand ohne Farbe lesbar ist.
    const float w = ui_.px(compact_ ? 8 : 10) + ImFloor(grab * ui_.px(2)), hgt = ui_.px(compact_ ? 12 : 16) + ImFloor(grab * ui_.px(2));
    const ImRect thumb(tx - ImFloor(w * 0.5f), cy - ImFloor(hgt * 0.5f), tx - ImFloor(w * 0.5f) + w, cy - ImFloor(hgt * 0.5f) + hgt);
    ui_.fill(thumb, disabled_ ? t.textDisabled : Ui::mix(t.text, IM_COL32_WHITE, hov * 0.5f), ui_.px(t.radiusControl));
    if (grab > 0.01f) {
        ui_.stroke(ImRect(thumb.Min.x - ui_.px(2), thumb.Min.y - ui_.px(2), thumb.Max.x + ui_.px(2), thumb.Max.y + ui_.px(2)), Ui::withAlpha(active, grab), ui_.px(t.radiusControl) + ui_.px(2));
        const ImU32 groove = Ui::withAlpha(t.base, grab);
        const float gi = ui_.px(compact_ ? 3 : 5);
        ui_.fill(ImRect(tx - ui_.px(2), thumb.Min.y + gi, tx - ui_.px(1), thumb.Max.y - gi), groove);
        ui_.fill(ImRect(tx + ui_.px(1), thumb.Min.y + gi, tx + ui_.px(2), thumb.Max.y - gi), groove);
    }
    if (h.ring) ui_.ring(thumb, ui_.px(t.radiusControl));
    return changed;
}

bool NumberField::draw(const ImRect& r, float& value) {
    const theme::Tokens& t = ui_.t;
    const ImGuiIO& io = ImGui::GetIO();
    NumberEditState& st = ui_.number;
    const Hit h = hit(r);
    const float rad = ui_.px(t.radiusControl);
    bool changed = false;

    auto commit = [&]() {
        for (char* p = st.text; *p; ++p)
            if (*p == ',') *p = '.';
        char* end = nullptr;
        const float parsed = std::strtof(st.text, &end);
        if (end != st.text) {
            // Grenzwerte: Eingaben außerhalb werden auf die Grenze gesetzt und auf die Rastung gerundet.
            const float v = snapValue(parsed, min_, max_, step_);
            changed = v != value;
            value = v;
        }
        st.id = 0;
    };

    // Direkteingabe verlassen, sobald der Fokus weg ist: Wert übernehmen.
    if (st.id == id_ && !h.focused) commit();

    if (st.id == id_) {
        if (ui_.layers.open(ui_.id(7, id_))) {
            st.id = 0;  // Esc verwirft die Eingabe
        } else {
            ui_.fill(r, t.base, rad);
            ui_.frameCtl(r, t.accent);
            const ImRect inner(r.Min.x + ui_.px(6), r.Min.y, r.Max.x - ui_.px(6), r.Max.y);
            const EditResult e = ui_.editText(id_, inner, st.text, static_cast<int>(sizeof(st.text)), Font::Mono, t.text, h, false, true);
            if (e.enter) commit();
            ui_.ring(r, rad);
            return changed;
        }
    }

    if (h.pressed) {
        st.dragId = id_;
        st.dragValue = value;
        st.dragX = io.MousePos.x;
    }
    const bool dragging = h.held && st.dragId == id_ && ImGui::IsMouseDragging(0, ui_.px(2));
    if (dragging) {
        // Ziehen: 4 px pro Schritt, mit Umschalt zehnfach.
        const float steps = std::round((io.MousePos.x - st.dragX) / ui_.px(4)) * (io.KeyShift ? 10.0f : 1.0f);
        const float v = snapValue(st.dragValue + steps * step_, min_, max_, step_);
        changed = v != value;
        value = v;
    }
    if (h.hovered || h.held) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (h.focused && !ui_.typing()) {
        float v = value;
        if (ui_.key(ImGuiKey_UpArrow) || ui_.key(ImGuiKey_RightArrow)) v = snapValue(value + step_ * (io.KeyShift ? 10.0f : 1.0f), min_, max_, step_);
        if (ui_.key(ImGuiKey_DownArrow) || ui_.key(ImGuiKey_LeftArrow)) v = snapValue(value - step_ * (io.KeyShift ? 10.0f : 1.0f), min_, max_, step_);
        if (v != value) {
            value = v;
            changed = true;
        }
    }
    const bool startEdit = h.dbl || (h.focused && !ui_.typing() && (ui_.key(ImGuiKey_Enter, false) || ui_.key(ImGuiKey_KeypadEnter, false)));
    if (startEdit && !disabled_) {
        st.id = id_;
        std::snprintf(st.text, sizeof(st.text), "%.*f", decimals_, static_cast<double>(value));
        ui_.edit.id = 0;
        ui_.focus.set(id_, ui_.focus.keyboard());
    }

    const float hov = anim(0, h.hovered ? 1.0f : 0.0f, t.animFast);
    ui_.fill(r, disabled_ ? t.card : t.base, rad);
    ui_.frameCtl(r, dragging ? t.accent : (disabled_ ? t.hairline : Ui::mix(t.hairlineActive, t.textMuted, hov)));
    char text[32];
    std::snprintf(text, sizeof(text), "%.*f", decimals_, static_cast<double>(value));
    const float unitW = unit_ && *unit_ ? ui_.measure(Font::Small, unit_).x + ui_.px(4) : 0.0f;
    const float right = r.Max.x - ui_.px(6);
    if (unitW > 0.0f) ui_.textIn(ImRect(right - unitW + ui_.px(4), r.Min.y, right + 1, r.Max.y), Align::Left, disabled_ ? t.textDisabled : t.textMuted, Font::Small, unit_);
    ui_.textIn(ImRect(r.Min.x + ui_.px(6), r.Min.y, right - unitW, r.Max.y), Align::Right, disabled_ ? t.textDisabled : t.text, Font::Mono, text);
    if (h.ring) ui_.ring(r, rad);
    return changed;
}

}  // namespace ui
