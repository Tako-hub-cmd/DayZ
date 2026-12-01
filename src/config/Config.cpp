#include "config/Config.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

namespace cfg {
namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

fs::path toPath(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

// TextList: bis zu count Bezeichner (Buchstaben, Ziffern, Unterstrich) mit höchstens max Zeichen, ohne Dopplung.
enum class Type { Bool, Int, Float, BoolArray, Color, Text, TextList };

// Eine Zeile je Schlüssel: Abschnitt ("" = Wurzel), Name, Typ, Grenzwerte, Lage im Profil.
// Diese Tabelle ist die einzige Quelle für Lesen, Schreiben, Prüfen und das JSON-Schema.
struct Field {
    const char* section;
    const char* key;
    Type type;
    double min, max;
    size_t offset;
    int count;
};

#define F(section, key, type, lo, hi, member, count) {section, key, Type::type, lo, hi, offsetof(Profile, member), count}
#define BOX(section, m)                                                                                      \
    F(section, "boxes", Bool, 0, 1, m.box.enabled, 1), F(section, "filled", Bool, 0, 1, m.box.filled, 1),    \
    F(section, "corner", Int, 0, 2, m.box.corner, 1), F(section, "lineWidth", Float, 1, 4, m.box.lineWidth, 1), \
    F(section, "fillOpacity", Float, 0, 100, m.box.fillOpacity, 1), F(section, "color", Color, 0, 0, m.box.color, 1)

const Field kFields[] = {
    F("", "distance", Float, 50, 1200, distance, 1),

    BOX("players", players),
    F("players", "skeleton", Bool, 0, 1, players.skeleton, 1),
    F("players", "skeletonColor", Color, 0, 0, players.skeletonColor, 1),
    F("players", "name", Bool, 0, 1, players.name, 1),
    F("players", "nameColor", Color, 0, 0, players.nameColor, 1),
    F("players", "health", Bool, 0, 1, players.health, 1),
    F("players", "healthColor", Color, 0, 0, players.healthColor, 1),
    F("players", "weapon", Bool, 0, 1, players.weapon, 1),
    F("players", "weaponColor", Color, 0, 0, players.weaponColor, 1),
    F("players", "distanceLabel", Bool, 0, 1, players.distanceLabel, 1),
    F("players", "distanceColor", Color, 0, 0, players.distanceColor, 1),
    F("players", "headDot", Bool, 0, 1, players.headDot, 1),
    F("players", "headDotColor", Color, 0, 0, players.headDotColor, 1),
    F("players", "snaplines", Bool, 0, 1, players.snaplines, 1),
    F("players", "snapColor", Color, 0, 0, players.snapColor, 1),
    F("players", "lineOfSight", Bool, 0, 1, players.lineOfSight, 1),
    F("players", "aliveOnly", Bool, 0, 1, players.aliveOnly, 1),
    F("players", "armedOnly", Bool, 0, 1, players.armedOnly, 1),
    F("players", "teamMark", Bool, 0, 1, players.teamMark, 1),
    F("players", "teamColor", Color, 0, 0, players.teamColor, 1),

    BOX("infected", infected),
    F("infected", "skeleton", Bool, 0, 1, infected.skeleton, 1),
    F("infected", "skeletonColor", Color, 0, 0, infected.skeletonColor, 1),
    F("infected", "typeLabel", Bool, 0, 1, infected.typeLabel, 1),
    F("infected", "typeColor", Color, 0, 0, infected.typeColor, 1),
    F("infected", "health", Bool, 0, 1, infected.health, 1),
    F("infected", "healthColor", Color, 0, 0, infected.healthColor, 1),
    F("infected", "types", BoolArray, 0, 1, infected.types, kInfectedTypes),
    F("infected", "aggressiveOnly", Bool, 0, 1, infected.aggressiveOnly, 1),
    F("infected", "limit", Float, 1, 200, infected.limit, 1),

    F("loot", "categories", BoolArray, 0, 1, loot.cats, kLootCategories),
    F("loot", "minTier", Int, 1, 5, loot.minTier, 1),
    F("loot", "conditionOnly", Bool, 0, 1, loot.conditionOnly, 1),
    F("loot", "minValue", Float, 0, 1000, loot.minValue, 1),
    F("loot", "showDistance", Bool, 0, 1, loot.showDistance, 1),
    F("loot", "name", Bool, 0, 1, loot.name, 1),
    F("loot", "containers", Bool, 0, 1, loot.containers, 1),
    F("loot", "corpses", Bool, 0, 1, loot.corpses, 1),
    F("loot", "filter", Text, 0, 63, loot.filter, 64),
    F("loot", "maxHits", Float, 10, 500, loot.maxHits, 1),
    F("loot", "items", TextList, 1, kLootItemLength - 1, loot.items, kLootItemsMax),

    F("world", "grass", Bool, 0, 1, world.grass, 1),
    F("world", "timeOfDay", Float, 0, 24, world.timeOfDay, 1),
    F("world", "weather", Int, 0, 3, world.weather, 1),
    F("world", "fog", Float, 0, 100, world.fog, 1),
    F("world", "vehicles", Bool, 0, 1, world.vehicles, 1),
    F("world", "animals", Bool, 0, 1, world.animals, 1),
    F("world", "corpses", Bool, 0, 1, world.corpses, 1),
    F("world", "containers", Bool, 0, 1, world.containers, 1),
    F("world", "doors", Bool, 0, 1, world.doors, 1),
    F("world", "bases", Bool, 0, 1, world.bases, 1),
    F("world", "freecam", Bool, 0, 1, world.freecam, 1),
    F("world", "viewDistance", Float, 500, 5000, world.viewDistance, 1),
    F("world", "fov", Float, 60, 120, world.fov, 1),

    F("radar", "map", Int, 0, 63, radar.map, 1),
    F("radar", "zoom", Float, 50, 1200, radar.zoom, 1),
    F("radar", "rotate", Bool, 0, 1, radar.rotate, 1),
    F("radar", "players", Bool, 0, 1, radar.players, 1),
    F("radar", "playerColor", Color, 0, 0, radar.playerColor, 1),
    F("radar", "infected", Bool, 0, 1, radar.infected, 1),
    F("radar", "infectedColor", Color, 0, 0, radar.infectedColor, 1),
    F("radar", "loot", Bool, 0, 1, radar.loot, 1),
    F("radar", "lootColor", Color, 0, 0, radar.lootColor, 1),
    F("radar", "vehicles", Bool, 0, 1, radar.vehicles, 1),
    F("radar", "vehicleColor", Color, 0, 0, radar.vehicleColor, 1),
    F("radar", "altitude", Bool, 0, 1, radar.altitude, 1),
    F("radar", "background", Float, 0, 100, radar.background, 1),

    F("aim", "enabled", Bool, 0, 1, aim.enabled, 1),
    F("aim", "key", Text, 0, 31, aim.key, 32),
    F("aim", "mode", Int, 0, 1, aim.mode, 1),
    F("aim", "fovRadius", Float, 20, 600, aim.fovRadius, 1),
    F("aim", "drawFov", Bool, 0, 1, aim.drawFov, 1),
    F("aim", "smoothing", Float, 1, 10, aim.smoothing, 1),
    F("aim", "deadZone", Float, 0, 40, aim.deadZone, 1),
    F("aim", "delay", Float, 0, 300, aim.delay, 1),
    F("aim", "jitter", Float, 0, 8, aim.jitter, 1),
    F("aim", "curve", Int, 0, 2, aim.curve, 1),
    F("aim", "bone", Int, 0, 3, aim.bone, 1),
    F("aim", "leadTarget", Bool, 0, 1, aim.leadTarget, 1),
    F("aim", "bulletDrop", Bool, 0, 1, aim.bulletDrop, 1),
    F("aim", "flightTime", Bool, 0, 1, aim.flightTime, 1),
    F("aim", "forceLos", Bool, 0, 1, aim.forceLos, 1),
    F("aim", "priority", Int, 0, 2, aim.priority, 1),
    F("aim", "lockTarget", Bool, 0, 1, aim.lockTarget, 1),
    F("aim", "onInfected", Bool, 0, 1, aim.onInfected, 1),
    F("aim", "maxDistance", Float, 50, 1000, aim.maxDistance, 1),
};

#undef BOX
#undef F

const char* const kSections[] = {"players", "infected", "loot", "world", "aim", "radar"};

template <class T>
T& at(Profile& p, size_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(&p) + offset);
}
template <class T>
const T& at(const Profile& p, size_t offset) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const char*>(&p) + offset);
}

LoadResult fail(LoadStatus status, std::string detail, int version = 0) { return {status, version, std::move(detail)}; }

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parseColor(const std::string& s, Rgb& out) {
    if (s.size() != 7 || s[0] != '#') return false;
    std::uint32_t v[3];
    for (int i = 0; i < 3; ++i) {
        const int hi = hexDigit(s[static_cast<size_t>(1 + i * 2)]), lo = hexDigit(s[static_cast<size_t>(2 + i * 2)]);
        if (hi < 0 || lo < 0) return false;
        v[i] = static_cast<std::uint32_t>(hi * 16 + lo);
    }
    out = 0xFF000000u | (v[2] << 16) | (v[1] << 8) | v[0];
    return true;
}

std::string formatColor(Rgb c) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", static_cast<unsigned>(c & 0xFF), static_cast<unsigned>((c >> 8) & 0xFF), static_cast<unsigned>((c >> 16) & 0xFF));
    return buf;
}

// ---- Migration ---------------------------------------------------------------------------------
// v1: flach, "corner" als Text, "distance" in Metern, Loot-Kategorien als Bitmaske "loot".
// v2: Abschnitt "esp", "corner" als Zahl, Distanz heißt "maxDistance", Bitmaske "lootCategories".
// v3: "esp" mit "distance" und "lootCat", dazu "radar".
// v4: Abschnitte je Tab (players, infected, loot, world, radar), Distanz global, Farben als "#RRGGBB".

bool migrate1to2(json& j) {
    json esp = json::object();
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (it.key() == "version") continue;
        if (it.key() == "corner") {
            const std::string c = it->is_string() ? it->get<std::string>() : "round";
            esp["corner"] = c == "square" ? 0 : (c == "cut" ? 2 : 1);
        } else if (it.key() == "distance") {
            esp["maxDistance"] = *it;
        } else if (it.key() == "loot") {
            esp["lootCategories"] = *it;
        } else {
            esp[it.key()] = *it;
        }
    }
    j = json{{"version", 2}, {"esp", esp}};
    return true;
}

bool migrate2to3(json& j) {
    if (!j.contains("esp") || !j["esp"].is_object()) return false;
    json& esp = j["esp"];
    if (esp.contains("maxDistance")) {
        esp["distance"] = esp["maxDistance"];
        esp.erase("maxDistance");
    }
    if (esp.contains("lootCategories")) {
        const unsigned mask = esp["lootCategories"].is_number_integer() ? esp["lootCategories"].get<unsigned>() : 0u;
        json arr = json::array();
        for (int i = 0; i < kLootCategories; ++i) arr.push_back((mask >> i & 1u) != 0);
        esp["lootCat"] = arr;
        esp.erase("lootCategories");
    }
    j["radar"] = json::object();
    j["version"] = 3;
    return true;
}

bool migrate3to4(json& j) {
    const json esp = j.contains("esp") && j["esp"].is_object() ? j["esp"] : json::object();
    const json oldRadar = j.contains("radar") && j["radar"].is_object() ? j["radar"] : json::object();
    json out = {{"version", 4}};
    json players = json::object(), loot = json::object(), world = json::object(), radar = json::object();
    auto move = [](const json& from, const char* key, json& to, const char* newKey) {
        if (from.contains(key)) to[newKey] = from[key];
    };
    if (esp.contains("distance")) out["distance"] = esp["distance"];
    move(esp, "boxes", players, "boxes");
    move(esp, "filled", players, "filled");
    move(esp, "corner", players, "corner");
    move(esp, "skeleton", players, "skeleton");
    move(esp, "healthBar", players, "health");
    move(esp, "nameBar", players, "name");
    move(esp, "weapon", players, "weapon");
    move(esp, "distanceTag", players, "distanceLabel");
    move(esp, "headDot", players, "headDot");
    move(esp, "visibleOnly", players, "lineOfSight");
    if (esp.contains("lineWidth") && esp["lineWidth"].is_number()) {
        const double w = std::round(esp["lineWidth"].get<double>());
        players["lineWidth"] = w < 1 ? 1.0 : (w > 4 ? 4.0 : w);
    }
    move(esp, "fillOpacity", players, "fillOpacity");
    if (esp.contains("snaplines") && esp["snaplines"].is_number_integer()) players["snaplines"] = esp["snaplines"].get<int>() != 0;
    if (esp.contains("color") && esp["color"].is_number_integer()) {
        // v3 kannte fünf feste Farben, v4 speichert den Farbwert.
        static const char* const palette[] = {"#4C6EF5", "#E4E8EF", "#E0A458", "#4FA97A", "#78818F"};
        const int index = esp["color"].get<int>();
        players["color"] = palette[index < 0 || index > 4 ? 0 : index];
    }
    move(esp, "lootCat", loot, "categories");
    if (esp.contains("lootTier3") && esp["lootTier3"].is_boolean()) loot["minTier"] = esp["lootTier3"].get<bool>() ? 3 : 1;
    move(esp, "lootDistance", loot, "showDistance");
    move(esp, "lootContainers", loot, "containers");
    move(esp, "lootCorpses", loot, "corpses");
    move(esp, "vehicles", world, "vehicles");
    move(esp, "animals", world, "animals");
    for (const char* key : {"map", "zoom", "rotate", "altitude", "players", "infected", "vehicles", "loot"}) move(oldRadar, key, radar, key);
    out["players"] = players;
    out["loot"] = loot;
    out["world"] = world;
    out["radar"] = radar;
    j = out;
    return true;
}

// ---- Schema-Prüfung ----------------------------------------------------------------------------

LoadResult readValue(const Field& f, const json& v, const std::string& where, Profile& p) {
    switch (f.type) {
        case Type::Bool:
            if (!v.is_boolean()) return fail(LoadStatus::Invalid, where);
            at<bool>(p, f.offset) = v.get<bool>();
            break;
        case Type::Int: {
            if (!v.is_number_integer()) return fail(LoadStatus::Invalid, where);
            const long long n = v.get<long long>();
            if (n < static_cast<long long>(f.min) || n > static_cast<long long>(f.max)) return fail(LoadStatus::Invalid, where);
            at<int>(p, f.offset) = static_cast<int>(n);
            break;
        }
        case Type::Float: {
            if (!v.is_number()) return fail(LoadStatus::Invalid, where);
            const double d = v.get<double>();
            if (!(d >= f.min && d <= f.max)) return fail(LoadStatus::Invalid, where);
            at<float>(p, f.offset) = static_cast<float>(d);
            break;
        }
        case Type::BoolArray: {
            if (!v.is_array() || static_cast<int>(v.size()) != f.count) return fail(LoadStatus::Invalid, where);
            bool* dst = &at<bool>(p, f.offset);
            for (int i = 0; i < f.count; ++i) {
                if (!v[static_cast<size_t>(i)].is_boolean()) return fail(LoadStatus::Invalid, where);
                dst[i] = v[static_cast<size_t>(i)].get<bool>();
            }
            break;
        }
        case Type::Color:
            if (!v.is_string() || !parseColor(v.get<std::string>(), at<Rgb>(p, f.offset))) return fail(LoadStatus::Invalid, where);
            break;
        case Type::Text: {
            if (!v.is_string()) return fail(LoadStatus::Invalid, where);
            const std::string text = v.get<std::string>();
            if (static_cast<int>(text.size()) >= f.count) return fail(LoadStatus::Invalid, where);
            std::snprintf(&at<char>(p, f.offset), static_cast<size_t>(f.count), "%s", text.c_str());
            break;
        }
        case Type::TextList: {
            if (!v.is_array() || static_cast<int>(v.size()) > f.count) return fail(LoadStatus::Invalid, where);
            const size_t width = static_cast<size_t>(f.max) + 1;
            char* dst = &at<char>(p, f.offset);
            std::memset(dst, 0, width * static_cast<size_t>(f.count));
            for (size_t i = 0; i < v.size(); ++i) {
                if (!v[i].is_string()) return fail(LoadStatus::Invalid, where);
                const std::string text = v[i].get<std::string>();
                if (text.empty() || text.size() >= width || text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
                    return fail(LoadStatus::Invalid, where);
                for (size_t k = 0; k < i; ++k)
                    if (text == dst + k * width) return fail(LoadStatus::Invalid, where);  // doppelt
                std::memcpy(dst + i * width, text.c_str(), text.size());
            }
            break;
        }
    }
    return {};
}

LoadResult readProfile(const json& j, Profile& out) {
    Profile p;
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string& key = it.key();
        if (key == "version") continue;
        bool isSection = false;
        for (const char* s : kSections) isSection = isSection || key == s;
        if (!isSection) {
            const Field* field = nullptr;
            for (const Field& f : kFields)
                if (f.section[0] == 0 && key == f.key) field = &f;
            if (!field) return fail(LoadStatus::Invalid, key);  // unbekannter Schlüssel
            const LoadResult r = readValue(*field, *it, key, p);
            if (r.status != LoadStatus::Ok) return r;
            continue;
        }
        if (!it->is_object()) return fail(LoadStatus::Invalid, key);
        for (auto v = it->begin(); v != it->end(); ++v) {
            const Field* field = nullptr;
            for (const Field& f : kFields)
                if (key == f.section && v.key() == f.key) field = &f;
            const std::string where = key + "." + v.key();
            if (!field) return fail(LoadStatus::Invalid, where);
            const LoadResult r = readValue(*field, *v, where, p);
            if (r.status != LoadStatus::Ok) return r;
        }
    }
    out = p;
    return {};
}

json writeProfile(const Profile& p) {
    json j = {{"version", kSchemaVersion}};
    for (const Field& f : kFields) {
        json& target = f.section[0] ? j[f.section][f.key] : j[f.key];
        switch (f.type) {
            case Type::Bool: target = at<bool>(p, f.offset); break;
            case Type::Int: target = at<int>(p, f.offset); break;
            case Type::Float: target = static_cast<double>(std::round(static_cast<double>(at<float>(p, f.offset)) * 100.0) / 100.0); break;
            case Type::BoolArray: {
                target = json::array();
                const bool* src = &at<bool>(p, f.offset);
                for (int i = 0; i < f.count; ++i) target.push_back(src[i]);
                break;
            }
            case Type::Color: target = formatColor(at<Rgb>(p, f.offset)); break;
            case Type::Text: target = std::string(&at<char>(p, f.offset)); break;
            case Type::TextList: {
                target = json::array();
                const size_t width = static_cast<size_t>(f.max) + 1;
                const char* src = &at<char>(p, f.offset);
                for (int i = 0; i < f.count && src[static_cast<size_t>(i) * width]; ++i) target.push_back(std::string(src + static_cast<size_t>(i) * width));
                break;
            }
        }
    }
    return j;
}

bool readText(const std::string& path, std::string& out) {
    std::ifstream in(toPath(path), std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

// Erst in eine temporäre Datei schreiben, dann ersetzen: ein Abbruch hinterlässt keine halbe Datei.
bool writeText(const std::string& path, const std::string& text) {
    const fs::path target = toPath(path);
    fs::path temp = target;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << text;
        if (!out.good()) return false;
    }
    std::error_code ec;
    fs::rename(temp, target, ec);
    if (ec) {
        fs::remove(target, ec);
        fs::rename(temp, target, ec);
    }
    return !ec;
}

std::string formatTime(const fs::file_time_type& ft) {
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
    const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(ft);
#else  // libc++ kennt clock_cast nicht: über die aktuelle Zeit beider Uhren umrechnen
    const auto sys = std::chrono::system_clock::now() + (ft - fs::file_time_type::clock::now());
#endif
    const std::time_t tt = std::chrono::system_clock::to_time_t(std::chrono::time_point_cast<std::chrono::system_clock::duration>(sys));
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm);
    return buf;
}

std::string formatSize(std::uintmax_t bytes) {
    char buf[32];
    const unsigned tenths = static_cast<unsigned>(bytes * 10 / 1024);
    std::snprintf(buf, sizeof(buf), "%u,%u KB", tenths / 10, tenths % 10);
    return buf;
}

}  // namespace

LoadResult parseProfile(const std::string& text, Profile& out) {
    json j = json::parse(text, nullptr, false, true);
    if (j.is_discarded() || !j.is_object()) return fail(LoadStatus::Corrupt, "");
    if (!j.contains("version") || !j["version"].is_number_integer()) return fail(LoadStatus::Invalid, "version");
    const int version = j["version"].get<int>();
    if (version > kSchemaVersion) return fail(LoadStatus::TooNew, "version", version);
    if (version < 1) return fail(LoadStatus::Invalid, "version", version);
    if (version == 1 && !migrate1to2(j)) return fail(LoadStatus::Invalid, "v1", version);
    if (version <= 2 && !migrate2to3(j)) return fail(LoadStatus::Invalid, "v2", version);
    if (version <= 3 && !migrate3to4(j)) return fail(LoadStatus::Invalid, "v3", version);
    LoadResult r = readProfile(j, out);
    r.fromVersion = version;
    if (r.status == LoadStatus::Ok && version < kSchemaVersion) r.status = LoadStatus::Migrated;
    return r;
}

std::string serializeProfile(const Profile& profile) { return writeProfile(profile).dump(2) + "\n"; }

LoadResult loadProfile(const std::string& path, Profile& out) {
    std::string text;
    if (!readText(path, text)) return fail(LoadStatus::NotFound, path);
    return parseProfile(text, out);
}

bool saveProfile(const std::string& path, const Profile& profile) { return writeText(path, serializeProfile(profile)); }

LoadResult loadPrefs(const std::string& path, Prefs& out) {
    std::string text;
    if (!readText(path, text)) return fail(LoadStatus::NotFound, path);
    return parsePrefs(text, out);
}

LoadResult parsePrefs(const std::string& text, Prefs& out) {
    json j = json::parse(text, nullptr, false, true);
    if (j.is_discarded() || !j.is_object()) return fail(LoadStatus::Corrupt, "");
    if (!j.contains("version") || !j["version"].is_number_integer()) return fail(LoadStatus::Invalid, "version");
    if (j["version"].get<int>() > kSchemaVersion) return fail(LoadStatus::TooNew, "version", j["version"].get<int>());
    Prefs p;
    auto integer = [&](const char* key, int& v, int lo, int hi) {
        if (!j.contains(key)) return true;
        if (!j[key].is_number_integer()) return false;
        const long long n = j[key].get<long long>();
        if (n < lo || n > hi) return false;
        v = static_cast<int>(n);
        return true;
    };
    auto boolean = [&](const char* key, bool& v) {
        if (!j.contains(key)) return true;
        if (!j[key].is_boolean()) return false;
        v = j[key].get<bool>();
        return true;
    };
    if (!integer("language", p.language, 0, 1)) return fail(LoadStatus::Invalid, "language");
    if (!integer("scale", p.scale, 0, 3)) return fail(LoadStatus::Invalid, "scale");
    if (!boolean("reduceMotion", p.reduceMotion)) return fail(LoadStatus::Invalid, "reduceMotion");
    if (!boolean("highContrast", p.highContrast)) return fail(LoadStatus::Invalid, "highContrast");
    if (!boolean("grain", p.grain)) return fail(LoadStatus::Invalid, "grain");
    if (!integer("backend", p.backend, 0, 1)) return fail(LoadStatus::Invalid, "backend");
    int fps = static_cast<int>(p.fpsLimit);
    if (!integer("fpsLimit", fps, 30, 240)) return fail(LoadStatus::Invalid, "fpsLimit");
    p.fpsLimit = static_cast<float>(fps);
    if (!integer("windowX", p.windowX, -100000, 100000) || !integer("windowY", p.windowY, -100000, 100000) ||
        !integer("windowW", p.windowW, 0, 100000) || !integer("windowH", p.windowH, 0, 100000) || !boolean("windowMaximized", p.windowMaximized))
        return fail(LoadStatus::Invalid, "window");
    if (j.contains("activeSlot")) {
        if (!j["activeSlot"].is_string()) return fail(LoadStatus::Invalid, "activeSlot");
        p.activeSlot = j["activeSlot"].get<std::string>();
    }
    if (j.contains("hotkeys")) {
        const json& keys = j["hotkeys"];
        if (!keys.is_array() || keys.size() != static_cast<size_t>(kHotkeys)) return fail(LoadStatus::Invalid, "hotkeys");
        for (int i = 0; i < kHotkeys; ++i) {
            if (!keys[static_cast<size_t>(i)].is_string() || keys[static_cast<size_t>(i)].get<std::string>().size() > 24) return fail(LoadStatus::Invalid, "hotkeys");
            p.hotkeys[i] = keys[static_cast<size_t>(i)].get<std::string>();
        }
    }
    auto str = [&](const char* key, std::string& v, size_t maxLen) {
        if (!j.contains(key)) return true;
        if (!j[key].is_string()) return false;
        auto s = j[key].get<std::string>();
        if (s.size() > maxLen) return false;
        v = s;
        return true;
    };
    if (!str("overlayKey", p.overlayKey, 24)) return fail(LoadStatus::Invalid, "overlayKey");
    if (!str("clickThroughKey", p.clickThroughKey, 24)) return fail(LoadStatus::Invalid, "clickThroughKey");
    if (!str("panicKey", p.panicKey, 24)) return fail(LoadStatus::Invalid, "panicKey");
    if (!str("quitKey", p.quitKey, 24)) return fail(LoadStatus::Invalid, "quitKey");
    if (!integer("monitor", p.monitor, 0, 7)) return fail(LoadStatus::Invalid, "monitor");
    if (!boolean("statsOverlay", p.statsOverlay)) return fail(LoadStatus::Invalid, "statsOverlay");
    if (!boolean("entityCounter", p.entityCounter)) return fail(LoadStatus::Invalid, "entityCounter");
    if (!boolean("debugView", p.debugView)) return fail(LoadStatus::Invalid, "debugView");
    if (!boolean("notifications", p.notifications)) return fail(LoadStatus::Invalid, "notifications");
    if (!integer("colorScheme", p.colorScheme, 0, 3)) return fail(LoadStatus::Invalid, "colorScheme");
    if (j.contains("accentColor") && (!j["accentColor"].is_string() || !parseColor(j["accentColor"].get<std::string>(), p.accentColor)))
        return fail(LoadStatus::Invalid, "accentColor");
    if (!boolean("particles", p.particles)) return fail(LoadStatus::Invalid, "particles");
    if (j.contains("glowIntensity")) {
        if (!j["glowIntensity"].is_number()) return fail(LoadStatus::Invalid, "glowIntensity");
        const float glow = j["glowIntensity"].get<float>();
        if (!(glow >= 0.0f && glow <= 1.0f)) return fail(LoadStatus::Invalid, "glowIntensity");
        p.glowIntensity = glow;
    }
    if (j.contains("blurStrength")) {
        if (!j["blurStrength"].is_number()) return fail(LoadStatus::Invalid, "blurStrength");
        const float blur = j["blurStrength"].get<float>();
        if (!(blur >= 0.0f && blur <= 1.0f)) return fail(LoadStatus::Invalid, "blurStrength");
        p.blurStrength = blur;
    }
    if (j.contains("glassOpacity")) {
        if (!j["glassOpacity"].is_number()) return fail(LoadStatus::Invalid, "glassOpacity");
        const float glass = j["glassOpacity"].get<float>();
        if (!(glass >= 0.5f && glass <= 1.0f)) return fail(LoadStatus::Invalid, "glassOpacity");
        p.glassOpacity = glass;
    }
    if (!boolean("menuCentered", p.menuCentered) || !integer("menuX", p.menuX, -100000, 100000) || !integer("menuY", p.menuY, -100000, 100000)) return fail(LoadStatus::Invalid, "menu");
    out = p;
    return {};
}

bool savePrefs(const std::string& path, const Prefs& p) { return writeText(path, serializePrefs(p)); }

std::string serializePrefs(const Prefs& p) {
    json j = {{"version", kSchemaVersion},       {"language", p.language},   {"scale", p.scale},
                    {"reduceMotion", p.reduceMotion}, {"highContrast", p.highContrast}, {"grain", p.grain},
                    {"backend", p.backend},           {"fpsLimit", static_cast<int>(p.fpsLimit)},
                    {"windowX", p.windowX},           {"windowY", p.windowY},     {"windowW", p.windowW},
                    {"windowH", p.windowH},           {"windowMaximized", p.windowMaximized}, {"activeSlot", p.activeSlot},
                    {"overlayKey", p.overlayKey},     {"clickThroughKey", p.clickThroughKey}, {"panicKey", p.panicKey}, {"quitKey", p.quitKey},
                    {"monitor", p.monitor},           {"statsOverlay", p.statsOverlay},       {"entityCounter", p.entityCounter},
                    {"debugView", p.debugView},       {"notifications", p.notifications},     {"colorScheme", p.colorScheme}};
    j["hotkeys"] = json::array();
    for (const std::string& key : p.hotkeys) j["hotkeys"].push_back(key);
    j["accentColor"] = formatColor(p.accentColor);
    j["particles"] = p.particles;
    // Auf drei Stellen runden, damit 0.6f nicht als 0.6000000238 in der Datei steht.
    j["glowIntensity"] = std::round(static_cast<double>(p.glowIntensity) * 1000.0) / 1000.0;
    j["blurStrength"] = std::round(static_cast<double>(p.blurStrength) * 1000.0) / 1000.0;
    j["glassOpacity"] = std::round(static_cast<double>(p.glassOpacity) * 1000.0) / 1000.0;
    j["menuCentered"] = p.menuCentered;
    j["menuX"] = p.menuX;
    j["menuY"] = p.menuY;
    return j.dump(2) + "\n";
}

std::string profileSchemaJson() {
    json properties = {{"version", {{"type", "integer"}, {"const", kSchemaVersion}}}};
    for (const char* section : kSections) properties[section] = {{"type", "object"}, {"additionalProperties", false}, {"properties", json::object()}};
    for (const Field& f : kFields) {
        json def;
        switch (f.type) {
            case Type::Bool: def = {{"type", "boolean"}}; break;
            case Type::Int: def = {{"type", "integer"}, {"minimum", static_cast<long long>(f.min)}, {"maximum", static_cast<long long>(f.max)}}; break;
            case Type::Float: def = {{"type", "number"}, {"minimum", f.min}, {"maximum", f.max}}; break;
            case Type::BoolArray: def = {{"type", "array"}, {"items", {{"type", "boolean"}}}, {"minItems", f.count}, {"maxItems", f.count}}; break;
            case Type::Color: def = {{"type", "string"}, {"pattern", "^#[0-9A-Fa-f]{6}$"}}; break;
            case Type::Text: def = {{"type", "string"}, {"maxLength", f.count - 1}}; break;
            case Type::TextList:
                def = {{"type", "array"}, {"maxItems", f.count}, {"uniqueItems", true},
                       {"items", {{"type", "string"}, {"pattern", "^[A-Za-z0-9_]+$"}, {"minLength", 1}, {"maxLength", static_cast<int>(f.max)}}}};
                break;
        }
        if (f.section[0])
            properties[f.section]["properties"][f.key] = def;
        else
            properties[f.key] = def;
    }
    const json schema = {{"$schema", "https://json-schema.org/draft/2020-12/schema"},
                         {"title", "Analyse-Overlay Profil"},
                         {"type", "object"},
                         {"required", {"version"}},
                         {"additionalProperties", false},
                         {"properties", properties}};
    return schema.dump(2) + "\n";
}

// ---- Slots -------------------------------------------------------------------------------------

SlotStore::SlotStore(std::string directory) : directory_(std::move(directory)) {
    std::error_code ec;
    fs::create_directories(toPath(directory_), ec);
    refresh();
}

std::string SlotStore::pathOf(const std::string& name) const { return directory_ + "/" + name + ".json"; }

bool SlotStore::validName(const std::string& name) {
    if (name.empty() || name.size() > 40 || name.front() == ' ' || name.back() == ' ' || name.back() == '.') return false;
    for (const char c : name)
        if (static_cast<unsigned char>(c) < 32 || std::string("\\/:*?\"<>|").find(c) != std::string::npos) return false;
    return true;
}

void SlotStore::refresh() {
    slots_.clear();
    std::error_code ec;
    for (fs::directory_iterator it(toPath(directory_), ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != ".json") continue;
        SlotInfo info;
        const std::u8string stem = it->path().stem().u8string();
        info.name.assign(stem.begin(), stem.end());
        info.path = pathOf(info.name);
        info.modified = formatTime(it->last_write_time(ec));
        info.size = formatSize(it->file_size(ec));
        Profile scratch;
        const LoadResult r = loadProfile(info.path, scratch);
        info.status = r.status;
        info.version = r.fromVersion;
        if (r.usable()) {
            info.distance = scratch.distance;
            info.playerBoxes = scratch.players.box.enabled;
            info.infectedBoxes = scratch.infected.box.enabled;
            for (const bool on : scratch.loot.cats) info.lootCategories += on ? 1 : 0;
        }
        slots_.push_back(std::move(info));
    }
    std::sort(slots_.begin(), slots_.end(), [](const SlotInfo& a, const SlotInfo& b) { return a.name < b.name; });
}

int SlotStore::find(const std::string& name) const {
    for (size_t i = 0; i < slots_.size(); ++i)
        if (slots_[i].name == name) return static_cast<int>(i);
    return -1;
}

std::string SlotStore::freeName(const std::string& base) const {
    if (find(base) < 0) return base;
    for (int i = 2; i < 1000; ++i) {
        std::string candidate = base.substr(0, 34) + " " + std::to_string(i);
        if (find(candidate) < 0) return candidate;
    }
    return base;
}

bool SlotStore::save(const std::string& name, const Profile& profile) {
    if (!validName(name)) return false;
    const bool ok = saveProfile(pathOf(name), profile);
    refresh();
    return ok;
}

LoadResult SlotStore::load(const std::string& name, Profile& out) {
    const LoadResult r = loadProfile(pathOf(name), out);
    // Ein angehobener Stand wird sofort im aktuellen Format zurückgeschrieben.
    if (r.status == LoadStatus::Migrated && saveProfile(pathOf(name), out)) refresh();
    return r;
}

bool SlotStore::rename(const std::string& from, const std::string& to) {
    if (!validName(to) || find(from) < 0 || find(to) >= 0) return false;
    std::error_code ec;
    fs::rename(toPath(pathOf(from)), toPath(pathOf(to)), ec);
    refresh();
    return !ec;
}

bool SlotStore::duplicate(const std::string& name, const std::string& suffix, std::string& createdName) {
    if (find(name) < 0) return false;
    createdName = freeName(name.substr(0, 30) + " " + suffix);
    std::error_code ec;
    fs::copy_file(toPath(pathOf(name)), toPath(pathOf(createdName)), ec);
    refresh();
    return !ec;
}

bool SlotStore::remove(const std::string& name) {
    if (find(name) < 0) return false;
    std::error_code ec;
    const bool removed = fs::remove(toPath(pathOf(name)), ec);
    refresh();
    return removed && !ec;
}

LoadResult SlotStore::importFile(const std::string& path, const std::string& fallbackName, std::string& createdName) {
    Profile p;
    LoadResult r = loadProfile(path, p);
    if (!r.usable()) return r;  // defekte oder fremde Dateien werden nicht übernommen
    const std::u8string stem = toPath(path).stem().u8string();
    std::string base(stem.begin(), stem.end());
    if (!validName(base)) base = fallbackName;
    createdName = freeName(base);
    if (!saveProfile(pathOf(createdName), p)) r.status = LoadStatus::NotFound;
    refresh();
    return r;
}

bool SlotStore::exportFile(const std::string& name, const std::string& path) {
    Profile p;
    if (!loadProfile(pathOf(name), p).usable()) return false;
    return saveProfile(path, p);
}

}  // namespace cfg
