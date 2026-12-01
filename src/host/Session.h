#pragma once
#include <memory>
#include <string>
#include <vector>

#include "config/Config.h"
#include "data/IDataProvider.h"

// Verbindung zwischen Web-Oberfläche und Programm: nimmt deren Nachrichten (JSON) entgegen, hält Profil,
// Einstellungen und Slots und antwortet mit JSON. Kennt weder Fenster noch WebView – das macht sie prüfbar.
// Die Nachrichten sind im Kopf von web/js/bridge.js beschrieben.
namespace host {

// Was die Sitzung vom umgebenden Programm braucht.
class Shell {
public:
    virtual ~Shell() = default;
    virtual void setVisible(bool visible) = 0;
    virtual void prefsChanged() = 0;  // Tasten, Zoom, Monitor neu anwenden
    virtual std::string openJsonDialog() = 0;
    virtual std::string saveJsonDialog(const std::string& suggestedName) = 0;
    virtual void openFolder(const std::string& path) = 0;
    virtual void quit() = 0;
};

struct SystemInfo {
    std::string adapter;  // Anzeige in der Fußzeile
    std::string version;
    std::string model;    // Dateiname unter assets/models
};

class Session {
public:
    Session(std::string configDir, const data::IDataProvider& data, Shell& shell, SystemInfo system);

    // Verarbeitet eine Nachricht der Oberfläche und liefert die Antworten in Sendereihenfolge.
    std::vector<std::string> handle(const std::string& message);

    // Nachrichten, die das Programm von sich aus schickt.
    std::string visibleMessage(bool visible) const;
    std::string statsMessage(float frameMs) const;

    const cfg::Profile& profile() const { return profile_; }
    const cfg::Prefs& prefs() const { return prefs_; }

private:
    struct Impl;
    void savePrefs();

    std::string configDir_;
    const data::IDataProvider& data_;
    Shell& shell_;
    SystemInfo system_;
    cfg::Profile profile_;
    cfg::Prefs prefs_;
    cfg::SlotStore slots_;
};

}  // namespace host
