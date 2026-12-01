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

struct PreviewEntity {
    const char* name;
    const char* weapon;
    int weaponTier;  // 1..5
    float distanceM;
    float health;  // 0..1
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
    int count;
};

struct LootItem {
    const char* name;
    int category;
    int tier;
    float distanceM;
};

struct Alert {
    const char* time;
    const char* text;
};

struct Status {
    bool connected;
    const char* source;
};

enum class LoginResult { Ok, MissingInput, Rejected };

class IDataProvider {
public:
    virtual ~IDataProvider() = default;

    virtual Status status() const = 0;
    virtual Profile profile() const = 0;
    virtual std::span<const Stat> stats() const = 0;
    virtual std::span<const HistoryEntry> history() const = 0;
    virtual PreviewEntity previewEntity() const = 0;
    virtual std::span<const Blip> blips() const = 0;
    virtual float headingDeg() const = 0;
    virtual std::span<const MapInfo> maps() const = 0;
    virtual std::span<const LootCategory> lootCategories() const = 0;
    virtual std::span<const LootItem> lootItems() const = 0;
    virtual std::span<const Alert> alerts() const = 0;
    virtual LoginResult login(std::string_view user, std::string_view password) = 0;
    virtual LoginResult loginWithPlatform() = 0;
};

}  // namespace data
