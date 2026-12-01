#include "config/Config.h"

#include <algorithm>
#include <chrono>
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

enum class Type { Bool, Int, Float, BoolArray };

// Eine Zeile je Schlüssel: Abschnitt, Name, Typ, Grenzwerte, Lage im Profil.
// Diese Tabelle ist die einzige Quelle für Lesen, Schreiben, Prüfen und das JSON-Schema.
struct Field {
    const char* section;
    const char* key;
    Type type;
    double min, max;
    size_t offset;
    int count;
};

#define ESP(member) offsetof(Profile, esp) + offsetof(Esp, member)
#define RADAR(member) offsetof(Profile, radar) + offsetof(Radar, member)

const Field kFields[] = {
    {"esp", "boxes", Type::Bool, 0, 1, ESP(boxes), 1},
    {"esp", "filled", Type::Bool, 0, 1, ESP(filled), 1},
    {"esp", "corner", Type::Int, 0, 2, ESP(corner), 1},
    {"esp", "lineWidth", Type::Float, 0.5, 4.0, ESP(lineWidth), 1},
    {"esp", "fillOpacity", Type::Float, 0, 60, ESP(fillOpacity), 1},
    {"esp", "color", Type::Int, 0, 4, ESP(color), 1},
    {"esp", "visibleOnly", Type::Bool, 0, 1, ESP(visibleOnly), 1},
    {"esp", "tiers", Type::BoolArray, 0, 1, ESP(tiers), kWeaponTiers},
    {"esp", "distance", Type::Float, 50, 1200, ESP(distance), 1},
    {"esp", "players", Type::Bool, 0, 1, ESP(players), 1},
    {"esp", "infected", Type::Bool, 0, 1, ESP(infected), 1},
    {"esp", "animals", Type::Bool, 0, 1, ESP(animals), 1},
    {"esp", "vehicles", Type::Bool, 0, 1, ESP(vehicles), 1},
    {"esp", "skeleton", Type::Bool, 0, 1, ESP(skeleton), 1},
    {"esp", "healthBar", Type::Bool, 0, 1, ESP(healthBar), 1},
    {"esp", "nameBar", Type::Bool, 0, 1, ESP(nameBar), 1},
    {"esp", "weapon", Type::Bool, 0, 1, ESP(weapon), 1},
    {"esp", "distanceTag", Type::Bool, 0, 1, ESP(distanceTag), 1},
    {"esp", "headDot", Type::Bool, 0, 1, ESP(headDot), 1},
    {"esp", "snaplines", Type::Int, 0, 2, ESP(snaplines), 1},
    {"esp", "lootCat", Type::BoolArray, 0, 1, ESP(lootCat), kLootCategories},
    {"esp", "lootTier3", Type::Bool, 0, 1, ESP(lootTier3), 1},
    {"esp", "lootDistance", Type::Bool, 0, 1, ESP(lootDistance), 1},
    {"esp", "lootContainers", Type::Bool, 0, 1, ESP(lootContainers), 1},
    {"esp", "lootCorpses", Type::Bool, 0, 1, ESP(lootCorpses), 1},
    {"radar", "enabled", Type::Bool, 0, 1, RADAR(enabled), 1},
    {"radar", "map", Type::Int, 0, 63, RADAR(map), 1},
    {"radar", "zoom", Type::Float, 50, 1200, RADAR(zoom), 1},
    {"radar", "rotate", Type::Bool, 0, 1, RADAR(rotate), 1},
    {"radar", "altitude", Type::Bool, 0, 1, RADAR(altitude), 1},
    {"radar", "grid", Type::Bool, 0, 1, RADAR(grid), 1},
    {"radar", "players", Type::Bool, 0, 1, RADAR(players), 1},
    {"radar", "infected", Type::Bool, 0, 1, RADAR(infected), 1},
    {"radar", "animals", Type::Bool, 0, 1, RADAR(animals), 1},
    {"radar", "vehicles", Type::Bool, 0, 1, RADAR(vehicles), 1},
    {"radar", "loot", Type::Bool, 0, 1, RADAR(loot), 1},
};

#undef ESP
#undef RADAR

template <class T>
T& at(Profile& p, size_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(&p) + offset);
}
template <class T>
const T& at(const Profile& p, size_t offset) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const char*>(&p) + offset);
}

LoadResult fail(LoadStatus status, std::string detail, int version = 0) { return {status, version, std::move(detail)}; }

// ---- Migration ---------------------------------------------------------------------------------
// v1: flach, "corner" als Text, "distance" in Metern, Loot-Kategorien als Bitmaske "loot".
// v2: Abschnitt "esp", "corner" als Zahl, Distanz heißt "maxDistance", Bitmaske "lootCategories".
// v3: "distance", "lootCat" als Feld von Wahrheitswerten, neuer Abschnitt "radar".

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

// ---- Schema-Prüfung ----------------------------------------------------------------------------

LoadResult readProfile(const json& j, Profile& out) {
    Profile p;
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string& section = it.key();
        if (section == "version") continue;
        if (section != "esp" && section != "radar") return fail(LoadStatus::Invalid, section);
        if (!it->is_object()) return fail(LoadStatus::Invalid, section);
        for (auto v = it->begin(); v != it->end(); ++v) {
            const Field* field = nullptr;
            for (const Field& f : kFields)
                if (section == f.section && v.key() == f.key) field = &f;
            const std::string where = section + "." + v.key();
            if (!field) return fail(LoadStatus::Invalid, where);  // unbekannter Schlüssel
            switch (field->type) {
                case Type::Bool:
                    if (!v->is_boolean()) return fail(LoadStatus::Invalid, where);
                    at<bool>(p, field->offset) = v->get<bool>();
                    break;
                case Type::Int: {
                    if (!v->is_number_integer()) return fail(LoadStatus::Invalid, where);
                    const long long n = v->get<long long>();
                    if (n < static_cast<long long>(field->min) || n > static_cast<long long>(field->max)) return fail(LoadStatus::Invalid, where);
                    at<int>(p, field->offset) = static_cast<int>(n);
                    break;
                }
                case Type::Float: {
                    if (!v->is_number()) return fail(LoadStatus::Invalid, where);
                    const double d = v->get<double>();
                    if (!(d >= field->min && d <= field->max)) return fail(LoadStatus::Invalid, where);
                    at<float>(p, field->offset) = static_cast<float>(d);
                    break;
                }
                case Type::BoolArray: {
                    if (!v->is_array() || static_cast<int>(v->size()) != field->count) return fail(LoadStatus::Invalid, where);
                    bool* dst = &at<bool>(p, field->offset);
                    for (int i = 0; i < field->count; ++i) {
                        if (!(*v)[static_cast<size_t>(i)].is_boolean()) return fail(LoadStatus::Invalid, where);
                        dst[i] = (*v)[static_cast<size_t>(i)].get<bool>();
                    }
                    break;
                }
            }
        }
    }
    out = p;
    return {};
}

json writeProfile(const Profile& p) {
    json j = {{"version", kSchemaVersion}, {"esp", json::object()}, {"radar", json::object()}};
    for (const Field& f : kFields) {
        json& target = j[f.section][f.key];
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
    const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(ft);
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
    out = p;
    return {};
}

bool savePrefs(const std::string& path, const Prefs& p) {
    const json j = {{"version", kSchemaVersion},       {"language", p.language},   {"scale", p.scale},
                    {"reduceMotion", p.reduceMotion}, {"highContrast", p.highContrast}, {"grain", p.grain},
                    {"backend", p.backend},           {"fpsLimit", static_cast<int>(p.fpsLimit)},
                    {"windowX", p.windowX},           {"windowY", p.windowY},     {"windowW", p.windowW},
                    {"windowH", p.windowH},           {"windowMaximized", p.windowMaximized}, {"activeSlot", p.activeSlot}};
    return writeText(path, j.dump(2) + "\n");
}

std::string profileSchemaJson() {
    json sections = json::object();
    for (const Field& f : kFields) {
        json& props = sections[f.section];
        json def;
        switch (f.type) {
            case Type::Bool: def = {{"type", "boolean"}}; break;
            case Type::Int: def = {{"type", "integer"}, {"minimum", static_cast<long long>(f.min)}, {"maximum", static_cast<long long>(f.max)}}; break;
            case Type::Float: def = {{"type", "number"}, {"minimum", f.min}, {"maximum", f.max}}; break;
            case Type::BoolArray: def = {{"type", "array"}, {"items", {{"type", "boolean"}}}, {"minItems", f.count}, {"maxItems", f.count}}; break;
        }
        props[f.key] = def;
    }
    json properties = {{"version", {{"type", "integer"}, {"const", kSchemaVersion}}}};
    for (auto it = sections.begin(); it != sections.end(); ++it)
        properties[it.key()] = {{"type", "object"}, {"additionalProperties", false}, {"properties", *it}};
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
