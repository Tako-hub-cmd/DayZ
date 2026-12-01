#include <cstring>

#include "ui/controls/Controls.h"

namespace ui {

bool TextField::draw(const ImRect& r, char* buf, int cap) {
    const theme::Tokens& t = ui_.t;
    const Hit h = hit(r);
    const float rad = ui_.px(t.radiusControl);
    const float hov = anim(0, h.hovered ? 1.0f : 0.0f, t.animFast);
    bool changed = false;
    submitted_ = false;

    ImU32 frame = Ui::mix(t.hairlineActive, t.textMuted, hov);
    if (h.focused) frame = t.accent;
    if (error_) frame = t.warning;
    if (disabled_) frame = t.hairline;
    ui_.fill(r, disabled_ ? t.card : t.base, rad);
    ui_.frameCtl(r, frame);
    if (h.hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);

    float left = r.Min.x + ui_.px(8), right = r.Max.x - ui_.px(8);
    if (search_) {
        ui_.icon(Icon::Search, ImRect(left, r.Min.y, left + ui_.px(16), r.Max.y), h.focused ? t.text : t.textMuted, 14);
        left += ui_.px(16) + ui_.px(6);
        // Löschen-Knopf: der Platz ist immer reserviert, sichtbar nur mit Inhalt.
        const ImRect clear(r.Max.x - ui_.px(24), r.Min.y + ui_.px(2), r.Max.x - ui_.px(2), r.Max.y - ui_.px(2));
        right = clear.Min.x - ui_.px(2);
        if (buf[0] != 0 && !disabled_) {
            const Hit hc = ui_.hit(ui_.id(1, id_), clear, false, false);
            if (hc.clicked) {
                buf[0] = 0;
                changed = true;
                ui_.edit.id = 0;
                ui_.focus.set(id_, false);
            }
            ui_.icon(Icon::Close, clear, hc.hovered ? t.text : t.textMuted, 12);
        }
    }
    const ImRect inner(left, r.Min.y, right, r.Max.y);

    if (h.focused && !disabled_) {
        const EditResult e = ui_.editText(id_, inner, buf, cap, Font::Body, t.text, h, password_, false);
        changed = changed || e.changed;
        submitted_ = e.enter;
        // Textfelder zeigen den Fokusring immer, auch nach einem Mausklick.
        ui_.ring(r, rad);
    } else if (buf[0] == 0) {
        ui_.textIn(inner, Align::Left, disabled_ ? t.textDisabled : t.textMuted, Font::Body, placeholder_);
    } else if (password_) {
        char masked[96 * 3 + 1];
        int n = 0;
        for (const char* p = buf; *p && n < 96; ++p)
            if ((static_cast<unsigned char>(*p) & 0xC0) != 0x80) std::memcpy(masked + (n++) * 3, "\xE2\x80\xA2", 3);
        masked[n * 3] = 0;
        ui_.textIn(inner, Align::Left, disabled_ ? t.textDisabled : t.text, Font::Body, masked);
    } else {
        ui_.textIn(inner, Align::Left, disabled_ ? t.textDisabled : t.text, Font::Body, buf);
    }
    return changed;
}

}  // namespace ui
