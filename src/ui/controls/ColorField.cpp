#include <cstdio>
#include <cstring>

#include "ui/controls/Controls.h"

namespace ui {
namespace {

constexpr int kCols = 6, kRows = 2;
const ImU32 kPresets[kCols * kRows] = {
    IM_COL32(0x4C, 0x6E, 0xF5, 255), IM_COL32(0xE4, 0xE8, 0xEF, 255), IM_COL32(0xE0, 0xA4, 0x58, 255), IM_COL32(0x4F, 0xA9, 0x7A, 255),
    IM_COL32(0x78, 0x81, 0x8F, 255), IM_COL32(0x2C, 0x34, 0x44, 255), IM_COL32(0xE0, 0x6C, 0x75, 255), IM_COL32(0x56, 0xB6, 0xC2, 255),
    IM_COL32(0xC6, 0x78, 0xDD, 255), IM_COL32(0xD1, 0x9A, 0x66, 255), IM_COL32(0x98, 0xC3, 0x79, 255), IM_COL32(0xFF, 0xFF, 0xFF, 255),
};

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parseHex(const char* s, ImU32& out) {
    if (*s == '#') ++s;
    if (std::strlen(s) != 6) return false;
    int v[3];
    for (int i = 0; i < 3; ++i) {
        const int hi = hexDigit(s[i * 2]), lo = hexDigit(s[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        v[i] = hi * 16 + lo;
    }
    out = IM_COL32(v[0], v[1], v[2], 255);
    return true;
}

}  // namespace

bool ColorField::draw(const ImRect& r, ImU32& color) {
    const theme::Tokens& t = ui_.t;
    ColorPopupState& st = ui_.color;
    const float rad = ui_.px(t.radiusControl);
    const Hit h = hit(r);
    bool open = st.id == id_;
    bool changed = false;

    if (!open && (h.activated || (h.focused && !ui_.typing() && ui_.key(ImGuiKey_DownArrow, false)))) {
        st = ColorPopupState{};
        st.id = id_;
        std::snprintf(st.hex, sizeof(st.hex), "#%02X%02X%02X", static_cast<unsigned>(color & 0xFF), static_cast<unsigned>((color >> 8) & 0xFF), static_cast<unsigned>((color >> 16) & 0xFF));
        for (int i = 0; i < kCols * kRows; ++i)
            if ((kPresets[i] & 0x00FFFFFF) == (color & 0x00FFFFFF)) st.highlight = i;
        st.appearing = true;
        open = true;
    } else if (open && h.clicked && !st.appearing) {
        st.id = 0;
        open = false;
    }

    // Das Feld selbst: Farbfläche mit Rahmen; die Farbe steht zusätzlich als Hex-Wert im Tooltip der Palette.
    const float hov = anim(0, h.hovered ? 1.0f : 0.0f, t.animFast);
    ui_.fill(r, disabled_ ? Ui::mix(color | IM_COL32_A_MASK, t.card, 0.7f) : (color | IM_COL32_A_MASK), rad);
    ui_.frameCtl(r, open ? t.text : (disabled_ ? t.hairline : Ui::mix(t.hairlineActive, t.text, hov)));
    if (h.ring && !open) ui_.ring(r, rad);
    if (!open) return false;

    const float cell = ui_.px(20), gap = ui_.px(6), pad = ui_.px(8), rowH = ui_.px(t.rowHeight);
    const float w = pad * 2 + cell * kCols + gap * (kCols - 1);
    const float hgt = pad * 2 + cell * kRows + gap * (kRows - 1) + gap + rowH;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    float x = ImClamp(r.Max.x - w, ui_.px(4), display.x - w - ui_.px(4));
    float y = r.Max.y + ui_.px(4);
    if (y + hgt > display.y - ui_.px(4)) y = r.Min.y - ui_.px(4) - hgt;

    const ImGuiID fadeId = ui_.id(3, id_), gridId = ui_.id(4, id_), hexId = ui_.id(5, id_);
    if (st.appearing) ui_.anim(fadeId, 0.0f, 0.0f);
    const float a = ui_.anim(fadeId, 1.0f, t.animBase);
    const ImRect popup(x, y - ImFloor((1.0f - a) * ui_.px(4)), x + w, y - ImFloor((1.0f - a) * ui_.px(4)) + hgt);

    ui_.beginOverlay("##color", popup, st.appearing);
    ui_.focus.pushScope(id_);
    bool close = ui_.layers.open(id_);
    const float savedAlpha = ui_.alpha;
    ui_.alpha *= a;
    ui_.fill(popup, t.cardHigh, ui_.px(t.radiusOuter));
    ui_.frame(popup, t.hairlineActive);

    if (st.appearing) ui_.focus.set(gridId, ui_.focus.keyboard());
    const bool gridFocused = ui_.focus.add(gridId, false);
    int picked = -1;
    if (gridFocused && !st.appearing && !ui_.typing()) {
        if (ui_.key(ImGuiKey_RightArrow)) st.highlight = ImMin(st.highlight + 1, kCols * kRows - 1);
        if (ui_.key(ImGuiKey_LeftArrow)) st.highlight = ImMax(st.highlight - 1, 0);
        if (ui_.key(ImGuiKey_DownArrow) && st.highlight + kCols < kCols * kRows) st.highlight += kCols;
        if (ui_.key(ImGuiKey_UpArrow) && st.highlight - kCols >= 0) st.highlight -= kCols;
        if (ui_.key(ImGuiKey_Enter, false) || ui_.key(ImGuiKey_Space, false)) picked = st.highlight;
    }
    for (int i = 0; i < kCols * kRows; ++i) {
        const float cx = popup.Min.x + pad + static_cast<float>(i % kCols) * (cell + gap), cy = popup.Min.y + pad + static_cast<float>(i / kCols) * (cell + gap);
        const ImRect box(cx, cy, cx + cell, cy + cell);
        const Hit hc = ui_.hit(ui_.id(100 + i, id_), box, false, false);
        if (hc.pressed) ui_.focus.set(gridId, false);
        if (hc.clicked) picked = i;
        ui_.fill(box, kPresets[i], rad);
        const bool current = (kPresets[i] & 0x00FFFFFF) == (color & 0x00FFFFFF);
        // Aktuelle Farbe: doppelter Rahmen. Tastaturposition: Fokusring.
        if (current) ui_.stroke(ImRect(box.Min.x - ui_.px(3), box.Min.y - ui_.px(3), box.Max.x + ui_.px(3), box.Max.y + ui_.px(3)), t.text, rad + ui_.px(3));
        else if (hc.hovered) ui_.stroke(box, t.text, rad);
        if (gridFocused && ui_.focus.keyboard() && i == st.highlight) ui_.ring(box, rad);
    }
    const ImRect field(popup.Min.x + pad, popup.Max.y - pad - rowH, popup.Max.x - pad, popup.Max.y - pad);
    TextField hex(ui_, hexId);
    ImU32 parsed = 0;
    const bool valid = parseHex(st.hex, parsed);
    if (hex.error(!valid).draw(field, st.hex, static_cast<int>(sizeof(st.hex))) && parseHex(st.hex, parsed)) {
        changed = parsed != color;
        color = parsed;
    }
    if (hex.submitted() && valid) close = true;
    if (!st.appearing && ImGui::IsMouseClicked(0) && !popup.Contains(ImGui::GetIO().MousePos) && !h.hovered) close = true;

    ui_.alpha = savedAlpha;
    ui_.focus.popScope();
    ui_.endOverlay();
    st.appearing = false;

    if (picked >= 0) {
        changed = changed || kPresets[picked] != color;
        color = kPresets[picked];
        close = true;
    }
    if (close) {
        st.id = 0;
        ui_.focus.set(id_, ui_.focus.keyboard());
    }
    return changed;
}

}  // namespace ui
