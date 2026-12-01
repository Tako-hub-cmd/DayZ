#pragma once
#include <span>
#include <string_view>

#include "core/Strings.h"

// Schnittstelle zwischen UI und Datenquelle. Die UI kennt nur diese Typen.
// In diesem Projekt existiert ausschließlich stub::StubProvider mit festen Werten.
namespace data {

enum class Role { User, Moderator, Admin };

struct Profile {
    const char* name;
    const char* initials;
    const char* id;
    Role role;
    const char* memberSince;
};

struct Stat {
    core::S label;
    const char* value;
};

struct HistoryEntry {
    const char* time;
    core::S action;
    const char* detail;
};

// Vorschauziel für den Viewport. blood: Blutwert 0..5000.
struct PreviewEntity {
    const char* name;
    const char* weapon;   // leer = unbewaffnet
    float distanceM;
    float blood;
    bool alive;
    bool teammate;
};

struct PreviewInfected {
    int type;  // 0 Normal, 1 Runner, 2 Brute, 3 Screamer
    float distanceM;
    float blood;
    bool aggressive;
};

enum class BlipKind { Player, Infected, Animal, Vehicle, Loot };

struct Blip {
    float east;   // Meter relativ zur eigenen Position
    float north;
    float deltaHeight;  // Meter, positiv = höher
    BlipKind kind;
    bool large;
    const char* label;
};

struct MapInfo {
    const char* name;
    float sizeKm;
};

struct LootCategory {
    core::S name;
};

enum class Condition { Unknown, Ruined, Damaged, Worn, Pristine };

struct LootItem {
    const char* name;
    int category;
    int tier;  // 1..5
    float distanceM;
    Condition condition;
    float value;
    bool inContainer;
    bool onCorpse;
};

struct Status {
    bool connected;
    const char* source;
};

class IDataProvider {
public:
    virtual ~IDataProvider() = default;

    virtual Status status() const = 0;
    virtual Profile profile() const = 0;
    virtual std::span<const Stat> stats() const = 0;
    virtual std::span<const HistoryEntry> history() const = 0;
    virtual PreviewEntity previewPlayer() const = 0;
    virtual PreviewInfected previewInfected() const = 0;
    virtual std::span<const Blip> blips() const = 0;
    virtual float headingDeg() const = 0;
    virtual std::span<const MapInfo> maps() const = 0;
    virtual std::span<const LootCategory> lootCategories() const = 0;
    virtual std::span<const LootItem> lootItems() const = 0;
};

}  // namespace data
