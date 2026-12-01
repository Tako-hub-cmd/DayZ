#include <cstdio>
#include <cstring>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr int kAimTab = static_cast<int>(Tab::Aim);


}  // namespace

void AimTab::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::Aim& aim = state.profile.aim;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const char* const kAimModes[] = {tr(S::AimModeHold), tr(S::AimModeToggle)};
    const char* const kCurves[] = {tr(S::CurveLinear), tr(S::CurveEaseOut), tr(S::CurveBezier)};
    const char* const kBones[] = {tr(S::BoneHead), tr(S::BoneNeck), tr(S::BoneChest), tr(S::BonePelvis)};
    const char* const kPriorities[] = {tr(S::PriorityCenter), tr(S::PriorityNearest), tr(S::PriorityLeastHp)};

    // Links: Allgemein + Bewegung, Rechts: Ziel
    const float leftW = ImFloor((area.GetWidth() - gap) * 0.56f);
    const ImRect left(area.Min.x, area.Min.y, area.Min.x + leftW, area.Max.y);
    const ImRect right(area.Min.x + leftW + gap, area.Min.y, area.Max.x, area.Max.y);

    // ---- Allgemein-Karte
    const float h1 = Card::height(ui, row * 5);
    {
        const ImRect rect(left.Min.x, left.Min.y, left.Max.x, left.Min.y + h1);
        if (ui.hovering(rect)) state.group[kAimTab] = S::GroupAimGeneral;
        Card card(ui, rect, tr(S::CardAimGeneral));
        Column& c = card.body;

        bool changed = false;
        changed |= toggleRow(ui, c, rowId(kAimTab, S::AimActive), tr(S::AimActive), aim.enabled);

        // Hotkey-Capture-Zeile für Aim-Taste
        {
            const Row line = formRow(ui, c, rowId(kAimTab, S::AimKey), tr(S::AimKey));
            const ImRect field = line.control(ui.px(120), ui.px(22));
            const bool active = capture_ == 0;
            if (Button(ui, rowId(kAimTab, S::AimKey)).draw(field, active ? tr(S::PressKey) : aim.key) && !active) {
                capture_ = 0;
            }
            if (active) {
                ui.stroke(field, t.text, ui.px(t.radiusControl));
                if (ui.layers.open(ui.id(7, rowId(kAimTab, S::AimKey)))) {
                    capture_ = -1;
                } else {
                    for (int k = ImGuiKey_Tab; k < ImGuiKey_GamepadStart; ++k) {
                        const ImGuiKey key = static_cast<ImGuiKey>(k);
                        if (key == ImGuiKey_Escape || key == ImGuiKey_Enter || key == ImGuiKey_Space || (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper)) continue;
                        if (!ImGui::IsKeyPressed(key, false)) continue;
                        std::snprintf(aim.key, sizeof(aim.key), "%s", ImGui::GetKeyName(key));
                        capture_ = -1;
                        changed = true;
                        break;
                    }
                }
            }
        }

        changed |= dropdownRow(ui, c, rowId(kAimTab, S::AimMode), tr(S::AimMode), kAimModes, aim.mode);
        changed |= sliderRow(ui, c, rowId(kAimTab, S::FovRadius), tr(S::FovRadius), aim.fovRadius, 20.0f, 600.0f, 10.0f, "px", 0);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::DrawFov), tr(S::DrawFov), aim.drawFov);
        if (changed) state.dirty = true;
    }

    // ---- Bewegungs-Karte
    const float y2 = left.Min.y + h1 + gap;
    const float h2 = Card::height(ui, row * 5);
    {
        const ImRect rect(left.Min.x, y2, left.Max.x, y2 + h2);
        if (ui.hovering(rect)) state.group[kAimTab] = S::GroupMovement;
        Card card(ui, rect, tr(S::CardMovement));
        Column& c = card.body;

        bool changed = false;
        changed |= sliderRow(ui, c, rowId(kAimTab, S::Smoothing), tr(S::Smoothing), aim.smoothing, 1.0f, 10.0f, 0.1f, "", 1);
        changed |= sliderRow(ui, c, rowId(kAimTab, S::DeadZone),  tr(S::DeadZone),  aim.deadZone,  0.0f, 40.0f,  1.0f, "px", 0);
        changed |= sliderRow(ui, c, rowId(kAimTab, S::Delay),     tr(S::Delay),     aim.delay,     0.0f, 300.0f, 10.0f, "ms", 0);
        changed |= sliderRow(ui, c, rowId(kAimTab, S::Jitter),    tr(S::Jitter),    aim.jitter,    0.0f, 8.0f,   0.5f, "px", 1);
        changed |= dropdownRow(ui, c, rowId(kAimTab, S::Curve),   tr(S::Curve),     kCurves, aim.curve);
        if (changed) state.dirty = true;
    }

    // ---- Ziel-Karte (rechte Spalte)
    {
        const ImRect rect(right.Min.x, right.Min.y, right.Max.x, right.Max.y);
        if (ui.hovering(rect)) state.group[kAimTab] = S::GroupAimTarget;
        Card card(ui, rect, tr(S::CardAimTarget));
        Column& c = card.body;

        bool changed = false;
        changed |= dropdownRow(ui, c, rowId(kAimTab, S::Bone),       tr(S::Bone),       kBones,      aim.bone);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::LeadTarget),   tr(S::LeadTarget), aim.leadTarget);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::BulletDrop),   tr(S::BulletDrop), aim.bulletDrop);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::FlightTime),   tr(S::FlightTime), aim.flightTime);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::ForceLos),     tr(S::ForceLos),   aim.forceLos);
        changed |= dropdownRow(ui, c, rowId(kAimTab, S::Priority),   tr(S::Priority),   kPriorities, aim.priority);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::LockTarget),   tr(S::LockTarget), aim.lockTarget);
        changed |= toggleRow(ui, c, rowId(kAimTab, S::OnInfected),   tr(S::OnInfected), aim.onInfected);
        changed |= sliderRow(ui, c, rowId(kAimTab, S::MaxDistance),  tr(S::MaxDistance), aim.maxDistance, 50.0f, 1000.0f, 50.0f, "m", 0);
        if (changed) state.dirty = true;
    }
}

}  // namespace ui
