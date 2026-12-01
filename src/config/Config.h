#pragma once
#include <string>
#include <vector>

// Konfiguration als versioniertes JSON mit Schema-Prüfung und Migration alter Stände.
// Zwei Dokumente: Profile (ein Konfigurationsslot) und Prefs (Einstellungen der Anwendung).
namespace cfg {

inline constexpr int kSchemaVersion = 3;
inline constexpr int kLootCategories = 8;
inline constexpr int kWeaponTiers = 5;

struct Esp {
    bool boxes = true;
    bool filled = true;
    int corner = 1;  // 0 eckig, 1 abgerundet, 2 angeschnitten
    float lineWidth = 1.5f;
    float fillOpacity = 14.0f;  // Prozent
    int color = 0;
    bool visibleOnly = false;
    bool tiers[kWeaponTiers] = {true, true, true, false, false};
    float distance = 350.0f;  // Meter, 50..1200, Rastung 10
    bool players = true;
    bool infected = true;
    bool animals = false;
    bool vehicles = true;
    bool skeleton = true;
    bool healthBar = true;
    bool nameBar = true;
    bool weapon = true;
    bool distanceTag = true;
    bool headDot = false;
    int snaplines = 1;  // 0 aus, 1 unten, 2 oben
    bool lootCat[kLootCategories] = {true, true, true, false, false, false, false, false};
    bool lootTier3 = true;
    bool lootDistance = false;
    bool lootContainers = true;
    bool lootCorpses = false;
};

struct Radar {
    bool enabled = true;
    int map = 0;
    float zoom = 300.0f;  // Meter bis zum Rand, 50..1200, Rastung 10
    bool rotate = true;
    bool altitude = true;
    bool grid = false;
    bool players = true;
    bool infected = true;
    bool animals = false;
    bool vehicles = true;
    bool loot = false;
};

struct Profile {
    Esp esp;
    Radar radar;
};

struct Prefs {
    int language = 0;  // 0 Deutsch, 1 Englisch
    int scale = 0;     // 0 automatisch, 1 = 100 %, 2 = 125 %, 3 = 150 %
    bool reduceMotion = false;
    bool highContrast = false;
    bool grain = true;
    int backend = 0;  // 0 Direct3D 11, 1 Direct3D 12
    float fpsLimit = 60.0f;
    int windowX = 0, windowY = 0, windowW = 0, windowH = 0;
    bool windowMaximized = false;
    std::string activeSlot;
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
    std::string detail;  // betroffener Schlüssel, nur für Protokoll und Anzeige
    bool usable() const { return status == LoadStatus::Ok || status == LoadStatus::Migrated; }
};

LoadResult parseProfile(const std::string& text, Profile& out);
std::string serializeProfile(const Profile& profile);
LoadResult loadProfile(const std::string& path, Profile& out);
bool saveProfile(const std::string& path, const Profile& profile);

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
