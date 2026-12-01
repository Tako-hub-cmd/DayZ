#pragma once
#include "ui/AppState.h"
#include "ui/Layout.h"

namespace ui {

// Hauptansicht, Tab ESP: vier Karten und der 3D-Viewport, der live auf die Optionen reagiert.
class EspScreen {
public:
    float preferredHeight(const Ui& ui, float width, const AppState& state) const;
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    struct Split {
        float column, viewport;
    };
    Split split(const Ui& ui, float width) const;
    float chipsHeight(const Ui& ui, float width, const AppState& state) const;
    void drawViewport(Ui& ui, AppState& state, const ImRect& r);

    float yaw_ = 0.55f, pitch_ = 0.14f, distance_ = 3.7f;
    float yawTarget_ = 0.55f, pitchTarget_ = 0.14f, distanceTarget_ = 3.7f;
    float yawVelocity_ = 0, pitchVelocity_ = 0, modelYaw_ = 0;
};

class RadarScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    void drawScope(Ui& ui, AppState& state, const ImRect& r);
};

// Konfigurationsslots: Speichern, Laden, Umbenennen, Duplizieren, Löschen, Import, Export.
class BuilderScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    enum class NameMode { Create, Rename };
    void openNameModal(NameMode mode, const char* initial);
    void drawModals(Ui& ui, AppState& state);
    void report(AppState& state, Ui& ui, const cfg::LoadResult& r, core::S okText, const std::string& name);

    int selected_ = 0;
    float scroll_ = 0;
    bool deleteOpen_ = false, nameOpen_ = false, nameInvalid_ = false, nameFocus_ = false;
    NameMode nameMode_ = NameMode::Create;
    char name_[48] = "";
};

class ProfileScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    float scroll_ = 0;
};

class LoginScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    enum class Phase { Idle, Loading, Error };
    Phase phase_ = Phase::Idle;
    core::S error_ = core::S::Empty;
    double started_ = 0;
    bool platform_ = false, remember_ = true;
    char user_[48] = "";
    char password_[48] = "";
};

class SystemScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);
};

class AlertsScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);
};

class LootScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    char search_[64] = "";
    float scroll_ = 0;
};

// Alle Controls in allen Zuständen nebeneinander, einschließlich eingefrorener Zwischenzustände.
class GalleryScreen {
public:
    void draw(Ui& ui, AppState& state, const ImRect& area);

private:
    bool on_ = true, off_ = false, mid_ = true, chipA_ = true, chipB_ = false, modal_ = false;
    Check checks_[3] = {Check::Off, Check::On, Check::Mixed};
    float slider_ = 350, sliderGrab_ = 800, number_ = 350;
    int dropdown_ = 1, swatch_ = 0, tab_ = 0;
    char text_[48] = "";
    char textError_[48] = "1400";
    float scroll_ = 0;
};

// Rahmen aller Ansichten: Topbar, große Karte, Navigation.
class Shell {
public:
    void draw(Ui& ui, AppState& state);

private:
    void topbar(Ui& ui, AppState& state, const ImRect& r);
    void notice(Ui& ui, AppState& state, ImVec2 display);

    EspScreen esp_;
    RadarScreen radar_;
    BuilderScreen builder_;
    ProfileScreen profile_;
    LoginScreen login_;
    SystemScreen system_;
    AlertsScreen alerts_;
    LootScreen loot_;
    GalleryScreen gallery_;
    bool reserved_ = false;
};

}  // namespace ui
