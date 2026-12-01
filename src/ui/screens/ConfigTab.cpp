#include <cstdio>
#include <cstring>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

constexpr int kConfigTab = static_cast<int>(Tab::Config);

S statusText(cfg::LoadStatus s) {
    switch (s) {
        case cfg::LoadStatus::Ok: return S::SlotValid;
        case cfg::LoadStatus::Migrated: return S::SlotOld;
        case cfg::LoadStatus::TooNew: return S::SlotTooNew;
        case cfg::LoadStatus::NotFound: return S::SlotMissing;
        default: return S::SlotBroken;
    }
}

// Von der Suche angesprungene Schaltfläche: Rahmen in Textfarbe, klingt nach 2,5 s ab.
void markButton(Ui& ui, S label, const ImRect& r) {
    if (ui.markId != rowId(kConfigTab, label)) return;
    const float a = ImSaturate(static_cast<float>(2.5 - (ui.time - ui.markTime)) / 0.6f);
    if (a > 0.01f) ui.stroke(ImRect(r.Min.x - ui.px(3), r.Min.y - ui.px(3), r.Max.x + ui.px(3), r.Max.y + ui.px(3)), Ui::withAlpha(ui.t.accent, a), ui.px(ui.t.radiusControl) + ui.px(3), ui.px(2));
}

}  // namespace

ImGuiKey keyFromName(const char* name) {
    for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
        if (std::strcmp(ImGui::GetKeyName(static_cast<ImGuiKey>(k)), name) == 0) return static_cast<ImGuiKey>(k);
    return ImGuiKey_None;
}

void ConfigTab::openNameModal(NameMode mode, const char* initial) {
    nameMode_ = mode;
    nameOpen_ = true;
    nameFocus_ = true;
    nameInvalid_ = false;
    std::snprintf(name_, sizeof(name_), "%s", initial);
}

void ConfigTab::report(AppState& state, Ui& ui, const cfg::LoadResult& r, core::S okText, const std::string& name) {
    char detail[96];
    switch (r.status) {
        case cfg::LoadStatus::Ok:
            state.notify(okText, true, name.c_str(), ui.time);
            break;
        case cfg::LoadStatus::Migrated:
            std::snprintf(detail, sizeof(detail), "%s  v%d \xE2\x86\x92 v%d", name.c_str(), r.fromVersion, cfg::kSchemaVersion);
            state.notify(S::NoticeMigrated, true, detail, ui.time);
            break;
        case cfg::LoadStatus::Corrupt:
            state.notify(S::NoticeCorrupt, false, name.c_str(), ui.time);
            break;
        case cfg::LoadStatus::Invalid:
            std::snprintf(detail, sizeof(detail), "%s  (%s)", name.c_str(), r.detail.c_str());
            state.notify(S::NoticeInvalid, false, detail, ui.time);
            break;
        case cfg::LoadStatus::TooNew:
            state.notify(S::NoticeTooNew, false, name.c_str(), ui.time);
            break;
        case cfg::LoadStatus::NotFound:
            state.notify(S::NoticeFileError, false, name.c_str(), ui.time);
            break;
    }
}

void ConfigTab::slots(Ui& ui, AppState& state, const ImRect& r, Action& action) {
    const theme::Tokens& t = ui.t;
    const std::vector<cfg::SlotInfo>& list = state.slots->slots();
    const int count = static_cast<int>(list.size());
    int& selected = state.selectedSlot;
    selected = count > 0 ? ImClamp(selected, 0, count - 1) : 0;
    const cfg::SlotInfo* sel = count > 0 ? &list[static_cast<size_t>(selected)] : nullptr;
    const bool usable = sel && (sel->status == cfg::LoadStatus::Ok || sel->status == cfg::LoadStatus::Migrated);
    const float row = ui.px(t.rowHeight), gap = ui.px(8);
    if (ui.hovering(r)) state.group[kConfigTab] = S::GroupSlots;

    char counter[16];
    std::snprintf(counter, sizeof(counter), "%d", count);
    Card card(ui, r, tr(S::CardSlots), counter);
    Column& c = card.body;
    c.space(gap);

    // Aktionen: oben neu anlegen, importieren, exportieren; darunter die Aktionen für den gewählten Slot.
    {
        const ImRect line = c.take(row);
        const float third = ImFloor((line.GetWidth() - gap * 2) / 4.0f);
        const ImRect a(line.Min.x, line.Min.y, line.Max.x - (third + gap) * 2, line.Max.y);
        const ImRect b(a.Max.x + gap, line.Min.y, a.Max.x + gap + third, line.Max.y);
        const ImRect d(b.Max.x + gap, line.Min.y, line.Max.x, line.Max.y);
        if (Button(ui, ui.id("cfg.new")).kind(Button::Kind::Primary).icon(Icon::Plus).draw(a, tr(S::SaveAsNew))) openNameModal(NameMode::Create, "");
        if (Button(ui, ui.id("cfg.import")).icon(Icon::Import).draw(b, tr(S::Import))) action = Action::Import;
        if (Button(ui, ui.id("cfg.export")).icon(Icon::Export).disabled(!usable).draw(d, tr(S::Export))) action = Action::Export;
        markButton(ui, S::SaveAsNew, a);
    }
    c.space(gap);
    {
        const ImRect line = c.take(row);
        const float w = ImFloor((line.GetWidth() - gap * 4) / 5.0f);
        auto cell = [&](int i) { return ImRect(line.Min.x + static_cast<float>(i) * (w + gap), line.Min.y, i == 4 ? line.Max.x : line.Min.x + static_cast<float>(i) * (w + gap) + w, line.Max.y); };
        if (Button(ui, ui.id("cfg.save")).icon(Icon::Save).disabled(!sel).tip(tr(S::SaveTip)).draw(cell(0), tr(S::Save))) action = Action::Save;
        if (Button(ui, ui.id("cfg.load")).icon(Icon::Folder).disabled(!usable).draw(cell(1), tr(S::Load))) action = Action::Load;
        if (Button(ui, ui.id("cfg.rename")).icon(Icon::Pencil).disabled(!sel).draw(cell(2), tr(S::Rename))) openNameModal(NameMode::Rename, sel->name.c_str());
        if (Button(ui, ui.id("cfg.duplicate")).icon(Icon::Copy).disabled(!usable).draw(cell(3), tr(S::Duplicate))) action = Action::Duplicate;
        if (Button(ui, ui.id("cfg.delete")).kind(Button::Kind::Danger).icon(Icon::Trash).disabled(!sel).draw(cell(4), tr(S::Delete))) deleteOpen_ = true;
        markButton(ui, S::Load, cell(1));
        markButton(ui, S::Rename, cell(2));
        markButton(ui, S::Duplicate, cell(3));
        markButton(ui, S::Delete, cell(4));
    }
    c.space(gap);

    const float colDate = ui.px(140), colVer = ui.px(56), colStatus = ui.px(120);
    const ImRect head = c.take(row);
    const float xStatus = head.Max.x - colStatus, xVer = xStatus - colVer, xDate = xVer - colDate;
    ui.hline(head.Min.x, head.Max.x, head.Min.y, t.hairline);
    ui.textIn(ImRect(head.Min.x + ui.px(20), head.Min.y, xDate, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColName));
    ui.textIn(ImRect(xDate, head.Min.y, xVer, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColModified));
    ui.textIn(ImRect(xVer, head.Min.y, xStatus, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColSchema));
    ui.textIn(ImRect(xStatus, head.Min.y, head.Max.x, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColStatus));
    ui.hline(head.Min.x, head.Max.x, head.Max.y - ui.px(1), t.hairline);

    const ImRect listArea(c.r.Min.x, c.y, c.r.Max.x, c.r.Max.y);
    if (count == 0) {
        emptyState(ui, listArea, Icon::Inbox, tr(S::NoSlotsTitle), tr(S::NoSlotsText));
        return;
    }
    // Die Liste ist ein Tab-Stopp: Pfeile wählen, Enter lädt, Entf löscht, F2 benennt um.
    const ImGuiID listId = ui.id("cfg.list");
    const bool focused = ui.focus.add(listId, false);
    bool reveal = false;
    if (focused && !ui.typing() && !ui.layers.any()) {
        if (ui.key(ImGuiKey_DownArrow)) {
            selected = ImMin(selected + 1, count - 1);
            reveal = true;
        }
        if (ui.key(ImGuiKey_UpArrow)) {
            selected = ImMax(selected - 1, 0);
            reveal = true;
        }
        if (ui.key(ImGuiKey_Delete, false)) deleteOpen_ = true;
        if (ui.key(ImGuiKey_F2, false)) openNameModal(NameMode::Rename, list[static_cast<size_t>(selected)].name.c_str());
        if ((ui.key(ImGuiKey_Enter, false) || ui.key(ImGuiKey_KeypadEnter, false)) && usable) action = Action::Load;
    }
    ScrollArea scroll(ui, listId, listArea, static_cast<float>(count) * row, scroll_);
    const ImRect content = scroll.content();
    for (int i = 0; i < count; ++i) {
        const cfg::SlotInfo& s = list[static_cast<size_t>(i)];
        const ImRect line(content.Min.x, content.Min.y + static_cast<float>(i) * row, content.Max.x, content.Min.y + static_cast<float>(i + 1) * row);
        if (i == selected && reveal) scroll.reveal(line);
        if (!scroll.visible(line)) continue;
        const Hit h = ui.hit(ui.id(i, listId), line, false, false);
        if (h.pressed) {
            selected = i;
            ui.focus.set(listId, false);
        }
        const bool isSel = i == selected;
        if (isSel || h.hovered) ui.fill(line, Ui::withAlpha(t.cardHigh, isSel ? 1.0f : 0.6f));
        if (isSel) ui.fill(ImRect(line.Min.x, line.Min.y, line.Min.x + ui.px(2), line.Max.y), t.accent);
        // Marke: gefülltes Quadrat = geladener Slot, hohles = nicht geladen.
        const float m = ui.px(6), mx = line.Min.x + ui.px(8), my = ImFloor(line.Min.y + (row - m) * 0.5f);
        const bool active = s.name == state.prefs.activeSlot;
        if (active) ui.fill(ImRect(mx, my, mx + m, my + m), t.accent);
        ui.stroke(ImRect(mx, my, mx + m, my + m), active ? t.accent : t.textMuted);
        char ver[16];
        std::snprintf(ver, sizeof(ver), "v%d", s.version);
        ui.textIn(ImRect(line.Min.x + ui.px(20), line.Min.y, xDate - ui.px(8), line.Max.y), Align::Left, t.text, Font::Body, s.name.c_str());
        ui.textIn(ImRect(xDate, line.Min.y, xVer, line.Max.y), Align::Left, isSel ? t.text : t.textMuted, Font::MonoSmall, s.modified.c_str());
        ui.textIn(ImRect(xVer, line.Min.y, xStatus, line.Max.y), Align::Left, isSel ? t.text : t.textMuted, Font::MonoSmall, s.status == cfg::LoadStatus::Corrupt ? "\xE2\x80\x93" : ver);
        ui.textIn(ImRect(xStatus, line.Min.y, line.Max.x, line.Max.y), Align::Left, s.status != cfg::LoadStatus::Ok ? t.warning : (isSel ? t.text : t.textMuted), Font::Small, tr(statusText(s.status)));
    }
    if (focused && ui.focus.keyboard()) ui.ring(listArea, ui.px(t.radiusControl));
}

void ConfigTab::settings(Ui& ui, AppState& state, const ImRect& r) {
    const theme::Tokens& t = ui.t;
    cfg::Prefs& p = state.prefs;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    bool changed = false;

    // ---- Profilblock
    const std::span<const data::Stat> stats = state.data->stats();
    const int statRows = static_cast<int>(ImMin(stats.size(), static_cast<size_t>(3)));
    const float h1 = Card::height(ui, ui.px(56) + row * static_cast<float>(statRows));
    {
        const ImRect rect(r.Min.x, r.Min.y, r.Max.x, r.Min.y + h1);
        if (ui.hovering(rect)) state.group[kConfigTab] = S::GroupProfile;
        Card card(ui, rect, tr(S::CardProfile));
        const data::Profile who = state.data->profile();
        const ImRect block = card.body.take(ui.px(56));
        const ImVec2 centre(block.Min.x + ui.px(20), ImFloor((block.Min.y + block.Max.y) * 0.5f));
        ui.dl->AddCircleFilled(centre, ui.px(20), ui.col(t.cardHigh), 48);
        ui.dl->AddCircle(centre, ui.px(20) - 0.5f, ui.col(t.hairlineActive), 48, ImMax(1.0f, ui.px(1)));
        ui.textIn(ImRect(centre.x - ui.px(20), centre.y - ui.px(20), centre.x + ui.px(20), centre.y + ui.px(20)), Align::Center, t.text, Font::Title, who.initials);
        const float x = block.Min.x + ui.px(52);
        ui.textIn(ImRect(x, block.Min.y + ui.px(10), block.Max.x - ui.px(72), block.Min.y + ui.px(28)), Align::Left, t.text, Font::Title, who.name);
        char id[48];
        std::snprintf(id, sizeof(id), "ID %s", who.id);
        ui.textIn(ImRect(x, block.Min.y + ui.px(30), block.Max.x - ui.px(72), block.Min.y + ui.px(46)), Align::Left, t.textMuted, Font::MonoSmall, id);
        const S role = who.role == data::Role::Admin ? S::RoleAdmin : (who.role == data::Role::Moderator ? S::RoleModerator : S::RoleUser);
        const float bw = ui.measure(Font::Small, tr(role)).x + ui.px(16);
        const ImRect badge(block.Max.x - bw, centre.y - ui.px(9), block.Max.x, centre.y + ui.px(9));
        ui.frameCtl(badge, t.hairlineActive);
        ui.textIn(badge, Align::Center, t.text, Font::Small, tr(role));
        card.body.rows = 1;
        for (int i = 0; i < statRows; ++i) valueRow(ui, card.body, tr(stats[static_cast<size_t>(i)].label), stats[static_cast<size_t>(i)].value, true);
    }

    // ---- Einstellungen
    const float y2 = r.Min.y + h1 + gap, h2 = Card::height(ui, row * 7);
    {
        const ImRect rect(r.Min.x, y2, r.Max.x, y2 + h2);
        if (ui.hovering(rect)) state.group[kConfigTab] = S::GroupSettings;
        Card card(ui, rect, tr(S::CardSettings));
        Column& c = card.body;
        const char* languages[2] = {"Deutsch", "English"};
        const char* scales[4] = {tr(S::ScaleAuto), "100 %", "125 %", "150 %"};
        const char* backends[2] = {"Direct3D 11", "Direct3D 12"};
        RowOpts motion;
        motion.hint = tr(S::ReduceMotionHint);
        RowOpts grain;
        grain.disabled = p.highContrast;
        changed |= dropdownRow(ui, c, rowId(kConfigTab, S::Language), tr(S::Language), languages, p.language);
        changed |= dropdownRow(ui, c, rowId(kConfigTab, S::Scaling), tr(S::Scaling), scales, p.scale);
        changed |= toggleRow(ui, c, rowId(kConfigTab, S::ReduceMotion), tr(S::ReduceMotion), p.reduceMotion, motion);
        changed |= toggleRow(ui, c, rowId(kConfigTab, S::HighContrast), tr(S::HighContrast), p.highContrast);
        changed |= toggleRow(ui, c, rowId(kConfigTab, S::Grain), tr(S::Grain), p.grain, grain);
        changed |= dropdownRow(ui, c, rowId(kConfigTab, S::Backend), tr(S::Backend), backends, p.backend);
        changed |= numberRow(ui, c, rowId(kConfigTab, S::FrameLimit), tr(S::FrameLimit), p.fpsLimit, 30.0f, 240.0f, 10.0f, "fps", 0);
    }

    // ---- Hotkeys: Klick oder Enter, dann die neue Taste drücken. Esc bricht ab.
    {
        const ImRect rect(r.Min.x, y2 + h2 + gap, r.Max.x, r.Max.y);
        if (ui.hovering(rect)) state.group[kConfigTab] = S::GroupHotkeys;
        Card card(ui, rect, tr(S::CardHotkeys));
        Column& c = card.body;
        static const S labels[cfg::kHotkeys] = {S::HotkeySearch, S::HotkeyNext, S::HotkeyPrev, S::HotkeyMotion};
        for (int i = 0; i < cfg::kHotkeys; ++i) {
            const ImGuiID id = rowId(kConfigTab, labels[i]);
            const Row line = formRow(ui, c, id, tr(labels[i]));
            const bool active = capture_ == i;
            const ImRect field = line.control(ui.px(120), ui.px(22));
            if (Button(ui, id).draw(field, active ? tr(S::PressKey) : p.hotkeys[i].c_str()) && !active) {
                capture_ = i;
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
                break;
            }
        }
        if (c.remaining() >= ui.px(40)) {
            char text[96];
            std::snprintf(text, sizeof(text), "%s \xC2\xB7 %s \xC2\xB7 %.1f ms", state.services->adapterName(), tr(state.services->softwareRenderer() ? S::ModeSoftware : S::ModeHardware),
                          static_cast<double>(state.services->frameMs()));
            ui.textIn(ImRect(c.r.Min.x, c.r.Max.y - ui.px(20), c.r.Max.x, c.r.Max.y), Align::Left, t.textMuted, Font::Small, text);
        }
    }
    if (changed) state.services->prefsChanged();
}

void ConfigTab::modals(Ui& ui, AppState& state) {
    const theme::Tokens& t = ui.t;
    cfg::SlotStore& store = *state.slots;
    const std::vector<cfg::SlotInfo>& list = store.slots();
    const bool hasSel = !list.empty() && state.selectedSlot < static_cast<int>(list.size());
    const float row = ui.px(t.rowHeight);

    // Löschen wird immer bestätigt.
    Modal del(ui, ui.id("cfg.deleteModal"));
    if (!hasSel) deleteOpen_ = false;
    if (del.begin(deleteOpen_, tr(S::DeleteTitle), ImVec2(400, 176))) {
        const ImRect c = del.content();
        const std::string name = list[static_cast<size_t>(state.selectedSlot)].name;
        char line[128];
        std::snprintf(line, sizeof(line), "\xE2\x80\x9E%s\xE2\x80\x9C", name.c_str());
        ui.textIn(ImRect(c.Min.x, c.Min.y, c.Max.x, c.Min.y + ui.px(18)), Align::Left, t.text, Font::Title, line);
        ui.textIn(ImRect(c.Min.x, c.Min.y + ui.px(22), c.Max.x, c.Min.y + ui.px(40)), Align::Left, t.textMuted, Font::Body, tr(S::DeleteText));
        const float bw = ui.px(120);
        const ImRect cancel(c.Max.x - bw * 2 - ui.px(8), c.Max.y - row, c.Max.x - bw - ui.px(8), c.Max.y);
        const ImRect confirm(c.Max.x - bw, c.Max.y - row, c.Max.x, c.Max.y);
        if (Button(ui, ui.id("cfg.deleteCancel")).draw(cancel, tr(S::Cancel))) deleteOpen_ = false;
        if (Button(ui, ui.id("cfg.deleteConfirm")).kind(Button::Kind::Danger).icon(Icon::Trash).draw(confirm, tr(S::Delete))) {
            const bool ok = store.remove(name);
            if (ok && state.prefs.activeSlot == name) state.prefs.activeSlot.clear();
            state.notify(ok ? S::NoticeDeleted : S::NoticeFileError, ok, name.c_str(), ui.time);
            deleteOpen_ = false;
        }
        del.end();
    }

    // Name für neuen Slot oder Umbenennen.
    Modal nm(ui, ui.id("cfg.nameModal"));
    if (nm.begin(nameOpen_, tr(nameMode_ == NameMode::Create ? S::NewSlotTitle : S::RenameTitle), ImVec2(400, 196))) {
        const ImRect c = nm.content();
        const ImGuiID fieldId = ui.id("cfg.nameField");
        if (nameFocus_) {
            ui.focus.set(fieldId, true);
            nameFocus_ = false;
        }
        ui.textIn(ImRect(c.Min.x, c.Min.y, c.Max.x, c.Min.y + ui.px(16)), Align::Left, t.textMuted, Font::Small, tr(S::SlotName));
        TextField field(ui, fieldId);
        if (field.error(nameInvalid_).placeholder(tr(S::SlotNamePlaceholder)).draw(ImRect(c.Min.x, c.Min.y + ui.px(20), c.Max.x, c.Min.y + ui.px(20) + row), name_, static_cast<int>(sizeof(name_))))
            nameInvalid_ = false;
        ui.textIn(ImRect(c.Min.x, c.Min.y + ui.px(52), c.Max.x, c.Min.y + ui.px(68)), Align::Left, nameInvalid_ ? t.warning : t.textMuted, Font::Small,
                  tr(nameInvalid_ ? S::SlotNameInvalid : S::SlotNameRules));
        const float bw = ui.px(120);
        const ImRect cancel(c.Max.x - bw * 2 - ui.px(8), c.Max.y - row, c.Max.x - bw - ui.px(8), c.Max.y);
        const ImRect confirm(c.Max.x - bw, c.Max.y - row, c.Max.x, c.Max.y);
        if (Button(ui, ui.id("cfg.nameCancel")).draw(cancel, tr(S::Cancel))) nameOpen_ = false;
        const bool go = Button(ui, ui.id("cfg.nameConfirm")).kind(Button::Kind::Primary).draw(confirm, tr(nameMode_ == NameMode::Create ? S::Save : S::Rename)) || field.submitted();
        if (go) {
            const std::string name = name_;
            const std::string current = hasSel ? list[static_cast<size_t>(state.selectedSlot)].name : std::string();
            const bool taken = store.find(name) >= 0 && !(nameMode_ == NameMode::Rename && name == current);
            if (!cfg::SlotStore::validName(name) || taken) {
                nameInvalid_ = true;
            } else if (nameMode_ == NameMode::Create) {
                const bool ok = store.save(name, state.profile);
                if (ok) {
                    state.prefs.activeSlot = name;
                    state.dirty = false;
                    state.selectedSlot = ImMax(0, store.find(name));
                }
                state.notify(ok ? S::NoticeSaved : S::NoticeFileError, ok, name.c_str(), ui.time);
                nameOpen_ = false;
            } else {
                const bool ok = name == current || store.rename(current, name);
                if (ok && state.prefs.activeSlot == current) state.prefs.activeSlot = name;
                if (ok) state.selectedSlot = ImMax(0, store.find(name));
                state.notify(ok ? S::NoticeRenamed : S::NoticeFileError, ok, name.c_str(), ui.time);
                nameOpen_ = false;
            }
        }
        nm.end();
    }
}

void ConfigTab::draw(Ui& ui, AppState& state, const ImRect& area) {
    cfg::SlotStore& store = *state.slots;
    const float gap = ui.px(ui.t.gap);
    const float leftW = ImFloor((area.GetWidth() - gap) * 0.56f);
    Action action = Action::None;
    slots(ui, state, ImRect(area.Min.x, area.Min.y, area.Min.x + leftW, area.Max.y), action);
    settings(ui, state, ImRect(area.Min.x + leftW + gap, area.Min.y, area.Max.x, area.Max.y));

    // Name vor den Modals sichern: Löschen und Umbenennen bauen die Slot-Liste neu auf.
    const std::vector<cfg::SlotInfo>& list = store.slots();
    char selectedName[64];
    std::snprintf(selectedName, sizeof(selectedName), "%s", !list.empty() && state.selectedSlot < static_cast<int>(list.size()) ? list[static_cast<size_t>(state.selectedSlot)].name.c_str() : "");
    modals(ui, state);
    if (action == Action::None) return;

    // Aktionen erst nach dem Zeichnen ausführen: sie verändern die Slot-Liste.
    const std::string name = selectedName;
    switch (action) {
        case Action::Save: {
            const bool ok = store.save(name, state.profile);
            if (ok) {
                state.prefs.activeSlot = name;
                state.dirty = false;
            }
            state.notify(ok ? S::NoticeSaved : S::NoticeFileError, ok, name.c_str(), ui.time);
            break;
        }
        case Action::Load: {
            const cfg::LoadResult res = store.load(name, state.profile);
            report(state, ui, res, S::NoticeLoaded, name);
            if (res.usable()) {
                state.prefs.activeSlot = name;
                state.dirty = false;
            }
            break;
        }
        case Action::Duplicate: {
            std::string created;
            const bool ok = store.duplicate(name, tr(S::CopySuffix), created);
            state.notify(ok ? S::NoticeDuplicated : S::NoticeFileError, ok, created.c_str(), ui.time);
            if (ok) state.selectedSlot = ImMax(0, store.find(created));
            break;
        }
        case Action::Import: {
            const std::string path = state.services->openJsonDialog();
            if (path.empty()) break;
            std::string created;
            const cfg::LoadResult res = store.importFile(path, tr(S::ImportName), created);
            report(state, ui, res, S::NoticeImported, res.usable() ? created : path);
            if (res.usable()) state.selectedSlot = ImMax(0, store.find(created));
            break;
        }
        case Action::Export: {
            const std::string path = state.services->saveJsonDialog(name + ".json");
            if (path.empty()) break;
            const bool ok = store.exportFile(name, path);
            state.notify(ok ? S::NoticeExported : S::NoticeFileError, ok, name.c_str(), ui.time);
            break;
        }
        case Action::None:
            break;
    }
}

}  // namespace ui
