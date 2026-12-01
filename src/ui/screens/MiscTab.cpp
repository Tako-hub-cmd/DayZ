#include <cstdio>
#include <cstring>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr int kMiscTab = static_cast<int>(Tab::Misc);

}  // namespace

void MiscTab::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::Prefs& p = state.prefs;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    bool changed = false;

    const float leftW = ImFloor((area.GetWidth() - gap) * 0.56f);
    const ImRect left(area.Min.x, area.Min.y, area.Min.x + leftW, area.Max.y);
    const ImRect right(area.Min.x + leftW + gap, area.Min.y, area.Max.x, area.Max.y);

    // ---- Overlay-Karte (linke Spalte oben)
    const float h1 = Card::height(ui, row * 4);
    {
        const ImRect rect(left.Min.x, left.Min.y, left.Max.x, left.Min.y + h1);
        if (ui.hovering(rect)) state.group[kMiscTab] = S::GroupOverlay;
        Card card(ui, rect, tr(S::CardOverlay));
        Column& c = card.body;

        auto keybindRow = [&](S label, std::string& key, int captureIdx) {
            const ImGuiID id = rowId(kMiscTab, label);
            const Row line = formRow(ui, c, id, tr(label));
            const ImRect field = line.control(ui.px(120), ui.px(22));
            const bool active = capture_ == captureIdx;
            if (Button(ui, id).draw(field, active ? tr(S::PressKey) : key.c_str()) && !active) capture_ = captureIdx;
            if (active) {
                ui.stroke(field, t.text, ui.px(t.radiusControl));
                if (ui.layers.open(ui.id(7, id))) {
                    capture_ = -1;
                } else {
                    for (int k = ImGuiKey_Tab; k < ImGuiKey_GamepadStart; ++k) {
                        const ImGuiKey ikey = static_cast<ImGuiKey>(k);
                        if (ikey == ImGuiKey_Escape || ikey == ImGuiKey_Enter || ikey == ImGuiKey_Space || (ikey >= ImGuiKey_LeftCtrl && ikey <= ImGuiKey_RightSuper)) continue;
                        if (!ImGui::IsKeyPressed(ikey, false)) continue;
                        key = ImGui::GetKeyName(ikey);
                        capture_ = -1;
                        changed = true;
                        break;
                    }
                }
            }
        };

        keybindRow(S::OverlayToggle, p.overlayKey,      0);
        keybindRow(S::ClickThrough,  p.clickThroughKey, 1);
        keybindRow(S::PanicKey,      p.panicKey,        2);

        // Monitor-Auswahl als einfaches Zahlenfeld
        float monitor = static_cast<float>(p.monitor);
        if (numberRow(ui, c, rowId(kMiscTab, S::Monitor), tr(S::Monitor), monitor, 0.0f, 7.0f, 1.0f, "", 0)) {
            p.monitor = static_cast<int>(monitor);
            changed = true;
        }
    }

    // ---- Anzeige-Karte (linke Spalte unten)
    const float y2 = left.Min.y + h1 + gap;
    const float h2 = Card::height(ui, row * 5);
    {
        const ImRect rect(left.Min.x, y2, left.Max.x, y2 + h2);
        if (ui.hovering(rect)) state.group[kMiscTab] = S::GroupAnzeige;
        Card card(ui, rect, tr(S::CardAnzeige));
        Column& c = card.body;

        changed |= toggleRow(ui, c, rowId(kMiscTab, S::StatsOverlay),  tr(S::StatsOverlay),  p.statsOverlay);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::EntityCounter), tr(S::EntityCounter), p.entityCounter);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::DebugView),     tr(S::DebugView),     p.debugView);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::Notifications), tr(S::Notifications), p.notifications);

        const char* schemes[1] = {tr(S::ColorSchemeDefault)};
        changed |= dropdownRow(ui, c, rowId(kMiscTab, S::ColorScheme), tr(S::ColorScheme), schemes, p.colorScheme);
    }

    // ---- Darstellungs-Karte (rechte Spalte oben)
    const float h3 = Card::height(ui, row * 7);
    {
        const ImRect rect(right.Min.x, right.Min.y, right.Max.x, right.Min.y + h3);
        if (ui.hovering(rect)) state.group[kMiscTab] = S::GroupSettings;
        Card card(ui, rect, tr(S::CardSettings));
        Column& c = card.body;

        const char* languages[2] = {"Deutsch", "English"};
        const char* scales[4] = {tr(S::ScaleAuto), "100 %", "125 %", "150 %"};
        const char* backends[2] = {"Direct3D 11", "Direct3D 12"};
        RowOpts motion;
        motion.hint = tr(S::ReduceMotionHint);
        RowOpts grain;
        grain.disabled = p.highContrast;

        changed |= dropdownRow(ui, c, rowId(kMiscTab, S::Language),     tr(S::Language),     languages, p.language);
        changed |= dropdownRow(ui, c, rowId(kMiscTab, S::Scaling),      tr(S::Scaling),      scales, p.scale);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::ReduceMotion),   tr(S::ReduceMotion), p.reduceMotion, motion);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::HighContrast),   tr(S::HighContrast), p.highContrast);
        changed |= toggleRow(ui, c, rowId(kMiscTab, S::Grain),          tr(S::Grain),        p.grain, grain);
        changed |= dropdownRow(ui, c, rowId(kMiscTab, S::Backend),      tr(S::Backend),      backends, p.backend);
        changed |= numberRow(ui, c, rowId(kMiscTab, S::FrameLimit),     tr(S::FrameLimit),   p.fpsLimit, 30.0f, 240.0f, 10.0f, "fps", 0);
    }

    // ---- Hotkeys-Karte (rechte Spalte unten)
    {
        const ImRect rect(right.Min.x, right.Min.y + h3 + gap, right.Max.x, right.Max.y);
        if (ui.hovering(rect)) state.group[kMiscTab] = S::GroupHotkeys;
        Card card(ui, rect, tr(S::CardHotkeys));
        Column& c = card.body;

        static const S labels[cfg::kHotkeys] = {S::HotkeySearch, S::HotkeyNext, S::HotkeyPrev, S::HotkeyMotion};
        for (int i = 0; i < cfg::kHotkeys; ++i) {
            const int captureIdx = 3 + i;
            const ImGuiID id = rowId(kMiscTab, labels[i]);
            const Row line = formRow(ui, c, id, tr(labels[i]));
            const bool active = capture_ == captureIdx;
            const ImRect field = line.control(ui.px(120), ui.px(22));
            if (Button(ui, id).draw(field, active ? tr(S::PressKey) : p.hotkeys[i].c_str()) && !active) {
                capture_ = captureIdx;
                continue;
            }
            if (!active) continue;
            ui.stroke(field, t.text, ui.px(t.radiusControl));
            if (ui.layers.open(ui.id(7, id))) {
                capture_ = -1;
                continue;
            }
            for (int k = ImGuiKey_Tab; k < ImGuiKey_GamepadStart; ++k) {
                const ImGuiKey key = static_cast<ImGuiKey>(k);
                if (key == ImGuiKey_Escape || key == ImGuiKey_Enter || key == ImGuiKey_Space || (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper)) continue;
                if (!ImGui::IsKeyPressed(key, false)) continue;
                p.hotkeys[i] = ImGui::GetKeyName(key);
                capture_ = -1;
                changed = true;
                break;
            }
        }
        if (c.remaining() >= ui.px(40)) {
            char text[96];
            std::snprintf(text, sizeof(text), "%s \xC2\xB7 %s \xC2\xB7 %.1f ms",
                          state.services->adapterName(),
                          tr(state.services->softwareRenderer() ? S::ModeSoftware : S::ModeHardware),
                          static_cast<double>(state.services->frameMs()));
            ui.textIn(ImRect(c.r.Min.x, c.r.Max.y - ui.px(20), c.r.Max.x, c.r.Max.y), Align::Left, t.textMuted, Font::Small, text);
        }
    }

    if (changed) state.services->prefsChanged();
}

}  // namespace ui
