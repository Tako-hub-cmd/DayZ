#include "ui/Options.h"

#include <cstdio>
#include <cstring>

namespace ui {
namespace {

using cfg::Profile;

#define P(member) offsetof(Profile, member)

Option toggle(S label, size_t value, size_t dep = kNone, int indent = 0, S hint = S::Empty) {
    Option o;
    o.label = label;
    o.kind = Kind::Toggle;
    o.value = value;
    o.dep = dep;
    o.indent = indent;
    o.hint = hint;
    return o;
}
Option colorToggle(S label, size_t value, size_t color) {
    Option o = toggle(label, value);
    o.kind = Kind::ColorToggle;
    o.color = color;
    return o;
}
Option slider(S label, size_t value, float min, float max, float step, const char* unit, size_t dep = kNone, int indent = 0, int decimals = 0) {
    Option o = toggle(label, value, dep, indent);
    o.kind = Kind::Slider;
    o.min = min;
    o.max = max;
    o.step = step;
    o.unit = unit;
    o.decimals = decimals;
    return o;
}
template <int N>
Option dropdown(S label, size_t value, const S (&items)[N], size_t dep = kNone, int indent = 0) {
    Option o = toggle(label, value, dep, indent);
    o.kind = Kind::Dropdown;
    o.items = items;
    o.itemCount = N;
    return o;
}
Option special(S label, Kind kind, size_t value = kNone) {
    Option o = toggle(label, value);
    o.kind = kind;
    return o;
}
Option color(S label, size_t value, size_t dep, int indent) {
    Option o = toggle(label, kNone, dep, indent);
    o.kind = Kind::Color;
    o.color = value;
    return o;
}
Option lineWidth(size_t value, size_t dep) {
    Option o = slider(S::LineWidth, value, 1, 4, 1, "px", dep, 1);
    o.hint = S::LineWidthHint;
    o.hintAtMin = true;
    return o;
}

const S kCorners[] = {S::CornerSquare, S::CornerRound, S::CornerBracket};
const S kWeather[] = {S::WeatherClear, S::WeatherCloudy, S::WeatherRain, S::WeatherStorm};

// ---- Spieler
const Option kPlayerBoxes[] = {
    toggle(S::Boxes, P(players.box.enabled)),
    toggle(S::Filled, P(players.box.filled), P(players.box.enabled), 1),
    dropdown(S::CornerStyle, P(players.box.corner), kCorners, P(players.box.enabled), 1),
    lineWidth(P(players.box.lineWidth), P(players.box.enabled)),
    slider(S::FillOpacity, P(players.box.fillOpacity), 0, 100, 1, "%", P(players.box.enabled), 1),
    color(S::Color, P(players.box.color), P(players.box.enabled), 1),
};
const Option kPlayerElements[] = {
    colorToggle(S::Skeleton, P(players.skeleton), P(players.skeletonColor)),
    colorToggle(S::Name, P(players.name), P(players.nameColor)),
    colorToggle(S::HealthBar, P(players.health), P(players.healthColor)),
    colorToggle(S::WeaponInHand, P(players.weapon), P(players.weaponColor)),
    colorToggle(S::DistanceLabel, P(players.distanceLabel), P(players.distanceColor)),
    colorToggle(S::HeadDot, P(players.headDot), P(players.headDotColor)),
    colorToggle(S::SnapLines, P(players.snaplines), P(players.snapColor)),
};
const Option kPlayerAccuracy[] = {
    toggle(S::LineOfSight, P(players.lineOfSight)),
    toggle(S::AliveOnly, P(players.aliveOnly)),
    toggle(S::ArmedOnly, P(players.armedOnly)),
    colorToggle(S::TeamMark, P(players.teamMark), P(players.teamColor)),
};
const CardDef kPlayerCards[] = {
    {S::CardBoxes, S::GroupBoxes, 0, kPlayerBoxes, 6, false},
    {S::CardAccuracy, S::GroupAccuracy, 0, kPlayerAccuracy, 4, true},
    {S::CardElements, S::GroupElements, 1, kPlayerElements, 7, true},
};

// ---- Infizierte
const Option kInfectedBoxes[] = {
    toggle(S::Boxes, P(infected.box.enabled)),
    toggle(S::Filled, P(infected.box.filled), P(infected.box.enabled), 1),
    dropdown(S::CornerStyle, P(infected.box.corner), kCorners, P(infected.box.enabled), 1),
    lineWidth(P(infected.box.lineWidth), P(infected.box.enabled)),
    slider(S::FillOpacity, P(infected.box.fillOpacity), 0, 100, 1, "%", P(infected.box.enabled), 1),
    color(S::Color, P(infected.box.color), P(infected.box.enabled), 1),
};
const Option kInfectedElements[] = {
    colorToggle(S::Skeleton, P(infected.skeleton), P(infected.skeletonColor)),
    colorToggle(S::TypeLabel, P(infected.typeLabel), P(infected.typeColor)),
    colorToggle(S::HealthBar, P(infected.health), P(infected.healthColor)),
};
const Option kInfectedFilter[] = {
    special(S::InfectedType, Kind::TypeGrid, P(infected.types)),
    toggle(S::AggressiveOnly, P(infected.aggressiveOnly)),
    slider(S::CountLimit, P(infected.limit), 1, 200, 1, ""),
};
const CardDef kInfectedCards[] = {
    {S::CardBoxes, S::GroupBoxes, 0, kInfectedBoxes, 6, false},
    {S::CardFilter, S::GroupFilter, 0, kInfectedFilter, 3, false},
    {S::CardElements, S::GroupElements, 1, kInfectedElements, 3, true},
};

// ---- Loot
const Option kLootCategories[] = {
    special(S::AllCategories, Kind::LootMaster),
    special(S::Categories, Kind::LootChips, P(loot.cats)),
};
const Option kLootQuality[] = {
    special(S::MinTier, Kind::Tier, P(loot.minTier)),
    toggle(S::ConditionOnly, P(loot.conditionOnly), kNone, 0, S::ConditionHint),
    slider(S::MinValue, P(loot.minValue), 0, 1000, 10, ""),
};
const Option kLootDisplay[] = {
    toggle(S::ShowDistance, P(loot.showDistance)),
    toggle(S::Name, P(loot.name)),
    toggle(S::Containers, P(loot.containers)),
    toggle(S::Corpses, P(loot.corpses)),
};
const Option kLootFilter[] = {
    special(S::LootSearch, Kind::TextFilter, P(loot.filter)),
    slider(S::MaxHits, P(loot.maxHits), 10, 500, 10, ""),
};
const CardDef kLootCards[] = {
    {S::CardCategories, S::GroupCategories, 0, kLootCategories, 2, false},
    {S::CardFilter, S::GroupFilter, 0, kLootFilter, 2, false},
    {S::CardQuality, S::GroupQuality, 1, kLootQuality, 3, false},
    {S::CardDisplay, S::GroupDisplay, 1, kLootDisplay, 4, false},
};

// ---- Welt
const Option kWorldEnvironment[] = {
    toggle(S::Grass, P(world.grass)),
    slider(S::TimeOfDay, P(world.timeOfDay), 0, 24, 0.5f, "h", kNone, 0, 1),
    dropdown(S::Weather, P(world.weather), kWeather),
    slider(S::Fog, P(world.fog), 0, 100, 1, "%"),
};
const Option kWorldObjects[] = {
    toggle(S::Vehicles, P(world.vehicles)), toggle(S::Animals, P(world.animals)), toggle(S::Corpses, P(world.corpses)),
    toggle(S::Containers, P(world.containers)), toggle(S::Doors, P(world.doors)), toggle(S::Bases, P(world.bases)),
};
const Option kWorldCamera[] = {
    toggle(S::Freecam, P(world.freecam), kNone, 0, S::FreecamHint),
    slider(S::ViewDistance, P(world.viewDistance), 500, 5000, 100, "m"),
    slider(S::Fov, P(world.fov), 60, 120, 1, "\xC2\xB0"),
};
const CardDef kWorldCards[] = {
    {S::CardEnvironment, S::GroupEnvironment, 0, kWorldEnvironment, 4, false},
    {S::CardCamera, S::GroupCamera, 0, kWorldCamera, 3, false},
    {S::CardObjects, S::GroupObjects, 1, kWorldObjects, 6, false},
};

// ---- Radar
const Option kRadarMap[] = {
    special(S::Map, Kind::MapDropdown, P(radar.map)),
    slider(S::Zoom, P(radar.zoom), 50, 1200, 10, "m"),
    toggle(S::Rotate, P(radar.rotate)),
    toggle(S::AltitudeIndicator, P(radar.altitude)),
    slider(S::BackgroundOpacity, P(radar.background), 0, 100, 1, "%"),
};
const Option kRadarBlips[] = {
    colorToggle(S::Players, P(radar.players), P(radar.playerColor)),
    colorToggle(S::Infected, P(radar.infected), P(radar.infectedColor)),
    colorToggle(S::Loot, P(radar.loot), P(radar.lootColor)),
    colorToggle(S::Vehicles, P(radar.vehicles), P(radar.vehicleColor)),
};
const CardDef kRadarCards[] = {
    {S::CardMap, S::GroupMap, 0, kRadarMap, 5, false},
    {S::CardBlips, S::GroupBlips, 1, kRadarBlips, 4, true},
};

#undef P

const TabDef kTabs[kTabCount] = {
    {S::TabPlayers, Icon::Person,    kPlayerCards,   3},
    {S::TabInfected, Icon::Biohazard, kInfectedCards, 3},
    {S::TabLoot,    Icon::Cube,      kLootCards,     4},
    {S::TabWorld,   Icon::Globe,     kWorldCards,    3},
    {S::TabAim,     Icon::Crosshair, nullptr,        0},
    {S::TabRadar,   Icon::Radar,     kRadarCards,    2},
    {S::TabMisc,    Icon::Tiles,     nullptr,        0},
    {S::TabConfig,  Icon::Sliders,   nullptr,        0},
};

// Zeilen der Tabs Zielen, Sonstiges und Konfiguration, die die Suche ebenfalls findet.
const SearchEntry kAimEntries[] = {
    {4, S::GroupAimGeneral, S::AimActive},   {4, S::GroupAimGeneral, S::AimKey},      {4, S::GroupAimGeneral, S::AimMode},
    {4, S::GroupAimGeneral, S::FovRadius},   {4, S::GroupAimGeneral, S::DrawFov},
    {4, S::GroupMovement,   S::Smoothing},   {4, S::GroupMovement,   S::DeadZone},    {4, S::GroupMovement, S::Delay},
    {4, S::GroupMovement,   S::Jitter},      {4, S::GroupMovement,   S::Curve},
    {4, S::GroupAimTarget,  S::Bone},        {4, S::GroupAimTarget,  S::LeadTarget},  {4, S::GroupAimTarget, S::BulletDrop},
    {4, S::GroupAimTarget,  S::FlightTime},  {4, S::GroupAimTarget,  S::ForceLos},    {4, S::GroupAimTarget, S::Priority},
    {4, S::GroupAimTarget,  S::LockTarget},  {4, S::GroupAimTarget,  S::OnInfected},  {4, S::GroupAimTarget, S::MaxDistance},
};
const SearchEntry kMiscEntries[] = {
    {6, S::GroupOverlay,   S::OverlayToggle}, {6, S::GroupOverlay,  S::ClickThrough}, {6, S::GroupOverlay, S::PanicKey},
    {6, S::GroupOverlay,   S::Monitor},
    {6, S::GroupAnzeige,   S::StatsOverlay},  {6, S::GroupAnzeige,  S::EntityCounter},{6, S::GroupAnzeige, S::DebugView},
    {6, S::GroupAnzeige,   S::Notifications}, {6, S::GroupAnzeige,  S::ColorScheme},
    {6, S::GroupSettings,  S::Language},      {6, S::GroupSettings, S::Scaling},      {6, S::GroupSettings, S::ReduceMotion},
    {6, S::GroupSettings,  S::HighContrast},  {6, S::GroupSettings, S::Grain},        {6, S::GroupSettings, S::Backend},
    {6, S::GroupSettings,  S::FrameLimit},
    {6, S::GroupHotkeys,   S::HotkeySearch},  {6, S::GroupHotkeys,  S::HotkeyNext},  {6, S::GroupHotkeys, S::HotkeyPrev},
    {6, S::GroupHotkeys,   S::HotkeyMotion},
};
const SearchEntry kConfigEntries[] = {
    {7, S::GroupSlots, S::SaveAsNew}, {7, S::GroupSlots, S::Load},      {7, S::GroupSlots, S::Rename},
    {7, S::GroupSlots, S::Duplicate}, {7, S::GroupSlots, S::Delete},
    {7, S::GroupFile,  S::OpenProfile}, {7, S::GroupFile, S::Export},
};

template <class T>
T& at(Profile& p, size_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(&p) + offset);
}

float optionHeight(const Ui& ui, const AppState& state, const Option& o, float width) {
    const float row = ui.px(ui.t.rowHeight);
    if (o.kind == Kind::TypeGrid) return ui.px(20) + row * 2;
    if (o.kind != Kind::LootChips) return row;
    // Chips fließen zeilenweise; die Zähler ändern die Breite nicht (feste Zählerspalte).
    const float gap = ui.px(8), cw = ui.measure(Font::MonoSmall, "000").x;
    float x = 0, y = 0;
    for (const data::LootCategory& c : state.data->lootCategories()) {
        const float w = Chip::width(ui, tr(c.name), nullptr) + ui.px(6) + cw;
        if (x > 0 && x + w > width) {
            x = 0;
            y += Chip::height(ui) + gap;
        }
        x += w + gap;
    }
    return ui.px(8) + y + Chip::height(ui) + ui.px(8);
}

bool matchesFilter(const char* name, const char* filter) {
    // Begriffe durch Leerzeichen getrennt; "-wort" schließt aus, alle anderen müssen vorkommen.
    char term[64];
    for (const char* p = filter; *p;) {
        while (*p == ' ') ++p;
        int n = 0;
        while (*p && *p != ' ' && n < 63) term[n++] = *p++;
        term[n] = 0;
        if (n == 0) break;
        const bool exclude = term[0] == '-';
        const char* word = exclude ? term + 1 : term;
        if (!*word) continue;
        if (containsNoCase(name, word) == exclude) return false;
    }
    return true;
}

}  // namespace

const TabDef& tabDef(int tab) { return kTabs[tab < 0 || tab >= kTabCount ? 0 : tab]; }

ImGuiID rowId(int tab, core::S label) {
    const int key[2] = {tab, static_cast<int>(label)};
    return ImHashData(key, sizeof(key), 0x524F57u);
}

std::span<const SearchEntry> searchIndex() {
    static SearchEntry entries[256];
    static int count = 0;
    if (count == 0) {
        for (int t = 0; t < kTabCount; ++t)
            for (int c = 0; c < kTabs[t].cardCount; ++c)
                for (int o = 0; o < kTabs[t].cards[c].count && count < 220; ++o) entries[count++] = {t, kTabs[t].cards[c].group, kTabs[t].cards[c].options[o].label};
        for (const SearchEntry& e : kAimEntries) entries[count++] = e;
        for (const SearchEntry& e : kMiscEntries) entries[count++] = e;
        for (const SearchEntry& e : kConfigEntries) entries[count++] = e;
    }
    return {entries, static_cast<size_t>(count)};
}

LootStats lootStats(const AppState& state) {
    const cfg::Loot& l = state.profile.loot;
    LootStats st;
    float nearest[6];
    for (float& d : nearest) d = 1e9f;
    const std::span<const data::LootItem> items = state.data->lootItems();
    for (size_t i = 0; i < items.size(); ++i) {
        const data::LootItem& it = items[i];
        if (it.category < 0 || it.category >= cfg::kLootCategories) continue;
        if (it.tier < l.minTier || it.value < l.minValue || it.distanceM > state.profile.distance) continue;
        if (l.conditionOnly && (it.condition == data::Condition::Unknown || it.condition == data::Condition::Ruined)) continue;
        if (!l.containers && it.inContainer) continue;
        if (!l.corpses && it.onCorpse) continue;
        if (!matchesFilter(it.name, l.filter)) continue;
        ++st.perCategory[it.category];
        if (!l.cats[it.category]) continue;
        ++st.hits;
        // Die nächsten Treffer sortiert einfügen.
        int pos = st.firstCount < 6 ? st.firstCount : 5;
        if (st.firstCount == 6 && it.distanceM >= nearest[5]) continue;
        while (pos > 0 && nearest[pos - 1] > it.distanceM) {
            nearest[pos] = nearest[pos - 1];
            st.first[pos] = st.first[pos - 1];
            --pos;
        }
        nearest[pos] = it.distanceM;
        st.first[pos] = static_cast<int>(i);
        if (st.firstCount < 6) ++st.firstCount;
    }
    st.shown = ImMin(st.hits, static_cast<int>(l.maxHits));
    return st;
}

void drawOptionCards(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const TabDef& def = tabDef(state.tab);
    Profile& p = state.profile;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const float colW = ImFloor((area.GetWidth() - gap) * 0.5f);
    const float inner = colW - ui.px(t.cardPadding) * 2;
    bool changed = false;

    for (int column = 0; column < 2; ++column) {
        const float x = area.Min.x + static_cast<float>(column) * (colW + gap);
        int last = -1;
        for (int c = 0; c < def.cardCount; ++c)
            if (def.cards[c].column == column) last = c;
        float y = area.Min.y;
        for (int c = 0; c < def.cardCount; ++c) {
            const CardDef& cd = def.cards[c];
            if (cd.column != column) continue;
            float bodyH = 0;
            for (int i = 0; i < cd.count; ++i) bodyH += optionHeight(ui, state, cd.options[i], inner);
            // Die letzte Karte jeder Spalte reicht bis zum unteren Rand: das Raster füllt die Höhe.
            const float bottom = c == last ? area.Max.y : ImMin(area.Max.y, y + Card::height(ui, bodyH));
            const ImRect rect(x, y, x + colW, bottom);
            if (ui.hovering(rect)) state.group[state.tab] = cd.group;
            Card card(ui, rect, tr(cd.title));
            Column& col = card.body;

            for (int i = 0; i < cd.count; ++i) {
                const Option& o = cd.options[i];
                const ImGuiID id = rowId(state.tab, o.label);
                RowOpts opts;
                opts.disabled = o.dep != kNone && !at<bool>(p, o.dep);
                opts.indent = o.indent;
                opts.colorColumn = cd.colorColumn;
                if (o.hint != S::Empty && !o.hintAtMin) opts.hint = tr(o.hint);
                switch (o.kind) {
                    case Kind::Toggle:
                        changed |= toggleRow(ui, col, id, tr(o.label), at<bool>(p, o.value), opts);
                        break;
                    case Kind::ColorToggle:
                        changed |= colorToggleRow(ui, col, id, tr(o.label), at<bool>(p, o.value), at<ImU32>(p, o.color), opts);
                        break;
                    case Kind::Color:
                        changed |= colorRow(ui, col, id, tr(o.label), at<ImU32>(p, o.color), opts);
                        break;
                    case Kind::Dropdown: {
                        const char* names[8];
                        const int n = ImMin(o.itemCount, 8);
                        for (int k = 0; k < n; ++k) names[k] = tr(o.items[k]);
                        changed |= dropdownRow(ui, col, id, tr(o.label), std::span<const char* const>(names, static_cast<size_t>(n)), at<int>(p, o.value), opts);
                        break;
                    }
                    case Kind::MapDropdown: {
                        const std::span<const data::MapInfo> maps = state.data->maps();
                        const char* names[32];
                        const int n = static_cast<int>(ImMin(maps.size(), static_cast<size_t>(32)));
                        for (int k = 0; k < n; ++k) names[k] = maps[static_cast<size_t>(k)].name;
                        changed |= dropdownRow(ui, col, id, tr(o.label), std::span<const char* const>(names, static_cast<size_t>(n)), at<int>(p, o.value), opts);
                        break;
                    }
                    case Kind::Slider: {
                        float& v = at<float>(p, o.value);
                        if (o.hintAtMin && v <= o.min) {
                            opts.hint = tr(o.hint);
                            opts.hintWarns = true;
                        }
                        changed |= sliderRow(ui, col, id, tr(o.label), v, o.min, o.max, o.step, o.unit, o.decimals, opts);
                        break;
                    }
                    case Kind::LootMaster: {
                        // Master über alle Chips: an, aus oder gemischt.
                        int on = 0;
                        for (const bool b : p.loot.cats) on += b ? 1 : 0;
                        const Row r = formRow(ui, col, id, tr(o.label), opts);
                        bool all = on == cfg::kLootCategories;
                        const ImVec2 ts = Toggle::size(ui);
                        if (Toggle(ui, id).mixed(on > 0 && !all).hitArea(r.rect).draw(r.control(ts.x, ts.y), all)) {
                            for (bool& b : p.loot.cats) b = all;
                            changed = true;
                        }
                        break;
                    }
                    case Kind::LootChips: {
                        const LootStats stats = lootStats(state);
                        const std::span<const data::LootCategory> cats = state.data->lootCategories();
                        const float h = optionHeight(ui, state, o, inner);
                        const ImRect block = col.take(h);
                        ++col.rows;
                        ui.hline(block.Min.x, block.Max.x, block.Min.y, t.hairline);
                        const float chipGap = ui.px(8), cw = ui.measure(Font::MonoSmall, "000").x;
                        float cx = 0, cy = ui.px(8);
                        char count[8];
                        for (size_t k = 0; k < cats.size() && k < static_cast<size_t>(cfg::kLootCategories); ++k) {
                            const float w = Chip::width(ui, tr(cats[k].name), nullptr) + ui.px(6) + cw;
                            if (cx > 0 && cx + w > inner) {
                                cx = 0;
                                cy += Chip::height(ui) + chipGap;
                            }
                            // Zähler live aus dem Filter über die Stub-Daten.
                            std::snprintf(count, sizeof(count), "%d", stats.perCategory[k]);
                            const ImRect cr(block.Min.x + cx, block.Min.y + cy, block.Min.x + cx + w, block.Min.y + cy + Chip::height(ui));
                            changed |= Chip(ui, ui.id(static_cast<int>(k), id)).draw(cr, tr(cats[k].name), count, p.loot.cats[k]);
                            cx += w + chipGap;
                        }
                        break;
                    }
                    case Kind::TypeGrid: {
                        const ImRect label = col.take(ui.px(20));
                        if (col.rows++ > 0) ui.hline(label.Min.x, label.Max.x, label.Min.y, t.hairline);
                        ui.textIn(label, Align::Left, t.textMuted, Font::Small, tr(o.label));
                        static const S names[cfg::kInfectedTypes] = {S::TypeNormal, S::TypeRunner, S::TypeBrute, S::TypeScreamer};
                        const ImVec2 cs = Checkbox::size(ui);
                        const ImRect grid = col.take(row * 2);
                        const float cellW = ImFloor(grid.GetWidth() * 0.5f);
                        for (int k = 0; k < cfg::kInfectedTypes; ++k) {
                            const ImRect cell(grid.Min.x + static_cast<float>(k % 2) * cellW, grid.Min.y + static_cast<float>(k / 2) * row,
                                              grid.Min.x + static_cast<float>(k % 2 + 1) * cellW - ui.px(8), grid.Min.y + static_cast<float>(k / 2 + 1) * row);
                            const float by = ImFloor(cell.Min.y + (row - cs.y) * 0.5f);
                            changed |= Checkbox(ui, ui.id(k, id)).hitArea(cell).draw(ImRect(cell.Min.x, by, cell.Min.x + cs.x, by + cs.y), p.infected.types[k]);
                            ui.textIn(ImRect(cell.Min.x + cs.x + ui.px(8), cell.Min.y, cell.Max.x, cell.Max.y), Align::Left, t.text, Font::Body, tr(names[k]));
                        }
                        break;
                    }
                    case Kind::Tier: {
                        const Row r = formRow(ui, col, id, tr(o.label), opts);
                        static const char* const tiers[5] = {"1", "2", "3", "4", "5"};
                        int index = at<int>(p, o.value) - 1;
                        const ImVec2 size = SegmentRow::size(ui, 5);
                        if (SegmentRow(ui, id).draw(r.control(size.x, size.y), tiers, index)) {
                            at<int>(p, o.value) = index + 1;
                            changed = true;
                        }
                        break;
                    }
                    case Kind::TextFilter: {
                        opts.hint = tr(S::LootSearchHint);
                        const Row r = formRow(ui, col, id, tr(o.label), opts);
                        changed |= TextField(ui, id).search().placeholder(tr(S::LootSearchPlaceholder)).draw(r.control(ui.px(220), ui.px(22)), &at<char>(p, o.value), 64);
                        break;
                    }
                }
            }
            y = bottom + gap;
        }
    }
    if (changed) state.dirty = true;
}

}  // namespace ui
