#include <cmath>
#include <cstdio>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr float kDegToRad = 0.01745329252f;

}  // namespace

void RadarScreen::drawScope(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    const cfg::Radar& rd = state.profile.radar;
    ui.fill(r, t.base, ui.px(t.radiusOuter));
    ui.frame(r, t.hairline);

    const ImVec2 c(ImFloor((r.Min.x + r.Max.x) * 0.5f), ImFloor((r.Min.y + r.Max.y) * 0.5f));
    const float radius = ImFloor(ImMin(r.GetWidth(), r.GetHeight()) * 0.5f) - ui.px(24);
    const float on = ui.anim(ui.id("radar.on"), rd.enabled ? 1.0f : 0.3f, t.animBase);
    const float savedAlpha = ui.alpha;
    ui.alpha *= on;

    // Drehung: Norden oben oder Blickrichtung oben. Der Wechsel dreht die Karte animiert.
    const float heading = state.data->headingDeg();
    const float rot = ui.anim(ui.id("radar.rot"), rd.rotate ? heading : 0.0f, t.animSlow) * kDegToRad;
    const float cs = std::cos(rot), sn = std::sin(rot);
    const float scale = radius / ImMax(1.0f, rd.zoom);
    auto place = [&](float east, float north) { return ImVec2(c.x + (east * cs - north * sn) * scale, c.y - (east * sn + north * cs) * scale); };

    const float line = ImMax(1.0f, ui.px(1));
    if (rd.grid) {
        // Raster in Weltmetern, mitgedreht und auf den Kreis beschnitten.
        const float cell = rd.zoom > 600.0f ? 200.0f : 100.0f;
        ui.dl->PushClipRect(ImVec2(c.x - radius, c.y - radius), ImVec2(c.x + radius, c.y + radius), true);
        for (float m = -std::floor(rd.zoom / cell) * cell; m <= rd.zoom; m += cell) {
            const float half = std::sqrt(ImMax(0.0f, rd.zoom * rd.zoom - m * m));
            ui.dl->AddLine(place(m, -half), place(m, half), ui.col(Ui::withAlpha(t.hairline, 0.9f)), line);
            ui.dl->AddLine(place(-half, m), place(half, m), ui.col(Ui::withAlpha(t.hairline, 0.9f)), line);
        }
        ui.dl->PopClipRect();
    }
    for (int i = 1; i <= 3; ++i) ui.dl->AddCircle(c, radius * static_cast<float>(i) / 3.0f, ui.col(i == 3 ? t.hairlineActive : t.hairline), 96, line);

    // Entfernungen der Ringe und Nordmarke.
    char label[32];
    for (int i = 1; i <= 3; ++i) {
        std::snprintf(label, sizeof(label), "%.0f m", static_cast<double>(rd.zoom * static_cast<float>(i) / 3.0f));
        ui.text(ImVec2(c.x + ui.px(4), c.y - radius * static_cast<float>(i) / 3.0f + ui.px(3)), t.textMuted, Font::MonoSmall, label);
    }
    const ImVec2 north(c.x - std::sin(rot) * (radius + ui.px(12)), c.y - std::cos(rot) * (radius + ui.px(12)));
    ui.textIn(ImRect(north.x - ui.px(8), north.y - ui.px(8), north.x + ui.px(8), north.y + ui.px(8)), Align::Center, t.text, Font::Small, "N");

    // Blips: die Art steckt in der Form, große Blips sind Spieler und Fahrzeuge.
    for (const data::Blip& b : state.data->blips()) {
        const bool visible = (b.kind == data::BlipKind::Player && rd.players) || (b.kind == data::BlipKind::Infected && rd.infected) ||
                             (b.kind == data::BlipKind::Animal && rd.animals) || (b.kind == data::BlipKind::Vehicle && rd.vehicles) ||
                             (b.kind == data::BlipKind::Loot && rd.loot);
        if (!visible) continue;
        if (b.east * b.east + b.north * b.north > rd.zoom * rd.zoom) continue;
        const ImVec2 p = place(b.east, b.north);
        const float s = b.large ? ui.px(4) : ui.px(2.5f);
        const ImU32 ink = ui.col(b.large ? t.text : t.textMuted);
        switch (b.kind) {
            case data::BlipKind::Player: ui.dl->AddCircleFilled(p, s, ink, 16); break;
            case data::BlipKind::Infected: ui.dl->AddCircle(p, s, ink, 16, ImMax(1.0f, 1.25f * ui.s)); break;
            case data::BlipKind::Animal: ui.dl->AddTriangle(ImVec2(p.x, p.y - s), ImVec2(p.x + s, p.y + s), ImVec2(p.x - s, p.y + s), ink, ImMax(1.0f, 1.25f * ui.s)); break;
            case data::BlipKind::Vehicle: ui.dl->AddRectFilled(ImVec2(p.x - s, p.y - s * 0.7f), ImVec2(p.x + s, p.y + s * 0.7f), ink); break;
            case data::BlipKind::Loot: ui.dl->AddQuad(ImVec2(p.x, p.y - s), ImVec2(p.x + s, p.y), ImVec2(p.x, p.y + s), ImVec2(p.x - s, p.y), ink, ImMax(1.0f, ui.s)); break;
        }
        // Höhenindikator: Pfeil und Differenz ab drei Metern Unterschied.
        float tx = p.x + s + ui.px(4);
        if (rd.altitude && std::fabs(b.deltaHeight) >= 3.0f) {
            const float a = ui.px(3), ay = p.y;
            const bool up = b.deltaHeight > 0.0f;
            ui.dl->AddTriangleFilled(ImVec2(tx, ay + (up ? a : -a)), ImVec2(tx + a * 2, ay + (up ? a : -a)), ImVec2(tx + a, ay + (up ? -a : a)), ui.col(t.warning));
            std::snprintf(label, sizeof(label), "%+.0f", static_cast<double>(b.deltaHeight));
            ui.text(ImVec2(tx + a * 2 + ui.px(3), p.y - ui.px(6)), t.warning, Font::MonoSmall, label);
            tx += a * 2 + ui.px(3) + ui.measure(Font::MonoSmall, label).x + ui.px(4);
        }
        if (b.large && b.label && *b.label) ui.text(ImVec2(tx, p.y - ui.px(7)), t.text, Font::Small, b.label);
    }

    // Eigene Position: Pfeil in Blickrichtung.
    const float hr = heading * kDegToRad, a = ui.px(7);
    auto own = [&](float forward, float side) {
        const float east = std::sin(hr) * forward + std::cos(hr) * side, north = std::cos(hr) * forward - std::sin(hr) * side;
        return ImVec2(c.x + (east * cs - north * sn), c.y - (east * sn + north * cs));
    };
    ui.dl->AddTriangleFilled(own(a, 0), own(-a * 0.8f, a * 0.7f), own(-a * 0.8f, -a * 0.7f), ui.col(t.accent));
    ui.alpha = savedAlpha;

    const std::span<const data::MapInfo> maps = state.data->maps();
    if (rd.map >= 0 && static_cast<size_t>(rd.map) < maps.size()) {
        const data::MapInfo& m = maps[static_cast<size_t>(rd.map)];
        std::snprintf(label, sizeof(label), "%.2f km", static_cast<double>(m.sizeKm));
        ui.text(ImVec2(r.Min.x + ui.px(12), r.Min.y + ui.px(12)), t.text, Font::Body, m.name);
        ui.text(ImVec2(r.Min.x + ui.px(12), r.Min.y + ui.px(30)), t.textMuted, Font::MonoSmall, label);
    }
    if (!rd.enabled) ui.textIn(ImRect(r.Min.x, r.Max.y - ui.px(32), r.Max.x, r.Max.y - ui.px(12)), Align::Center, t.textMuted, Font::Small, tr(S::RadarOff));
}

void RadarScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::Radar& rd = state.profile.radar;
    const char* filter = state.search[0] ? state.search : nullptr;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    bool changed = false;

    // Quadratische Karte links, Einstellungen rechts.
    const float side = ImMin(area.GetHeight(), area.GetWidth() - ui.px(360) - gap);
    drawScope(ui, state, ImRect(area.Min.x, area.Min.y, area.Min.x + side, area.Min.y + side));

    const float x = area.Min.x + side + gap;
    const float h1 = Card::height(ui, row * 3 + Slider::height(ui) + row * 3);
    {
        Card card(ui, ImRect(x, area.Min.y, area.Max.x, area.Min.y + h1), tr(S::CardRadar));
        Column& c = card.body;
        const std::span<const data::MapInfo> maps = state.data->maps();
        const char* names[32];
        const int n = static_cast<int>(ImMin(maps.size(), static_cast<size_t>(32)));
        for (int i = 0; i < n; ++i) names[i] = maps[static_cast<size_t>(i)].name;
        changed |= toggleRow(ui, c, ui.id("radar.enabled"), tr(S::RadarEnabled), rd.enabled, false, nullptr, filter);
        changed |= dropdownRow(ui, c, ui.id("radar.map"), tr(S::Map), std::span<const char* const>(names, static_cast<size_t>(n)), rd.map, !rd.enabled, filter);
        // Zoom: Reichweite bis zum Kartenrand, 50-1200 m, Rastung 10 m.
        changed |= numberRow(ui, c, ui.id("radar.zoom"), tr(S::Zoom), rd.zoom, 50.0f, 1200.0f, 10.0f, "m", 0, !rd.enabled, filter);
        changed |= Slider(ui, ui.id("radar.zoomSlider")).range(50.0f, 1200.0f, 10.0f).notches(50.0f, 200.0f).disabled(!rd.enabled).draw(c.take(Slider::height(ui)), rd.zoom);
        changed |= toggleRow(ui, c, ui.id("radar.rotate"), tr(S::RotateWithView), rd.rotate, !rd.enabled, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("radar.altitude"), tr(S::AltitudeIndicator), rd.altitude, !rd.enabled, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("radar.grid"), tr(S::Grid), rd.grid, !rd.enabled, nullptr, filter);
    }
    const float y2 = area.Min.y + h1 + gap;
    const float h2 = Card::height(ui, row * 5);
    {
        Card card(ui, ImRect(x, y2, area.Max.x, y2 + h2), tr(S::CardObjects));
        Column& c = card.body;
        changed |= toggleRow(ui, c, ui.id("radar.players"), tr(S::Players), rd.players, !rd.enabled, tr(S::BlipLarge), filter);
        changed |= toggleRow(ui, c, ui.id("radar.infected"), tr(S::Infected), rd.infected, !rd.enabled, tr(S::BlipSmall), filter);
        changed |= toggleRow(ui, c, ui.id("radar.animals"), tr(S::Animals), rd.animals, !rd.enabled, tr(S::BlipSmall), filter);
        changed |= toggleRow(ui, c, ui.id("radar.vehicles"), tr(S::Vehicles), rd.vehicles, !rd.enabled, tr(S::BlipLarge), filter);
        changed |= toggleRow(ui, c, ui.id("radar.loot"), tr(S::Loot), rd.loot, !rd.enabled, tr(S::BlipSmall), filter);
    }
    if (changed) state.dirty = true;
}

}  // namespace ui
