#pragma once
#include <string>

#include "config/Config.h"
#include "core/Math.h"
#include "core/Strings.h"
#include "data/IDataProvider.h"
#include "render/IRenderer.h"

namespace ui {

// Dienste, die die UI vom Rest braucht. Die Anwendung implementiert sie; die UI kennt weder Fenster noch Direct3D.
class Services {
public:
    virtual ~Services() = default;
    virtual std::string openJsonDialog() = 0;
    virtual std::string saveJsonDialog(const std::string& suggestedName) = 0;
    virtual const char* adapterName() const = 0;
    virtual bool softwareRenderer() const = 0;
    virtual float frameMs() const = 0;
    virtual void prefsChanged() = 0;  // Sprache, Theme, Skalierung oder Backend neu anwenden
    virtual void signIn() = 0;        // Anmeldung starten (öffnet den Browser)
    virtual void cancelSignIn() = 0;
    virtual void signOut() = 0;
};

// Die acht Tabs, 1:1 zu den Icon-Tabs der Topbar.
enum class Tab : int { Players = 0, Infected, Loot, World, Aim, Radar, Misc, Config, Count_ };
inline constexpr int kTabCount = static_cast<int>(Tab::Count_);

struct Notice {
    core::S text = core::S::Empty;
    char detail[96] = "";
    bool ok = true;
    double time = -100.0;
};

// Stand der Anmeldung, von der Anwendung je Frame gespiegelt. Ohne SignedIn zeichnet die Shell nur den Anmeldeschirm.
enum class AuthPhase { SignedOut, Starting, Waiting, SignedIn, Failed };

struct AuthView {
    AuthPhase phase = AuthPhase::SignedOut;
    core::S error = core::S::Empty;  // Text zu Failed
    char name[96] = "";              // Anzeigename aus dem Profil
    char initials[12] = "";
};

// Gemeinsamer Zustand aller Ansichten.
struct AppState {
    cfg::Profile profile;  // aktive Einstellungen
    cfg::Prefs prefs;
    cfg::SlotStore* slots = nullptr;
    data::IDataProvider* data = nullptr;
    render::IViewport3D* viewport = nullptr;
    Services* services = nullptr;
    AuthView auth;
    core::Vec3 modelMin, modelMax, modelHead;  // Hülle und Kopf des Vorschaumodells

    int tab = static_cast<int>(Tab::Players);
    core::S group[kTabCount] = {};  // zuletzt berührte Karte je Tab, für den Breadcrumb
    char search[64] = "";
    int searchHighlight = 0;
    int selectedSlot = 0;
    bool dirty = false;  // Einstellungen seit dem letzten Speichern geändert
    Notice notice;

    void notify(core::S text, bool ok, const char* detail, double now);
};

}  // namespace ui
