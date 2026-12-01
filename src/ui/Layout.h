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

struct Row {
    ImRect rect;
    bool hovered = false;
    bool dimmed = false;  // vom Suchfilter ausgeblendet
    ImRect control(float width, float height) const {
        const float y = ImFloor(rect.Min.y + (rect.GetHeight() - height) * 0.5f);
        return ImRect(rect.Max.x - width, y, rect.Max.x, y + height);
    }
};

// Zeichnet Trenner, Hover-Fläche und Label einer 28-px-Zeile. filter: Suchtext oder nullptr.
Row formRow(Ui& ui, Column& col, const char* label, bool disabled = false, const char* hint = nullptr, const char* filter = nullptr);

// Fertige Zeilen: Label links, Control rechts. id ist die Control-ID.
bool toggleRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, bool disabled = false, const char* hint = nullptr, const char* filter = nullptr);
bool checkRow(Ui& ui, Column& col, ImGuiID id, const char* label, Check& value, const char* filter = nullptr);
bool checkRow(Ui& ui, Column& col, ImGuiID id, const char* label, bool& value, const char* filter = nullptr);
bool dropdownRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const char* const> items, int& index, bool disabled = false, const char* filter = nullptr);
bool numberRow(Ui& ui, Column& col, ImGuiID id, const char* label, float& value, float min, float max, float step, const char* unit, int decimals, bool disabled = false,
               const char* filter = nullptr);
bool swatchRow(Ui& ui, Column& col, ImGuiID id, const char* label, std::span<const ImU32> colors, int& index, bool disabled = false, const char* filter = nullptr);
// Beschriftete Nur-Lese-Zeile: Label links, Wert rechts (mono = Zahlen, Distanzen, IDs).
void valueRow(Ui& ui, Column& col, const char* label, const char* value, bool mono, ImU32 color = 0);

bool matchesFilter(const char* label, const char* filter);

}  // namespace ui
