#include <cstdio>
#include <cstring>

#include "ui/screens/Screens.h"

namespace ui {

void AppState::notify(core::S text, bool ok, const char* detail, double now) {
    notice.text = text;
    notice.ok = ok;
    notice.time = now;
    std::snprintf(notice.detail, sizeof(notice.detail), "%s", detail ? detail : "");
}

namespace {

const Icon kSectionIcons[] = {Icon::Person, Icon::Eye, Icon::Flask, Icon::Warning, Icon::List, Icon::Layers};
const S kSectionNames[] = {S::SecProfile, S::SecVisuals, S::SecSystem, S::SecAlerts, S::SecLoot, S::SecGallery};
const S kTabNames[] = {S::TabEsp, S::TabRadar, S::TabBuilder};
const S kCrumbTabs[] = {S::CrumbEsp, S::CrumbRadar, S::CrumbBuilder};

}  // namespace

void Shell::topbar(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    ui.fill(r, t.card, ui.px(t.radiusOuter));
    ui.frame(r, t.hairline);

    // Breadcrumb: zwei Zeilen, unten klein, gedämpft, Monospace.
    const float x = r.Min.x + ui.px(16);
    char crumb[96];
    const char* section = tr(kSectionNames[state.section]);
    const char* sub = state.section == static_cast<int>(Section::Visuals) ? tr(kCrumbTabs[state.visualsTab]) : tr(S::CrumbOverview);
    std::snprintf(crumb, sizeof(crumb), "%s > %s", section, sub);
    ui.textIn(ImRect(x, r.Min.y + ui.px(11), x + ui.px(152), r.Min.y + ui.px(27)), Align::Left, t.text, Font::Title, section);
    ui.textIn(ImRect(x, r.Min.y + ui.px(30), x + ui.px(152), r.Min.y + ui.px(44)), Align::Left, t.textMuted, Font::MonoSmall, crumb);

    // Sechs Icon-Tabs im eingesenkten Pill.
    const char* tips[6];
    for (int i = 0; i < 6; ++i) tips[i] = tr(kSectionNames[i]);
    const ImVec2 pill = IconTabs::size(ui, 6);
    const float px0 = x + ui.px(168), py0 = ImFloor(r.Min.y + (r.GetHeight() - pill.y) * 0.5f);
    IconTabs(ui, ui.id("sections")).draw(ImRect(px0, py0, px0 + pill.x, py0 + pill.y), kSectionIcons, tips, state.section);

    // Avatar mit Rollen-Badge darunter. Führt zum Profil.
    const data::Profile profile = state.data->profile();
    const S roleName = profile.role == data::Role::Admin ? S::RoleAdmin : (profile.role == data::Role::Moderator ? S::RoleModerator : S::RoleUser);
    const float cx = r.Max.x - ui.px(16) - ui.px(24);
    const ImRect area(cx - ui.px(24), r.Min.y + ui.px(6), cx + ui.px(24), r.Max.y - ui.px(6));
    const ImGuiID avatarId = ui.id("avatar");
    const Hit h = ui.hit(avatarId, area);
    ui.tooltip(avatarId, h, area, tr(S::SecProfile));
    if (h.activated) state.section = static_cast<int>(Section::Profile);
    const float hov = ui.anim(avatarId, h.hovered ? 1.0f : 0.0f, t.animFast);
    const ImVec2 center(cx, r.Min.y + ui.px(6) + ui.px(13));
    ui.dl->AddCircleFilled(center, ui.px(13), ui.col(t.cardHigh), 32);
    ui.dl->AddCircle(center, ui.px(13) - 0.5f, ui.col(Ui::mix(t.hairlineActive, t.text, hov)), 32, ImMax(1.0f, ui.px(1)));
    ui.textIn(ImRect(cx - ui.px(13), center.y - ui.px(13), cx + ui.px(13), center.y + ui.px(13)), Align::Center, t.text, Font::Small, profile.initials);
    const ImRect badge(cx - ui.px(24), r.Max.y - ui.px(6) - ui.px(14), cx + ui.px(24), r.Max.y - ui.px(6));
    ui.frameCtl(badge, t.hairlineActive);
    ui.textIn(badge, Align::Center, t.textMuted, Font::Small, tr(roleName));
    if (h.ring) ui.ring(area, ui.px(t.radiusControl));
}

void Shell::notice(Ui& ui, AppState& state, ImVec2 display) {
    const theme::Tokens& t = ui.t;
    const bool visible = ui.time - state.notice.time < 3.5;
    const float a = ui.anim(ui.id("notice"), visible ? 1.0f : 0.0f, t.animSlow);
    if (a <= 0.01f || state.notice.text == S::Empty) return;
    char line[160];
    if (state.notice.detail[0])
        std::snprintf(line, sizeof(line), "%s: %s", tr(state.notice.text), state.notice.detail);
    else
        std::snprintf(line, sizeof(line), "%s", tr(state.notice.text));
    const float w = ImMin(ui.measure(Font::Body, line).x + ui.px(52), display.x - ui.px(48)), h = ui.px(32);
    const float x = ImFloor((display.x - w) * 0.5f), y = display.y - ui.px(24) - h + ImFloor((1.0f - a) * ui.px(8));
    const ImRect r(x, y, x + w, y + h);
    const float saved = ui.alpha;
    ui.alpha *= a;
    ui.fill(r, t.cardHigh, ui.px(t.radiusOuter));
    ui.frame(r, state.notice.ok ? t.hairlineActive : t.warning);
    ui.icon(state.notice.ok ? Icon::Check : Icon::Warning, ImRect(r.Min.x + ui.px(8), r.Min.y, r.Min.x + ui.px(32), r.Max.y), state.notice.ok ? t.success : t.warning, 14);
    ui.textIn(ImRect(r.Min.x + ui.px(36), r.Min.y, r.Max.x - ui.px(12), r.Max.y), Align::Left, t.text, Font::Body, line);
    ui.alpha = saved;
}

void Shell::draw(Ui& ui, AppState& state) {
    const theme::Tokens& t = ui.t;
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 display = io.DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(display);
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking);
    ui.dl = ImGui::GetWindowDrawList();
    if (!reserved_) {
        // Puffer einmal groß genug anlegen, damit im Frame-Pfad nichts nachwächst.
        ui.dl->VtxBuffer.reserve(32768);
        ui.dl->IdxBuffer.reserve(65536);
        ui.dl->CmdBuffer.reserve(64);
        reserved_ = true;
    }

    if (state.loginVisible) {
        login_.draw(ui, state, ImRect(0, 0, display.x, display.y));
    } else {
        const ImGuiID searchId = ui.id("search");
        if (io.KeyCtrl && ui.key(ImGuiKey_K, false)) {
            state.section = static_cast<int>(Section::Visuals);
            if (state.visualsTab == 2) state.visualsTab = 0;
            ui.focus.set(searchId, true);
        }

        const float topW = ImMin(ui.px(880), display.x - ui.px(48));
        const float topX = ImFloor((display.x - topW) * 0.5f);
        topbar(ui, state, ImRect(topX, ui.px(16), topX + topW, ui.px(16) + ui.px(56)));

        const float pad = ui.px(t.cardPadding), headH = ui.px(40);
        const float cardW = ImMin(display.x - ui.px(48), ui.px(1552));
        const float cardX = ImFloor((display.x - cardW) * 0.5f), cardY = ui.px(88);
        const float availBody = display.y - cardY - ui.px(16) - headH - pad * 2;
        const bool visuals = state.section == static_cast<int>(Section::Visuals);
        const float wanted = visuals && state.visualsTab == 0 ? esp_.preferredHeight(ui, cardW - pad * 2, state) : availBody;
        const float bodyH = ImMax(ui.px(120), ImMin(wanted, availBody));
        const ImRect card(cardX, cardY, cardX + cardW, cardY + headH + pad * 2 + bodyH);
        ui.fill(card, t.card, ui.px(t.radiusOuter));
        ui.frame(card, t.hairline);
        const ImRect head(card.Min.x + pad, card.Min.y, card.Max.x - pad, card.Min.y + headH);
        ui.hline(card.Min.x + ui.px(1), card.Max.x - ui.px(1), head.Max.y - ui.px(1), t.hairline);
        const ImRect body(card.Min.x + pad, head.Max.y + pad, card.Max.x - pad, head.Max.y + pad + bodyH);

        if (visuals) {
            const char* tabs[3] = {tr(kTabNames[0]), tr(kTabNames[1]), tr(kTabNames[2])};
            const float tabsW = SegmentTabs::width(ui, tabs);
            SegmentTabs(ui, ui.id("tabs")).draw(ImRect(head.Min.x - pad + ui.px(4), head.Min.y, head.Min.x - pad + ui.px(4) + tabsW, head.Max.y), tabs, state.visualsTab);

            float right = head.Max.x;
            if (state.visualsTab != 2) {
                const ImRect field(right - ui.px(240), head.Min.y + ui.px(6), right, head.Min.y + ui.px(34));
                TextField(ui, searchId).search().placeholder(tr(S::SearchSettings)).tip(tr(S::SearchShortcut)).draw(field, state.search, static_cast<int>(sizeof(state.search)));
                right = field.Min.x - ui.px(16);
            }
            if (state.dirty) {
                const char* label = tr(S::Unsaved);
                const float lw = ui.measure(Font::Small, label).x;
                const float mx = right - lw - ui.px(14), my = ImFloor(head.Min.y + (headH - ui.px(6)) * 0.5f);
                ui.fill(ImRect(mx, my, mx + ui.px(6), my + ui.px(6)), t.warning);
                ui.textIn(ImRect(right - lw, head.Min.y, right + 1, head.Max.y), Align::Left, t.warning, Font::Small, label);
            }
            const char* filter = state.search[0] ? state.search : nullptr;
            (void)filter;
            if (state.visualsTab == 0)
                esp_.draw(ui, state, body);
            else if (state.visualsTab == 1)
                radar_.draw(ui, state, body);
            else
                builder_.draw(ui, state, body);
        } else {
            ui.textIn(head, Align::Left, t.text, Font::Title, tr(kSectionNames[state.section]));
            switch (static_cast<Section>(state.section)) {
                case Section::Profile: profile_.draw(ui, state, body); break;
                case Section::System: system_.draw(ui, state, body); break;
                case Section::Alerts: alerts_.draw(ui, state, body); break;
                case Section::Loot: loot_.draw(ui, state, body); break;
                case Section::Gallery: gallery_.draw(ui, state, body); break;
                default: break;
            }
        }
        notice(ui, state, display);
    }

    // Esc ohne offene Ebene löst den Tastaturfokus.
    if (ui.layers.escUnhandled()) ui.focus.clear();
    ImGui::End();

    // Korn über allem, aus derselben Atlas-Textur.
    if (state.prefs.grain) ui.fx.grain(ImGui::GetForegroundDrawList(), ImVec2(0, 0), display, t.grainOpacity);
}

}  // namespace ui
