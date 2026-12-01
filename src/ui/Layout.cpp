#include "ui/Layout.h"

namespace ui {
namespace {

unsigned char lower(unsigned char c) { return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + 32) : c; }

float sliderStepForNotches(float min, float max, float step) {
    // Höchstens rund 20 Kerben: bei feiner Rastung nur jede n-te zeigen.
    float notch = step;
    while ((max - min) / notch > 20.0f) notch *= ((max - min) / notch > 100.0f ? 10.0f : 5.0f);
    return notch;
}

}  // namespace

bool containsNoCase(const char* text, const char* needle) {
    if (!needle || !*needle) return true;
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

Card::Card(Ui& ui, const ImRect& rect, const char* titleCaps, const char* counter) : body(rect) {
    const theme::Tokens& t = ui.t;
    // Nach einem Tabwechsel: einblenden und von unten einschweben, Karte für Karte versetzt.
    ImRect r = rect;
    if (ui.entering()) {
        const float e = ui.enterNext();
        ui.alpha = e;
        r.TranslateY((1.0f - e) * ui.px(10));
    }
    const float pad = ui.px(t.cardPadding);
    ui.frame(r, t.hairline);
    const ImRect head(r.Min.x + pad, r.Min.y + pad, r.Max.x - pad, r.Min.y + pad + ui.px(16));
    ui.textIn(head, Align::Left, t.accent, Font::Caps, titleCaps);
    if (counter && *counter) ui.textIn(head, Align::Right, t.textMuted, Font::MonoSmall, counter);
    ui.hline(r.Min.x + pad, r.Max.x - pad, r.Min.y + pad + headerHeight(ui) - ui.px(1), t.hairline);
    body = Column(ImRect(r.Min.x + pad, r.Min.y + pad + headerHeight(ui), r.Max.x - pad, r.Max.y - pad));
}

Row formRow(Ui& ui, Column& col, ImGuiID id, const char* label, const RowOpts& o) {
    const theme::Tokens& t = ui.t;
    Row row;
    row.rect = col.take(ui.px(t.rowHeight));
    row.hovered = !o.disabled && ui.hovering(row.rect);
    if (col.rows++ > 0) ui.hline(row.rect.Min.x, row.rect.Max.x, row.rect.Min.y, t.hairline);

    // Hover: hellere Fläche über die ganze Zeile, Radius 0. Die Zeile wird dadurch weder höher noch breiter.
    const float hov = ui.anim(ui.id(1, id), row.hovered ? 1.0f : 0.0f, t.animFast);
    // Suchtreffer: Zeile bleibt 2,5 s markiert, mit Balken links (Form) und heller Fläche.
    const float mark = ui.markId == id ? ImSaturate(static_cast<float>(2.5 - (ui.time - ui.markTime)) / 0.6f) : 0.0f;
    const float bleed = ui.px(t.cardPadding) - ui.px(1);
    const ImRect band(row.rect.Min.x - bleed, row.rect.Min.y + ui.px(1), row.rect.Max.x + bleed, row.rect.Max.y);
    if (ImMax(hov, mark) > 0.01f) ui.fill(band, Ui::withAlpha(t.cardHigh, ImMax(hov, mark)), ui.px(t.radiusRow));
    if (mark > 0.01f) ui.fill(ImRect(band.Min.x, band.Min.y, band.Min.x + ui.px(2), band.Max.y), Ui::withAlpha(t.accent, mark));

    float x = row.rect.Min.x;
    if (o.indent > 0) {
        // Führungslinie zeigt die Abhängigkeit von der Zeile darüber.
        const float gx = x + ui.px(6);
        ui.vline(gx, row.rect.Min.y, row.rect.Max.y - ui.px(10), t.hairlineActive);
        ui.hline(gx, gx + ui.px(8), row.rect.Max.y - ui.px(14), t.hairlineActive);
        x += ui.px(20) * static_cast<float>(o.indent);
    }
    const ImU32 ink = o.disabled ? t.textDisabled : t.text;
    const float lw = ui.measure(Font::Body, label).x;
    ui.textIn(ImRect(x, row.rect.Min.y, x + lw + 1, row.rect.Max.y), Align::Left, ink, Font::Body, label);
    // Auf der Hover-Fläche (Karte hoch) erreicht gedämpfter Text keine 4,5:1, deshalb dort volle Textfarbe.
    if (o.hint && *o.hint)
        ui.textIn(ImRect(x + lw + ui.px(8), row.rect.Min.y, row.rect.Max.x - ui.px(230), row.rect.Max.y), Align::Left,
                  o.disabled ? t.textDisabled : (o.hintWarns ? t.warning : Ui::mix(t.textMuted, t.text, hov)), Font::Small, o.hint);
    return row;
}

bool toggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    const ImVec2 size = Toggle::size(ui);
    const float inset = o.colorColumn ? ColorField::size(ui).x + ui.px(12) : 0.0f;
    // Die ganze Zeile ist Trefferfläche.
    return Toggle(ui, id).disabled(o.disabled).hitArea(row.rect).draw(row.control(size.x, size.y, inset), value);
}

// Schalter und Farbfeld: der Schalter steht in derselben Flucht wie in Zeilen ohne Farbe, das Farbfeld ganz rechts.
bool colorToggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, ImU32& color, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    const ImVec2 ts = Toggle::size(ui), cs = ColorField::size(ui);
    const ImRect colorRect = row.control(cs.x, cs.y);
    const ImRect toggleRect = row.control(ts.x, ts.y, cs.x + ui.px(12));
    const ImRect area(row.rect.Min.x, row.rect.Min.y, toggleRect.Max.x + ui.px(4), row.rect.Max.y);
    bool changed = Toggle(ui, id).disabled(o.disabled).hitArea(area).draw(toggleRect, value);
    changed |= ColorField(ui, ui.id(2, id)).disabled(o.disabled || !value).draw(colorRect, color);
    return changed;
}

bool colorRow(Ui& ui, Column& col, ImGuiID id, const char* label, ImU32& color, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    const ImVec2 cs = ColorField::size(ui);
    return ColorField(ui, id).disabled(o.disabled).draw(row.control(cs.x, cs.y), color);
}

bool dropdownRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const char* const> items, int& index, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    return Dropdown(ui, id).disabled(o.disabled).draw(row.control(ui.px(160), Dropdown::height(ui)), items, index);
}

bool sliderRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    const float fieldW = ui.px(72), sliderW = ui.px(140);
    const ImRect field = row.control(fieldW, ui.px(22));
    const ImRect track = row.control(sliderW, Slider::compactHeight(ui), fieldW + ui.px(8));
    const float notch = sliderStepForNotches(min, max, step);
    bool changed = Slider(ui, id).range(min, max, step).notches(notch, notch * 5.0f).compact().disabled(o.disabled).draw(track, value);
    changed |= NumberField(ui, ui.id(2, id)).range(min, max, step).unit(unit).decimals(decimals).disabled(o.disabled).draw(field, value);
    return changed;
}

bool numberRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, const RowOpts& o) {
    const Row row = formRow(ui, col, id, label, o);
    const ImVec2 size = NumberField::size(ui);
    return NumberField(ui, id).range(min, max, step).unit(unit).decimals(decimals).disabled(o.disabled).draw(row.control(size.x, size.y), value);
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
