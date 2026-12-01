#include <cmath>
#include <cstdio>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr int kBoxRows = 7, kOtherRows = 7, kLootRows = 5, kFilterToggles = 4;

void toFloat4(ImU32 c, float out[4], float alpha = 1.0f) {
    out[0] = static_cast<float>(c & 0xFF) / 255.0f;
    out[1] = static_cast<float>((c >> 8) & 0xFF) / 255.0f;
    out[2] = static_cast<float>((c >> 16) & 0xFF) / 255.0f;
    out[3] = alpha;
}

struct ChipLayout {
    ImRect rects[cfg::kLootCategories];
    float height = 0;
};

// Chips fließen zeilenweise; die Höhe ergibt sich aus der Breite und fließt in die Kartenhöhe ein.
ChipLayout layoutChips(const Ui& ui, float width, std::span<const data::LootCategory> cats, ImVec2 origin) {
    ChipLayout out;
    const float gap = ui.px(8), h = Chip::height(ui);
    float x = 0, y = 0;
    char count[16];
    for (size_t i = 0; i < cats.size() && i < static_cast<size_t>(cfg::kLootCategories); ++i) {
        std::snprintf(count, sizeof(count), "%d", cats[i].count);
        const float w = Chip::width(ui, tr(cats[i].name), count);
        if (x > 0 && x + w > width) {
            x = 0;
            y += h + gap;
        }
        out.rects[i] = ImRect(origin.x + x, origin.y + y, origin.x + x + w, origin.y + y + h);
        x += w + gap;
    }
    out.height = y + h;
    return out;
}

}  // namespace

EspScreen::Split EspScreen::split(const Ui& ui, float width) const {
    const float gap = ui.px(ui.t.gap);
    const float viewport = ImClamp(ImFloor(width * 0.31f), ui.px(360), ui.px(480));
    return {ImFloor((width - viewport - gap * 2) * 0.5f), viewport};
}

float EspScreen::chipsHeight(const Ui& ui, float width, const AppState& state) const {
    return layoutChips(ui, width, state.data->lootCategories(), ImVec2(0, 0)).height;
}

float EspScreen::preferredHeight(const Ui& ui, float width, const AppState& state) const {
    const float row = ui.px(ui.t.rowHeight), inner = split(ui, width).column - ui.px(ui.t.cardPadding) * 2;
    const float boxes = Card::height(ui, row * kBoxRows);
    const float filters = Card::height(ui, row * 2 + Slider::height(ui) + row * kFilterToggles);
    const float others = Card::height(ui, row * kOtherRows);
    const float loot = Card::height(ui, ui.px(20) + chipsHeight(ui, inner, state) + ui.px(8) + row * kLootRows);
    return ImMax(boxes, filters) + ui.px(ui.t.gap) + ImMax(others, loot);
}

void EspScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::Esp& e = state.profile.esp;
    const char* filter = state.search[0] ? state.search : nullptr;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const Split sp = split(ui, area.GetWidth());
    const float inner = sp.column - ui.px(t.cardPadding) * 2;
    const float top = ImMax(Card::height(ui, row * kBoxRows), Card::height(ui, row * 2 + Slider::height(ui) + row * kFilterToggles));
    const float x0 = area.Min.x, x1 = x0 + sp.column + gap, y0 = area.Min.y, y1 = y0 + top + gap;
    const float bottom = area.Max.y - y1;
    bool changed = false;

    {   // Boxes
        Card card(ui, ImRect(x0, y0, x0 + sp.column, y0 + top), tr(S::CardBoxes));
        Column& c = card.body;
        const bool off = !e.boxes;
        const char* corners[3] = {tr(S::CornerSquare), tr(S::CornerRound), tr(S::CornerCut)};
        const ImU32 colors[5] = {t.accent, t.text, t.warning, t.success, t.textMuted};
        changed |= toggleRow(ui, c, ui.id("esp.boxes"), tr(S::Boxes), e.boxes, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.filled"), tr(S::Filled), e.filled, off, nullptr, filter);
        changed |= dropdownRow(ui, c, ui.id("esp.corner"), tr(S::Corner), corners, e.corner, off, filter);
        changed |= numberRow(ui, c, ui.id("esp.lineWidth"), tr(S::LineWidth), e.lineWidth, 0.5f, 4.0f, 0.5f, "px", 1, off, filter);
        changed |= numberRow(ui, c, ui.id("esp.fillOpacity"), tr(S::FillOpacity), e.fillOpacity, 0.0f, 60.0f, 2.0f, "%", 0, off || !e.filled, filter);
        changed |= swatchRow(ui, c, ui.id("esp.color"), tr(S::Color), colors, e.color, off, filter);
        changed |= toggleRow(ui, c, ui.id("esp.visibleOnly"), tr(S::VisibleOnly), e.visibleOnly, false, tr(S::VisibleOnlyHint), filter);
    }
    {   // Filters
        Card card(ui, ImRect(x1, y0, x1 + sp.column, y0 + top), tr(S::CardFilters));
        Column& c = card.body;
        const Row tiers = formRow(ui, c, tr(S::WeaponTiers), false, nullptr, filter);
        {
            const float saved = ui.alpha;
            if (tiers.dimmed) ui.alpha *= 0.28f;
            const float chipW = Chip::width(ui, "5", nullptr), chipGap = ui.px(4);
            float cx = tiers.rect.Max.x - (chipW * cfg::kWeaponTiers + chipGap * (cfg::kWeaponTiers - 1));
            const float cy = ImFloor(tiers.rect.Min.y + (row - Chip::height(ui)) * 0.5f);
            for (int i = 0; i < cfg::kWeaponTiers; ++i) {
                char label[2] = {static_cast<char>('1' + i), 0};
                changed |= Chip(ui, ui.id(i, ui.id("esp.tiers"))).disabled(tiers.dimmed).draw(ImRect(cx, cy, cx + chipW, cy + Chip::height(ui)), label, nullptr, e.tiers[i]);
                cx += chipW + chipGap;
            }
            ui.alpha = saved;
        }
        // Distanz: Zahlenfeld mit Einheit, darunter der Regler. Bereich 50-1200 m, Rastung 10 m.
        changed |= numberRow(ui, c, ui.id("esp.distance"), tr(S::Distance), e.distance, 50.0f, 1200.0f, 10.0f, "m", 0, false, filter);
        {
            const bool dim = !matchesFilter(tr(S::Distance), filter);
            const float saved = ui.alpha;
            if (dim) ui.alpha *= 0.28f;
            changed |= Slider(ui, ui.id("esp.distanceSlider")).range(50.0f, 1200.0f, 10.0f).notches(50.0f, 200.0f).disabled(dim).draw(c.take(Slider::height(ui)), e.distance);
            ui.alpha = saved;
        }
        changed |= toggleRow(ui, c, ui.id("esp.players"), tr(S::Players), e.players, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.infected"), tr(S::Infected), e.infected, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.animals"), tr(S::Animals), e.animals, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.vehicles"), tr(S::Vehicles), e.vehicles, false, nullptr, filter);
    }
    {   // Others
        Card card(ui, ImRect(x0, y1, x0 + sp.column, y1 + bottom), tr(S::CardOthers));
        Column& c = card.body;
        const char* snap[3] = {tr(S::SnapOff), tr(S::SnapBottom), tr(S::SnapTop)};
        changed |= toggleRow(ui, c, ui.id("esp.skeleton"), tr(S::Skeleton), e.skeleton, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.healthBar"), tr(S::HealthBar), e.healthBar, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.nameBar"), tr(S::NameBar), e.nameBar, !e.boxes, e.boxes ? nullptr : tr(S::NeedsBoxes), filter);
        changed |= toggleRow(ui, c, ui.id("esp.weapon"), tr(S::Weapon), e.weapon, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.distanceTag"), tr(S::DistanceTag), e.distanceTag, false, nullptr, filter);
        changed |= toggleRow(ui, c, ui.id("esp.headDot"), tr(S::HeadDot), e.headDot, false, nullptr, filter);
        changed |= dropdownRow(ui, c, ui.id("esp.snaplines"), tr(S::Snaplines), snap, e.snaplines, false, filter);
    }
    {   // Loot
        Card card(ui, ImRect(x1, y1, x1 + sp.column, y1 + bottom), tr(S::CardLoot));
        Column& c = card.body;
        const std::span<const data::LootCategory> cats = state.data->lootCategories();
        const ImRect label = c.take(ui.px(20));
        ui.textIn(label, Align::Left, t.textMuted, Font::Small, tr(S::Categories));
        const ChipLayout chips = layoutChips(ui, inner, cats, ImVec2(c.r.Min.x, c.y));
        int on = 0;
        char count[16];
        for (size_t i = 0; i < cats.size() && i < static_cast<size_t>(cfg::kLootCategories); ++i) {
            std::snprintf(count, sizeof(count), "%d", cats[i].count);
            changed |= Chip(ui, ui.id(static_cast<int>(i), ui.id("esp.loot"))).draw(chips.rects[i], tr(cats[i].name), count, e.lootCat[i]);
            if (e.lootCat[i]) ++on;
        }
        c.space(chips.height + ui.px(8));
        // "Alle Kategorien" fasst die Chips zusammen: an, aus oder gemischt.
        const int total = static_cast<int>(ImMin(cats.size(), static_cast<size_t>(cfg::kLootCategories)));
        Check all = on == 0 ? Check::Off : (on == total ? Check::On : Check::Mixed);
        if (checkRow(ui, c, ui.id("esp.lootAll"), tr(S::AllCategories), all, filter)) {
            for (int i = 0; i < total; ++i) e.lootCat[i] = all == Check::On;
            changed = true;
        }
        changed |= checkRow(ui, c, ui.id("esp.lootTier3"), tr(S::LootTier3), e.lootTier3, filter);
        changed |= checkRow(ui, c, ui.id("esp.lootDistance"), tr(S::LootDistance), e.lootDistance, filter);
        changed |= checkRow(ui, c, ui.id("esp.lootContainers"), tr(S::LootContainers), e.lootContainers, filter);
        changed |= checkRow(ui, c, ui.id("esp.lootCorpses"), tr(S::LootCorpses), e.lootCorpses, filter);
    }
    if (changed) state.dirty = true;

    drawViewport(ui, state, ImRect(area.Max.x - sp.viewport, area.Min.y, area.Max.x, area.Max.y));
}

void EspScreen::drawViewport(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    const cfg::Esp& e = state.profile.esp;
    const ImGuiIO& io = ImGui::GetIO();
    const float radius = ui.px(t.radiusOuter);
    const ImRect img(r.Min.x + ui.px(1), r.Min.y + ui.px(1), r.Max.x - ui.px(1), r.Max.y - ui.px(1));
    const ImGuiID id = ui.id("esp.viewport");
    const Hit h = ui.hit(id, img);

    // Orbit-Kamera: Ziehen dreht, Umschalt+Ziehen dreht das Modell, Mausrad zoomt. Bewegung läuft gedämpft nach.
    const float dt = ImMax(ui.dt, 1e-4f);
    if (h.held && io.KeyShift) {
        modelYaw_ += io.MouseDelta.x * 0.010f;
    } else if (h.held) {
        yawTarget_ -= io.MouseDelta.x * 0.008f;
        pitchTarget_ += io.MouseDelta.y * 0.006f;
        yawVelocity_ = ImClamp(-io.MouseDelta.x * 0.008f / dt, -6.0f, 6.0f);
        pitchVelocity_ = ImClamp(io.MouseDelta.y * 0.006f / dt, -4.0f, 4.0f);
    } else if (!ui.reduceMotion) {
        yawTarget_ += yawVelocity_ * dt;
        pitchTarget_ += pitchVelocity_ * dt;
        const float decay = std::exp(-dt * 5.0f);
        yawVelocity_ *= decay;
        pitchVelocity_ *= decay;
    }
    if (h.hovered && io.MouseWheel != 0.0f) distanceTarget_ -= io.MouseWheel * 0.4f;
    if (h.focused && !ui.typing()) {
        if (ui.key(ImGuiKey_LeftArrow)) yawTarget_ += 0.12f;
        if (ui.key(ImGuiKey_RightArrow)) yawTarget_ -= 0.12f;
        if (ui.key(ImGuiKey_UpArrow)) pitchTarget_ += 0.08f;
        if (ui.key(ImGuiKey_DownArrow)) pitchTarget_ -= 0.08f;
        if (ui.key(ImGuiKey_Equal) || ui.key(ImGuiKey_KeypadAdd)) distanceTarget_ -= 0.3f;
        if (ui.key(ImGuiKey_Minus) || ui.key(ImGuiKey_KeypadSubtract)) distanceTarget_ += 0.3f;
    }
    if (h.dbl || (h.focused && ui.key(ImGuiKey_Home, false))) {
        yawTarget_ = 0.55f;
        pitchTarget_ = 0.14f;
        distanceTarget_ = 3.7f;
        modelYaw_ = yawVelocity_ = pitchVelocity_ = 0.0f;
    }
    pitchTarget_ = ImClamp(pitchTarget_, -0.10f, 1.10f);
    distanceTarget_ = ImClamp(distanceTarget_, 2.6f, 8.0f);
    const float k = ui.reduceMotion ? 1.0f : 1.0f - std::exp(-dt * 14.0f);
    yaw_ += (yawTarget_ - yaw_) * k;
    pitch_ += (pitchTarget_ - pitch_) * k;
    distance_ += (distanceTarget_ - distance_) * k;

    const core::Vec3 target{0.0f, (state.modelMin.y + state.modelMax.y) * 0.5f, 0.0f};
    const core::Vec3 eye = target + core::Vec3{std::cos(pitch_) * std::sin(yaw_), std::sin(pitch_), -std::cos(pitch_) * std::cos(yaw_)} * distance_;
    render::ViewportFrame f;
    f.width = static_cast<int>(img.GetWidth());
    f.height = static_cast<int>(img.GetHeight());
    f.view = core::lookAtLH(eye, target, {0, 1, 0});
    f.proj = core::perspectiveFovLH(0.61f, img.GetWidth() / ImMax(1.0f, img.GetHeight()), 0.1f, 60.0f);
    f.model = core::rotationY(modelYaw_);
    f.eye = eye;
    f.skeleton = e.skeleton;
    toFloat4(t.viewportBg, f.background);
    toFloat4(t.modelBase, f.base);
    toFloat4(t.modelRim, f.rim, 0.55f);
    toFloat4(t.gridLine, f.grid, 0.9f);
    toFloat4(t.skeleton, f.bone, 0.9f);
    f.vignette = t.vignette;

    ui.fill(r, t.viewportBg, radius);
    if (state.viewport && f.width > 0 && f.height > 0) {
        state.viewport->submit(f);
        const ImTextureID tex = state.viewport->texture();
        if (tex != ImTextureID_Invalid) ui.dl->AddImageRounded(ImTextureRef(tex), img.Min, img.Max, ImVec2(0, 0), ImVec2(1, 1), ui.col(IM_COL32_WHITE), radius - ui.px(1));
    }
    ui.frame(r, h.focused ? t.hairlineActive : t.hairline);

    ui.dl->PushClipRect(img.Min, img.Max, true);
    const core::Mat4 viewProj = core::mul(f.view, f.proj);
    const float w = img.GetWidth(), hgt = img.GetHeight();

    // Bildschirmrechteck des Modells: alle acht Ecken der Hülle projizieren.
    ImRect box(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
    bool onScreen = true;
    for (int i = 0; i < 8; ++i) {
        const core::Vec3 corner{i & 1 ? state.modelMax.x : state.modelMin.x, i & 2 ? state.modelMax.y : state.modelMin.y, i & 4 ? state.modelMax.z : state.modelMin.z};
        float sx = 0, sy = 0;
        if (!core::project(core::transformPoint(corner, f.model), viewProj, w, hgt, sx, sy)) {
            onScreen = false;
            break;
        }
        box.Add(ImVec2(img.Min.x + sx, img.Min.y + sy));
    }
    box.Min = ImVec2(ImFloor(box.Min.x), ImFloor(box.Min.y));
    box.Max = ImVec2(ImFloor(box.Max.x + 0.5f), ImFloor(box.Max.y + 0.5f));

    const data::PreviewEntity ent = state.data->previewEntity();
    const bool inRange = ent.distanceM <= e.distance;
    const ImU32 palette[5] = {t.accent, t.text, t.warning, t.success, t.textMuted};
    const ImU32 color = palette[ImClamp(e.color, 0, 4)];
    const float show = ui.anim(ui.id(1, id), inRange && onScreen ? 1.0f : 0.0f, t.animBase);
    const float savedAlpha = ui.alpha;
    ui.alpha *= show;
    if (show > 0.01f && onScreen) {
        const float aBox = ui.anim(ui.id(2, id), e.boxes ? 1.0f : 0.0f, t.animBase);
        const float aFill = ui.anim(ui.id(3, id), e.boxes && e.filled ? e.fillOpacity / 100.0f : 0.0f, t.animBase);
        const float lw = ImMax(1.0f, e.lineWidth * ui.s);
        if (aBox > 0.01f) {
            const ImU32 line = ui.col(Ui::withAlpha(color, aBox)), fillCol = ui.col(Ui::withAlpha(color, aFill));
            if (e.corner == 2) {
                // Angeschnitten: achteckiger Umriss.
                const float c = ImMin(ui.px(10), box.GetWidth() * 0.25f);
                const ImVec2 pts[8] = {{box.Min.x + c, box.Min.y}, {box.Max.x - c, box.Min.y}, {box.Max.x, box.Min.y + c}, {box.Max.x, box.Max.y - c},
                                       {box.Max.x - c, box.Max.y}, {box.Min.x + c, box.Max.y}, {box.Min.x, box.Max.y - c}, {box.Min.x, box.Min.y + c}};
                if (aFill > 0.005f) ui.dl->AddConvexPolyFilled(pts, 8, fillCol);
                ui.dl->AddPolyline(pts, 8, line, ImDrawFlags_Closed, lw);
            } else {
                const float rounding = e.corner == 1 ? ui.px(8) : 0.0f;
                if (aFill > 0.005f) ui.dl->AddRectFilled(box.Min, box.Max, fillCol, rounding);
                ui.dl->AddRect(box.Min, box.Max, line, rounding, ImDrawFlags_None, lw);
            }
        }

        const float aHealth = ui.anim(ui.id(4, id), e.healthBar ? 1.0f : 0.0f, t.animBase);
        if (aHealth > 0.01f) {
            const float bx = box.Min.x - ui.px(8), bw = ui.px(4);
            const float filled = ImFloor(box.GetHeight() * ImSaturate(ent.health));
            ui.fill(ImRect(bx, box.Min.y, bx + bw, box.Max.y), Ui::withAlpha(t.base, aHealth));
            ui.fill(ImRect(bx, box.Max.y - filled, bx + bw, box.Max.y), Ui::withAlpha(t.success, aHealth));
            ui.stroke(ImRect(bx - ui.px(1), box.Min.y - ui.px(1), bx + bw + ui.px(1), box.Max.y + ui.px(1)), Ui::withAlpha(t.hairlineActive, aHealth));
            char hp[8];
            std::snprintf(hp, sizeof(hp), "%d", static_cast<int>(ent.health * 100.0f + 0.5f));
            const float tw = ui.measure(Font::MonoSmall, hp).x;
            ui.text(ImVec2(bx - tw - ui.px(4), box.Max.y - filled - ui.px(6)), Ui::withAlpha(t.textMuted, aHealth), Font::MonoSmall, hp);
        }

        const float aName = ui.anim(ui.id(5, id), e.nameBar && e.boxes ? 1.0f : 0.0f, t.animBase);
        if (aName > 0.01f)
            ui.textIn(ImRect(box.Min.x - ui.px(40), box.Min.y - ui.px(20), box.Max.x + ui.px(40), box.Min.y - ui.px(4)), Align::Center, Ui::withAlpha(t.text, aName), Font::Small, ent.name);

        float below = box.Max.y + ui.px(4);
        const float aDist = ui.anim(ui.id(6, id), e.distanceTag ? 1.0f : 0.0f, t.animBase);
        if (aDist > 0.01f) {
            char dist[24];
            std::snprintf(dist, sizeof(dist), "%.0f m", static_cast<double>(ent.distanceM));
            ui.textIn(ImRect(box.Min.x - ui.px(40), below, box.Max.x + ui.px(40), below + ui.px(14)), Align::Center, Ui::withAlpha(t.text, aDist), Font::MonoSmall, dist);
            below += ui.px(14);
        }
        const bool tierOn = ent.weaponTier >= 1 && ent.weaponTier <= cfg::kWeaponTiers && e.tiers[ent.weaponTier - 1];
        const float aWeapon = ui.anim(ui.id(7, id), e.weapon && tierOn ? 1.0f : 0.0f, t.animBase);
        if (aWeapon > 0.01f)
            ui.textIn(ImRect(box.Min.x - ui.px(40), below, box.Max.x + ui.px(40), below + ui.px(14)), Align::Center, Ui::withAlpha(t.textMuted, aWeapon), Font::Small, ent.weapon);

        const float aHead = ui.anim(ui.id(8, id), e.headDot ? 1.0f : 0.0f, t.animBase);
        float hx = 0, hy = 0;
        if (aHead > 0.01f && core::project(core::transformPoint(state.modelHead, f.model), viewProj, w, hgt, hx, hy)) {
            ui.dl->AddCircleFilled(ImVec2(img.Min.x + hx, img.Min.y + hy), ui.px(3), ui.col(Ui::withAlpha(color, aHead)), 16);
            ui.dl->AddCircle(ImVec2(img.Min.x + hx, img.Min.y + hy), ui.px(3), ui.col(Ui::withAlpha(t.base, aHead)), 16, 1.0f);
        }

        const float aSnap = ui.anim(ui.id(9, id), e.snaplines != 0 ? 1.0f : 0.0f, t.animBase);
        if (aSnap > 0.01f) {
            const bool fromTop = e.snaplines == 2;
            const float sx = ImFloor((box.Min.x + box.Max.x) * 0.5f);
            const float ya = fromTop ? img.Min.y : box.Max.y + ui.px(34), yb = fromTop ? box.Min.y - ui.px(22) : img.Max.y;
            const ImU32 line = ui.col(Ui::withAlpha(color, aSnap * 0.9f));
            for (float y = ya; y < yb; y += ui.px(7)) ui.dl->AddRectFilled(ImVec2(sx, y), ImVec2(sx + ImMax(1.0f, ui.px(1)), ImMin(y + ui.px(4), yb)), line);
        }
    }
    ui.alpha = savedAlpha;

    if (!inRange) {
        char note[96];
        std::snprintf(note, sizeof(note), "%s (%.0f m)", tr(S::OutOfRange), static_cast<double>(ent.distanceM));
        ui.textIn(ImRect(img.Min.x, img.Min.y + ui.px(32), img.Max.x, img.Min.y + ui.px(48)), Align::Center, t.warning, Font::Small, note);
    }

    ui.text(ImVec2(img.Min.x + ui.px(12), img.Min.y + ui.px(12)), t.accent, Font::Caps, tr(S::CardPreview));
    ui.textIn(ImRect(img.Min.x + ui.px(64), img.Max.y - ui.px(26), img.Max.x - ui.px(12), img.Max.y - ui.px(10)), Align::Right, t.textMuted, Font::Small, tr(S::ViewportHint));

    // Orbit-Achse unten links: die drei Weltachsen in Kamerasicht, hintere zuerst.
    const ImVec2 o(img.Min.x + ui.px(32), img.Max.y - ui.px(32));
    struct Axis {
        core::Vec3 dir;
        const char* name;
    };
    Axis axes[3] = {{core::transformDir({1, 0, 0}, f.view), "X"}, {core::transformDir({0, 1, 0}, f.view), "Y"}, {core::transformDir({0, 0, 1}, f.view), "Z"}};
    for (int pass = 0; pass < 2; ++pass) {
        for (const Axis& a : axes) {
            const bool back = a.dir.z > 0.0f;
            if ((pass == 0) != back) continue;
            const ImVec2 tip(o.x + a.dir.x * ui.px(18), o.y - a.dir.y * ui.px(18));
            const ImU32 ink = back ? t.textDisabled : t.text;
            ui.dl->AddLine(o, tip, ui.col(ink), ImMax(1.0f, 1.5f * ui.s));
            ui.text(ImVec2(tip.x + a.dir.x * ui.px(7) - ui.px(3), tip.y - a.dir.y * ui.px(7) - ui.px(6)), back ? t.textDisabled : t.textMuted, Font::MonoSmall, a.name);
        }
    }
    ui.dl->PopClipRect();
    if (h.ring) ui.ring(r, radius);
}

}  // namespace ui
