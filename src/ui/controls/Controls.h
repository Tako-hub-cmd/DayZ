#pragma once
#include <span>

#include "ui/Ui.h"

// Eigene Control-Bibliothek. Jedes Control ist eine Klasse mit Layout (size/width/height),
// Treffertest, Fokus, Hover, Pressed, Disabled, Animationskurve und Tastaturpfad.
// Gezeichnet wird ausschließlich über ImDrawList, der Treffertest läuft über InvisibleButton.
// Kein Zustandswechsel ändert die Größe eines Controls: Maße sind reine Funktionen der Tokens.
namespace ui {

template <class Derived>
class Control {
public:
    Control(Ui& ui, ImGuiID id) : ui_(ui), id_(id) {}
    Derived& disabled(bool v = true) {
        disabled_ = v;
        return self();
    }
    // Vergrößert die Trefferfläche (z. B. auf die ganze Zeile), ohne die Darstellung zu ändern.
    Derived& hitArea(const ImRect& r) {
        hitArea_ = r;
        hasHitArea_ = true;
        return self();
    }
    Derived& tip(const char* text) {
        tip_ = text;
        return self();
    }

protected:
    Derived& self() { return static_cast<Derived&>(*this); }
    Hit hit(const ImRect& visual, bool focusable = true) {
        Hit h = ui_.hit(id_, hasHitArea_ ? hitArea_ : visual, disabled_, focusable);
        if (tip_) ui_.tooltip(id_, h, visual, tip_);
        return h;
    }
    float anim(int channel, float target, float ms) { return ui_.anim(ui_.id(channel, id_), target, ms); }
    float spring(int channel, float target, float hz = 6.0f, float damping = 0.72f) { return ui_.spring(ui_.id(channel, id_), target, hz, damping); }

    Ui& ui_;
    ImGuiID id_;
    bool disabled_ = false;
    bool hasHitArea_ = false;
    ImRect hitArea_;
    const char* tip_ = nullptr;
};

// Schalter als Pille. Die Lage trägt den Zustand: Knopf links = aus, Mitte = gemischt, rechts = an.
// An: Akzentverlauf mit Glow, der Knopf federt in die Endlage.
// Tastatur: Leertaste/Enter schaltet, Pfeil links = aus, Pfeil rechts = an.
class Toggle : public Control<Toggle> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui) { return ImVec2(ui.px(36), ui.px(20)); }
    Toggle& frozen(float progress) {  // hält die Animation an (Zustandsübersicht)
        frozen_ = progress;
        return *this;
    }
    Toggle& mixed(bool v) {  // dritter Zustand eines Master-Schalters: Knopf in der Mitte
        mixed_ = v;
        return *this;
    }
    bool draw(const ImRect& r, bool& value);

private:
    float frozen_ = -1.0f;
    bool mixed_ = false;
};

enum class Check { Off, On, Mixed };

// Kontrollkästchen mit drittem Zustand. Leertaste/Enter schaltet.
class Checkbox : public Control<Checkbox> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui) { return ImVec2(ui.px(16), ui.px(16)); }
    bool draw(const ImRect& r, Check& state);
    bool draw(const ImRect& r, bool& value);
};

class Button : public Control<Button> {
public:
    enum class Kind { Primary, Secondary, Ghost, Danger };
    using Control::Control;
    Button& kind(Kind k) {
        kind_ = k;
        return *this;
    }
    Button& icon(Icon ic) {
        icon_ = ic;
        hasIcon_ = true;
        return *this;
    }
    Button& loading(bool v) {
        loading_ = v;
        return *this;
    }
    static float width(const Ui& ui, const char* label, bool withIcon);
    static float height(const Ui& ui) { return ui.px(ui.t.rowHeight); }
    bool draw(const ImRect& r, const char* label);  // label == nullptr: reiner Icon-Button

private:
    Kind kind_ = Kind::Secondary;
    Icon icon_ = Icon::Check;
    bool hasIcon_ = false, loading_ = false;
};

// Icon-Tabs im eingesenkten Pill. Ein Tab-Stopp, Pfeil links/rechts wechselt.
class IconTabs : public Control<IconTabs> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui, int count);
    bool draw(const ImRect& r, std::span<const Icon> icons, std::span<const char* const> tips, int& index);
};

// Text-Tabs mit gleitendem Akzent-Unterstrich. Ein Tab-Stopp, Pfeil links/rechts wechselt.
class SegmentTabs : public Control<SegmentTabs> {
public:
    using Control::Control;
    static float width(const Ui& ui, std::span<const char* const> labels);
    bool draw(const ImRect& r, std::span<const char* const> labels, int& index);
};

// Segment-Reihe: genau eine von n Stufen. Ein Tab-Stopp, Pfeil links/rechts wechselt.
// Die gewählte Stufe trägt eine helle Fläche und einen Unterstrich; alle Stufen bis dorthin sind markiert.
class SegmentRow : public Control<SegmentRow> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui, int count) { return ImVec2(ui.px(28) * static_cast<float>(count) + ui.px(1) * static_cast<float>(count + 1), ui.px(22)); }
    bool draw(const ImRect& r, std::span<const char* const> labels, int& index);
};

// Schieberegler mit Kerben und Rastpunkten. Tastatur: Pfeile = ein Schritt, Umschalt/Bild = zehn Schritte,
// Pos1/Ende = Grenzen. Beim Ziehen rastet der Wert an Hauptkerben ein (Alt hebt das auf).
class Slider : public Control<Slider> {
public:
    using Control::Control;
    Slider& range(float min, float max, float step) {
        min_ = min;
        max_ = max;
        step_ = step;
        return *this;
    }
    Slider& notches(float minorEvery, float majorEvery) {
        minor_ = minorEvery;
        major_ = majorEvery;
        return *this;
    }
    Slider& grabbed(bool v) {  // erzwingt die Darstellung "gegriffen" (Zustandsübersicht)
        forceGrab_ = v;
        return *this;
    }
    Slider& compact(bool v = true) {  // ohne Beschriftung, für Zeilen und Topbar (22 px hoch)
        compact_ = v;
        return *this;
    }
    static float height(const Ui& ui) { return ui.px(44); }
    static float compactHeight(const Ui& ui) { return ui.px(22); }
    bool draw(const ImRect& r, float& value);
    bool grabbedNow() const { return held_; }

private:
    float min_ = 0, max_ = 100, step_ = 1, minor_ = 0, major_ = 0;
    bool forceGrab_ = false, compact_ = false, held_ = false;
};

// Zahlenfeld mit Einheit. Ziehen verändert, Doppelklick oder Enter öffnet die Direkteingabe,
// Pfeil hoch/runter = ein Schritt. Eingaben außerhalb der Grenzen werden auf die Grenze gesetzt.
class NumberField : public Control<NumberField> {
public:
    using Control::Control;
    NumberField& range(float min, float max, float step) {
        min_ = min;
        max_ = max;
        step_ = step;
        return *this;
    }
    NumberField& unit(const char* u) {
        unit_ = u;
        return *this;
    }
    NumberField& decimals(int d) {
        decimals_ = d;
        return *this;
    }
    static ImVec2 size(const Ui& ui) { return ImVec2(ui.px(80), ui.px(22)); }
    bool draw(const ImRect& r, float& value);

private:
    float min_ = 0, max_ = 100, step_ = 1;
    const char* unit_ = "";
    int decimals_ = 0;
};

class TextField : public Control<TextField> {
public:
    using Control::Control;
    TextField& placeholder(const char* p) {
        placeholder_ = p;
        return *this;
    }
    TextField& password(bool v = true) {
        password_ = v;
        return *this;
    }
    TextField& error(bool v) {
        error_ = v;
        return *this;
    }
    TextField& search(bool v = true) {  // Lupe links, Löschen-Knopf rechts
        search_ = v;
        return *this;
    }
    static float height(const Ui& ui) { return ui.px(ui.t.rowHeight); }
    bool draw(const ImRect& r, char* buf, int cap);  // true, wenn sich der Text geändert hat
    bool submitted() const { return submitted_; }

private:
    const char* placeholder_ = "";
    bool password_ = false, error_ = false, search_ = false, submitted_ = false;
};

// Auswahlliste mit Suchfilter. Tastatur: Enter/Leertaste/Pfeil runter öffnet, Pfeile wählen,
// Enter übernimmt, Esc schließt, Tippen filtert.
class Dropdown : public Control<Dropdown> {
public:
    using Control::Control;
    static float height(const Ui& ui) { return ui.px(22); }
    bool draw(const ImRect& r, std::span<const char* const> items, int& index);
};

class Chip : public Control<Chip> {
public:
    using Control::Control;
    static float width(const Ui& ui, const char* label, const char* count);
    static float height(const Ui& ui) { return ui.px(24); }
    bool draw(const ImRect& r, const char* label, const char* count, bool& on);
};

class Swatches : public Control<Swatches> {
public:
    using Control::Control;
    static float width(const Ui& ui, int count) { return ui.px(16) * static_cast<float>(count) + ui.px(8) * static_cast<float>(count - 1); }
    bool draw(const ImRect& r, std::span<const ImU32> colors, int& index);
};

// Farbfeld: zeigt die Farbe, öffnet eine Palette mit Hex-Eingabe. Pfeile wählen, Enter übernimmt, Esc schließt.
class ColorField : public Control<ColorField> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui) { return ImVec2(ui.px(28), ui.px(18)); }
    bool draw(const ImRect& r, ImU32& color);
};

class Scrollbar : public Control<Scrollbar> {
public:
    using Control::Control;
    static float width(const Ui& ui) { return ui.px(8); }
    bool draw(const ImRect& track, float contentHeight, float viewHeight, float& scroll);
};

// Scrollbereich ohne BeginChild: Clip-Rect, Mausrad und eigene Scrollbar.
class ScrollArea {
public:
    ScrollArea(Ui& ui, ImGuiID id, const ImRect& r, float contentHeight, float& scroll);
    ~ScrollArea();
    ImRect content() const { return content_; }  // bereits um den Scrollversatz verschoben
    bool visible(const ImRect& row) const { return row.Max.y > view_.Min.y && row.Min.y < view_.Max.y; }
    void reveal(const ImRect& row);              // sorgt dafür, dass die Zeile sichtbar ist (Tastatur)

private:
    Ui& ui_;
    ImRect view_, content_;
    float& scroll_;
    float max_;
};

// Modaler Dialog: dunkelt ab, hält den Fokus, Esc schließt.
class Modal {
public:
    Modal(Ui& ui, ImGuiID id) : ui_(ui), id_(id) {}
    bool begin(bool& open, const char* title, ImVec2 size);
    ImRect content() const { return content_; }
    void end();

private:
    Ui& ui_;
    ImGuiID id_;
    ImRect content_;
    float savedAlpha_ = 1.0f;
};

void emptyState(Ui& ui, const ImRect& area, Icon icon, const char* title, const char* text);

// Sprachschalter: zwei Flaggen nebeneinander (USA = Englisch, Deutschland = Deutsch), die aktive ist umrandet.
// Tastatur: Leertaste/Enter wechselt, Pfeil links = Englisch, Pfeil rechts = Deutsch.
class LangSwitch : public Control<LangSwitch> {
public:
    using Control::Control;
    static ImVec2 size(const Ui& ui) { return ImVec2(ui.px(64), ui.px(22)); }
    bool draw(const ImRect& r, int& language);  // 0 Deutsch, 1 Englisch, wie cfg::Prefs::language
};

}  // namespace ui
