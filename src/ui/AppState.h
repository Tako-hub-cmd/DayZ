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
    virtual int activeBackend() const = 0;
    virtual float frameMs() const = 0;
    virtual float monitorScale() const = 0;
    virtual void prefsChanged() = 0;  // Sprache, Theme, Skalierung oder Backend neu anwenden
    virtual void reloadTheme() = 0;
};

enum class Section : int { Profile = 0, Visuals, System, Alerts, Loot, Gallery, Count_ };

struct Notice {
    core::S text = core::S::Empty;
    char detail[96] = "";
    bool ok = true;
    double time = -100.0;
};

// Gemeinsamer Zustand aller Ansichten.
struct AppState {
    cfg::Profile profile;   // aktive Einstellungen
    cfg::Prefs prefs;
    cfg::SlotStore* slots = nullptr;
    data::IDataProvider* data = nullptr;
    render::IViewport3D* viewport = nullptr;
    Services* services = nullptr;
    core::Vec3 modelMin, modelMax, modelHead;  // Hülle und Kopf des Vorschaumodells

    int section = static_cast<int>(Section::Visuals);
    int visualsTab = 0;  // 0 ESP, 1 Radar, 2 Builder
    bool loginVisible = false;
    char search[64] = "";
    bool dirty = false;  // Einstellungen seit dem letzten Speichern geändert
    Notice notice;

    void notify(core::S text, bool ok, const char* detail, double now);
};

}  // namespace ui
