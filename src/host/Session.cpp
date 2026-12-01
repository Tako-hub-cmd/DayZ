#include "host/Session.h"

#include <nlohmann/json.hpp>

#include "core/Strings.h"

namespace host {
namespace {

using json = nlohmann::json;
using core::S;

const char* slotStatus(cfg::LoadStatus status) {
    switch (status) {
        case cfg::LoadStatus::Ok: return "SlotValid";
        case cfg::LoadStatus::Migrated: return "SlotOld";
        case cfg::LoadStatus::TooNew: return "SlotTooNew";
        case cfg::LoadStatus::NotFound: return "SlotMissing";
        default: return "SlotBroken";
    }
}

S loadFailure(cfg::LoadStatus status) {
    switch (status) {
        case cfg::LoadStatus::Corrupt: return S::NoticeCorrupt;
        case cfg::LoadStatus::Invalid: return S::NoticeInvalid;
        case cfg::LoadStatus::TooNew: return S::NoticeTooNew;
        default: return S::NoticeFileError;
    }
}

const char* conditionName(data::Condition condition) {
    switch (condition) {
        case data::Condition::Ruined: return "ruined";
        case data::Condition::Damaged: return "damaged";
        case data::Condition::Worn: return "worn";
        case data::Condition::Pristine: return "pristine";
        default: return "unknown";
    }
}

const char* roleName(data::Role role) { return core::name(role == data::Role::Admin ? S::RoleAdmin : role == data::Role::Moderator ? S::RoleModerator : S::RoleUser); }

// Setzt den Wert an einem punktgetrennten Pfad. Nur vorhandene Schlüssel und Listenplätze, nie neue.
bool assign(json& root, const std::string& path, const json& value) {
    if (path.empty() || path == "version") return false;
    json* node = &root;
    for (size_t start = 0;;) {
        const size_t dot = path.find('.', start);
        const std::string key = path.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        json* next = nullptr;
        if (node->is_object()) {
            const auto it = node->find(key);
            if (it == node->end()) return false;
            next = &*it;
        } else if (node->is_array()) {
            if (key.empty() || key.size() > 4 || key.find_first_not_of("0123456789") != std::string::npos) return false;
            const size_t index = static_cast<size_t>(std::stoul(key));
            if (index >= node->size()) return false;
            next = &(*node)[index];
        } else {
            return false;
        }
        if (dot == std::string::npos) {
            *next = value;
            return true;
        }
        node = next;
        start = dot + 1;
    }
}

std::string text(const json& message, const char* key) {
    const auto it = message.find(key);
    return it != message.end() && it->is_string() ? it->get<std::string>() : std::string();
}

}  // namespace

struct Session::Impl {
    Session& s;
    std::vector<std::string>& out;

    void push(const json& message) { out.push_back(message.dump()); }
    void notice(S id, bool ok, const std::string& detail = {}) { push({{"type", "notice"}, {"text", core::name(id)}, {"tone", ok ? "ok" : "warn"}, {"detail", detail}}); }
    json profileJson() const { return json::parse(cfg::serializeProfile(s.profile_)); }
    json prefsJson() const { return json::parse(cfg::serializePrefs(s.prefs_)); }

    void pushSlots() {
        s.slots_.refresh();
        json list = json::array();
        for (const cfg::SlotInfo& slot : s.slots_.slots())
            list.push_back({{"name", slot.name}, {"modified", slot.modified}, {"size", slot.size}, {"schema", slot.version}, {"status", slotStatus(slot.status)}});
        push({{"type", "slots"}, {"slots", list}, {"activeSlot", s.prefs_.activeSlot}});
    }

    void init() {
        s.slots_.refresh();
        json slotList = json::array();
        for (const cfg::SlotInfo& slot : s.slots_.slots())
            slotList.push_back({{"name", slot.name}, {"modified", slot.modified}, {"size", slot.size}, {"schema", slot.version}, {"status", slotStatus(slot.status)}});
        const data::Profile user = s.data_.profile();
        json stats = json::array(), maps = json::array(), loot = json::array();
        for (const data::Stat& stat : s.data_.stats()) stats.push_back({core::name(stat.label), stat.value});
        for (const data::MapInfo& map : s.data_.maps()) maps.push_back(map.name);
        for (const data::LootItem& item : s.data_.lootItems())
            loot.push_back({{"name", item.name}, {"category", item.category}, {"tier", item.tier}, {"distance", item.distanceM}, {"condition", conditionName(item.condition)},
                            {"value", item.value}, {"inContainer", item.inContainer}, {"onCorpse", item.onCorpse}});
        push({{"type", "init"},
              {"profile", profileJson()},
              {"prefs", prefsJson()},
              {"slots", slotList},
              {"activeSlot", s.prefs_.activeSlot},
              {"user", {{"name", user.name}, {"initials", user.initials}, {"id", user.id}, {"role", roleName(user.role)}, {"since", user.memberSince}}},
              {"stats", stats},
              {"system", {{"adapter", s.system_.adapter}, {"version", s.system_.version}, {"model", s.system_.model}, {"frameMs", 0.0}, {"maps", maps}, {"loot", loot}}}});
    }

    void set(const json& m) {
        const std::string store = text(m, "store"), path = text(m, "path");
        if (!m.contains("value")) return;
        if (store == "profile") {
            json root = profileJson();
            cfg::Profile next;
            if (assign(root, path, m["value"]) && cfg::parseProfile(root.dump(), next).status == cfg::LoadStatus::Ok) {
                s.profile_ = next;
                return;
            }
            push({{"type", "profile"}, {"profile", profileJson()}});
            notice(S::NoticeInvalid, false, path);
        } else if (store == "prefs") {
            json root = prefsJson();
            cfg::Prefs next;
            if (assign(root, path, m["value"]) && cfg::parsePrefs(root.dump(), next).status == cfg::LoadStatus::Ok) {
                s.prefs_ = next;
                core::setLanguage(s.prefs_.language == 1 ? core::Lang::En : core::Lang::De);
                s.savePrefs();
                s.shell_.prefsChanged();
                return;
            }
            push({{"type", "prefs"}, {"prefs", prefsJson()}});
            notice(S::NoticeInvalid, false, path);
        }
    }

    void activate(const std::string& name) {
        s.prefs_.activeSlot = name;
        s.savePrefs();
    }

    void slot(const json& m) {
        const std::string action = text(m, "action"), name = text(m, "name"), to = text(m, "to");
        cfg::SlotStore& store = s.slots_;
        store.refresh();
        if (action == "saveAs" || action == "save") {
            const bool exists = store.find(name) >= 0;
            if (action == "saveAs" && (!cfg::SlotStore::validName(name) || exists)) return notice(S::SlotNameInvalid, false, name);
            if (action == "save" && !exists) return notice(S::NoticeFileError, false, name);
            if (!store.save(name, s.profile_)) return notice(S::NoticeFileError, false, name);
            activate(name);
            pushSlots();
            push({{"type", "saved"}});
            notice(S::NoticeSaved, true, name);
        } else if (action == "load") {
            cfg::Profile loaded;
            const cfg::LoadResult result = store.load(name, loaded);
            if (!result.usable()) return notice(loadFailure(result.status), false, name);
            s.profile_ = loaded;
            activate(name);
            push({{"type", "profile"}, {"profile", profileJson()}, {"slot", name}});
            pushSlots();
            notice(result.status == cfg::LoadStatus::Migrated ? S::NoticeMigrated : S::NoticeLoaded, true, name);
        } else if (action == "rename") {
            if (!cfg::SlotStore::validName(to) || store.find(to) >= 0 || !store.rename(name, to)) return notice(S::SlotNameInvalid, false, to);
            if (s.prefs_.activeSlot == name) activate(to);
            pushSlots();
            notice(S::NoticeRenamed, true, to);
        } else if (action == "duplicate") {
            std::string created;
            if (!store.duplicate(name, core::tr(S::CopySuffix), created)) return notice(S::NoticeFileError, false, name);
            pushSlots();
            notice(S::NoticeDuplicated, true, created);
        } else if (action == "delete") {
            if (!store.remove(name)) return notice(S::NoticeFileError, false, name);
            if (s.prefs_.activeSlot == name) activate("");
            pushSlots();
            notice(S::NoticeDeleted, true, name);
        }
    }
};

Session::Session(std::string configDir, const data::IDataProvider& data, Shell& shell, SystemInfo system)
    : configDir_(std::move(configDir)), data_(data), shell_(shell), system_(std::move(system)), slots_(configDir_ + "/slots") {
    const cfg::LoadResult loaded = cfg::loadPrefs(configDir_ + "/prefs.json", prefs_);
    // Defekte Einstellungsdatei: Standardwerte verwenden, sie wird beim nächsten Speichern ersetzt.
    if (loaded.status != cfg::LoadStatus::Ok && loaded.status != cfg::LoadStatus::NotFound) prefs_ = cfg::Prefs{};
    core::setLanguage(prefs_.language == 1 ? core::Lang::En : core::Lang::De);

    if (slots_.slots().empty()) {
        const std::string name = core::tr(S::DefaultSlot);
        if (slots_.save(name, cfg::Profile{})) prefs_.activeSlot = name;
    }
    if (!prefs_.activeSlot.empty()) {
        cfg::Profile stored;
        if (slots_.load(prefs_.activeSlot, stored).usable())
            profile_ = stored;
        else
            prefs_.activeSlot.clear();  // defekter oder fehlender Slot: Standardwerte bleiben aktiv
    }
}

void Session::savePrefs() { cfg::savePrefs(configDir_ + "/prefs.json", prefs_); }

std::vector<std::string> Session::handle(const std::string& message) {
    std::vector<std::string> out;
    const json m = json::parse(message, nullptr, false);
    if (!m.is_object()) return out;
    const std::string type = text(m, "type");
    Impl impl{*this, out};
    if (type == "ready") {
        impl.init();
    } else if (type == "set") {
        impl.set(m);
    } else if (type == "slot") {
        impl.slot(m);
    } else if (type == "window") {
        if (m.value("centered", false)) {
            prefs_.menuCentered = true;
        } else if (m.contains("x") && m.contains("y") && m["x"].is_number() && m["y"].is_number()) {
            prefs_.menuCentered = false;
            prefs_.menuX = static_cast<int>(m["x"].get<double>());
            prefs_.menuY = static_cast<int>(m["y"].get<double>());
        }
        savePrefs();
    } else if (type == "visible") {
        if (m.contains("value") && m["value"].is_boolean()) shell_.setVisible(m["value"].get<bool>());
    } else if (type == "import") {
        const std::string path = shell_.openJsonDialog();
        if (!path.empty()) {
            std::string created;
            const cfg::LoadResult result = slots_.importFile(path, core::tr(S::ImportName), created);
            if (result.usable()) {
                impl.pushSlots();
                impl.notice(S::NoticeImported, true, created);
            } else {
                impl.notice(loadFailure(result.status), false, path);
            }
        }
    } else if (type == "export") {
        const std::string name = text(m, "name");
        const std::string path = shell_.saveJsonDialog(name + ".json");
        if (!path.empty()) {
            const bool ok = slots_.exportFile(name, path);
            impl.notice(ok ? S::NoticeExported : S::NoticeFileError, ok, name);
        }
    } else if (type == "openProfile") {
        shell_.openFolder(configDir_ + "/slots");
    } else if (type == "quit") {
        shell_.quit();
    }
    return out;
}

std::string Session::visibleMessage(bool visible) const { return json{{"type", "visible"}, {"value", visible}}.dump(); }
std::string Session::statsMessage(float frameMs) const { return json{{"type", "stats"}, {"frameMs", frameMs}}.dump(); }

}  // namespace host
