#include <cstring>

#include "ui/controls/Controls.h"

namespace ui {
namespace {

constexpr int kMaxItems = 256;
constexpr int kVisibleRows = 8;

unsigned char lower(unsigned char c) { return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + 32) : c; }

bool containsNoCase(const char* text, const char* needle) {
    if (!*needle) return true;
    for (const char* p = text; *p; ++p) {
        const char* a = p;
        const char* b = needle;
        while (*a && *b && lower(static_cast<unsigned char>(*a)) == lower(static_cast<unsigned char>(*b))) {
            ++a;
            ++b;
        }
        if (!*b) return true;
    }
    return false;
}

}  // namespace

bool Dropdown::draw(const ImRect& r, std::span<const char* const> items, int& index) {
    const theme::Tokens& t = ui_.t;
    DropdownState& st = ui_.drop;
    const int count = ImMin(static_cast<int>(items.size()), kMaxItems);
    const float rad = ui_.px(t.radiusControl);
    const Hit h = hit(r);
    bool open = st.id == id_;
    bool changed = false;

    if (!open && (h.activated || (h.focused && !ui_.typing() && ui_.key(ImGuiKey_DownArrow, false)))) {
        st = DropdownState{};
        st.id = id_;
        st.highlight = ImMax(0, index);
        st.appearing = true;
        open = true;
    } else if (open && h.clicked && !st.appearing) {
        st.id = 0;
        open = false;
    }

    const float hov = anim(0, h.hovered ? 1.0f : 0.0f, t.animFast);
    ui_.fill(r, disabled_ ? t.card : t.base, rad);
    ui_.frameCtl(r, open ? t.accent : (disabled_ ? t.hairline : Ui::mix(t.hairlineActive, t.textMuted, hov)));
    const ImRect chevron(r.Max.x - ui_.px(22), r.Min.y, r.Max.x - ui_.px(4), r.Max.y);
    const char* current = index >= 0 && index < count ? items[static_cast<size_t>(index)] : "";
    ui_.textIn(ImRect(r.Min.x + ui_.px(8), r.Min.y, chevron.Min.x, r.Max.y), Align::Left, disabled_ ? t.textDisabled : t.text, Font::Body, current);
    ui_.icon(open ? Icon::ChevronUp : Icon::ChevronDown, chevron, disabled_ ? t.textDisabled : t.textMuted, 12);
    if (h.ring && !open) ui_.ring(r, rad);
    if (!open) return false;

    // Gefilterte Liste.
    int map[kMaxItems];
    int n = 0;
    for (int i = 0; i < count; ++i)
        if (containsNoCase(items[static_cast<size_t>(i)], st.filter)) map[n++] = i;
    st.highlight = ImClamp(st.highlight, 0, ImMax(0, n - 1));

    const bool searchable = count > 6;
    const float rowH = ui_.px(t.rowHeight), pad = ui_.px(4);
    const float searchH = searchable ? rowH + pad : 0.0f;
    const int rows = ImClamp(n, 1, kVisibleRows);
    const float w = ImMax(r.GetWidth(), ui_.px(200));
    const float hgt = pad * 2 + searchH + static_cast<float>(rows) * rowH;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    float x = ImMin(r.Max.x - w < 0 ? r.Min.x : r.Max.x - w, display.x - w - ui_.px(4));
    float y = r.Max.y + ui_.px(4);
    if (y + hgt > display.y - ui_.px(4)) y = r.Min.y - ui_.px(4) - hgt;  // nach oben klappen, wenn unten kein Platz ist

    const ImGuiID fadeId = ui_.id(3, id_), listId = ui_.id(4, id_), filterId = ui_.id(5, id_);
    if (st.appearing) ui_.anim(fadeId, 0.0f, 0.0f);
    const float a = ui_.anim(fadeId, 1.0f, t.animBase);
    const float slide = ImFloor((1.0f - a) * ui_.px(4));
    const ImRect popup(x, y - slide, x + w, y - slide + hgt);

    ui_.beginOverlay("##dropdown", popup, st.appearing);
    ui_.focus.pushScope(id_);
    bool close = ui_.layers.open(id_);
    const float savedAlpha = ui_.alpha;
    ui_.alpha *= a;
    ui_.fill(popup, t.cardHigh, ui_.px(t.radiusOuter));
    ui_.frame(popup, t.hairlineActive);

    const ImRect listRect(popup.Min.x + pad, popup.Min.y + pad + searchH, popup.Max.x - pad, popup.Max.y - pad);
    if (searchable) {
        const ImRect field(popup.Min.x + pad, popup.Min.y + pad, popup.Max.x - pad, popup.Min.y + pad + rowH);
        if (st.appearing) ui_.focus.set(filterId, ui_.focus.keyboard());
        if (TextField(ui_, filterId).search().placeholder(tr(S::Filter)).draw(field, st.filter, static_cast<int>(sizeof(st.filter)))) {
            st.highlight = 0;
            st.scroll = 0;
        }
    } else {
        if (st.appearing) ui_.focus.set(listId, ui_.focus.keyboard());
        ui_.focus.add(listId, false);
    }

    int picked = -1;
    bool keyboardMoved = false;
    if (!st.appearing) {
        if (ui_.key(ImGuiKey_DownArrow)) {
            st.highlight = ImMin(st.highlight + 1, ImMax(0, n - 1));
            keyboardMoved = true;
        }
        if (ui_.key(ImGuiKey_UpArrow)) {
            st.highlight = ImMax(st.highlight - 1, 0);
            keyboardMoved = true;
        }
        if ((ui_.key(ImGuiKey_Enter, false) || ui_.key(ImGuiKey_KeypadEnter, false)) && n > 0) picked = map[st.highlight];
        if (ui_.key(ImGuiKey_Tab, false)) close = true;
    }

    if (n == 0) {
        ui_.textIn(listRect, Align::Center, t.textMuted, Font::Small, tr(S::NoMatches));
    } else {
        ScrollArea area(ui_, listId, listRect, static_cast<float>(n) * rowH, st.scroll);
        const ImRect content = area.content();
        const ImVec2 delta = ImGui::GetIO().MouseDelta;
        for (int i = 0; i < n; ++i) {
            const ImRect row(content.Min.x, content.Min.y + static_cast<float>(i) * rowH, content.Max.x, content.Min.y + static_cast<float>(i + 1) * rowH);
            if (i == st.highlight && keyboardMoved) area.reveal(row);
            if (!area.visible(row)) continue;
            const Hit hr = ui_.hit(ui_.id(1000 + map[i], id_), row, false, false);
            if (hr.hovered && (delta.x != 0.0f || delta.y != 0.0f)) st.highlight = i;
            if (hr.clicked) picked = map[i];
            if (i == st.highlight) ui_.fill(row, t.hairline, rad);
            const bool selected = map[i] == index;
            ui_.textIn(ImRect(row.Min.x + ui_.px(8), row.Min.y, row.Max.x - ui_.px(28), row.Max.y), Align::Left, selected || i == st.highlight ? t.text : t.textMuted, Font::Body,
                       items[static_cast<size_t>(map[i])]);
            if (selected) ui_.icon(Icon::Check, ImRect(row.Max.x - ui_.px(24), row.Min.y, row.Max.x - ui_.px(4), row.Max.y), t.accent, 14);
        }
    }

    // Klick außerhalb schließt.
    if (!st.appearing && ImGui::IsMouseClicked(0) && !popup.Contains(ImGui::GetIO().MousePos) && !h.hovered) close = true;

    ui_.alpha = savedAlpha;
    ui_.focus.popScope();
    ui_.endOverlay();
    st.appearing = false;

    if (picked >= 0) {
        changed = picked != index;
        index = picked;
        close = true;
    }
    if (close) {
        st.id = 0;
        ui_.focus.set(id_, ui_.focus.keyboard());
    }
    return changed;
}

}  // namespace ui
