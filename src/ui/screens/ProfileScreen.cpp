#include <cstdio>

#include "ui/screens/Screens.h"

namespace ui {

void ProfileScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const data::Profile p = state.data->profile();
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const float leftW = ui.px(320);

    // ---- Identität und Aktionen
    {
        const ImRect r(area.Min.x, area.Min.y, area.Min.x + leftW, area.Max.y);
        Card card(ui, r, tr(S::CardAccount));
        Column& c = card.body;
        c.space(ui.px(12));
        const ImRect avatarRow = c.take(ui.px(96));
        const ImVec2 center(ImFloor((avatarRow.Min.x + avatarRow.Max.x) * 0.5f), avatarRow.Min.y + ui.px(48));
        ui.dl->AddCircleFilled(center, ui.px(48), ui.col(t.cardHigh), 64);
        ui.dl->AddCircle(center, ui.px(48) - 0.5f, ui.col(t.hairlineActive), 64, ImMax(1.0f, ui.px(1)));
        ui.textIn(ImRect(center.x - ui.px(48), center.y - ui.px(48), center.x + ui.px(48), center.y + ui.px(48)), Align::Center, t.text, Font::Title, p.initials);

        c.space(ui.px(12));
        const S roleName = p.role == data::Role::Admin ? S::RoleAdmin : (p.role == data::Role::Moderator ? S::RoleModerator : S::RoleUser);
        const float bw = ui.measure(Font::Small, tr(roleName)).x + ui.px(16);
        const ImRect badgeRow = c.take(ui.px(18));
        const float bx = ImFloor((badgeRow.Min.x + badgeRow.Max.x - bw) * 0.5f);
        const ImRect badge(bx, badgeRow.Min.y, bx + bw, badgeRow.Max.y);
        ui.frameCtl(badge, t.accent);
        ui.textIn(badge, Align::Center, t.text, Font::Small, tr(roleName));
        c.space(ui.px(8));
        ui.textIn(c.take(ui.px(18)), Align::Center, t.text, Font::Title, p.name);
        char id[48];
        std::snprintf(id, sizeof(id), "ID %s", p.id);
        ui.textIn(c.take(ui.px(16)), Align::Center, t.textMuted, Font::MonoSmall, id);
        c.space(ui.px(12));
        c.rows = 1;
        valueRow(ui, c, tr(S::MemberSince), p.memberSince, true);
        valueRow(ui, c, tr(S::ActiveSlot), state.prefs.activeSlot.empty() ? "-" : state.prefs.activeSlot.c_str(), false);
        c.space(ui.px(12));

        // Aktionen für Konfigurationen.
        const std::string& active = state.prefs.activeSlot;
        if (Button(ui, ui.id("profile.save")).kind(Button::Kind::Primary).icon(Icon::Save).disabled(active.empty() || !state.dirty).draw(c.take(row), tr(S::SaveActive))) {
            const bool ok = state.slots->save(active, state.profile);
            if (ok) state.dirty = false;
            state.notify(ok ? S::NoticeSaved : S::NoticeFileError, ok, active.c_str(), ui.time);
        }
        c.space(ui.px(8));
        if (Button(ui, ui.id("profile.reload")).icon(Icon::Refresh).disabled(active.empty()).draw(c.take(row), tr(S::ReloadActive))) {
            cfg::Profile loaded;
            const cfg::LoadResult res = state.slots->load(active, loaded);
            if (res.usable()) {
                state.profile = loaded;
                state.dirty = false;
            }
            state.notify(res.usable() ? S::NoticeLoaded : S::NoticeCorrupt, res.usable(), active.c_str(), ui.time);
        }
        c.space(ui.px(8));
        if (Button(ui, ui.id("profile.manage")).icon(Icon::List).draw(c.take(row), tr(S::ManageSlots))) {
            state.section = static_cast<int>(Section::Visuals);
            state.visualsTab = 2;
        }
        c.space(ui.px(8));
        if (Button(ui, ui.id("profile.defaults")).kind(Button::Kind::Ghost).draw(c.take(row), tr(S::ResetDefaults))) {
            state.profile = cfg::Profile{};
            state.dirty = true;
            state.notify(S::NoticeDefaults, true, "", ui.time);
        }
        if (c.remaining() >= row) {
            const ImRect out(c.r.Min.x, c.r.Max.y - row, c.r.Max.x, c.r.Max.y);
            if (Button(ui, ui.id("profile.logout")).kind(Button::Kind::Ghost).icon(Icon::Logout).draw(out, tr(S::Logout))) state.loginVisible = true;
        }
    }

    // ---- Statistik
    const float x = area.Min.x + leftW + gap;
    const std::span<const data::Stat> stats = state.data->stats();
    const float statH = Card::height(ui, row * static_cast<float>(stats.size()));
    {
        Card card(ui, ImRect(x, area.Min.y, area.Max.x, area.Min.y + statH), tr(S::CardStats));
        for (const data::Stat& s : stats) valueRow(ui, card.body, tr(s.label), s.value, true);
    }

    // ---- Verlauf
    {
        const ImRect r(x, area.Min.y + statH + gap, area.Max.x, area.Max.y);
        const std::span<const data::HistoryEntry> history = state.data->history();
        char counter[16];
        std::snprintf(counter, sizeof(counter), "%d", static_cast<int>(history.size()));
        Card card(ui, r, tr(S::CardHistory), counter);
        const ImRect listArea(card.body.r.Min.x, card.body.y, card.body.r.Max.x, card.body.r.Max.y);
        if (history.empty()) {
            emptyState(ui, listArea, Icon::Inbox, tr(S::NoHistoryTitle), tr(S::NoHistoryText));
        } else {
            const ImGuiID listId = ui.id("profile.history");
            // Tastatur: der Verlauf ist ein Tab-Stopp und rollt mit den Pfeiltasten.
            const bool focused = ui.focus.add(listId, false);
            if (focused && !ui.typing()) {
                if (ui.key(ImGuiKey_DownArrow)) scroll_ += row;
                if (ui.key(ImGuiKey_UpArrow)) scroll_ -= row;
                if (ui.key(ImGuiKey_PageDown)) scroll_ += listArea.GetHeight();
                if (ui.key(ImGuiKey_PageUp)) scroll_ -= listArea.GetHeight();
            }
            ScrollArea scroll(ui, listId, listArea, row * static_cast<float>(history.size()), scroll_);
            const ImRect content = scroll.content();
            for (size_t i = 0; i < history.size(); ++i) {
                const ImRect line(content.Min.x, content.Min.y + row * static_cast<float>(i), content.Max.x, content.Min.y + row * static_cast<float>(i + 1));
                if (!scroll.visible(line)) continue;
                if (i > 0) ui.hline(line.Min.x, line.Max.x, line.Min.y, t.hairline);
                ui.textIn(ImRect(line.Min.x, line.Min.y, line.Min.x + ui.px(128), line.Max.y), Align::Left, t.textMuted, Font::MonoSmall, history[i].time);
                ui.textIn(ImRect(line.Min.x + ui.px(136), line.Min.y, line.Min.x + ui.px(300), line.Max.y), Align::Left, t.text, Font::Body, tr(history[i].action));
                ui.textIn(ImRect(line.Min.x + ui.px(308), line.Min.y, line.Max.x, line.Max.y), Align::Left, t.textMuted, Font::Body, history[i].detail);
            }
            if (focused && ui.focus.keyboard()) ui.ring(listArea, ui.px(t.radiusControl));
        }
    }
}

}  // namespace ui
