#pragma once
#include "ui/controls/Controls.h"

// Eigener Layout-Container: Spalten, Karten und Formularzeilen. Kein BeginChild, kein ImGui-Layout.
// Alle Maße stammen aus den Tokens; Label links, Bedienelement rechts, bündig.
namespace ui {

struct Column {
    ImRect r;
    float y;
    int rows = 0;
    explicit Column(const ImRect& rect) : r(rect), y(rect.Min.y) {}
    ImRect take(float height) {
        const ImRect out(r.Min.x, y, r.Max.x, y + height);
        y += height;
        return out;
    }
    void space(float height) { y += height; }
    float remaining() const { return r.Max.y - y; }
};

// Umrandete Karte mit 10-px-Versalüberschrift im Akzent. Liefert die Inhaltsspalte.
class Card {
public:
    Card(Ui& ui, const ImRect& r, const char* titleCaps, const char* counter = nullptr);
    Column body;
    static float headerHeight(const Ui& ui) { return ui.px(24); }
    static float height(const Ui& ui, float bodyHeight) { return ui.px(ui.t.cardPadding) * 2 + headerHeight(ui) + bodyHeight; }
};

struct RowOpts {
    bool disabled = false;
    int indent = 0;              // Unteroption: eingerückt, mit Führungslinie
    const char* hint = nullptr;  // kleiner Zusatz hinter dem Label
    bool hintWarns = false;      // Zusatz in Warnfarbe
    bool colorColumn = false;    // Platz für ein Farbfeld rechts freihalten (gleiche Flucht der Schalter)
};

struct Row {
    ImRect rect;
    bool hovered = false;
    ImRect control(float width, float height, float rightOffset = 0) const {
        const float y = ImFloor(rect.Min.y + (rect.GetHeight() - height) * 0.5f);
        return ImRect(rect.Max.x - rightOffset - width, y, rect.Max.x - rightOffset, y + height);
    }
};

// Zeichnet Trenner, Hover-Fläche, Suchmarkierung und Label einer 28-px-Zeile. id identifiziert die Zeile.
Row formRow(Ui& ui, Column& col, ImGuiID id, const char* label, const RowOpts& opts = {});

// Fertige Zeilen: Label links, Control rechts. Es gibt genau ein Schaltersystem: Toggle.
bool toggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, const RowOpts& opts = {});
// Schalter mit eigenem Farbfeld links daneben.
bool colorToggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, ImU32& color, const RowOpts& opts = {});
bool colorRow(Ui& ui, Column& col, ImGuiID id, const char* label, ImU32& color, const RowOpts& opts = {});
bool dropdownRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const char* const> items, int& index, const RowOpts& opts = {});
// Regler mit Kerben plus Zahlenfeld mit Einheit in einer Zeile.
bool sliderRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, const RowOpts& opts = {});
bool numberRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, const RowOpts& opts = {});
// Beschriftete Nur-Lese-Zeile: Label links, Wert rechts (mono = Zahlen, Distanzen, IDs).
void valueRow(Ui& ui, Column& col, const char* label, const char* value, bool mono, ImU32 color = 0);

bool containsNoCase(const char* text, const char* needle);

}  // namespace ui
