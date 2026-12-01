#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Konfiguration als versioniertes JSON mit Schema-Prüfung und Migration alter Stände.
// Zwei Dokumente: Profile (ein Konfigurationsslot) und Prefs (Einstellungen der Anwendung).
namespace cfg {

inline constexpr int kSchemaVersion = 4;
inline constexpr int kLootCategories = 8;
inline constexpr int kLootItemsMax = 256;   // einzeln ausgewählte Gegenstände
inline constexpr int kLootItemLength = 40;  // Klassenname mit Abschluss, also höchstens 39 Zeichen
inline constexpr int kInfectedTypes = 4;

using Rgb = std::uint32_t;  // 0xAABBGGRR, identisch zu ImU32

constexpr Rgb rgb(std::uint32_t hex) { return 0xFF000000u | ((hex & 0xFFu) << 16) | (hex & 0xFF00u) | ((hex >> 16) & 0xFFu); }

struct BoxStyle {
    bool enabled = true;
    bool filled = true;
    int corner = 1;            // 0 eckig, 1 abgerundet, 2 Bracket
    float lineWidth = 2.0f;    // 1..4 px, Rastung 1
    float fillOpacity = 14.0f; // 0..100 %
    Rgb color = rgb(0xFF3355);
};

struct Players {
    BoxStyle box;
    bool skeleton = true;
    Rgb skeletonColor = rgb(0xECEDF2);
    bool name = true;
    Rgb nameColor = rgb(0xECEDF2);
    bool health = true;
    Rgb healthColor = rgb(0x2C3444);
    bool weapon = true;
    Rgb weaponColor = rgb(0x78818F);
    bool distanceLabel = true;
    Rgb distanceColor = rgb(0xECEDF2);
    bool headDot = false;
    Rgb headDotColor = rgb(0xE0A458);
    bool snaplines = false;
    Rgb snapColor = rgb(0xFF3355);
    bool lineOfSight = false;
    bool aliveOnly = true;
    bool armedOnly = false;
    bool teamMark = true;
    Rgb teamColor = rgb(0x4FA97A);
};

struct Infected {
    BoxStyle box{true, false, 2, 1.0f, 10.0f, rgb(0xE0A458)};
    bool skeleton = false;
    Rgb skeletonColor = rgb(0xECEDF2);
    bool typeLabel = true;
    Rgb typeColor = rgb(0xE0A458);
    bool health = true;
    Rgb healthColor = rgb(0x2C3444);
    bool types[kInfectedTypes] = {true, true, true, true};  // Normal, Runner, Brute, Screamer
    bool aggressiveOnly = false;
    float limit = 50.0f;  // 1..200
};

struct Loot {
    bool cats[kLootCategories] = {true, true, true, false, false, false, false, false};
    int minTier = 1;  // 1..5
    bool conditionOnly = false;
    float minValue = 0.0f;  // 0..1000, Rastung 10
    bool showDistance = true;
    bool name = true;
    bool containers = true;
    bool corpses = false;
    char filter[64] = "";    // Begriffe mit Leerzeichen getrennt, "-wort" schließt aus
    float maxHits = 100.0f;  // 10..500
    // Einzeln ausgewählte Gegenstände (Klassennamen wie "AKM"), lückenlos von vorn; der erste leere Eintrag
    // beendet die Liste. Sie gelten zusätzlich zu den Kategorien.
    char items[kLootItemsMax][kLootItemLength] = {};
};

struct World {
    bool grass = true;
    float timeOfDay = 12.0f;  // Stunden, 0..24, Rastung 0,5
    int weather = 0;          // 0 klar, 1 bewölkt, 2 Regen, 3 Sturm
    float fog = 10.0f;        // 0..100 %
    bool vehicles = true;
    bool animals = false;
    bool corpses = false;
    bool containers = true;
    bool doors = false;
    bool bases = true;
    bool freecam = false;
    float viewDistance = 1500.0f;  // 500..5000 m, Rastung 100
    float fov = 75.0f;             // 60..120 Grad
};

struct Radar {
    int map = 0;
    float zoom = 300.0f;  // 50..1200 m, Rastung 10
    bool rotate = true;
    bool players = true;
    Rgb playerColor = rgb(0xECEDF2);
    bool infected = true;
    Rgb infectedColor = rgb(0xE0A458);
    bool loot = false;
    Rgb lootColor = rgb(0x4FA97A);
    bool vehicles = true;
    Rgb vehicleColor = rgb(0xFF3355);
    bool altitude = true;
    float background = 85.0f;  // 0..100 %
};

struct Aim {
    bool enabled = false;
    char key[32] = "Mouse5";
    int mode = 0;              // 0=Halten, 1=Umschalten
    float fovRadius = 120.0f;  // 20..600 px
    bool drawFov = true;
    float smoothing = 1.8f;    // 1.0..10.0
    float deadZone = 6.0f;     // 0..40 px
    float delay = 60.0f;       // 0..300 ms
    float jitter = 1.5f;       // 0..8 px
    int curve = 1;             // 0=Linear, 1=Ease-Out, 2=Bezier
    int bone = 0;              // 0=Kopf, 1=Hals, 2=Brust, 3=Becken
    bool leadTarget = true;
    bool bulletDrop = true;
    bool flightTime = true;
    bool forceLos = true;
    int priority = 0;          // 0=Nächste Mitte, 1=Nächster, 2=Wenigste HP
    bool lockTarget = false;
    bool onInfected = false;
    float maxDistance = 400.0f;  // 50..1000
};

struct Profile {
    float distance = 350.0f;  // global, 50..1200 m, Rastung 10
    Players players;
    Infected infected;
    Loot loot;
    World world;
    Aim aim;
    Radar radar;
};

inline constexpr int kHotkeys = 4;  // Suche, nächster Tab, vorheriger Tab, Bewegung reduzieren

struct Prefs {
    int language = 1;  // 0 Deutsch, 1 Englisch; Vorgabe Englisch
    int scale = 0;     // 0 automatisch, 1 = 100 %, 2 = 125 %, 3 = 150 %
    bool reduceMotion = false;
    bool highContrast = false;
    bool grain = true;
    int backend = 0;  // 0 Direct3D 11, 1 Direct3D 12
    float fpsLimit = 60.0f;
    int windowX = 0, windowY = 0, windowW = 0, windowH = 0;
    bool windowMaximized = false;
    std::string activeSlot;
    std::string hotkeys[kHotkeys] = {"F3", "F6", "F4", "F8"};  // Tastennamen
    // Overlay-Steuerung (Tab Sonstiges)
    std::string overlayKey = "Insert";
    std::string clickThroughKey = "F9";
    std::string panicKey = "F12";
    std::string quitKey = "End";  // beendet das Overlay ganz (global)
    int monitor = 0;              // 0 = Primärmonitor
    bool statsOverlay = true;
    bool entityCounter = false;
    bool debugView = false;
    bool notifications = true;
    int colorScheme = 0;          // 0 = Standard
    // Erscheinungsbild
    Rgb accentColor = rgb(0xFF3355);
    bool particles = true;
    float glowIntensity = 0.25f;  // 0..1
    float blurStrength = 0.6f;    // 0..1, Unschärfe der Glasflächen
    float glassOpacity = 0.86f;   // 0.5..1, Deckkraft der Glasflächen; hält Text auf hellem Spielbild lesbar
    // Lage des Tab-Fensters in der Web-Oberfläche (CSS-Pixel); zentriert, solange es nicht verschoben wurde
    bool menuCentered = true;
    int menuX = 0, menuY = 0;
};

enum class LoadStatus {
    Ok,
    Migrated,  // älterer Stand wurde angehoben
    NotFound,
    Corrupt,   // kein gültiges JSON
    Invalid,   // JSON, aber Schema verletzt
    TooNew,    // Version neuer als diese Anwendung
};

struct LoadResult {
    LoadStatus status = LoadStatus::Ok;
    int fromVersion = kSchemaVersion;
    std::string detail;  // betroffener Schlüssel, für Protokoll und Anzeige
    bool usable() const { return status == LoadStatus::Ok || status == LoadStatus::Migrated; }
};

LoadResult parseProfile(const std::string& text, Profile& out);
std::string serializeProfile(const Profile& profile);
LoadResult loadProfile(const std::string& path, Profile& out);
bool saveProfile(const std::string& path, const Profile& profile);

LoadResult parsePrefs(const std::string& text, Prefs& out);
std::string serializePrefs(const Prefs& prefs);
LoadResult loadPrefs(const std::string& path, Prefs& out);
bool savePrefs(const std::string& path, const Prefs& prefs);

// JSON-Schema (Draft 2020-12) des Profils, aus derselben Feldtabelle erzeugt wie die Prüfung.
std::string profileSchemaJson();

struct SlotInfo {
    std::string name;
    std::string path;
    std::string modified;  // "JJJJ-MM-TT hh:mm"
    std::string size;      // "4,2 KB"
    LoadStatus status = LoadStatus::Ok;
    int version = kSchemaVersion;
    float distance = 0;    // Kennwerte für die Slot-Details, nur bei lesbarem Slot
    bool playerBoxes = false, infectedBoxes = false;
    int lootCategories = 0;
};

// Konfigurationsslots als einzelne Dateien in einem Verzeichnis.
class SlotStore {
public:
    explicit SlotStore(std::string directory);
    void refresh();
    const std::vector<SlotInfo>& slots() const { return slots_; }
    int find(const std::string& name) const;

    static bool validName(const std::string& name);
    bool save(const std::string& name, const Profile& profile);
    LoadResult load(const std::string& name, Profile& out);
    bool rename(const std::string& from, const std::string& to);
    bool duplicate(const std::string& name, const std::string& suffix, std::string& createdName);
    bool remove(const std::string& name);
    LoadResult importFile(const std::string& path, const std::string& fallbackName, std::string& createdName);
    bool exportFile(const std::string& name, const std::string& path);

private:
    std::string pathOf(const std::string& name) const;
    std::string freeName(const std::string& base) const;
    std::string directory_;
    std::vector<SlotInfo> slots_;
};

}  // namespace cfg
