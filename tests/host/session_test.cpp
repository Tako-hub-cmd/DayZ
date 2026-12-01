// Prüft die Host-Sitzung: Nachrichten der Web-Oberfläche rein, Antworten raus. Läuft ohne Windows.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "host/Session.h"
#include "stub/StubProvider.h"

using json = nlohmann::json;

namespace {

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[ok]  " : "[FAIL]", what);
    if (!ok) ++failures;
}

struct FakeShell final : host::Shell {
    void setVisible(bool visible) override { visibility.push_back(visible); }
    void prefsChanged() override { ++prefsChanges; }
    std::string openJsonDialog() override { return openPath; }
    std::string saveJsonDialog(const std::string& suggested) override {
        suggestedName = suggested;
        return savePath;
    }
    void openFolder(const std::string& path) override { opened = path; }
    void quit() override { ++quits; }
    std::vector<bool> visibility;
    int prefsChanges = 0, quits = 0;
    std::string openPath, savePath, suggestedName, opened;
};

std::vector<json> send(host::Session& session, const json& message) {
    std::vector<json> out;
    for (const std::string& text : session.handle(message.dump())) out.push_back(json::parse(text));
    return out;
}
const json* find(const std::vector<json>& messages, const char* type) {
    for (const json& m : messages)
        if (m.value("type", "") == type) return &m;
    return nullptr;
}
bool hasSlot(const json& slots, const char* name) {
    for (const json& s : slots)
        if (s.value("name", "") == name) return true;
    return false;
}

}  // namespace

int main() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "nexus-session-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    stub::StubProvider data;
    FakeShell shell;
    const host::SystemInfo system{"Testadapter", "0.9.3", "operator.glb"};

    {
        host::Session session(dir.string(), data, shell, system);

        // ---- ready -> init
        auto out = send(session, {{"type", "ready"}});
        const json* init = find(out, "init");
        check(out.size() == 1 && init != nullptr, "ready liefert genau eine init-Nachricht");
        if (init == nullptr) return 1;
        check((*init)["profile"]["distance"] == 350.0 && (*init)["profile"]["players"]["boxes"] == true, "init enthält das Profil als Objekt");
        check((*init)["prefs"]["accentColor"] == "#FF3355" && (*init)["prefs"]["blurStrength"] == 0.6 && (*init)["prefs"]["menuCentered"] == true, "init enthält die Einstellungen");
        check((*init)["slots"].size() == 1 && (*init)["slots"][0]["name"] == "Default" && (*init)["slots"][0]["status"] == "SlotValid" && (*init)["activeSlot"] == "Default", "ohne Slots wird der Standard-Slot angelegt und ist aktiv");
        check((*init)["user"]["name"] == "Operator 01" && (*init)["user"]["role"] == "RoleAdmin" && (*init)["stats"].size() == 6 && (*init)["stats"][0][0] == "StatSessions", "init enthält Nutzer und Kennzahlen mit Text-IDs");
        check((*init)["system"]["adapter"] == "Testadapter" && (*init)["system"]["model"] == "operator.glb" && (*init)["system"]["maps"].size() == 8 && (*init)["system"]["maps"][0] == "Chernarus+", "init enthält Systemdaten und Karten");
        check(!(*init)["system"].contains("loot") && (*init)["profile"]["loot"]["items"].is_array() && (*init)["profile"]["loot"]["items"].empty(), "init: Gegenstände kommen aus assets/data/items.json, das Profil trägt nur die Auswahl");

        // ---- set: Profil
        out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "players.boxes"}, {"value", false}});
        check(out.empty() && !session.profile().players.box.enabled, "set ändert einen Schalter im Profil, ohne Antwort");
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "aim.fovRadius"}, {"value", 310}});
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.categories"}, {"value", json::array({true, false, true, false, false, false, false, true})}});
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "aim.key"}, {"value", "F6"}});
        check(session.profile().aim.fovRadius == 310.0f && session.profile().loot.cats[7] && !session.profile().loot.cats[1] && std::string(session.profile().aim.key) == "F6", "set übernimmt Zahl, Liste und Text");
        out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "distance"}, {"value", 5000}});
        const json* resync = find(out, "profile");
        check(session.profile().distance == 350.0f && resync != nullptr && (*resync)["profile"]["distance"] == 350.0 && find(out, "notice") != nullptr && (*find(out, "notice"))["tone"] == "warn",
              "Wert außerhalb der Grenzen wird abgelehnt, die Oberfläche bekommt den gültigen Stand zurück");
        out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "players.gibtEsNicht"}, {"value", true}});
        check(find(out, "profile") != nullptr, "unbekannter Pfad wird abgelehnt");
        out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "players.boxes"}, {"value", "ja"}});
        check(find(out, "profile") != nullptr && !session.profile().players.box.enabled, "falscher Typ wird abgelehnt");

        // ---- Einzeln ausgewählte Gegenstände (loot.items)
        out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", json::array({"AKM", "Mag_AKM_30Rnd"})}});
        check(out.empty() && std::string(session.profile().loot.items[0]) == "AKM" && std::string(session.profile().loot.items[1]) == "Mag_AKM_30Rnd" && session.profile().loot.items[2][0] == 0,
              "loot.items nimmt eine Liste von Klassennamen");
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", json::array({"M4A1"})}});
        check(std::string(session.profile().loot.items[0]) == "M4A1" && session.profile().loot.items[1][0] == 0, "eine kürzere Liste ersetzt die alte vollständig");
        {
            const json bad[] = {json::array({"A K M"}), json::array({"AKM", "AKM"}), json::array({1}), json::array({std::string(40, 'a')}), json::array({""}), json("AKM"), json(std::vector<std::string>(257, "X"))};
            bool rejected = true;
            for (json value : bad) {
                if (value.is_array() && value.size() == 257)
                    for (size_t i = 0; i < value.size(); ++i) value[i] = "Item_" + std::to_string(i);
                out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", value}});
                rejected &= find(out, "profile") != nullptr && std::string(session.profile().loot.items[0]) == "M4A1" && session.profile().loot.items[1][0] == 0;
            }
            check(rejected, "ungültige Listen werden abgelehnt (Leerzeichen, doppelt, keine Texte, zu lang, leer, zu viele)");
            json full = json::array();
            for (int i = 0; i < cfg::kLootItemsMax; ++i) full.push_back("Item_" + std::to_string(i));
            out = send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", full}});
            check(out.empty() && std::string(session.profile().loot.items[cfg::kLootItemsMax - 1]) == "Item_255", "die volle Liste mit 256 Einträgen passt");
            send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", json::array({"M4A1", "Mag_STANAG_30Rnd"})}});
        }
        {
            const std::string text = cfg::serializeProfile(session.profile());
            cfg::Profile back;
            check(cfg::parseProfile(text, back).status == cfg::LoadStatus::Ok && std::string(back.loot.items[1]) == "Mag_STANAG_30Rnd" && back.loot.items[2][0] == 0, "loot.items übersteht Schreiben und Lesen");
            json old = json::parse(text);
            old["loot"].erase("items");
            check(cfg::parseProfile(old.dump(), back).status == cfg::LoadStatus::Ok && back.loot.items[0][0] == 0, "Profile ohne loot.items (ältere Dateien) laden weiter");
            const json schema = json::parse(cfg::profileSchemaJson());
            check(schema["properties"]["loot"]["properties"]["items"]["maxItems"] == cfg::kLootItemsMax && schema["properties"]["loot"]["properties"]["items"]["items"]["type"] == "string", "das JSON-Schema beschreibt loot.items");
        }
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "loot.items"}, {"value", json::array()}});

        // ---- set: Einstellungen
        out = send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "accentColor"}, {"value", "#00E5FF"}});
        check(out.empty() && session.prefs().accentColor == cfg::rgb(0x00E5FF) && shell.prefsChanges == 1, "set ändert die Akzentfarbe und meldet es dem Programm");
        {
            cfg::Prefs stored;
            check(cfg::loadPrefs((dir / "prefs.json").string(), stored).status == cfg::LoadStatus::Ok && stored.accentColor == cfg::rgb(0x00E5FF), "Einstellungen werden sofort gespeichert");
        }
        send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "hotkeys.1"}, {"value", "F7"}});
        send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "glowIntensity"}, {"value", 0.4}});
        send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "blurStrength"}, {"value", 0.35}});
        check(session.prefs().hotkeys[1] == "F7" && session.prefs().hotkeys[0] == "F3" && session.prefs().glowIntensity == 0.4f && session.prefs().blurStrength == 0.35f, "set erreicht Listenelemente und Kommazahlen");
        send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "quitKey"}, {"value", "F10"}});
        check(session.prefs().quitKey == "F10" && cfg::Prefs{}.quitKey == "End", "Taste zum Beenden: Vorgabe Ende, einstellbar");
        send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "glassOpacity"}, {"value", 0.9}});
        out = send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "glassOpacity"}, {"value", 0.2}});
        check(session.prefs().glassOpacity == 0.9f && find(out, "prefs") != nullptr && (*find(out, "prefs"))["prefs"]["glassOpacity"] == 0.9, "Glas-Deckkraft: 0,5 bis 1, zu durchsichtig wird abgelehnt");
        out = send(session, {{"type", "set"}, {"store", "prefs"}, {"path", "accentColor"}, {"value", "rot"}});
        check(find(out, "prefs") != nullptr && (*find(out, "prefs"))["prefs"]["accentColor"] == "#00E5FF" && session.prefs().accentColor == cfg::rgb(0x00E5FF), "ungültige Einstellung wird abgelehnt und zurückgesetzt");
        out = send(session, {{"type", "set"}, {"store", "sonstwo"}, {"path", "x"}, {"value", 1}});
        check(out.empty(), "unbekannter Speicher wird ignoriert");

        // ---- Fensterposition
        send(session, {{"type", "window"}, {"x", 120}, {"y", 240}});
        check(!session.prefs().menuCentered && session.prefs().menuX == 120 && session.prefs().menuY == 240, "Fensterposition wird gemerkt");
        send(session, {{"type", "window"}, {"centered", true}});
        check(session.prefs().menuCentered, "Zentrieren wird gemerkt");

        // ---- Slots
        out = send(session, {{"type", "slot"}, {"action", "saveAs"}, {"name", "Neu"}});
        check(find(out, "slots") != nullptr && hasSlot((*find(out, "slots"))["slots"], "Neu") && (*find(out, "slots"))["activeSlot"] == "Neu" && find(out, "saved") != nullptr &&
                  (*find(out, "notice"))["text"] == "NoticeSaved" && fs::exists(dir / "slots" / "Neu.json") && session.prefs().activeSlot == "Neu",
              "saveAs legt den Slot an, macht ihn aktiv und meldet gespeichert");
        out = send(session, {{"type", "slot"}, {"action", "saveAs"}, {"name", "Neu"}});
        check(find(out, "saved") == nullptr && (*find(out, "notice"))["text"] == "SlotNameInvalid", "saveAs mit vorhandenem Namen wird abgelehnt");
        out = send(session, {{"type", "slot"}, {"action", "saveAs"}, {"name", "a/b"}});
        check((*find(out, "notice"))["text"] == "SlotNameInvalid" && !fs::exists(dir / "slots" / "a"), "saveAs mit ungültigem Namen wird abgelehnt");

        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "distance"}, {"value", 900}});
        out = send(session, {{"type", "slot"}, {"action", "load"}, {"name", "Neu"}});
        check(find(out, "profile") != nullptr && (*find(out, "profile"))["profile"]["distance"] == 350.0 && (*find(out, "profile"))["slot"] == "Neu" && (*find(out, "notice"))["text"] == "NoticeLoaded" &&
                  session.profile().distance == 350.0f && session.profile().aim.fovRadius == 310.0f,
              "load stellt den gespeicherten Stand wieder her");
        send(session, {{"type", "set"}, {"store", "profile"}, {"path", "distance"}, {"value", 600}});
        out = send(session, {{"type", "slot"}, {"action", "save"}, {"name", "Neu"}});
        check(find(out, "saved") != nullptr, "save überschreibt den Slot");
        out = send(session, {{"type", "slot"}, {"action", "rename"}, {"name", "Neu"}, {"to", "Wettkampf"}});
        check(hasSlot((*find(out, "slots"))["slots"], "Wettkampf") && !hasSlot((*find(out, "slots"))["slots"], "Neu") && (*find(out, "slots"))["activeSlot"] == "Wettkampf" && session.prefs().activeSlot == "Wettkampf",
              "rename benennt um und zieht den aktiven Slot mit");
        out = send(session, {{"type", "slot"}, {"action", "duplicate"}, {"name", "Wettkampf"}});
        check((*find(out, "slots"))["slots"].size() == 3 && (*find(out, "notice"))["text"] == "NoticeDuplicated", "duplicate legt eine Kopie an");
        {
            std::ofstream broken(dir / "slots" / "Defekt.json");
            broken << "{ das ist kein json";
        }
        out = send(session, {{"type", "slot"}, {"action", "load"}, {"name", "Defekt"}});
        check(find(out, "profile") == nullptr && (*find(out, "notice"))["text"] == "NoticeCorrupt" && (*find(out, "notice"))["tone"] == "warn" && session.profile().distance == 600.0f,
              "defekte Datei wird nicht geladen, der Stand bleibt");
        out = send(session, {{"type", "slot"}, {"action", "delete"}, {"name", "Wettkampf"}});
        check(!hasSlot((*find(out, "slots"))["slots"], "Wettkampf") && (*find(out, "slots"))["activeSlot"] == "" && !fs::exists(dir / "slots" / "Wettkampf.json") && (*find(out, "notice"))["text"] == "NoticeDeleted",
              "delete entfernt die Datei, kein Slot ist mehr aktiv");
        out = send(session, {{"type", "slot"}, {"action", "load"}, {"name", "GibtEsNicht"}});
        check(find(out, "profile") == nullptr && find(out, "notice") != nullptr, "load eines fehlenden Slots meldet einen Fehler");

        // ---- Import, Export, Ordner
        shell.openPath = "";
        check(send(session, {{"type", "import"}}).empty(), "abgebrochener Import tut nichts");
        const fs::path external = dir / "extern.json";
        fs::copy_file(dir / "slots" / "Default.json", external);
        shell.openPath = external.string();
        out = send(session, {{"type", "import"}});
        check((*find(out, "notice"))["text"] == "NoticeImported" && (*find(out, "slots"))["slots"].size() >= 3, "Import übernimmt eine Datei als neuen Slot");
        shell.savePath = (dir / "export.json").string();
        out = send(session, {{"type", "export"}, {"name", "Default"}});
        check((*find(out, "notice"))["text"] == "NoticeExported" && fs::exists(dir / "export.json") && shell.suggestedName == "Default.json", "Export schreibt die Datei");
        send(session, {{"type", "openProfile"}});
        check(shell.opened == (dir / "slots").string(), "Profil öffnen zeigt den Slot-Ordner");

        // ---- Sichtbarkeit, Beenden, Unsinn
        send(session, {{"type", "visible"}, {"value", false}});
        check(shell.visibility == std::vector<bool>{false}, "visible blendet das Overlay aus");
        send(session, {{"type", "quit"}});
        check(shell.quits == 1, "quit beendet das Programm");
        check(session.handle("{ kaputt").empty() && session.handle("[1,2,3]").empty() && session.handle(R"({"type":"gibtsnicht"})").empty() && session.handle(R"({"type":"set"})").empty() &&
                  session.handle(R"({"type":"slot","action":"load"})").empty() == false,
              "defekte und unbekannte Nachrichten stürzen nicht ab");
        check(json::parse(session.visibleMessage(true)) == json({{"type", "visible"}, {"value", true}}) && json::parse(session.statsMessage(2.5f))["frameMs"] == 2.5, "Nachrichten des Hosts: visible und stats");
    }

    // ---- Neustart: Einstellungen und aktiver Slot bleiben
    {
        host::Session again(dir.string(), data, shell, system);
        auto out = send(again, {{"type", "ready"}});
        const json& init = *find(out, "init");
        check(init["prefs"]["accentColor"] == "#00E5FF" && init["prefs"]["hotkeys"][1] == "F7" && init["prefs"]["menuCentered"] == true, "nach Neustart sind die Einstellungen wieder da");
    }
    {
        std::ofstream broken(dir / "prefs.json");
        broken << "kaputt";
    }
    {
        host::Session fresh(dir.string(), data, shell, system);
        check(fresh.prefs().accentColor == cfg::rgb(0xFF3355), "defekte prefs.json: Standardwerte, Programm startet");
    }

    std::printf("\n%s (%d Fehler)\n", failures == 0 ? "ALLE PRÜFUNGEN BESTANDEN" : "PRÜFUNGEN FEHLGESCHLAGEN", failures);
    return failures == 0 ? 0 : 1;
}
