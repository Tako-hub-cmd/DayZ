#pragma once
#include "ui/AppState.h"
#include "ui/Layout.h"
#include "ui/Options.h"

namespace ui {

// Orbit-Kamera mit Dämpfung und Nachlauf.
struct Orbit {
    float yaw = 0.55f, pitch = 0.14f, distance = 3.7f;
    float yawTarget = 0.55f, pitchTarget = 0.14f, distanceTarget = 3.7f;
    float yawVelocity = 0, pitchVelocity = 0;
    float homeYaw = 0.55f, homePitch = 0.14f, homeDistance = 3.7f, minDistance = 2.6f, maxDistance = 8.0f;
    core::Vec3 pan;  // Versatz des Ziels (Freecam)
    void setHome(float y, float p, float d, float dMin, float dMax);
    void update(Ui& ui, const Hit& h, bool freecam);
    core::Vec3 eye(core::Vec3 target) const;
};

// Rechts-Panel: bleibt in jedem Tab, der Inhalt wechselt mit dem Tab.
class PreviewPanel {
public:
    void draw(Ui& ui, AppState& state, const ImRect& r);

private:
    void entity(Ui& ui, AppState& state, const ImRect& r, bool infected);
    void loot(Ui& ui, AppState& state, const ImRect& r);
    void world(Ui& ui, AppState& state, const ImRect& r);
    void radar(Ui& ui, AppState& state, const ImRect& r);
    void aim(Ui& ui, AppState& state, const ImRect& r);
    void slotDetails(Ui& ui, AppState& state, const ImRect& r);
    render::ViewportFrame beginFrame(Ui& ui, const ImRect& img, const Orbit& orbit, core::Vec3 target, float fovY);
    void present(Ui& ui, AppState& state, const ImRect& r, const ImRect& img, const render::ViewportFrame& f, const Hit& h);
    void axis(Ui& ui, const ImRect& img, const render::ViewportFrame& f);

    Orbit entityOrbit_, lootOrbit_, worldOrbit_;
    float modelYaw_ = 0;
    float blood_[2] = {-1, -1};  // Vorschauwert des Blutes, je Spieler und Infizierte
    bool homes_ = false;
};

// Tab Zielen: Allgemein-, Bewegungs- und Ziel-Karte mit Hotkey-Capture für die Aim-Taste.
class AimTab {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);
    bool capturing() const { return capture_ >= 0; }

private:
    int capture_ = -1;
};

// Tab Sonstiges: Overlay-, Anzeige-, Darstellungs- und Hilfe-Karte.
class MiscTab {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);
    bool capturing() const { return capture_ >= 0; }

private:
    int capture_ = -1;
};

// Tab Konfiguration: Slots, Datei-Karte, Profilblock.
class ConfigTab {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);
    bool capturing() const { return false; }

private:
    enum class NameMode { Create, Rename };
    enum class Action { None, Save, Load, Duplicate, Import, Export };
    void openNameModal(NameMode mode, const char* initial);
    void slots(Ui& ui, AppState& state, const ImRect& r, Action& action);
    void profile(Ui& ui, AppState& state, const ImRect& r);
    void modals(Ui& ui, AppState& state);
    void report(AppState& state, Ui& ui, const cfg::LoadResult& r, core::S okText, const std::string& name);

    float scroll_ = 0;
    bool deleteOpen_ = false, nameOpen_ = false, nameInvalid_ = false, nameFocus_ = false;
    NameMode nameMode_ = NameMode::Create;
    char name_[48] = "";
};

// Anmeldeschirm: einzige Ansicht, solange niemand angemeldet ist.
class LoginScreen {
public:
    void draw(Ui& ui, AppState& state, ImVec2 display);
};

// Rahmen: Topbar mit Breadcrumb, Icon-Tabs, globaler Distanz, Suche und Avatar; darunter Raster und Rechts-Panel.
class Shell {
public:
    void draw(Ui& ui, AppState& state);

private:
    void topbar(Ui& ui, AppState& state, const ImRect& r);
    void searchResults(Ui& ui, AppState& state, const ImRect& field, bool focused);
    void hotkeys(Ui& ui, AppState& state);
    void notice(Ui& ui, AppState& state, ImVec2 display);

    PreviewPanel preview_;
    AimTab aim_;
    MiscTab misc_;
    ConfigTab config_;
    LoginScreen login_;
    bool reserved_ = false;
    int lastTab_ = -1;        // für den Seitenübergang
    double tabSince_ = 0.0;
};

ImGuiKey keyFromName(const char* name);

}  // namespace ui
