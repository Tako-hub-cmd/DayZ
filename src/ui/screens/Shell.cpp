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

constexpr int kMaxResults = 8;

int collectResults(const AppState& state, const SearchEntry* out[kMaxResults]) {
    int n = 0;
    if (!state.search[0]) return 0;
    for (const SearchEntry& e : searchIndex()) {
        if (n >= kMaxResults) break;
        if (containsNoCase(tr(e.label), state.search) || containsNoCase(tr(e.group), state.search)) out[n++] = &e;
    }
    return n;
}

void jumpTo(Ui& ui, AppState& state, const SearchEntry& e) {
    // Treffer: in den Tab springen und die Zeile markieren.
    state.tab = e.tab;
    state.group[e.tab] = e.group;
    ui.markId = rowId(e.tab, e.label);
    ui.markTime = ui.time;
    state.search[0] = 0;
    state.searchHighlight = 0;
    ui.edit.id = 0;
    ui.focus.clear();
}

// Flaggen des Sprachumschalters, aus Rechtecken gezeichnet. Die Farben gehören zur Flagge, nicht zum Theme.
void drawFlag(Ui& ui, const ImRect& r, bool german, float strength) {
    const auto ink = [&](ImU32 c) { return Ui::withAlpha(c, strength); };
    const float h = r.GetHeight(), w = r.GetWidth();
    if (german) {
        static const ImU32 bands[3] = {IM_COL32(0x00, 0x00, 0x00, 0xFF), IM_COL32(0xDD, 0x00, 0x00, 0xFF), IM_COL32(0xFF, 0xCE, 0x00, 0xFF)};
        for (int i = 0; i < 3; ++i) {
            const float y0 = r.Min.y + ImFloor(h * static_cast<float>(i) / 3.0f + 0.5f), y1 = r.Min.y + ImFloor(h * static_cast<float>(i + 1) / 3.0f + 0.5f);
            ui.fill(ImRect(r.Min.x, y0, r.Max.x, y1), ink(bands[i]));
        }
    } else {
        // Sieben Streifen statt dreizehn: bei 14 px Höhe bleibt jeder Streifen ganze Pixel hoch.
        const ImU32 red = IM_COL32(0xB2, 0x22, 0x34, 0xFF), white = IM_COL32(0xF2, 0xF2, 0xF2, 0xFF), blue = IM_COL32(0x3C, 0x3B, 0x6E, 0xFF);
        for (int i = 0; i < 7; ++i) {
            const float y0 = r.Min.y + ImFloor(h * static_cast<float>(i) / 7.0f + 0.5f), y1 = r.Min.y + ImFloor(h * static_cast<float>(i + 1) / 7.0f + 0.5f);
            ui.fill(ImRect(r.Min.x, y0, r.Max.x, y1), ink(i % 2 == 0 ? red : white));
        }
        const float cw = ImFloor(w * 0.45f + 0.5f), ch = ImFloor(h * 4.0f / 7.0f + 0.5f);
        ui.fill(ImRect(r.Min.x, r.Min.y, r.Min.x + cw, r.Min.y + ch), ink(blue));
        const float dot = ImMax(1.0f, ui.px(1));
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                const float x = r.Min.x + ImFloor(cw * (static_cast<float>(col) + (row % 2 ? 1.0f : 0.5f)) / 3.5f), y = r.Min.y + ImFloor(ch * (static_cast<float>(row) + 0.5f) / 3.0f - dot * 0.5f + 0.5f);
                ui.fill(ImRect(x, y, x + dot, y + dot), ink(white));
            }
        }
    }
    ui.stroke(r, Ui::withAlpha(ui.t.hairlineActive, strength));
}

// Sprachumschalter: links Englisch, rechts Deutsch. Ein Tab-Stopp; Pfeile wählen, Leertaste/Enter wechselt.
// Lage der hellen Zelle und Unterstrich tragen den Zustand, nicht nur die Deckkraft der Flagge.
constexpr float kLangSwitchWidth = 66.0f;

bool languageSwitch(Ui& ui, const ImRect& r, int& language) {
    const theme::Tokens& t = ui.t;
    const ImGuiID id = ui.id("language");
    const bool focused = ui.focus.add(id, false);
    static const int order[2] = {1, 0};  // Zelle -> Wert in Prefs::language
    static const char* const names[2] = {"English", "Deutsch"};
    int next = language;

    ui.fill(r, t.base, ui.px(t.radiusOuter));
    ui.frame(r, t.hairline);
    const float pad = ui.px(2), cellW = ui.px(30), step = cellW + ui.px(2);
    const float pos = ui.anim(ui.id(9, id), language == 1 ? 0.0f : 1.0f, t.animSlow);
    const float ix = ImFloor(r.Min.x + pad + pos * step);
    const ImRect indicator(ix, r.Min.y + pad, ix + cellW, r.Max.y - pad);
    ui.fill(indicator, t.cardHigh, ui.px(t.radiusOuter) - pad);
    ui.fill(ImRect(ix + ui.px(8), indicator.Max.y - ui.px(2), ix + cellW - ui.px(8), indicator.Max.y), t.accent);

    for (int i = 0; i < 2; ++i) {
        const float x = r.Min.x + pad + static_cast<float>(i) * step;
        const ImRect cell(x, r.Min.y + pad, x + cellW, r.Max.y - pad);
        const ImGuiID cellId = ui.id(i, id);
        const Hit h = ui.hit(cellId, cell, false, false);
        if (h.pressed) ui.focus.set(id, false);
        if (h.clicked) next = order[i];
        ui.tooltip(cellId, h, cell, names[i]);
        const float hov = ui.anim(ui.id(100 + i, id), h.hovered ? 1.0f : 0.0f, t.animFast);
        const float fw = ui.px(22), fh = ui.px(14);
        const float fx = ImFloor(cell.Min.x + (cell.GetWidth() - fw) * 0.5f), fy = ImFloor(cell.Min.y + (cell.GetHeight() - ui.px(2) - fh) * 0.5f);
        drawFlag(ui, ImRect(fx, fy, fx + fw, fy + fh), order[i] == 0, order[i] == language ? 1.0f : 0.45f + 0.35f * hov);
    }

    if (focused && !ui.typing()) {
        if (ui.key(ImGuiKey_LeftArrow, false)) next = 1;
        if (ui.key(ImGuiKey_RightArrow, false)) next = 0;
        if (ui.key(ImGuiKey_Space, false) || ui.key(ImGuiKey_Enter, false) || ui.key(ImGuiKey_KeypadEnter, false)) next = language == 1 ? 0 : 1;
        if (ui.focus.keyboard()) ui.ring(r, ui.px(t.radiusOuter));
    }
    if (next == language) return false;
    language = next;
    return true;
}

}  // namespace

void Shell::searchResults(Ui& ui, AppState& state, const ImRect& field, bool focused) {
    const theme::Tokens& t = ui.t;
    const SearchEntry* results[kMaxResults];
    const int n = collectResults(state, results);
    if (!focused || !state.search[0]) return;
    state.searchHighlight = ImClamp(state.searchHighlight, 0, ImMax(0, n - 1));
    if (ui.key(ImGuiKey_DownArrow)) state.searchHighlight = ImMin(state.searchHighlight + 1, ImMax(0, n - 1));
    if (ui.key(ImGuiKey_UpArrow)) state.searchHighlight = ImMax(state.searchHighlight - 1, 0);

    const float row = ui.px(t.rowHeight), pad = ui.px(4);
    const float w = ImMax(field.GetWidth(), ui.px(340));
    const ImRect popup(field.Max.x - w, field.Max.y + ui.px(4), field.Max.x, field.Max.y + ui.px(4) + pad * 2 + row * static_cast<float>(ImMax(1, n)));
    ui.beginOverlay("##search", popup, false);
    ui.fill(popup, t.cardHigh, ui.px(t.radiusOuter));
    ui.frame(popup, t.hairlineActive);
    const SearchEntry* picked = nullptr;
    if (n == 0) {
        ui.textIn(ImRect(popup.Min.x, popup.Min.y + pad, popup.Max.x, popup.Max.y - pad), Align::Center, t.textMuted, Font::Small, tr(S::NoMatches));
    }
    const ImVec2 delta = ImGui::GetIO().MouseDelta;
    char where[96];
    for (int i = 0; i < n; ++i) {
        const ImRect line(popup.Min.x + pad, popup.Min.y + pad + row * static_cast<float>(i), popup.Max.x - pad, popup.Min.y + pad + row * static_cast<float>(i + 1));
        const Hit h = ui.hit(ui.id(i, ui.id("search.results")), line, false, false);
        if (h.hovered && (delta.x != 0.0f || delta.y != 0.0f)) state.searchHighlight = i;
        if (h.clicked) picked = results[i];
        if (i == state.searchHighlight) ui.fill(line, t.hairline, ui.px(t.radiusControl));
        std::snprintf(where, sizeof(where), "%s > %s", tr(tabDef(results[i]->tab).name), tr(results[i]->group));
        const float ww = ui.measure(Font::MonoSmall, where).x;
        ui.textIn(ImRect(line.Min.x + ui.px(8), line.Min.y, line.Max.x - ww - ui.px(20), line.Max.y), Align::Left, t.text, Font::Body, tr(results[i]->label));
        ui.textIn(ImRect(line.Max.x - ww - ui.px(8), line.Min.y, line.Max.x - ui.px(8) + 1, line.Max.y), Align::Left, t.textMuted, Font::MonoSmall, where);
    }
    ui.endOverlay();
    if (n > 0 && (ui.key(ImGuiKey_Enter, false) || ui.key(ImGuiKey_KeypadEnter, false))) picked = results[state.searchHighlight];
    if (picked) jumpTo(ui, state, *picked);
}

void Shell::topbar(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    ui.fill(r, t.card, ui.px(t.radiusOuter));
    ui.frame(r, t.hairline);
    const float midY = ImFloor((r.Min.y + r.Max.y) * 0.5f);

    // Breadcrumb spiegelt den aktiven Tab: oben das Modul, unten "Modul > Gruppe".
    const TabDef& def = tabDef(state.tab);
    if (state.group[state.tab] == S::Empty) state.group[state.tab] = def.cardCount > 0 ? def.cards[0].group : S::GroupSlots;
    const float x = r.Min.x + ui.px(16);
    char crumb[96];
    std::snprintf(crumb, sizeof(crumb), "%s > %s", tr(def.name), tr(state.group[state.tab]));
    const float nameW = ui.measure(Font::Title, tr(def.name)).x;
    ui.textIn(ImRect(x, r.Min.y + ui.px(11), x + ui.px(160), r.Min.y + ui.px(27)), Align::Left, t.text, Font::Title, tr(def.name));
    ui.textIn(ImRect(x, r.Min.y + ui.px(30), x + ui.px(160), r.Min.y + ui.px(44)), Align::Left, t.textMuted, Font::MonoSmall, crumb);
    if (state.dirty) {
        // Ungespeicherte Änderungen: kleines Warnquadrat hinter dem Modulnamen.
        const ImRect mark(x + nameW + ui.px(8), r.Min.y + ui.px(16), x + nameW + ui.px(14), r.Min.y + ui.px(22));
        ui.fill(mark, t.warning);
        Hit hm;
        hm.hovered = ui.hovering(ImRect(mark.Min.x - ui.px(4), mark.Min.y - ui.px(4), mark.Max.x + ui.px(4), mark.Max.y + ui.px(4)));
        ui.tooltip(ui.id("dirty"), hm, mark, tr(S::Unsaved));
    }

    // Sechs Icon-Tabs, 1:1 zu den Tabs.
    Icon icons[kTabCount];
    const char* tips[kTabCount];
    for (int i = 0; i < kTabCount; ++i) {
        icons[i] = tabDef(i).icon;
        tips[i] = tr(tabDef(i).name);
    }
    const ImVec2 pill = IconTabs::size(ui, kTabCount);
    const float pillX = x + ui.px(176), pillY = ImFloor(r.Min.y + (r.GetHeight() - pill.y) * 0.5f);
    IconTabs(ui, ui.id("tabs")).draw(ImRect(pillX, pillY, pillX + pill.x, pillY + pill.y), icons, tips, state.tab);

    // Ganz rechts: Avatar, darunter das Rollen-Badge.
    const data::Profile profile = state.data->profile();
    const S roleName = profile.role == data::Role::Admin ? S::RoleAdmin : (profile.role == data::Role::Moderator ? S::RoleModerator : S::RoleUser);
    const float cx = r.Max.x - ui.px(16) - ui.px(24);
    const ImRect area(cx - ui.px(24), r.Min.y + ui.px(6), cx + ui.px(24), r.Max.y - ui.px(6));
    const ImGuiID avatarId = ui.id("avatar");

    // Suchfeld über alle Tabs.
    const ImGuiID searchId = ui.id("search");
    // Sprachumschalter zwischen Suche und Avatar.
    const ImRect lang(area.Min.x - ui.px(12) - ui.px(kLangSwitchWidth), midY - ui.px(13), area.Min.x - ui.px(12), midY + ui.px(13));
    const ImRect field(lang.Min.x - ui.px(12) - ui.px(220), midY - ui.px(14), lang.Min.x - ui.px(12), midY + ui.px(14));

    // Globale Distanz: Regler mit Kerben, Zahlenfeld mit Einheit. 50-1200 m, Rastung 10.
    {
        const float fieldW = ui.px(72);
        const ImRect number(field.Min.x - ui.px(20) - fieldW, midY - ui.px(11), field.Min.x - ui.px(20), midY + ui.px(11));
        const float labelW = ui.measure(Font::Small, tr(S::Distance)).x;
        const float left = pillX + pill.x + ui.px(24) + labelW + ui.px(10);
        const float sliderW = ImClamp(number.Min.x - ui.px(8) - left, ui.px(120), ui.px(320));
        const ImRect track(number.Min.x - ui.px(8) - sliderW, midY - ui.px(11), number.Min.x - ui.px(8), midY + ui.px(11));
        ui.textIn(ImRect(track.Min.x - ui.px(10) - labelW, r.Min.y, track.Min.x - ui.px(10) + 1, r.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::Distance));
        const ImGuiID distId = ui.id("distance");
        bool changed = Slider(ui, distId).range(50.0f, 1200.0f, 10.0f).notches(50.0f, 200.0f).compact().tip(tr(S::DistanceTip)).draw(track, state.profile.distance);
        changed |= NumberField(ui, ui.id(2, distId)).range(50.0f, 1200.0f, 10.0f).unit("m").tip(tr(S::NumberTip)).draw(number, state.profile.distance);
        if (changed) state.dirty = true;
    }

    TextField search(ui, searchId);
    if (search.search().placeholder(tr(S::SearchSettings)).tip(tr(S::SearchShortcut)).draw(field, state.search, static_cast<int>(sizeof(state.search)))) state.searchHighlight = 0;
    const bool searchFocused = ui.focus.has(searchId);
    // Esc im Suchfeld leert zuerst den Text.
    if (searchFocused && state.search[0] && ui.layers.open(ui.id("search.layer"))) {
        state.search[0] = 0;
        ui.edit.id = 0;
    }
    searchResults(ui, state, field, searchFocused);

    if (languageSwitch(ui, lang, state.prefs.language)) state.services->prefsChanged();

    const Hit h = ui.hit(avatarId, area);
    ui.tooltip(avatarId, h, area, profile.name);
    if (h.activated) state.tab = static_cast<int>(Tab::Config);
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

void Shell::hotkeys(Ui& ui, AppState& state) {
    const ImGuiIO& io = ImGui::GetIO();
    const ImGuiID searchId = ui.id("search");
    if (io.KeyCtrl && ui.key(ImGuiKey_K, false)) ui.focus.set(searchId, true);
    if (ui.typing() || ui.layers.any() || config_.capturing() || io.KeyCtrl || io.KeyAlt) return;
    for (int i = 0; i < cfg::kHotkeys; ++i) {
        const ImGuiKey key = keyFromName(state.prefs.hotkeys[i].c_str());
        if (key == ImGuiKey_None || !ImGui::IsKeyPressed(key, false)) continue;
        switch (i) {
            case 0: ui.focus.set(searchId, true); break;
            case 1: state.tab = (state.tab + 1) % kTabCount; break;
            case 2: state.tab = (state.tab + kTabCount - 1) % kTabCount; break;
            default:
                state.prefs.reduceMotion = !state.prefs.reduceMotion;
                state.services->prefsChanged();
                break;
        }
    }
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
    const float x = ImFloor((display.x - w) * 0.5f), y = display.y - ui.px(32) - h + ImFloor((1.0f - a) * ui.px(8));
    const ImRect r(x, y, x + w, y + h);
    ImDrawList* saved = ui.dl;
    ui.dl = ImGui::GetForegroundDrawList();
    const float alpha = ui.alpha;
    ui.alpha *= a;
    ui.fill(r, t.cardHigh, ui.px(t.radiusOuter));
    ui.frame(r, state.notice.ok ? t.hairlineActive : t.warning);
    ui.icon(state.notice.ok ? Icon::Check : Icon::Warning, ImRect(r.Min.x + ui.px(8), r.Min.y, r.Min.x + ui.px(32), r.Max.y), state.notice.ok ? t.success : t.warning, 14);
    ui.textIn(ImRect(r.Min.x + ui.px(36), r.Min.y, r.Max.x - ui.px(12), r.Max.y), Align::Left, t.text, Font::Body, line);
    ui.alpha = alpha;
    ui.dl = saved;
}

void Shell::draw(Ui& ui, AppState& state) {
    const theme::Tokens& t = ui.t;
    const ImVec2 display = ImGui::GetIO().DisplaySize;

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
    hotkeys(ui, state);

    const float margin = ui.px(24), pad = ui.px(t.cardPadding), gap = ui.px(t.gap);
    const float width = ImMin(display.x - margin * 2, ui.px(1872));
    const float left = ImFloor((display.x - width) * 0.5f);
    topbar(ui, state, ImRect(left, ui.px(16), left + width, ui.px(16) + ui.px(56)));

    // Große Karte bis zum unteren Fensterrand: links das Raster, rechts das Panel.
    const ImRect card(left, ui.px(88), left + width, display.y - ui.px(16));
    ui.fill(card, t.card, ui.px(t.radiusOuter));
    ui.frame(card, t.hairline);
    const ImRect body(card.Min.x + pad, card.Min.y + pad, card.Max.x - pad, card.Max.y - pad);
    const float panelW = ImClamp(ImFloor(body.GetWidth() * 0.31f), ui.px(360), ui.px(520));
    const ImRect grid(body.Min.x, body.Min.y, body.Max.x - panelW - gap, body.Max.y);
    const ImRect panel(body.Max.x - panelW, body.Min.y, body.Max.x, body.Max.y);

    if (state.tab == static_cast<int>(Tab::Config))
        config_.draw(ui, state, grid);
    else
        drawOptionCards(ui, state, grid);
    preview_.draw(ui, state, panel);
    notice(ui, state, display);

    // Esc ohne offene Ebene löst den Tastaturfokus.
    if (ui.layers.escUnhandled()) ui.focus.clear();
    ImGui::End();

    // Korn über allem, aus derselben Atlas-Textur.
    if (state.prefs.grain) ui.fx.grain(ImGui::GetForegroundDrawList(), ImVec2(0, 0), display, t.grainOpacity);
}

}  // namespace ui
