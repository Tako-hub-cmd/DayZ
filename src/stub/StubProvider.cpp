#include "stub/StubProvider.h"

namespace stub {
namespace {

using core::S;
using namespace data;

const Stat kStats[] = {
    {S::StatSessions, "142"},
    {S::StatPlaytime, "318,4 h"},
    {S::StatLastSession, "2 h 14 min"},
    {S::StatConfigs, "3"},
    {S::StatLastChange, "2026-11-28 14:02"},
    {S::StatVersion, "0.9.3"},
};

const HistoryEntry kHistory[] = {
    {"2026-11-28 14:02", S::HistSaved, "Standard"},
    {"2026-11-28 13:47", S::HistLoaded, "Nachts"},
    {"2026-11-27 21:15", S::HistExported, "Standard.json"},
    {"2026-11-26 19:30", S::HistSaved, "Nachts"},
    {"2026-11-24 18:02", S::HistImported, "Kompakt.json"},
    {"2026-11-24 17:58", S::HistMigrated, "Kompakt  v1 \xE2\x86\x92 v3"},
    {"2026-11-20 22:45", S::HistSaved, "Nachts"},
    {"2026-11-18 20:11", S::HistLoaded, "Standard"},
    {"2026-11-15 16:40", S::HistSaved, "Standard"},
    {"2026-11-12 09:05", S::HistDeleted, "Test"},
    {"2026-11-12 09:01", S::HistSaved, "Test"},
    {"2026-11-10 23:18", S::HistLoaded, "Standard"},
};

// Namen enthalten bewusst Kyrillisch und CJK, damit die Schrift-Fallbacks sichtbar geprüft werden.
const Blip kBlips[] = {
    {120, 210, 0, BlipKind::Player, true, "Survivor"},
    {-260, 80, 14, BlipKind::Player, true, "\xD0\x92\xD1\x8B\xD0\xB6\xD0\xB8\xD0\xB2\xD1\x88\xD0\xB8\xD0\xB9"},
    {60, -330, -8, BlipKind::Player, true, "\xE7\x94\x9F\xE5\xAD\x98\xE8\x80\x85"},
    {-90, 150, 0, BlipKind::Infected, false, ""},
    {-70, 120, 0, BlipKind::Infected, false, ""},
    {210, -40, 2, BlipKind::Infected, false, ""},
    {340, 260, 0, BlipKind::Infected, false, ""},
    {-420, -200, 0, BlipKind::Infected, false, ""},
    {-180, -360, 0, BlipKind::Animal, false, ""},
    {480, 120, 0, BlipKind::Animal, false, ""},
    {260, 40, 0, BlipKind::Vehicle, true, "Olga 24"},
    {-520, 330, 5, BlipKind::Vehicle, true, "M3S"},
    {30, 70, 0, BlipKind::Loot, false, ""},
    {-140, -60, 6, BlipKind::Loot, false, ""},
    {180, -190, 0, BlipKind::Loot, false, ""},
    {700, -640, 0, BlipKind::Player, true, "Nomad"},
};

const MapInfo kMaps[] = {
    {"Chernarus+", 15.36f},
    {"Livonia", 12.80f},
    {"Sakhal", 15.36f},
    {"Namalsk", 12.80f},
    {"Deer Isle", 16.38f},
    {"Esseker", 12.80f},
    {"Takistan", 12.80f},
    {"Banov", 15.36f},
};

const LootCategory kCategories[] = {
    {S::CatWeapons, 12}, {S::CatAmmo, 31},    {S::CatMedical, 7}, {S::CatFood, 24},
    {S::CatTools, 9},    {S::CatClothing, 18}, {S::CatBackpack, 3}, {S::CatVehicle, 5},
};

const LootItem kLoot[] = {
    {"M4-A1", 0, 4, 184},          {"KA-M", 0, 3, 212},           {"SK 59/66", 0, 2, 96},
    {"Mosin 91/30", 0, 2, 301},    {"BK-18", 0, 1, 44},           {"VSD", 0, 5, 640},
    {"5.56x45 mm (20)", 1, 3, 184}, {"7.62x39 mm (20)", 1, 2, 212}, {"7.62x54 mmR (20)", 1, 3, 301},
    {".308 WIN (20)", 1, 3, 512},  {"9x19 mm (25)", 1, 1, 58},    {"12ga 00 Buck (10)", 1, 1, 77},
    {"Bandage", 2, 1, 23},         {"Tetracycline", 2, 3, 140},   {"Saline Bag", 2, 2, 141},
    {"Morphine", 2, 3, 388},       {"Canned Beans", 3, 1, 31},    {"Rice", 3, 1, 64},
    {"Water Bottle", 3, 1, 12},    {"Tactical Bacon", 3, 1, 205}, {"Hatchet", 4, 1, 52},
    {"Toolbox", 4, 2, 260},        {"Pliers", 4, 1, 133},         {"NV Goggles", 4, 5, 702},
    {"Plate Carrier", 5, 4, 415},  {"Ghillie Suit", 5, 4, 880},   {"Hunter Jacket", 5, 2, 118},
    {"Field Backpack", 6, 3, 305}, {"Assault Backpack", 6, 2, 171}, {"Spark Plug", 7, 2, 266},
    {"Car Battery", 7, 2, 268},    {"Radiator", 7, 2, 270},
};

}  // namespace

Status StubProvider::status() const { return {true, "Stub"}; }

Profile StubProvider::profile() const { return {"Operator 01", "KR", "4F2A-9C1E", Role::Admin, "2026-02-14"}; }

std::span<const Stat> StubProvider::stats() const { return kStats; }
std::span<const HistoryEntry> StubProvider::history() const { return kHistory; }
PreviewEntity StubProvider::previewEntity() const { return {"Survivor", "M4-A1", 4, 184.0f, 0.72f}; }
std::span<const Blip> StubProvider::blips() const { return kBlips; }
float StubProvider::headingDeg() const { return 35.0f; }
std::span<const MapInfo> StubProvider::maps() const { return kMaps; }
std::span<const LootCategory> StubProvider::lootCategories() const { return kCategories; }
std::span<const LootItem> StubProvider::lootItems() const { return kLoot; }
std::span<const Alert> StubProvider::alerts() const { return {}; }

// Keine echte Prüfung: leere Felder und zu kurze Passwörter zeigen den Fehlerzustand, alles andere den Erfolg.
LoginResult StubProvider::login(std::string_view user, std::string_view password) {
    if (user.empty() || password.empty()) return LoginResult::MissingInput;
    if (password.size() < 4) return LoginResult::Rejected;
    return LoginResult::Ok;
}

LoginResult StubProvider::loginWithPlatform() { return LoginResult::Ok; }

}  // namespace stub
