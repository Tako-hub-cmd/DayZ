#include <cstdio>

#include "ui/screens/Screens.h"

namespace ui {

void SystemScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::Prefs& p = state.prefs;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const float colW = ImFloor((area.GetWidth() - gap) * 0.5f);
    bool changed = false;

    const float h1 = Card::height(ui, row * 6);
    {
        Card card(ui, ImRect(area.Min.x, area.Min.y, area.Min.x + colW, area.Min.y + h1), tr(S::CardAppearance));
        Column& c = card.body;
        const char* languages[2] = {"Deutsch", "English"};
        const char* scales[4] = {tr(S::ScaleAuto), "100 %", "125 %", "150 %"};
        changed |= dropdownRow(ui, c, ui.id("sys.language"), tr(S::Language), languages, p.language);
        changed |= dropdownRow(ui, c, ui.id("sys.scale"), tr(S::Scaling), scales, p.scale);
        changed |= toggleRow(ui, c, ui.id("sys.contrast"), tr(S::HighContrast), p.highContrast);
        changed |= toggleRow(ui, c, ui.id("sys.motion"), tr(S::ReduceMotion), p.reduceMotion, false, tr(S::ReduceMotionHint));
        changed |= toggleRow(ui, c, ui.id("sys.grain"), tr(S::Grain), p.grain, p.highContrast);
        const Row r = formRow(ui, c, tr(S::ThemeFile), false, "F5");
        const float bw = Button::width(ui, tr(S::Reload), true);
        if (Button(ui, ui.id("sys.reload")).icon(Icon::Refresh).draw(r.control(bw, ui.px(22)), tr(S::Reload)) || ui.key(ImGuiKey_F5, false)) state.services->reloadTheme();
    }
    {
        Card card(ui, ImRect(area.Min.x + colW + gap, area.Min.y, area.Max.x, area.Min.y + h1), tr(S::CardRenderer));
        Column& c = card.body;
        const char* backends[2] = {"Direct3D 11", "Direct3D 12"};
        changed |= dropdownRow(ui, c, ui.id("sys.backend"), tr(S::Backend), backends, p.backend);
        changed |= numberRow(ui, c, ui.id("sys.fps"), tr(S::FrameLimit), p.fpsLimit, 30.0f, 240.0f, 10.0f, "fps", 0);
        char text[64];
        valueRow(ui, c, tr(S::Adapter), state.services->adapterName(), false);
        valueRow(ui, c, tr(S::RenderMode), tr(state.services->softwareRenderer() ? S::ModeSoftware : S::ModeHardware), false, state.services->softwareRenderer() ? t.warning : 0);
        std::snprintf(text, sizeof(text), "%.1f ms", static_cast<double>(state.services->frameMs()));
        valueRow(ui, c, tr(S::FrameTime), text, true, state.services->frameMs() > 16.0f ? t.warning : 0);
        std::snprintf(text, sizeof(text), "%.0f %%", static_cast<double>(ui.s * 100.0f));
        valueRow(ui, c, tr(S::ActiveScale), text, true);
    }
    {
        const float y = area.Min.y + h1 + gap;
        const S keys[][2] = {{S::KeyTab, S::KeyTabText},   {S::KeySpace, S::KeySpaceText}, {S::KeyArrows, S::KeyArrowsText},
                             {S::KeyEsc, S::KeyEscText},   {S::KeySearch, S::KeySearchText}, {S::KeyTheme, S::KeyThemeText}};
        const int n = static_cast<int>(sizeof(keys) / sizeof(keys[0]));
        Card card(ui, ImRect(area.Min.x, y, area.Max.x, ImMin(area.Max.y, y + Card::height(ui, row * static_cast<float>(n)))), tr(S::CardKeyboard));
        for (int i = 0; i < n; ++i) valueRow(ui, card.body, tr(keys[i][1]), tr(keys[i][0]), true);
    }
    if (changed) state.services->prefsChanged();
}

void AlertsScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const std::span<const data::Alert> alerts = state.data->alerts();
    Card card(ui, area, tr(S::CardAlerts));
    const ImRect body(card.body.r.Min.x, card.body.y, card.body.r.Max.x, card.body.r.Max.y);
    if (alerts.empty()) {
        // Leerzustand: Icon, Titel und ein Satz, mittig in der Fläche.
        emptyState(ui, body, Icon::Warning, tr(S::NoAlertsTitle), tr(S::NoAlertsText));
        return;
    }
    const float row = ui.px(t.rowHeight);
    for (size_t i = 0; i < alerts.size() && card.body.remaining() >= row; ++i) {
        const ImRect line = card.body.take(row);
        if (i > 0) ui.hline(line.Min.x, line.Max.x, line.Min.y, t.hairline);
        ui.textIn(ImRect(line.Min.x, line.Min.y, line.Min.x + ui.px(128), line.Max.y), Align::Left, t.textMuted, Font::MonoSmall, alerts[i].time);
        ui.textIn(ImRect(line.Min.x + ui.px(136), line.Min.y, line.Max.x, line.Max.y), Align::Left, t.text, Font::Body, alerts[i].text);
    }
}

void LootScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const std::span<const data::LootItem> items = state.data->lootItems();
    const std::span<const data::LootCategory> cats = state.data->lootCategories();
    const float row = ui.px(t.rowHeight);

    // Treffer sammeln: festes Feld, keine Allokation.
    constexpr int kMax = 512;
    int map[kMax];
    int n = 0;
    for (size_t i = 0; i < items.size() && n < kMax; ++i)
        if (matchesFilter(items[i].name, search_)) map[n++] = static_cast<int>(i);

    char counter[32];
    std::snprintf(counter, sizeof(counter), "%d / %d", n, static_cast<int>(items.size()));
    Card card(ui, area, tr(S::CardLootList), counter);
    Column& c = card.body;
    const ImRect bar = c.take(row);
    if (TextField(ui, ui.id("loot.search")).search().placeholder(tr(S::SearchLoot)).draw(ImRect(bar.Min.x, bar.Min.y, bar.Min.x + ui.px(280), bar.Max.y), search_, static_cast<int>(sizeof(search_)))) scroll_ = 0;
    c.space(ui.px(8));

    const ImRect head = c.take(row);
    const float xDist = head.Max.x - ui.px(120), xTier = xDist - ui.px(80), xCat = xTier - ui.px(180);
    ui.textIn(ImRect(head.Min.x, head.Min.y, xCat, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColName));
    ui.textIn(ImRect(xCat, head.Min.y, xTier, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColCategory));
    ui.textIn(ImRect(xTier, head.Min.y, xDist, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColTier));
    ui.textIn(ImRect(xDist, head.Min.y, head.Max.x - ui.px(16), head.Max.y), Align::Right, t.textMuted, Font::Small, tr(S::Distance));
    ui.hline(head.Min.x, head.Max.x, head.Max.y - ui.px(1), t.hairline);

    const ImRect listArea(c.r.Min.x, c.y, c.r.Max.x, c.r.Max.y);
    if (n == 0) {
        emptyState(ui, listArea, Icon::Search, tr(S::NoMatches), tr(S::NoMatchesText));
        return;
    }
    const ImGuiID listId = ui.id("loot.list");
    const bool focused = ui.focus.add(listId, false);
    if (focused && !ui.typing()) {
        if (ui.key(ImGuiKey_DownArrow)) scroll_ += row;
        if (ui.key(ImGuiKey_UpArrow)) scroll_ -= row;
        if (ui.key(ImGuiKey_PageDown)) scroll_ += listArea.GetHeight();
        if (ui.key(ImGuiKey_PageUp)) scroll_ -= listArea.GetHeight();
        if (ui.key(ImGuiKey_Home, false)) scroll_ = 0;
        if (ui.key(ImGuiKey_End, false)) scroll_ = row * static_cast<float>(n);
    }
    ScrollArea scroll(ui, listId, listArea, row * static_cast<float>(n), scroll_);
    const ImRect content = scroll.content();
    char text[32];
    for (int i = 0; i < n; ++i) {
        const ImRect line(content.Min.x, content.Min.y + row * static_cast<float>(i), content.Max.x, content.Min.y + row * static_cast<float>(i + 1));
        if (!scroll.visible(line)) continue;
        const data::LootItem& it = items[static_cast<size_t>(map[i])];
        if (ui.hovering(line)) ui.fill(line, t.cardHigh);
        if (i > 0) ui.hline(line.Min.x, line.Max.x, line.Min.y, t.hairline);
        ui.textIn(ImRect(line.Min.x, line.Min.y, xCat - ui.px(8), line.Max.y), Align::Left, t.text, Font::Body, it.name);
        const char* cat = it.category >= 0 && static_cast<size_t>(it.category) < cats.size() ? tr(cats[static_cast<size_t>(it.category)].name) : "";
        ui.textIn(ImRect(xCat, line.Min.y, xTier, line.Max.y), Align::Left, t.textMuted, Font::Body, cat);
        std::snprintf(text, sizeof(text), "T%d", it.tier);
        ui.textIn(ImRect(xTier, line.Min.y, xDist, line.Max.y), Align::Left, t.text, Font::Mono, text);
        std::snprintf(text, sizeof(text), "%.0f m", static_cast<double>(it.distanceM));
        ui.textIn(ImRect(xDist, line.Min.y, line.Max.x - ui.px(16) + (content.Max.x < listArea.Max.x ? ui.px(12) : 0.0f), line.Max.y), Align::Right, t.text, Font::Mono, text);
    }
    if (focused && ui.focus.keyboard()) ui.ring(listArea, ui.px(t.radiusControl));
}

}  // namespace ui
