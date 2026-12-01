#pragma once
#include <imgui.h>
#include <imgui_internal.h>

#include "assets/Effects.h"
#include "assets/Fonts.h"
#include "assets/Icons.h"
#include "core/Strings.h"
#include "theme/Tokens.h"
#include "ui/Particles.h"

// Kern der UI-Schicht: Zeichenhelfer, Animation, Fokus, Ebenen, Treffertest.
// Kennt ImGui (ImDrawList, InvisibleButton), aber kein Direct3D.
namespace ui {

using assets::Icon;
using core::S;
using core::tr;

enum class Ease { OutCubic, OutBack, InOutQuint };
enum class Font { Body, Small, Title, Mono, MonoSmall, Caps, Display, DisplayLarge };
enum class Align { Left, Center, Right };

struct Hit {
    bool hovered = false;    // Maus über dem Control
    bool held = false;       // Maustaste gehalten
    bool pressed = false;    // in diesem Frame gedrückt
    bool clicked = false;    // über dem Control losgelassen
    bool dbl = false;        // Doppelklick
    bool focused = false;    // hat Tastaturfokus
    bool ring = false;       // Fokusring zeigen
    bool activated = false;  // Klick oder Leertaste/Enter bei Fokus
};

// Tastaturfokus in logischer Reihenfolge (Zeichenreihenfolge). Tab/Umschalt+Tab wandern innerhalb der
// obersten Ebene, Modal und Dropdown halten den Fokus gefangen.
class Focus {
public:
    void beginFrame(bool tab, bool shift, bool mouseDown);
    bool add(ImGuiID id, bool disabled);
    void set(ImGuiID id, bool keyboard);
    void clear() { current_ = 0; }
    bool has(ImGuiID id) const { return id != 0 && current_ == id; }
    bool takeFresh(ImGuiID id);
    ImGuiID current() const { return current_; }
    bool keyboard() const { return keyboard_; }
    void keyboardUsed() { keyboard_ = true; }
    void pushScope(ImGuiID scope);
    void popScope();

private:
    static constexpr int kMax = 512;
    struct Entry {
        ImGuiID id, scope;
    };
    Entry order_[2][kMax];
    int count_[2] = {0, 0};
    int cur_ = 0;
    ImGuiID current_ = 0, fresh_ = 0;
    bool keyboard_ = false, seen_ = true;
    ImGuiID stack_[8] = {};
    int depth_ = 0;
    ImGuiID top_[2] = {0, 0};
};

// Ebenen, die Esc von innen nach außen schließt: Direkteingabe, Dropdown, Modal.
class Layers {
public:
    void beginFrame(bool esc);
    bool open(ImGuiID id);  // jeden Frame aufrufen, solange die Ebene offen ist; true = jetzt schließen
    bool any() const { return topPrev_ != 0; }
    bool escUnhandled() const { return esc_ && !consumed_ && topPrev_ == 0; }

private:
    ImGuiID topPrev_ = 0, topCur_ = 0;
    bool esc_ = false, consumed_ = false;
};

struct EditState {
    ImGuiID id = 0;
    int caret = 0, anchor = 0;
    float scroll = 0;
    double blinkStart = 0;
};

struct EditResult {
    bool changed = false;
    bool enter = false;
};

struct DropdownState {
    ImGuiID id = 0;
    char filter[64] = "";
    int highlight = 0;
    float scroll = 0;
    bool appearing = false;
};

struct NumberEditState {
    ImGuiID id = 0;       // Feld in Direkteingabe
    char text[32] = "";
    ImGuiID dragId = 0;   // Feld, das gerade gezogen wird
    float dragValue = 0, dragX = 0;
};

struct ColorPopupState {
    ImGuiID id = 0;
    char hex[10] = "";
    int highlight = 0;
    bool appearing = false;
};

class Ui {
public:
    theme::Tokens t;
    float s = 1.0f;  // DPI-Faktor
    assets::FontSet fonts;
    assets::Effects fx;
    ImDrawList* dl = nullptr;
    float dt = 0;
    double time = 0;
    bool reduceMotion = false;
    float alpha = 1.0f;  // Multiplikator für Ein-/Ausblenden ganzer Ebenen

    Particles particles;
    bool particlesOn = true;  // Einstellung; "Bewegung reduzieren" schaltet zusätzlich ab

    Focus focus;
    Layers layers;
    EditState edit;
    DropdownState drop;
    NumberEditState number;
    ColorPopupState color;
    ImGuiID markId = 0;    // von der Suche angesprungene Zeile
    double markTime = -100.0;

    void beginFrame(float deltaSeconds, double now);
    void endFrame();

    float px(float v) const { return ImFloor(v * s + 0.5f); }
    ImGuiID id(const char* label, ImGuiID seed = 0) const { return ImHashStr(label, 0, seed); }
    ImGuiID id(int n, ImGuiID seed) const { return ImHashData(&n, sizeof(n), seed); }

    // Farbe
    ImU32 col(ImU32 c) const;
    static ImU32 withAlpha(ImU32 c, float a);
    static ImU32 mix(ImU32 a, ImU32 b, float k);

    // Text
    ImFont* font(Font f) const;
    float tracking(Font f) const;  // Sperrung in Pixeln; 0 = normal gesetzt
    float fontSize(Font f) const;
    ImVec2 measure(Font f, const char* begin, const char* end = nullptr) const;
    void text(ImVec2 pos, ImU32 color, Font f, const char* begin, const char* end = nullptr);
    void textIn(const ImRect& r, Align align, ImU32 color, Font f, const char* begin, const char* end = nullptr);

    // Formen, immer auf ganzen Pixeln
    void fill(const ImRect& r, ImU32 color, float rounding = 0);
    void stroke(const ImRect& r, ImU32 color, float rounding = 0, float thickness = 1);
    void gradient(const ImRect& r, ImU32 from, ImU32 to, float rounding = 0, bool horizontal = false);
    void glow(const ImRect& r, ImU32 color, float rounding = 0, float strength = 1.0f);  // nach Theme: Spread, Stärke
    void shadow(const ImRect& r, float rounding = 0, float opacity = 0.35f);
    void hline(float x0, float x1, float y, ImU32 color);
    void vline(float x, float y0, float y1, ImU32 color);
    void frame(const ImRect& r, ImU32 color);       // Außenradius, aus dem Atlas
    void frameCtl(const ImRect& r, ImU32 color);    // Control-Radius, aus dem Atlas
    void ring(const ImRect& r, float rounding);     // Fokusring
    void icon(Icon ic, const ImRect& box, ImU32 color, float size = 16, float stroke = 1.5f, float fit = 0.0f);

    // Animation: ease-out (kubisch) vom aktuellen Wert zum Ziel. "Bewegung reduzieren" springt.
    float anim(ImGuiID id, float target, float milliseconds);
    // Gedämpfte Feder: läuft weich an und kann leicht überschwingen (damping < 1). Einmal je Frame aufrufen.
    float spring(ImGuiID id, float target, float frequencyHz = 6.0f, float damping = 0.72f);
    static float ease(Ease e, float x);  // x wird auf 0..1 begrenzt, Endpunkte exakt

    // Seitenübergang: Karten blenden nach einem Tabwechsel gestaffelt ein.
    void beginEnter(double since);
    void endEnter();
    bool entering() const { return entering_; }
    float enterNext();                     // Fortschritt der nächsten Karte, zählt weiter
    float enterProgress(int index) const;  // 0..1 für die Karte mit diesem Index

    // Treffertest über InvisibleButton plus Fokusverwaltung.
    Hit hit(ImGuiID id, const ImRect& r, bool disabled = false, bool focusable = true);
    bool hovering(const ImRect& r) const;
    bool key(ImGuiKey k, bool repeat = true) const;
    bool typing() const { return edit.id != 0 && focus.has(edit.id); }

    // Einzeilige Texteingabe (eigene Implementierung, kein InputText).
    EditResult editText(ImGuiID id, const ImRect& r, char* buf, int cap, Font f, ImU32 color, const Hit& h, bool password, bool numeric);

    // Überlagernde Ebene als eigenes ImGui-Fenster, damit darunterliegende Controls keinen Hover bekommen.
    void beginOverlay(const char* name, const ImRect& r, bool appearing);
    void endOverlay();

    // Tooltip nach kurzer Verweildauer oder bei Tastaturfokus.
    void tooltip(ImGuiID id, const Hit& h, const ImRect& anchor, const char* text);

private:
    struct AnimSlot {
        ImGuiID id = 0;
        float from = 0, to = 0, value = 0, t = 1, velocity = 0;
        int frame = 0;
    };
    static constexpr int kAnimSlots = 1024;
    AnimSlot anims_[kAnimSlots];
    int frame_ = 0;
    AnimSlot& slot(ImGuiID id);
    double enterSince_ = -1.0;
    int enterIndex_ = 0;
    bool entering_ = false;

    ImDrawList* dlStack_[4] = {};
    int dlDepth_ = 0;

    ImGuiID tipId_ = 0, tipCandidate_ = 0;
    double tipSince_ = 0;
    ImRect tipAnchor_;
    const char* tipText_ = nullptr;
};

}  // namespace ui
