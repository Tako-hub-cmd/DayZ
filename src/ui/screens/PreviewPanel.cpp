#include <cmath>
#include <cstdio>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr float kDegToRad = 0.01745329252f;

void toFloat4(ImU32 c, float out[4], float alpha = 1.0f) {
    out[0] = static_cast<float>(c & 0xFF) / 255.0f;
    out[1] = static_cast<float>((c >> 8) & 0xFF) / 255.0f;
    out[2] = static_cast<float>((c >> 16) & 0xFF) / 255.0f;
    out[3] = alpha;
}

void addItem(render::ViewportFrame& f, render::Mesh mesh, const core::Mat4& model, ImU32 color) {
    if (f.itemCount >= render::kMaxViewportItems) return;
    render::ViewportItem& it = f.items[f.itemCount++];
    it.mesh = mesh;
    it.model = model;
    toFloat4(color, it.color);
}

// Würfel mit Größe und Mittelpunkt.
void addBox(render::ViewportFrame& f, core::Vec3 centre, core::Vec3 size, ImU32 color, const core::Mat4* parent = nullptr) {
    core::Mat4 m = core::mul(core::scaling(size), core::translation(centre));
    if (parent) m = core::mul(m, *parent);
    addItem(f, render::Mesh::Cube, m, color);
}

// Bildschirmrechteck einer achsparallelen Hülle nach Modell- und Kameratransformation.
bool projectBounds(core::Vec3 lo, core::Vec3 hi, const core::Mat4& model, const core::Mat4& viewProj, const ImRect& img, ImRect& out) {
    out = ImRect(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (int i = 0; i < 8; ++i) {
        const core::Vec3 corner{i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
        float sx = 0, sy = 0;
        if (!core::project(core::transformPoint(corner, model), viewProj, img.GetWidth(), img.GetHeight(), sx, sy)) return false;
        out.Add(ImVec2(img.Min.x + sx, img.Min.y + sy));
    }
    out.Min = ImVec2(ImFloor(out.Min.x), ImFloor(out.Min.y));
    out.Max = ImVec2(ImFloor(out.Max.x + 0.5f), ImFloor(out.Max.y + 0.5f));
    return true;
}

// Box in einem der drei Stile: eckig, abgerundet, Bracket (nur die Ecken).
void drawBox(Ui& ui, const ImRect& box, const cfg::BoxStyle& s, float alpha) {
    const float lw = ImMax(1.0f, s.lineWidth * ui.s);
    const ImU32 line = ui.col(Ui::withAlpha(s.color, alpha));
    const void* key = &s;
    const float fillAlpha = ui.anim(ImHashData(&key, sizeof(key), 11), s.filled ? s.fillOpacity / 100.0f : 0.0f, ui.t.animBase) * alpha;
    const float rounding = s.corner == 1 ? ui.px(8) : 0.0f;
    if (fillAlpha > 0.004f) ui.dl->AddRectFilled(box.Min, box.Max, ui.col(Ui::withAlpha(s.color, fillAlpha)), rounding);
    if (s.corner != 2) {
        ui.dl->AddRect(box.Min, box.Max, line, rounding, ImDrawFlags_None, lw);
        return;
    }
    const float len = ImFloor(ImMin(box.GetWidth(), box.GetHeight()) * 0.22f);
    const ImVec2 c[4] = {box.Min, ImVec2(box.Max.x, box.Min.y), box.Max, ImVec2(box.Min.x, box.Max.y)};
    const float dx[4] = {1, -1, -1, 1}, dy[4] = {1, 1, -1, -1};
    for (int i = 0; i < 4; ++i) {
        const ImVec2 pts[3] = {ImVec2(c[i].x + dx[i] * len, c[i].y), c[i], ImVec2(c[i].x, c[i].y + dy[i] * len)};
        ui.dl->AddPolyline(pts, 3, line, ImDrawFlags_None, lw);
    }
}

// Health-Balken in fünf Stufen nach Blutwert (je 1000). Die Zahl der Stufen trägt den Zustand,
// die Farbe unterstützt: ab vier Stufen Erfolg, darunter Warnung.
void drawHealth(Ui& ui, const ImRect& box, float blood, ImU32 frame, float alpha) {
    const theme::Tokens& t = ui.t;
    const int steps = ImClamp(static_cast<int>(std::ceil(blood / 1000.0f)), 0, 5);
    const float w = ui.px(5), gap = ui.px(2), x = box.Min.x - ui.px(10);
    const float segH = ImFloor((box.GetHeight() - gap * 4) / 5.0f);
    const ImU32 fill = steps >= 4 ? t.success : t.warning;
    for (int i = 0; i < 5; ++i) {
        const float y1 = box.Max.y - static_cast<float>(i) * (segH + gap), y0 = y1 - segH;
        const ImRect seg(x, y0, x + w, y1);
        ui.fill(seg, Ui::withAlpha(i < steps ? fill : t.base, alpha));
        ui.stroke(seg, Ui::withAlpha(i < steps ? fill : frame, alpha));
    }
    char text[16];
    std::snprintf(text, sizeof(text), "%.0f", static_cast<double>(blood));
    const float tw = ui.measure(Font::MonoSmall, text).x;
    ui.text(ImVec2(x - tw - ui.px(4), box.Max.y - static_cast<float>(ImMax(steps, 1)) * (segH + gap) - ui.px(2)), Ui::withAlpha(t.textMuted, alpha), Font::MonoSmall, text);
}

}  // namespace

void Orbit::setHome(float y, float p, float d, float dMin, float dMax) {
    homeYaw = yaw = yawTarget = y;
    homePitch = pitch = pitchTarget = p;
    homeDistance = distance = distanceTarget = d;
    minDistance = dMin;
    maxDistance = dMax;
}

void Orbit::update(Ui& ui, const Hit& h, bool freecam) {
    const ImGuiIO& io = ImGui::GetIO();
    const float dt = ImMax(ui.dt, 1e-4f);
    if (h.held && !io.KeyShift) {
        yawTarget -= io.MouseDelta.x * 0.008f;
        pitchTarget += io.MouseDelta.y * 0.006f;
        yawVelocity = ImClamp(-io.MouseDelta.x * 0.008f / dt, -6.0f, 6.0f);
        pitchVelocity = ImClamp(io.MouseDelta.y * 0.006f / dt, -4.0f, 4.0f);
    } else if (!ui.reduceMotion) {
        // Nachlauf nach dem Loslassen, klingt exponentiell ab.
        yawTarget += yawVelocity * dt;
        pitchTarget += pitchVelocity * dt;
        const float decay = std::exp(-dt * 5.0f);
        yawVelocity *= decay;
        pitchVelocity *= decay;
    } else {
        yawVelocity = pitchVelocity = 0;
    }
    if (h.hovered && io.MouseWheel != 0.0f) distanceTarget -= io.MouseWheel * distanceTarget * 0.1f;
    if (h.focused && !ui.typing()) {
        const float fx = std::sin(yaw), fz = -std::cos(yaw);
        if (freecam) {
            // Freecam: Pfeiltasten verschieben das Ziel in Blickrichtung.
            const float step = distance * 0.04f;
            if (ui.key(ImGuiKey_UpArrow)) pan = pan - core::Vec3{fx, 0, fz} * step;
            if (ui.key(ImGuiKey_DownArrow)) pan = pan + core::Vec3{fx, 0, fz} * step;
            if (ui.key(ImGuiKey_LeftArrow)) pan = pan + core::Vec3{fz, 0, -fx} * step;
            if (ui.key(ImGuiKey_RightArrow)) pan = pan - core::Vec3{fz, 0, -fx} * step;
        } else {
            if (ui.key(ImGuiKey_LeftArrow)) yawTarget += 0.12f;
            if (ui.key(ImGuiKey_RightArrow)) yawTarget -= 0.12f;
            if (ui.key(ImGuiKey_UpArrow)) pitchTarget += 0.08f;
            if (ui.key(ImGuiKey_DownArrow)) pitchTarget -= 0.08f;
        }
        if (ui.key(ImGuiKey_Equal) || ui.key(ImGuiKey_KeypadAdd)) distanceTarget *= 0.92f;
        if (ui.key(ImGuiKey_Minus) || ui.key(ImGuiKey_KeypadSubtract)) distanceTarget *= 1.08f;
    }
    if (h.dbl || (h.focused && ui.key(ImGuiKey_Home, false))) {
        yawTarget = homeYaw;
        pitchTarget = homePitch;
        distanceTarget = homeDistance;
        yawVelocity = pitchVelocity = 0;
        pan = {};
    }
    pitchTarget = ImClamp(pitchTarget, -0.10f, 1.20f);
    distanceTarget = ImClamp(distanceTarget, minDistance, maxDistance);
    const float k = ui.reduceMotion ? 1.0f : 1.0f - std::exp(-dt * 14.0f);
    yaw += (yawTarget - yaw) * k;
    pitch += (pitchTarget - pitch) * k;
    distance += (distanceTarget - distance) * k;
}

core::Vec3 Orbit::eye(core::Vec3 target) const {
    return target + pan + core::Vec3{std::cos(pitch) * std::sin(yaw), std::sin(pitch), -std::cos(pitch) * std::cos(yaw)} * distance;
}

render::ViewportFrame PreviewPanel::beginFrame(Ui& ui, const ImRect& img, const Orbit& orbit, core::Vec3 target, float fovY) {
    const theme::Tokens& t = ui.t;
    render::ViewportFrame f;
    f.width = static_cast<int>(img.GetWidth());
    f.height = static_cast<int>(img.GetHeight());
    f.eye = orbit.eye(target);
    f.view = core::lookAtLH(f.eye, target + orbit.pan, {0, 1, 0});
    f.proj = core::perspectiveFovLH(fovY, img.GetWidth() / ImMax(1.0f, img.GetHeight()), 0.1f, 200.0f);
    toFloat4(t.viewportBg, f.background);
    toFloat4(t.modelRim, f.rim, 0.55f);
    toFloat4(t.gridLine, f.grid, 0.9f);
    toFloat4(t.skeleton, f.bone, 0.9f);
    f.vignette = t.vignette;
    return f;
}

void PreviewPanel::present(Ui& ui, AppState& state, const ImRect& r, const ImRect& img, const render::ViewportFrame& f, const Hit& h) {
    const theme::Tokens& t = ui.t;
    const float radius = ui.px(t.radiusControl);
    ui.fill(r, ImGui::ColorConvertFloat4ToU32(ImVec4(f.background[0], f.background[1], f.background[2], 1.0f)), radius);
    if (state.viewport && f.width > 0 && f.height > 0) {
        state.viewport->submit(f);
        const ImTextureID tex = state.viewport->texture();
        if (tex != ImTextureID_Invalid) ui.dl->AddImage(ImTextureRef(tex), img.Min, img.Max, ImVec2(0, 0), ImVec2(1, 1), ui.col(IM_COL32_WHITE));
    }
    ui.frameCtl(r, h.focused ? t.hairlineActive : t.hairline);
    if (h.ring) ui.ring(r, radius);
}

// Orbit-Achse unten links: die drei Weltachsen in Kamerasicht, hintere zuerst.
void PreviewPanel::axis(Ui& ui, const ImRect& img, const render::ViewportFrame& f) {
    const theme::Tokens& t = ui.t;
    const ImVec2 o(img.Min.x + ui.px(30), img.Max.y - ui.px(30));
    struct Axis {
        core::Vec3 dir;
        const char* name;
    };
    const Axis axes[3] = {{core::transformDir({1, 0, 0}, f.view), "X"}, {core::transformDir({0, 1, 0}, f.view), "Y"}, {core::transformDir({0, 0, 1}, f.view), "Z"}};
    for (int pass = 0; pass < 2; ++pass) {
        for (const Axis& a : axes) {
            const bool back = a.dir.z > 0.0f;
            if ((pass == 0) != back) continue;
            const ImVec2 tip(o.x + a.dir.x * ui.px(16), o.y - a.dir.y * ui.px(16));
            ui.dl->AddLine(o, tip, ui.col(back ? t.textDisabled : t.text), ImMax(1.0f, 1.5f * ui.s));
            ui.text(ImVec2(tip.x + a.dir.x * ui.px(7) - ui.px(3), tip.y - a.dir.y * ui.px(7) - ui.px(6)), back ? t.textDisabled : t.textMuted, Font::MonoSmall, a.name);
        }
    }
}

void PreviewPanel::entity(Ui& ui, AppState& state, const ImRect& area, bool infected) {
    const theme::Tokens& t = ui.t;
    const cfg::Profile& p = state.profile;
    const cfg::BoxStyle& box = infected ? p.infected.box : p.players.box;
    const data::PreviewEntity player = state.data->previewPlayer();
    const data::PreviewInfected zombie = state.data->previewInfected();
    float& blood = blood_[infected ? 1 : 0];
    if (blood < 0) blood = infected ? zombie.blood : player.blood;
    const float row = ui.px(t.rowHeight);

    // Fußzeile: Blutwert des Vorschauziels, damit die Stufen des Health-Balkens nachvollziehbar sind.
    const ImRect foot(area.Min.x, area.Max.y - row, area.Max.x, area.Max.y);
    const ImRect r(area.Min.x, area.Min.y, area.Max.x, foot.Min.y - ui.px(8));
    const ImRect img(r.Min.x + ui.px(1), r.Min.y + ui.px(1), r.Max.x - ui.px(1), r.Max.y - ui.px(1));
    const ImGuiID id = ui.id(infected ? "preview.infected" : "preview.player");
    const Hit h = ui.hit(id, img);
    if (h.held && ImGui::GetIO().KeyShift) modelYaw_ += ImGui::GetIO().MouseDelta.x * 0.010f;
    if (h.dbl) modelYaw_ = 0;
    entityOrbit_.update(ui, h, false);

    const core::Vec3 target{0.0f, (state.modelMin.y + state.modelMax.y) * 0.5f, 0.0f};
    render::ViewportFrame f = beginFrame(ui, img, entityOrbit_, target, 0.61f);
    const core::Mat4 model = core::rotationY(modelYaw_);
    addItem(f, render::Mesh::Humanoid, model, infected ? Ui::mix(t.modelBase, t.warning, 0.18f) : t.modelBase);
    f.skeleton = infected ? p.infected.skeleton : p.players.skeleton;
    f.skeletonModel = model;
    toFloat4(infected ? p.infected.skeletonColor : p.players.skeletonColor, f.bone, 0.95f);
    present(ui, state, r, img, f, h);

    // Passt das Vorschauziel durch die Filter? Sonst verschwindet das Overlay und der Grund steht im Bild.
    const float distance = infected ? zombie.distanceM : player.distanceM;
    S reason = S::Empty;
    if (distance > p.distance) reason = S::OutOfRange;
    else if (infected && !p.infected.types[ImClamp(zombie.type, 0, cfg::kInfectedTypes - 1)]) reason = S::FilteredType;
    else if (infected && p.infected.aggressiveOnly && !zombie.aggressive) reason = S::FilteredCalm;
    else if (!infected && p.players.aliveOnly && !player.alive) reason = S::FilteredDead;
    else if (!infected && p.players.armedOnly && player.weapon[0] == 0) reason = S::FilteredUnarmed;

    ui.dl->PushClipRect(img.Min, img.Max, true);
    const core::Mat4 viewProj = core::mul(f.view, f.proj);
    ImRect b;
    const bool onScreen = projectBounds(state.modelMin, state.modelMax, model, viewProj, img, b);
    const float show = ui.anim(ui.id(1, id), reason == S::Empty && onScreen ? 1.0f : 0.0f, t.animBase);
    if (show > 0.01f && onScreen) {
        const float aBox = ui.anim(ui.id(2, id), box.enabled ? 1.0f : 0.0f, t.animBase) * show;
        if (aBox > 0.01f) drawBox(ui, b, box, aBox);
        // Team-Markierung: zweite Linie in der Teamfarbe, sobald das Ziel zum Team gehört.
        if (!infected && p.players.teamMark && player.teammate) ui.dl->AddRect(ImVec2(b.Min.x - ui.px(4), b.Min.y - ui.px(4)), ImVec2(b.Max.x + ui.px(4), b.Max.y + ui.px(4)), ui.col(Ui::withAlpha(p.players.teamColor, show)));

        const bool health = infected ? p.infected.health : p.players.health;
        const float aHealth = ui.anim(ui.id(3, id), health ? 1.0f : 0.0f, t.animBase) * show;
        if (aHealth > 0.01f) drawHealth(ui, b, blood, infected ? p.infected.healthColor : p.players.healthColor, aHealth);

        static const S typeNames[cfg::kInfectedTypes] = {S::TypeNormal, S::TypeRunner, S::TypeBrute, S::TypeScreamer};
        const bool topLabel = infected ? p.infected.typeLabel : p.players.name;
        const float aTop = ui.anim(ui.id(4, id), topLabel ? 1.0f : 0.0f, t.animBase) * show;
        if (aTop > 0.01f)
            ui.textIn(ImRect(b.Min.x - ui.px(60), b.Min.y - ui.px(20), b.Max.x + ui.px(60), b.Min.y - ui.px(4)), Align::Center,
                      Ui::withAlpha(infected ? p.infected.typeColor : p.players.nameColor, aTop), Font::Small, infected ? tr(typeNames[ImClamp(zombie.type, 0, 3)]) : player.name);

        float below = b.Max.y + ui.px(4);
        if (!infected) {
            const float aDist = ui.anim(ui.id(5, id), p.players.distanceLabel ? 1.0f : 0.0f, t.animBase) * show;
            if (aDist > 0.01f) {
                char text[24];
                std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(distance));
                ui.textIn(ImRect(b.Min.x - ui.px(40), below, b.Max.x + ui.px(40), below + ui.px(14)), Align::Center, Ui::withAlpha(p.players.distanceColor, aDist), Font::MonoSmall, text);
                below += ui.px(14);
            }
            const float aWeapon = ui.anim(ui.id(6, id), p.players.weapon && player.weapon[0] ? 1.0f : 0.0f, t.animBase) * show;
            if (aWeapon > 0.01f) {
                ui.textIn(ImRect(b.Min.x - ui.px(40), below, b.Max.x + ui.px(40), below + ui.px(14)), Align::Center, Ui::withAlpha(p.players.weaponColor, aWeapon), Font::Small, player.weapon);
                below += ui.px(14);
            }
            const float aHead = ui.anim(ui.id(7, id), p.players.headDot ? 1.0f : 0.0f, t.animBase) * show;
            float hx = 0, hy = 0;
            if (aHead > 0.01f && core::project(core::transformPoint(state.modelHead, model), viewProj, img.GetWidth(), img.GetHeight(), hx, hy)) {
                ui.dl->AddCircleFilled(ImVec2(img.Min.x + hx, img.Min.y + hy), ui.px(3), ui.col(Ui::withAlpha(p.players.headDotColor, aHead)), 16);
                ui.dl->AddCircle(ImVec2(img.Min.x + hx, img.Min.y + hy), ui.px(3), ui.col(Ui::withAlpha(t.base, aHead)), 16, 1.0f);
            }
            const float aSnap = ui.anim(ui.id(8, id), p.players.snaplines ? 1.0f : 0.0f, t.animBase) * show;
            if (aSnap > 0.01f) {
                const float sx = ImFloor((b.Min.x + b.Max.x) * 0.5f);
                const ImU32 line = ui.col(Ui::withAlpha(p.players.snapColor, aSnap));
                for (float y = below + ui.px(4); y < img.Max.y; y += ui.px(7)) ui.dl->AddRectFilled(ImVec2(sx, y), ImVec2(sx + ImMax(1.0f, ui.px(1)), ImMin(y + ui.px(4), img.Max.y)), line);
            }
        }
    }
    if (reason != S::Empty) {
        char note[96];
        std::snprintf(note, sizeof(note), "%s (%.0f m)", tr(reason), static_cast<double>(distance));
        ui.textIn(ImRect(img.Min.x, img.Min.y + ui.px(12), img.Max.x, img.Min.y + ui.px(28)), Align::Center, t.warning, Font::Small, reason == S::OutOfRange ? note : tr(reason));
    }
    ui.textIn(ImRect(img.Min.x + ui.px(64), img.Max.y - ui.px(24), img.Max.x - ui.px(10), img.Max.y - ui.px(8)), Align::Right, t.textMuted, Font::Small, tr(S::ViewportHint));
    axis(ui, img, f);
    ui.dl->PopClipRect();

    // Blutwert der Vorschau (nicht Teil der Konfiguration).
    const ImGuiID bloodId = ui.id(9, id);
    const float lw = ui.measure(Font::Body, tr(S::PreviewBlood)).x;
    ui.textIn(ImRect(foot.Min.x, foot.Min.y, foot.Min.x + lw + 1, foot.Max.y), Align::Left, t.textMuted, Font::Body, tr(S::PreviewBlood));
    const float fieldW = ui.px(72);
    const ImRect field(foot.Max.x - fieldW, foot.Min.y + ui.px(3), foot.Max.x, foot.Max.y - ui.px(3));
    const ImRect track(foot.Min.x + lw + ui.px(12), foot.Min.y + ui.px(3), field.Min.x - ui.px(8), foot.Max.y - ui.px(3));
    Slider(ui, bloodId).range(0, 5000, 100).notches(500, 1000).compact().draw(track, blood);
    NumberField(ui, ui.id(2, bloodId)).range(0, 5000, 100).draw(field, blood);
}

void PreviewPanel::loot(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const cfg::Loot& l = state.profile.loot;
    const LootStats stats = lootStats(state);
    const std::span<const data::LootItem> items = state.data->lootItems();
    const float row = ui.px(t.rowHeight);
    const float listH = row * 7;
    const ImRect r(area.Min.x, area.Min.y, area.Max.x, area.Max.y - listH - ui.px(8));
    const ImRect img(r.Min.x + ui.px(1), r.Min.y + ui.px(1), r.Max.x - ui.px(1), r.Max.y - ui.px(1));
    const ImGuiID id = ui.id("preview.loot");
    const Hit h = ui.hit(id, img);
    lootOrbit_.update(ui, h, false);

    // Loot-Objekt: Kiste aus Würfeln.
    render::ViewportFrame f = beginFrame(ui, img, lootOrbit_, {0, 0.3f, 0}, 0.61f);
    addBox(f, {0, 0.25f, 0}, {0.90f, 0.50f, 0.60f}, t.modelBase);
    addBox(f, {0, 0.54f, 0}, {0.94f, 0.08f, 0.64f}, Ui::mix(t.modelBase, t.text, 0.15f));
    addBox(f, {-0.28f, 0.29f, 0}, {0.06f, 0.60f, 0.66f}, t.hairlineActive);
    addBox(f, {0.28f, 0.29f, 0}, {0.06f, 0.60f, 0.66f}, t.hairlineActive);
    addBox(f, {0, 0.40f, -0.32f}, {0.14f, 0.10f, 0.04f}, t.textMuted);
    present(ui, state, r, img, f, h);

    ui.dl->PushClipRect(img.Min, img.Max, true);
    if (stats.firstCount > 0) {
        const data::LootItem& it = items[static_cast<size_t>(stats.first[0])];
        ImRect b;
        if (projectBounds({-0.47f, 0, -0.32f}, {0.47f, 0.58f, 0.32f}, core::Mat4{}, core::mul(f.view, f.proj), img, b)) {
            cfg::BoxStyle style;
            style.corner = 2;
            style.filled = false;
            style.lineWidth = 1;
            style.color = t.accent;
            drawBox(ui, b, style, 1.0f);
            if (l.name) ui.textIn(ImRect(b.Min.x - ui.px(80), b.Min.y - ui.px(20), b.Max.x + ui.px(80), b.Min.y - ui.px(4)), Align::Center, t.text, Font::Small, it.name);
            if (l.showDistance) {
                char text[24];
                std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(it.distanceM));
                ui.textIn(ImRect(b.Min.x - ui.px(40), b.Max.y + ui.px(4), b.Max.x + ui.px(40), b.Max.y + ui.px(18)), Align::Center, t.text, Font::MonoSmall, text);
            }
        }
    } else {
        ui.textIn(ImRect(img.Min.x, img.Min.y + ui.px(12), img.Max.x, img.Min.y + ui.px(28)), Align::Center, t.warning, Font::Small, tr(S::NoLootHits));
    }
    axis(ui, img, f);
    ui.dl->PopClipRect();

    // Nächste Treffer: dieselben Daten, aus denen die Chip-Zähler kommen.
    Column c(ImRect(area.Min.x, r.Max.y + ui.px(8), area.Max.x, area.Max.y));
    char text[48];
    std::snprintf(text, sizeof(text), "%d / %d", stats.shown, stats.hits);
    const ImRect head = c.take(row);
    ui.textIn(head, Align::Left, t.textMuted, Font::Small, tr(S::NearestHits));
    ui.textIn(head, Align::Right, t.text, Font::MonoSmall, text);
    ++c.rows;
    for (int i = 0; i < 6; ++i) {
        const ImRect line = c.take(row);
        ui.hline(line.Min.x, line.Max.x, line.Min.y, t.hairline);
        if (i >= stats.firstCount || i >= stats.shown) continue;
        const data::LootItem& it = items[static_cast<size_t>(stats.first[i])];
        std::snprintf(text, sizeof(text), "T%d", it.tier);
        ui.textIn(ImRect(line.Min.x, line.Min.y, line.Min.x + ui.px(28), line.Max.y), Align::Left, t.textMuted, Font::MonoSmall, text);
        ui.textIn(ImRect(line.Min.x + ui.px(32), line.Min.y, line.Max.x - ui.px(64), line.Max.y), Align::Left, t.text, Font::Body, l.name ? it.name : "\xE2\x80\x93");
        std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(it.distanceM));
        if (l.showDistance) ui.textIn(ImRect(line.Max.x - ui.px(64), line.Min.y, line.Max.x, line.Max.y), Align::Right, t.text, Font::Mono, text);
    }
}

void PreviewPanel::world(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    const cfg::World& w = state.profile.world;
    const ImRect img(r.Min.x + ui.px(1), r.Min.y + ui.px(1), r.Max.x - ui.px(1), r.Max.y - ui.px(1));
    const ImGuiID id = ui.id("preview.world");
    const Hit h = ui.hit(id, img);
    worldOrbit_.update(ui, h, w.freecam);

    // Uhrzeit, Wetter und Nebel bestimmen Licht, Himmel und Sichttrübung der Szene.
    const float sun = ImMax(0.0f, std::sin(core::kPi * (w.timeOfDay - 6.0f) / 12.0f));
    static const float weatherLight[4] = {1.0f, 0.80f, 0.62f, 0.45f};
    const float daylight = sun * weatherLight[ImClamp(w.weather, 0, 3)];
    render::ViewportFrame f = beginFrame(ui, img, worldOrbit_, {0, 0.8f, 1.0f}, w.fov * 0.6f * kDegToRad);
    f.floorGrid = false;
    f.light = 0.28f + 0.72f * daylight;
    toFloat4(Ui::mix(t.viewportBg, t.hairlineActive, daylight), f.background);
    f.fog = w.fog / 100.0f * 0.12f + static_cast<float>(w.weather) * 0.012f + (5000.0f - w.viewDistance) / 4500.0f * 0.05f;

    const ImU32 ground = Ui::mix(t.card, t.hairlineActive, 0.5f), plain = Ui::mix(t.modelBase, t.viewportBg, 0.45f), marked = Ui::mix(t.modelBase, t.accent, 0.35f);
    auto tint = [&](bool on) { return on ? marked : plain; };
    addBox(f, {0, -0.02f, 1.0f}, {16, 0.04f, 16}, ground);
    // Haus mit Tür
    addBox(f, {-2.6f, 1.1f, 3.0f}, {3.0f, 2.2f, 2.6f}, plain);
    addItem(f, render::Mesh::Pyramid, core::mul(core::scaling({3.4f, 1.2f, 3.0f}), core::translation({-2.6f, 2.2f, 3.0f})), plain);
    addBox(f, {-2.6f, 0.75f, 1.66f}, {0.7f, 1.5f, 0.08f}, tint(w.doors));
    // Fahrzeug
    addBox(f, {2.6f, 0.55f, 1.2f}, {1.6f, 0.5f, 3.4f}, tint(w.vehicles));
    addBox(f, {2.6f, 1.02f, 1.5f}, {1.4f, 0.45f, 1.6f}, tint(w.vehicles));
    for (int i = 0; i < 4; ++i) addBox(f, {2.6f + (i & 1 ? 0.8f : -0.8f), 0.25f, 1.2f + (i & 2 ? 1.1f : -1.1f)}, {0.25f, 0.5f, 0.5f}, t.hairline);
    // Tier
    addBox(f, {1.3f, 0.62f, -2.4f}, {0.34f, 0.38f, 0.9f}, tint(w.animals));
    addBox(f, {1.3f, 0.86f, -2.95f}, {0.22f, 0.26f, 0.3f}, tint(w.animals));
    for (int i = 0; i < 4; ++i) addBox(f, {1.3f + (i & 1 ? 0.12f : -0.12f), 0.22f, -2.4f + (i & 2 ? 0.35f : -0.35f)}, {0.08f, 0.44f, 0.08f}, tint(w.animals));
    // Leiche: das Modell liegend
    addItem(f, render::Mesh::Humanoid, core::mul(core::rotationX(-core::kPi * 0.5f), core::translation({-1.6f, 0.12f, -1.2f})), tint(w.corpses));
    // Container
    addBox(f, {-0.2f, 0.35f, -0.4f}, {0.7f, 0.7f, 0.7f}, tint(w.containers));
    addBox(f, {-0.2f, 0.73f, -0.4f}, {0.76f, 0.06f, 0.76f}, tint(w.containers));
    // Basis: Wandsegmente mit Pfosten
    for (int i = 0; i < 3; ++i) addBox(f, {-1.7f + 1.7f * static_cast<float>(i), 0.8f, 6.2f}, {1.6f, 1.6f, 0.1f}, tint(w.bases));
    for (int i = 0; i < 4; ++i) addBox(f, {-2.55f + 1.7f * static_cast<float>(i), 0.9f, 6.2f}, {0.12f, 1.8f, 0.16f}, tint(w.bases));
    // Bäume und Gras
    for (int i = 0; i < 2; ++i) {
        const core::Vec3 at{i == 0 ? 5.0f : -5.4f, 0, i == 0 ? 5.0f : -2.0f};
        addBox(f, {at.x, 0.6f, at.z}, {0.2f, 1.2f, 0.2f}, plain);
        addItem(f, render::Mesh::Pyramid, core::mul(core::scaling({1.5f, 2.4f, 1.5f}), core::translation({at.x, 1.2f, at.z})), plain);
    }
    if (w.grass) {
        for (int i = 0; i < 14; ++i) {
            const float gx = std::sin(static_cast<float>(i) * 2.4f) * 5.5f, gz = 1.0f + std::cos(static_cast<float>(i) * 1.7f) * 5.5f;
            addItem(f, render::Mesh::Pyramid, core::mul(core::scaling({0.14f, 0.38f, 0.14f}), core::translation({gx, 0, gz})), Ui::mix(plain, t.success, 0.25f));
        }
    }
    present(ui, state, r, img, f, h);

    // Markierte Objektklassen tragen ein Label mit Entfernung, solange sie innerhalb der globalen Distanz liegen.
    ui.dl->PushClipRect(img.Min, img.Max, true);
    struct Tag {
        bool on;
        S name;
        core::Vec3 at;
        float distance;
    };
    const Tag tags[] = {{w.vehicles, S::Vehicles, {2.6f, 1.5f, 1.2f}, 84},   {w.animals, S::Animals, {1.3f, 1.2f, -2.6f}, 140}, {w.corpses, S::Corpses, {-1.6f, 0.5f, -2.0f}, 62},
                        {w.containers, S::Containers, {-0.2f, 1.0f, -0.4f}, 46}, {w.doors, S::Doors, {-2.6f, 1.7f, 1.66f}, 28},     {w.bases, S::Bases, {0, 2.0f, 6.2f}, 310}};
    const core::Mat4 viewProj = core::mul(f.view, f.proj);
    char text[64];
    for (const Tag& tag : tags) {
        float sx = 0, sy = 0;
        if (!tag.on || tag.distance > state.profile.distance || !core::project(tag.at, viewProj, img.GetWidth(), img.GetHeight(), sx, sy)) continue;
        std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(tag.distance));
        const float nw = ui.measure(Font::Small, tr(tag.name)).x, dw = ui.measure(Font::MonoSmall, text).x;
        const float x = ImFloor(img.Min.x + sx - (nw + dw + ui.px(6)) * 0.5f), y = ImFloor(img.Min.y + sy - ui.px(16));
        ui.fill(ImRect(x - ui.px(4), y - ui.px(2), x + nw + dw + ui.px(10), y + ui.px(14)), Ui::withAlpha(t.base, 0.72f), ui.px(t.radiusControl));
        ui.text(ImVec2(x, y), t.text, Font::Small, tr(tag.name));
        ui.text(ImVec2(x + nw + ui.px(6), y), t.textMuted, Font::MonoSmall, text);
    }
    std::snprintf(text, sizeof(text), "%04.1f h \xC2\xB7 %.0f\xC2\xB0", static_cast<double>(w.timeOfDay), static_cast<double>(w.fov));
    ui.text(ImVec2(img.Min.x + ui.px(10), img.Min.y + ui.px(8)), t.textMuted, Font::MonoSmall, text);
    ui.textIn(ImRect(img.Min.x + ui.px(64), img.Max.y - ui.px(24), img.Max.x - ui.px(10), img.Max.y - ui.px(8)), Align::Right, t.textMuted, Font::Small, tr(w.freecam ? S::FreecamHint : S::ViewportHint));
    axis(ui, img, f);
    ui.dl->PopClipRect();
}

void PreviewPanel::radar(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const cfg::Radar& rd = state.profile.radar;
    const float side = ImMin(area.GetWidth(), area.GetHeight());
    const ImRect r(area.Min.x, area.Min.y, area.Min.x + side, area.Min.y + side);
    ui.fill(r, Ui::withAlpha(t.base, rd.background / 100.0f), ui.px(t.radiusControl));
    ui.frameCtl(r, t.hairline);

    const ImVec2 c(ImFloor((r.Min.x + r.Max.x) * 0.5f), ImFloor((r.Min.y + r.Max.y) * 0.5f));
    const float radius = ImFloor(side * 0.5f) - ui.px(22);
    // Drehen: Norden oben oder Blickrichtung oben. Der Wechsel dreht die Karte animiert.
    const float heading = state.data->headingDeg();
    const float rot = ui.anim(ui.id("radar.rot"), rd.rotate ? heading : 0.0f, t.animSlow) * kDegToRad;
    const float cs = std::cos(rot), sn = std::sin(rot);
    // Der Rand entspricht dem Zoom, höchstens aber der globalen Distanz.
    const float range = ImMin(rd.zoom, state.profile.distance);
    const float scale = radius / ImMax(1.0f, range);
    auto place = [&](float east, float north) { return ImVec2(c.x + (east * cs - north * sn) * scale, c.y - (east * sn + north * cs) * scale); };

    const float line = ImMax(1.0f, ui.px(1));
    char label[32];
    for (int i = 1; i <= 3; ++i) {
        ui.dl->AddCircle(c, radius * static_cast<float>(i) / 3.0f, ui.col(i == 3 ? t.hairlineActive : t.hairline), 96, line);
        std::snprintf(label, sizeof(label), "%.0f m", static_cast<double>(range * static_cast<float>(i) / 3.0f));
        ui.text(ImVec2(c.x + ui.px(4), c.y - radius * static_cast<float>(i) / 3.0f + ui.px(3)), t.textMuted, Font::MonoSmall, label);
    }
    const ImVec2 north(c.x - sn * (radius + ui.px(11)), c.y - cs * (radius + ui.px(11)));
    ui.textIn(ImRect(north.x - ui.px(8), north.y - ui.px(8), north.x + ui.px(8), north.y + ui.px(8)), Align::Center, t.text, Font::Small, "N");

    // Blips in zwei Größen; die Art steckt in der Form, die Farbe kommt aus dem Tab.
    for (const data::Blip& b : state.data->blips()) {
        ImU32 ink = 0;
        if (b.kind == data::BlipKind::Player && rd.players) ink = rd.playerColor;
        if (b.kind == data::BlipKind::Infected && rd.infected) ink = rd.infectedColor;
        if (b.kind == data::BlipKind::Loot && rd.loot) ink = rd.lootColor;
        if (b.kind == data::BlipKind::Vehicle && rd.vehicles) ink = rd.vehicleColor;
        if (ink == 0 || b.east * b.east + b.north * b.north > range * range) continue;
        const ImVec2 p = place(b.east, b.north);
        const float s = b.large ? ui.px(4) : ui.px(2.5f);
        const ImU32 col = ui.col(ink);
        switch (b.kind) {
            case data::BlipKind::Player: ui.dl->AddCircleFilled(p, s, col, 16); break;
            case data::BlipKind::Infected: ui.dl->AddCircle(p, s, col, 16, ImMax(1.0f, 1.25f * ui.s)); break;
            case data::BlipKind::Vehicle: ui.dl->AddRectFilled(ImVec2(p.x - s, p.y - s * 0.7f), ImVec2(p.x + s, p.y + s * 0.7f), col); break;
            default: ui.dl->AddQuad(ImVec2(p.x, p.y - s), ImVec2(p.x + s, p.y), ImVec2(p.x, p.y + s), ImVec2(p.x - s, p.y), col, ImMax(1.0f, ui.s)); break;
        }
        float tx = p.x + s + ui.px(4);
        // Höhenindikator: Pfeil und Differenz ab drei Metern Unterschied.
        if (rd.altitude && std::fabs(b.deltaHeight) >= 3.0f) {
            const float a = ui.px(3);
            const bool up = b.deltaHeight > 0.0f;
            ui.dl->AddTriangleFilled(ImVec2(tx, p.y + (up ? a : -a)), ImVec2(tx + a * 2, p.y + (up ? a : -a)), ImVec2(tx + a, p.y + (up ? -a : a)), ui.col(t.warning));
            std::snprintf(label, sizeof(label), "%+.0f", static_cast<double>(b.deltaHeight));
            ui.text(ImVec2(tx + a * 2 + ui.px(3), p.y - ui.px(6)), t.warning, Font::MonoSmall, label);
            tx += a * 2 + ui.px(3) + ui.measure(Font::MonoSmall, label).x + ui.px(4);
        }
        if (b.large && b.label && *b.label) ui.text(ImVec2(tx, p.y - ui.px(7)), t.text, Font::Small, b.label);
    }
    // Eigene Position: Pfeil in Blickrichtung.
    const float hr = heading * kDegToRad, a = ui.px(7);
    auto own = [&](float forward, float sideways) {
        const float east = std::sin(hr) * forward + std::cos(hr) * sideways, northward = std::cos(hr) * forward - std::sin(hr) * sideways;
        return ImVec2(c.x + (east * cs - northward * sn), c.y - (east * sn + northward * cs));
    };
    ui.dl->AddTriangleFilled(own(a, 0), own(-a * 0.8f, a * 0.7f), own(-a * 0.8f, -a * 0.7f), ui.col(t.accent));

    // Unter der Karte: gewählte Karte und Reichweite.
    Column col(ImRect(area.Min.x, r.Max.y + ui.px(8), area.Max.x, area.Max.y));
    const std::span<const data::MapInfo> maps = state.data->maps();
    if (rd.map >= 0 && static_cast<size_t>(rd.map) < maps.size() && col.remaining() >= ui.px(t.rowHeight) * 3) {
        const data::MapInfo& m = maps[static_cast<size_t>(rd.map)];
        valueRow(ui, col, tr(S::Map), m.name, false);
        std::snprintf(label, sizeof(label), "%.2f km", static_cast<double>(m.sizeKm));
        valueRow(ui, col, tr(S::MapSize), label, true);
        std::snprintf(label, sizeof(label), "%.0f m", static_cast<double>(range));
        valueRow(ui, col, tr(S::RadarRange), label, true, range < rd.zoom ? t.warning : 0);
    }
}

void PreviewPanel::slotDetails(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const std::vector<cfg::SlotInfo>& slots = state.slots->slots();
    if (slots.empty() || state.selectedSlot < 0 || state.selectedSlot >= static_cast<int>(slots.size())) {
        emptyState(ui, area, Icon::Inbox, tr(S::NoSlotsTitle), tr(S::NoSlotsText));
        return;
    }
    const cfg::SlotInfo& s = slots[static_cast<size_t>(state.selectedSlot)];
    static const S status[] = {S::SlotValid, S::SlotOld, S::SlotMissing, S::SlotBroken, S::SlotBroken, S::SlotTooNew};
    const bool usable = s.status == cfg::LoadStatus::Ok || s.status == cfg::LoadStatus::Migrated;
    Column c(area);
    char text[48];
    valueRow(ui, c, tr(S::ColName), s.name.c_str(), false);
    valueRow(ui, c, tr(S::ColModified), s.modified.c_str(), true);
    valueRow(ui, c, tr(S::ColSize), s.size.c_str(), true);
    std::snprintf(text, sizeof(text), "v%d", s.version);
    valueRow(ui, c, tr(S::ColSchema), s.status == cfg::LoadStatus::Corrupt ? "\xE2\x80\x93" : text, true);
    valueRow(ui, c, tr(S::ColStatus), tr(status[static_cast<int>(s.status)]), false, s.status == cfg::LoadStatus::Ok ? t.success : t.warning);
    valueRow(ui, c, tr(S::SlotLoaded), tr(s.name == state.prefs.activeSlot ? S::Yes : S::No), false);
    if (!usable) return;
    c.space(ui.px(12));
    ui.textIn(c.take(ui.px(20)), Align::Left, t.accent, Font::Caps, tr(S::CardContents));
    c.rows = 0;
    std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(s.distance));
    valueRow(ui, c, tr(S::Distance), text, true);
    valueRow(ui, c, tr(S::SlotPlayerBoxes), tr(s.playerBoxes ? S::Yes : S::No), false);
    valueRow(ui, c, tr(S::SlotInfectedBoxes), tr(s.infectedBoxes ? S::Yes : S::No), false);
    std::snprintf(text, sizeof(text), "%d / %d", s.lootCategories, cfg::kLootCategories);
    valueRow(ui, c, tr(S::SlotLootCategories), text, true);
}

void PreviewPanel::aim(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const cfg::Aim& a = state.profile.aim;
    const ImRect img(area.Min.x + ui.px(1), area.Min.y + ui.px(1), area.Max.x - ui.px(1), area.Max.y - ui.px(1));
    const ImGuiID id = ui.id("preview.aim");
    const Hit h = ui.hit(id, img);
    entityOrbit_.update(ui, h, false);

    render::ViewportFrame f = beginFrame(ui, img, entityOrbit_, {0, 0.9f, 0}, 0.61f);
    addItem(f, render::Mesh::Humanoid, core::Mat4{}, t.modelBase);
    f.skeleton = false;
    present(ui, state, img, img, f, h);

    // FOV-Kreis und Zielmarkierung
    ui.dl->PushClipRect(img.Min, img.Max, true);
    const ImVec2 center(ImFloor((img.Min.x + img.Max.x) * 0.5f), ImFloor((img.Min.y + img.Max.y) * 0.5f));
    if (a.drawFov) {
        const float scale = img.GetWidth() / 800.0f;
        const float radius = a.fovRadius * scale;
        ui.dl->AddCircle(center, radius, ui.col(Ui::withAlpha(t.accent, 0.5f)), 64, ImMax(1.0f, ui.px(1)));
    }
    // Zielknochen-Markierung: Punkt an Kopf/Hals/Brust/Becken-Position
    const float boneOffsets[] = {0.0f, 0.08f, 0.18f, 0.30f};
    const int bone = ImClamp(a.bone, 0, 3);
    const core::Vec3 boneWorld{0, state.modelMax.y - boneOffsets[bone] * (state.modelMax.y - state.modelMin.y), 0};
    const core::Mat4 viewProj = core::mul(f.view, f.proj);
    float bx = 0, by = 0;
    if (core::project(boneWorld, viewProj, img.GetWidth(), img.GetHeight(), bx, by)) {
        const ImVec2 bp(img.Min.x + bx, img.Min.y + by);
        ui.dl->AddCircle(bp, ui.px(5), ui.col(t.warning), 16, ImMax(1.0f, 1.5f * ui.s));
        ui.dl->AddLine(ImVec2(bp.x - ui.px(8), bp.y), ImVec2(bp.x + ui.px(8), bp.y), ui.col(t.warning), ImMax(1.0f, ui.s));
        ui.dl->AddLine(ImVec2(bp.x, bp.y - ui.px(8)), ImVec2(bp.x, bp.y + ui.px(8)), ui.col(t.warning), ImMax(1.0f, ui.s));
    }
    axis(ui, img, f);
    ui.dl->PopClipRect();
}

void PreviewPanel::draw(Ui& ui, AppState& state, const ImRect& r) {
    if (!homes_) {
        entityOrbit_.setHome(0.55f, 0.14f, 3.7f, 2.6f, 8.0f);
        lootOrbit_.setHome(0.70f, 0.42f, 3.6f, 2.2f, 7.0f);
        worldOrbit_.setHome(0.50f, 0.40f, 15.0f, 6.0f, 30.0f);
        homes_ = true;
    }
    const Tab tab = static_cast<Tab>(state.tab);
    // Kopf: Titel links, rechts die globale Distanz. Sie ist derselbe Wert wie im Regler der Topbar.
    const S title = (tab == Tab::Config || tab == Tab::Misc) ? S::CardSlotDetails
                  : (tab == Tab::Radar ? S::CardRadarPreview
                  : (tab == Tab::World ? S::CardScene
                  : (tab == Tab::Aim  ? S::CardAimPreview : S::CardPreview)));
    char range[24];
    std::snprintf(range, sizeof(range), "%.0f m", static_cast<double>(state.profile.distance));
    const bool noRange = (tab == Tab::Config || tab == Tab::Misc);
    Card card(ui, r, tr(title), noRange ? nullptr : range);
    const ImRect body(card.body.r.Min.x, card.body.y + ui.px(8), card.body.r.Max.x, card.body.r.Max.y);
    switch (tab) {
        case Tab::Players: entity(ui, state, body, false); break;
        case Tab::Infected: entity(ui, state, body, true); break;
        case Tab::Loot: loot(ui, state, body); break;
        case Tab::World: world(ui, state, body); break;
        case Tab::Radar: radar(ui, state, body); break;
        case Tab::Aim: aim(ui, state, body); break;
        default: slotDetails(ui, state, ImRect(body.Min.x, card.body.y, body.Max.x, body.Max.y)); break;
    }
}

}  // namespace ui
