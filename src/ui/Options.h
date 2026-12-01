#pragma once
#include <cstddef>
#include <span>

#include "ui/AppState.h"
#include "ui/Layout.h"

// Inhalt der Tabs als Tabelle: jede Option steht genau einmal, in genau einem Tab.
// Dieselbe Tabelle speist das Zeichnen und die Suche der Topbar.
namespace ui {

enum class Kind { Toggle, ColorToggle, Dropdown, MapDropdown, Slider, Color, LootMaster, LootChips, TypeGrid, Tier, TextFilter };

inline constexpr size_t kNone = static_cast<size_t>(-1);

struct Option {
    core::S label = core::S::Empty;
    Kind kind = Kind::Toggle;
    size_t value = kNone;  // Lage im cfg::Profile
    size_t color = kNone;  // zugehöriges Farbfeld
    size_t dep = kNone;    // Schalter, von dem die Option abhängt
    int indent = 0;
    float min = 0, max = 0, step = 0;
    const char* unit = "";
    int decimals = 0;
    core::S hint = core::S::Empty;
    bool hintAtMin = false;  // Hinweis nur am unteren Grenzwert, in Warnfarbe
    const core::S* items = nullptr;
    int itemCount = 0;
};

struct CardDef {
    core::S title;  // Versalien
    core::S group;  // für Breadcrumb und Suche
    int column;     // 0 oder 1
    const Option* options;
    int count;
    bool colorColumn;  // Karte enthält Farbfelder: Schalter in gemeinsamer Flucht
};

struct TabDef {
    core::S name;
    Icon icon;
    const CardDef* cards;
    int cardCount;
};

const TabDef& tabDef(int tab);
ImGuiID rowId(int tab, core::S label);

struct SearchEntry {
    int tab;
    core::S group;
    core::S label;
};
std::span<const SearchEntry> searchIndex();

// Ergebnis des Loot-Filters über die Daten des Providers. Daraus kommen die Chip-Zähler.
struct LootStats {
    int perCategory[cfg::kLootCategories] = {};  // Treffer je Kategorie, unabhängig von der Chip-Auswahl
    int hits = 0;                                 // Treffer in den gewählten Kategorien
    int shown = 0;                                // nach Begrenzung durch die maximale Trefferzahl
    int first[6] = {};                            // Indizes der nächsten Treffer
    int firstCount = 0;
};
LootStats lootStats(const AppState& state);

// Zeichnet die Karten der Tabs Spieler bis Radar in zwei Spalten über die volle Höhe.
void drawOptionCards(Ui& ui, AppState& state, const ImRect& area);

}  // namespace ui
