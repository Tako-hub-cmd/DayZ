#include "ui/controls/Controls.h"

namespace ui {

float Button::width(const Ui& ui, const char* label, bool withIcon) {
    if (!label) return ui.px(ui.t.rowHeight);
    float w = ui.px(12) * 2 + ui.measure(Font::Body, label).x;
    if (withIcon) w += ui.px(16) + ui.px(6);
    return ImFloor(w + 0.5f);
}

bool Button::draw(const ImRect& r, const char* label) {
    const theme::Tokens& t = ui_.t;
    const bool inactive = disabled_ || loading_;
    Hit h = hit(r);
    if (loading_) h.activated = false;
    const float hov = anim(0, h.hovered && !loading_ ? 1.0f : 0.0f, t.animFast);
    const float press = anim(1, h.held && !loading_ ? 1.0f : 0.0f, t.animFast);
    const float rad = ui_.px(t.radiusControl);

    ImU32 fill = 0, frame = 0, ink = t.text;
    switch (kind_) {
        case Kind::Primary:
            fill = Ui::mix(Ui::mix(t.accent, IM_COL32_WHITE, hov * 0.10f), IM_COL32_BLACK, press * 0.16f);
            frame = fill;
            ink = t.onAccent;
            break;
        case Kind::Secondary:
            fill = Ui::mix(t.cardHigh, t.hairline, press);
            frame = Ui::mix(t.hairlineActive, t.textMuted, hov);
            break;
        case Kind::Ghost:
            fill = Ui::withAlpha(Ui::mix(t.cardHigh, t.hairline, press), ImMax(hov, press));
            frame = Ui::withAlpha(t.hairlineActive, hov);
            ink = Ui::mix(t.textMuted, t.text, hov);
            break;
        case Kind::Danger:
            fill = Ui::withAlpha(t.warning, 0.10f + hov * 0.08f + press * 0.08f);
            frame = t.warning;
            ink = t.warning;
            break;
    }
    if (disabled_) {
        fill = kind_ == Kind::Ghost ? 0 : t.card;
        frame = kind_ == Kind::Ghost ? 0 : t.hairline;
        ink = t.textDisabled;
    }
    if (fill & IM_COL32_A_MASK) ui_.fill(r, fill, rad);
    if (frame & IM_COL32_A_MASK) ui_.frameCtl(r, frame);

    // Inhalt zentriert. Im Ladezustand ersetzt der Ring das Icon, die Breite bleibt unverändert.
    const bool showIcon = hasIcon_ || loading_;
    const float iconW = showIcon ? ui_.px(16) : 0.0f;
    const float gap = showIcon && label ? ui_.px(6) : 0.0f;
    const Font font = kind_ == Kind::Primary ? Font::Title : Font::Body;
    const float labelW = label ? ui_.measure(font, label).x : 0.0f;
    float x = ImFloor(r.Min.x + (r.GetWidth() - (iconW + gap + labelW)) * 0.5f);
    if (showIcon) {
        const ImRect box(x, r.Min.y, x + iconW, r.Max.y);
        if (loading_) {
            const float a0 = ui_.reduceMotion ? 0.0f : static_cast<float>(ImFmod(static_cast<float>(ui_.time) * 5.0f, IM_PI * 2.0f));
            ui_.dl->PathArcTo(box.GetCenter(), ui_.px(6), a0, a0 + IM_PI * 1.4f, 20);
            ui_.dl->PathStroke(ui_.col(ink), ImDrawFlags_None, ImMax(1.0f, 1.5f * ui_.s));
        } else {
            ui_.icon(icon_, box, ink);
        }
        x += iconW + gap;
    }
    if (label) ui_.textIn(ImRect(x, r.Min.y, x + labelW + 1, r.Max.y), Align::Left, ink, font, label);
    if (h.ring) ui_.ring(r, rad);
    return h.activated && !inactive;
}

ImVec2 IconTabs::size(const Ui& ui, int count) {
    return ImVec2(ui.px(48) * static_cast<float>(count) + ui.px(2) * static_cast<float>(count - 1) + ui.px(2) * 2, ui.px(44));
}

bool IconTabs::draw(const ImRect& r, std::span<const Icon> icons, std::span<const char* const> tips, int& index) {
    const theme::Tokens& t = ui_.t;
    const int n = static_cast<int>(icons.size());
    const bool focused = ui_.focus.add(id_, disabled_);
    bool changed = false;

    // Eingesenktes Pill: dunkler als die Karte, Hairline als Innenkante.
    ui_.fill(r, t.base, ui_.px(t.radiusOuter));
    ui_.frame(r, t.hairline);

    // Zellen 48 x 40, Icon 22 px mit 2,4 px Strich, exakt auf die Mitte der gezeichneten Form zentriert und auf gleiche Formgröße gebracht.
    const float pad = ui_.px(2), tabW = ui_.px(48), step = tabW + ui_.px(2);
    const float pos = anim(0, static_cast<float>(index), t.animSlow);
    const float ix = ImFloor(r.Min.x + pad + pos * step);
    const ImRect indicator(ix, r.Min.y + pad, ix + tabW, r.Max.y - pad);
    ui_.fill(indicator, t.cardHigh, ui_.px(t.radiusOuter) - pad);
    ui_.fill(ImRect(ix + ui_.px(14), indicator.Max.y - ui_.px(2), ix + tabW - ui_.px(14), indicator.Max.y), t.accent);

    for (int i = 0; i < n; ++i) {
        const float x = r.Min.x + pad + static_cast<float>(i) * step;
        const ImRect tab(x, r.Min.y + pad, x + tabW, r.Max.y - pad);
        const ImGuiID tabId = ui_.id(i, id_);
        const Hit h = ui_.hit(tabId, tab, disabled_, false);
        if (h.pressed) ui_.focus.set(id_, false);
        if (h.clicked && index != i) {
            index = i;
            changed = true;
        }
        if (static_cast<size_t>(i) < tips.size()) ui_.tooltip(tabId, h, tab, tips[static_cast<size_t>(i)]);
        const float hov = ui_.anim(ui_.id(100 + i, id_), h.hovered ? 1.0f : 0.0f, t.animFast);
        const ImU32 ink = i == index ? t.accent : Ui::mix(Ui::mix(t.textMuted, t.text, 0.35f), t.text, hov);
        ui_.icon(icons[static_cast<size_t>(i)], tab, disabled_ ? t.textDisabled : ink, 22, 2.4f, 0.86f);
    }

    if (focused && !ui_.typing() && n > 0) {
        int next = index;
        if (ui_.key(ImGuiKey_LeftArrow)) next = ImMax(0, index - 1);
        if (ui_.key(ImGuiKey_RightArrow)) next = ImMin(n - 1, index + 1);
        if (ui_.key(ImGuiKey_Home, false)) next = 0;
        if (ui_.key(ImGuiKey_End, false)) next = n - 1;
        if (next != index) {
            index = next;
            changed = true;
        }
        if (ui_.focus.keyboard()) ui_.ring(r, ui_.px(t.radiusOuter));
    }
    return changed;
}

float SegmentTabs::width(const Ui& ui, std::span<const char* const> labels) {
    float w = 0;
    for (const char* l : labels) w += ImFloor(ui.measure(Font::Body, l).x) + ui.px(12) * 2;
    return w;
}

bool SegmentTabs::draw(const ImRect& r, std::span<const char* const> labels, int& index) {
    const theme::Tokens& t = ui_.t;
    const int n = static_cast<int>(labels.size());
    const bool focused = ui_.focus.add(id_, disabled_);
    bool changed = false;
    const float pad = ui_.px(12);
    float x = r.Min.x, underX = r.Min.x, underW = 0;
    for (int i = 0; i < n; ++i) {
        const char* label = labels[static_cast<size_t>(i)];
        const float lw = ImFloor(ui_.measure(Font::Body, label).x);
        const ImRect tab(x, r.Min.y, x + lw + pad * 2, r.Max.y);
        const Hit h = ui_.hit(ui_.id(i, id_), tab, disabled_, false);
        if (h.pressed) ui_.focus.set(id_, false);
        if (h.clicked && index != i) {
            index = i;
            changed = true;
        }
        const float hov = ui_.anim(ui_.id(100 + i, id_), h.hovered ? 1.0f : 0.0f, t.animFast);
        const float act = ui_.anim(ui_.id(200 + i, id_), i == index ? 1.0f : 0.0f, t.animBase);
        ui_.textIn(tab, Align::Center, Ui::mix(Ui::mix(t.textMuted, t.text, hov), t.text, act), Font::Body, label);
        if (i == index) {
            underX = tab.Min.x + pad - r.Min.x;
            underW = lw;
        }
        x = tab.Max.x;
    }
    // Akzent-Unterstrich gleitet zum aktiven Tab.
    const float ux = ImFloor(r.Min.x + anim(0, underX / ui_.s, t.animSlow) * ui_.s);
    const float uw = ImFloor(anim(1, underW / ui_.s, t.animSlow) * ui_.s);
    ui_.fill(ImRect(ux, r.Max.y - ui_.px(2), ux + uw, r.Max.y), t.accent);

    if (focused && !ui_.typing() && n > 0) {
        int next = index;
        if (ui_.key(ImGuiKey_LeftArrow)) next = ImMax(0, index - 1);
        if (ui_.key(ImGuiKey_RightArrow)) next = ImMin(n - 1, index + 1);
        if (next != index) {
            index = next;
            changed = true;
        }
        if (ui_.focus.keyboard()) ui_.ring(ImRect(r.Min.x, r.Min.y + ui_.px(6), x, r.Max.y - ui_.px(6)), ui_.px(t.radiusControl));
    }
    return changed;
}

}  // namespace ui

namespace ui {

bool SegmentRow::draw(const ImRect& r, std::span<const char* const> labels, int& index) {
    const theme::Tokens& t = ui_.t;
    const int n = static_cast<int>(labels.size());
    const bool focused = ui_.focus.add(id_, disabled_);
    const float rad = ui_.px(t.radiusControl), line = ui_.px(1), cell = ui_.px(28);
    bool changed = false;
    ui_.fill(r, disabled_ ? t.card : t.base, rad);
    ui_.frameCtl(r, disabled_ ? t.hairline : t.hairlineActive);
    for (int i = 0; i < n; ++i) {
        const float x = r.Min.x + line + static_cast<float>(i) * (cell + line);
        const ImRect seg(x, r.Min.y + line, x + cell, r.Max.y - line);
        const Hit h = ui_.hit(ui_.id(i, id_), seg, disabled_, false);
        if (h.pressed) ui_.focus.set(id_, false);
        if (h.clicked && index != i) {
            index = i;
            changed = true;
        }
        const float sel = ui_.anim(ui_.id(100 + i, id_), i == index ? 1.0f : 0.0f, t.animBase);
        const float hov = ui_.anim(ui_.id(200 + i, id_), h.hovered ? 1.0f : 0.0f, t.animFast);
        if (ImMax(sel, hov * 0.6f) > 0.01f) ui_.fill(seg, Ui::withAlpha(t.cardHigh, ImMax(sel, hov * 0.6f)));
        // Gewählte Stufe: Unterstrich im Akzent. Stufen darüber sind mit einer dünnen Linie als "enthalten" markiert.
        if (sel > 0.01f) ui_.fill(ImRect(seg.Min.x, seg.Max.y - ui_.px(2), seg.Max.x, seg.Max.y), Ui::withAlpha(disabled_ ? t.accentMuted : t.accent, sel));
        else if (i > index) ui_.fill(ImRect(seg.Min.x, seg.Max.y - ui_.px(1), seg.Max.x, seg.Max.y), disabled_ ? t.hairline : t.accentMuted);
        if (i > 0) ui_.vline(x - line, r.Min.y + line, r.Max.y - line, t.hairline);
        ui_.textIn(seg, Align::Center, disabled_ ? t.textDisabled : (i >= index ? t.text : t.textMuted), Font::MonoSmall, labels[static_cast<size_t>(i)]);
    }
    if (focused && !ui_.typing() && n > 0) {
        int next = index;
        if (ui_.key(ImGuiKey_LeftArrow)) next = ImMax(0, index - 1);
        if (ui_.key(ImGuiKey_RightArrow)) next = ImMin(n - 1, index + 1);
        if (next != index) {
            index = next;
            changed = true;
        }
        if (ui_.focus.keyboard()) ui_.ring(r, rad);
    }
    return changed;
}

}  // namespace ui
