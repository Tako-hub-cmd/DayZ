#include "ui/Layout.h"

namespace ui {
namespace {

// Blendet eine Zeile aus, solange sie nicht zum Suchtext passt. Die Geometrie bleibt unverändert.
struct DimScope {
    Ui& ui;
    float saved;
    DimScope(Ui& u, bool dim) : ui(u), saved(u.alpha) {
        if (dim) ui.alpha *= 0.28f;
    }
    ~DimScope() { ui.alpha = saved; }
};

unsigned char lower(unsigned char c) { return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + 32) : c; }

}  // namespace

bool matchesFilter(const char* label, const char* filter) {
    if (!filter || !*filter) return true;
    for (const char* p = label; *p; ++p) {
        const char* a = p;
        const char* b = filter;
        while (*a && *b && lower(static_cast<unsigned char>(*a)) == lower(static_cast<unsigned char>(*b))) {
            ++a;
            ++b;
        }
        if (!*b) return true;
    }
    return false;
}

Card::Card(Ui& ui, const ImRect& r, const char* titleCaps, const char* counter) : body(r) {
    const theme::Tokens& t = ui.t;
    const float pad = ui.px(t.cardPadding);
    ui.frame(r, t.hairline);
    const ImRect head(r.Min.x + pad, r.Min.y + pad, r.Max.x - pad, r.Min.y + pad + ui.px(16));
    ui.textIn(head, Align::Left, t.accent, Font::Caps, titleCaps);
    if (counter && *counter) ui.textIn(head, Align::Right, t.textMuted, Font::MonoSmall, counter);
    ui.hline(r.Min.x + pad, r.Max.x - pad, r.Min.y + pad + headerHeight(ui) - ui.px(1), t.hairline);
    body = Column(ImRect(r.Min.x + pad, r.Min.y + pad + headerHeight(ui), r.Max.x - pad, r.Max.y - pad));
}

Row formRow(Ui& ui, Column& col, const char* label, bool disabled, const char* hint, const char* filter) {
    const theme::Tokens& t = ui.t;
    Row row;
    row.rect = col.take(ui.px(t.rowHeight));
    row.dimmed = !matchesFilter(label, filter);
    row.hovered = !disabled && !row.dimmed && ui.hovering(row.rect);
    if (col.rows++ > 0) ui.hline(row.rect.Min.x, row.rect.Max.x, row.rect.Min.y, t.hairline);

    // Hover: hellere Fläche über die ganze Zeile, Radius 0. Die Zeile wird dadurch weder höher noch breiter.
    const float hov = ui.anim(ui.id(label, ui.id(static_cast<int>(row.rect.Min.y), ImGuiID(row.rect.Min.x))), row.hovered ? 1.0f : 0.0f, t.animFast);
    if (hov > 0.01f) {
        const float bleed = ui.px(t.cardPadding) - ui.px(1);
        ui.fill(ImRect(row.rect.Min.x - bleed, row.rect.Min.y + ui.px(1), row.rect.Max.x + bleed, row.rect.Max.y), Ui::withAlpha(t.cardHigh, hov), ui.px(t.radiusRow));
    }

    DimScope dim(ui, row.dimmed);
    const ImU32 ink = disabled ? t.textDisabled : t.text;
    const float lw = ui.measure(Font::Body, label).x;
    ui.textIn(ImRect(row.rect.Min.x, row.rect.Min.y, row.rect.Min.x + lw + 1, row.rect.Max.y), Align::Left, ink, Font::Body, label);
    // Auf der Hover-Fläche (Karte hoch) erreicht gedämpfter Text keine 4,5:1, deshalb dort volle Textfarbe.
    if (hint && *hint)
        ui.textIn(ImRect(row.rect.Min.x + lw + ui.px(8), row.rect.Min.y, row.rect.Max.x - ui.px(96), row.rect.Max.y), Align::Left,
                  disabled ? t.textDisabled : Ui::mix(t.textMuted, t.text, hov), Font::Small, hint);
    return row;
}

bool toggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, bool disabled, const char* hint, const char* filter) {
    const Row row = formRow(ui, col, label, disabled, hint, filter);
    DimScope dim(ui, row.dimmed);
    const ImVec2 size = Toggle::size(ui);
    // Die ganze Zeile ist Trefferfläche.
    return Toggle(ui, id).disabled(disabled || row.dimmed).hitArea(row.rect).draw(row.control(size.x, size.y), value);
}

bool checkRow(Ui& ui, Column& col, ImGuiID id, const char* label, Check& value, const char* filter) {
    const Row row = formRow(ui, col, label, false, nullptr, filter);
    DimScope dim(ui, row.dimmed);
    const ImVec2 size = Checkbox::size(ui);
    return Checkbox(ui, id).disabled(row.dimmed).hitArea(row.rect).draw(row.control(size.x, size.y), value);
}

bool checkRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, const char* filter) {
    Check c = value ? Check::On : Check::Off;
    const bool changed = checkRow(ui, col, id, label, c, filter);
    value = c == Check::On;
    return changed;
}

bool dropdownRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const char* const> items, int& index, bool disabled, const char* filter) {
    const Row row = formRow(ui, col, label, disabled, nullptr, filter);
    DimScope dim(ui, row.dimmed);
    return Dropdown(ui, id).disabled(disabled || row.dimmed).draw(row.control(ui.px(160), Dropdown::height(ui)), items, index);
}

bool numberRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, bool disabled,
               const char* filter) {
    const Row row = formRow(ui, col, label, disabled, nullptr, filter);
    DimScope dim(ui, row.dimmed);
    const ImVec2 size = NumberField::size(ui);
    return NumberField(ui, id).range(min, max, step).unit(unit).decimals(decimals).disabled(disabled || row.dimmed).draw(row.control(size.x, size.y), value);
}

bool swatchRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const ImU32> colors, int& index, bool disabled, const char* filter) {
    const Row row = formRow(ui, col, label, disabled, nullptr, filter);
    DimScope dim(ui, row.dimmed);
    const float w = Swatches::width(ui, static_cast<int>(colors.size()));
    return Swatches(ui, id).disabled(disabled || row.dimmed).draw(row.control(w + ui.px(3), ui.px(22)), colors, index);
}

void valueRow(Ui& ui, Column& col, const char* label, const char* value, bool mono, ImU32 color) {
    const theme::Tokens& t = ui.t;
    const ImRect r = col.take(ui.px(t.rowHeight));
    if (col.rows++ > 0) ui.hline(r.Min.x, r.Max.x, r.Min.y, t.hairline);
    const float lw = ui.measure(Font::Body, label).x;
    ui.textIn(ImRect(r.Min.x, r.Min.y, r.Min.x + lw + 1, r.Max.y), Align::Left, t.textMuted, Font::Body, label);
    ui.textIn(ImRect(r.Min.x + lw + ui.px(16), r.Min.y, r.Max.x, r.Max.y), Align::Right, color ? color : t.text, mono ? Font::Mono : Font::Body, value);
}

}  // namespace ui
