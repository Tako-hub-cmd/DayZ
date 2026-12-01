#include <cstdio>
#include <cstring>

#include "ui/screens/Screens.h"

namespace ui {
namespace {

S statusText(cfg::LoadStatus s) {
    switch (s) {
        case cfg::LoadStatus::Ok: return S::SlotValid;
        case cfg::LoadStatus::Migrated: return S::SlotOld;
        case cfg::LoadStatus::TooNew: return S::SlotTooNew;
        case cfg::LoadStatus::NotFound: return S::SlotMissing;
        default: return S::SlotBroken;
    }
}

}  // namespace

void BuilderScreen::openNameModal(NameMode mode, const char* initial) {
    nameMode_ = mode;
    nameOpen_ = true;
    nameFocus_ = true;
    nameInvalid_ = false;
    std::snprintf(name_, sizeof(name_), "%s", initial);
}

void BuilderScreen::report(AppState& state, Ui& ui, const cfg::LoadResult& r, core::S okText, const std::string& name) {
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

void BuilderScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    cfg::SlotStore& store = *state.slots;
    const std::vector<cfg::SlotInfo>& slots = store.slots();
    const int count = static_cast<int>(slots.size());
    selected_ = count > 0 ? ImClamp(selected_, 0, count - 1) : 0;
    const cfg::SlotInfo* sel = count > 0 ? &slots[static_cast<size_t>(selected_)] : nullptr;
    const bool usable = sel && (sel->status == cfg::LoadStatus::Ok || sel->status == cfg::LoadStatus::Migrated);
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    enum class Action { None, Save, Load, Duplicate, Import, Export };
    Action action = Action::None;

    const float listW = ImFloor((area.GetWidth() - gap) * 0.58f);
    const ImRect listRect(area.Min.x, area.Min.y, area.Min.x + listW, area.Max.y);
    const ImRect sideRect(listRect.Max.x + gap, area.Min.y, area.Max.x, area.Max.y);

    // ---- Liste der Slots
    {
        char counter[16];
        std::snprintf(counter, sizeof(counter), "%d", count);
        Card card(ui, listRect, tr(S::CardSlots), counter);
        Column& c = card.body;
        const float colDate = ui.px(150), colVer = ui.px(64), colStatus = ui.px(140);
        const ImRect head = c.take(row);
        const float xStatus = head.Max.x - colStatus, xVer = xStatus - colVer, xDate = xVer - colDate;
        ui.textIn(ImRect(head.Min.x + ui.px(20), head.Min.y, xDate, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColName));
        ui.textIn(ImRect(xDate, head.Min.y, xVer, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColModified));
        ui.textIn(ImRect(xVer, head.Min.y, xStatus, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColSchema));
        ui.textIn(ImRect(xStatus, head.Min.y, head.Max.x, head.Max.y), Align::Left, t.textMuted, Font::Small, tr(S::ColStatus));
        ui.hline(head.Min.x, head.Max.x, head.Max.y - ui.px(1), t.hairline);

        const ImRect listArea(c.r.Min.x, c.y, c.r.Max.x, c.r.Max.y);
        const ImGuiID listId = ui.id("builder.list");
        if (count == 0) {
            emptyState(ui, listArea, Icon::Inbox, tr(S::NoSlotsTitle), tr(S::NoSlotsText));
        } else {
            // Die Liste ist ein Tab-Stopp: Pfeile wählen, Enter lädt, Entf löscht, F2 benennt um.
            const bool focused = ui.focus.add(listId, false);
            bool reveal = false;
            if (focused && !ui.typing() && !ui.layers.any()) {
                if (ui.key(ImGuiKey_DownArrow)) {
                    selected_ = ImMin(selected_ + 1, count - 1);
                    reveal = true;
                }
                if (ui.key(ImGuiKey_UpArrow)) {
                    selected_ = ImMax(selected_ - 1, 0);
                    reveal = true;
                }
                if (ui.key(ImGuiKey_Delete, false)) deleteOpen_ = true;
                if (ui.key(ImGuiKey_F2, false)) openNameModal(NameMode::Rename, slots[static_cast<size_t>(selected_)].name.c_str());
                if ((ui.key(ImGuiKey_Enter, false) || ui.key(ImGuiKey_KeypadEnter, false)) && usable) action = Action::Load;
            }
            ScrollArea scroll(ui, listId, listArea, static_cast<float>(count) * row, scroll_);
            const ImRect content = scroll.content();
            for (int i = 0; i < count; ++i) {
                const cfg::SlotInfo& s = slots[static_cast<size_t>(i)];
                const ImRect r(content.Min.x, content.Min.y + static_cast<float>(i) * row, content.Max.x, content.Min.y + static_cast<float>(i + 1) * row);
                if (i == selected_ && reveal) scroll.reveal(r);
                if (!scroll.visible(r)) continue;
                const Hit h = ui.hit(ui.id(i, listId), r, false, false);
                if (h.pressed) {
                    selected_ = i;
                    ui.focus.set(listId, false);
                }
                const bool isSel = i == selected_;
                if (isSel || h.hovered) ui.fill(r, Ui::withAlpha(t.cardHigh, isSel ? 1.0f : 0.6f));
                if (isSel) ui.fill(ImRect(r.Min.x, r.Min.y, r.Min.x + ui.px(2), r.Max.y), t.accent);
                // Marke: gefülltes Quadrat = geladener Slot, hohles = nicht geladen.
                const float m = ui.px(6), mx = r.Min.x + ui.px(8), my = ImFloor(r.Min.y + (row - m) * 0.5f);
                const bool active = s.name == state.prefs.activeSlot;
                if (active) ui.fill(ImRect(mx, my, mx + m, my + m), t.accent);
                ui.stroke(ImRect(mx, my, mx + m, my + m), active ? t.accent : t.textMuted);
                const bool bad = s.status != cfg::LoadStatus::Ok;
                char ver[16];
                std::snprintf(ver, sizeof(ver), "v%d", s.version);
                ui.textIn(ImRect(r.Min.x + ui.px(20), r.Min.y, xDate - ui.px(8), r.Max.y), Align::Left, t.text, Font::Body, s.name.c_str());
                ui.textIn(ImRect(xDate, r.Min.y, xVer, r.Max.y), Align::Left, isSel ? t.text : t.textMuted, Font::MonoSmall, s.modified.c_str());
                ui.textIn(ImRect(xVer, r.Min.y, xStatus, r.Max.y), Align::Left, isSel ? t.text : t.textMuted, Font::MonoSmall, s.status == cfg::LoadStatus::Corrupt ? "-" : ver);
                ui.textIn(ImRect(xStatus, r.Min.y, r.Max.x, r.Max.y), Align::Left, bad ? t.warning : (isSel ? t.text : t.textMuted), Font::Small, tr(statusText(s.status)));
            }
            if (focused && ui.focus.keyboard()) ui.ring(listArea, ui.px(t.radiusControl));
        }
    }

    // ---- Aktionen
    {
        Card card(ui, sideRect, tr(S::CardActions));
        Column& c = card.body;
        const float half = ImFloor((c.r.GetWidth() - ui.px(8)) * 0.5f);
        auto pair = [&](int index) {
            const ImRect line = ImRect(c.r.Min.x, c.y, c.r.Max.x, c.y + row);
            return index == 0 ? ImRect(line.Min.x, line.Min.y, line.Min.x + half, line.Max.y) : ImRect(line.Max.x - half, line.Min.y, line.Max.x, line.Max.y);
        };

        if (Button(ui, ui.id("builder.new")).kind(Button::Kind::Primary).icon(Icon::Plus).draw(c.take(row), tr(S::SaveAsNew))) openNameModal(NameMode::Create, "");
        c.space(ui.px(8));

        if (Button(ui, ui.id("builder.save")).icon(Icon::Save).disabled(!sel).tip(tr(S::SaveTip)).draw(pair(0), tr(S::Save))) action = Action::Save;
        if (Button(ui, ui.id("builder.load")).icon(Icon::Folder).disabled(!usable).draw(pair(1), tr(S::Load))) action = Action::Load;
        c.space(row + ui.px(8));
        if (Button(ui, ui.id("builder.rename")).icon(Icon::Pencil).disabled(!sel).draw(pair(0), tr(S::Rename))) openNameModal(NameMode::Rename, sel->name.c_str());
        if (Button(ui, ui.id("builder.duplicate")).icon(Icon::Copy).disabled(!usable).draw(pair(1), tr(S::Duplicate))) action = Action::Duplicate;
        c.space(row + ui.px(8));
        if (Button(ui, ui.id("builder.import")).icon(Icon::Import).draw(pair(0), tr(S::Import))) action = Action::Import;
        if (Button(ui, ui.id("builder.export")).icon(Icon::Export).disabled(!usable).draw(pair(1), tr(S::Export))) action = Action::Export;
        c.space(row + ui.px(8));
        if (Button(ui, ui.id("builder.delete")).kind(Button::Kind::Danger).icon(Icon::Trash).disabled(!sel).draw(c.take(row), tr(S::Delete))) deleteOpen_ = true;
        c.space(ui.px(16));

        ui.hline(c.r.Min.x, c.r.Max.x, c.y, t.hairline);
        c.space(ui.px(8));
        ui.textIn(c.take(ui.px(20)), Align::Left, t.accent, Font::Caps, tr(S::CardSelection));
        c.rows = 0;
        if (sel) {
            char ver[16];
            std::snprintf(ver, sizeof(ver), "v%d", sel->version);
            valueRow(ui, c, tr(S::ColName), sel->name.c_str(), false);
            valueRow(ui, c, tr(S::ColModified), sel->modified.c_str(), true);
            valueRow(ui, c, tr(S::ColSize), sel->size.c_str(), true);
            valueRow(ui, c, tr(S::ColSchema), sel->status == cfg::LoadStatus::Corrupt ? "-" : ver, true);
            valueRow(ui, c, tr(S::ColStatus), tr(statusText(sel->status)), false, sel->status == cfg::LoadStatus::Ok ? t.success : t.warning);
        } else {
            ui.textIn(c.take(row), Align::Left, t.textMuted, Font::Small, tr(S::NoSelection));
        }
    }
    // Name vor den Modals sichern: Löschen und Umbenennen bauen die Slot-Liste neu auf.
    char selectedName[64];
    std::snprintf(selectedName, sizeof(selectedName), "%s", sel ? sel->name.c_str() : "");
    drawModals(ui, state);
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
            const cfg::LoadResult r = store.load(name, state.profile);
            report(state, ui, r, S::NoticeLoaded, name);
            if (r.usable()) {
                state.prefs.activeSlot = name;
                state.dirty = false;
            }
            break;
        }
        case Action::Duplicate: {
            std::string created;
            const bool ok = store.duplicate(name, tr(S::CopySuffix), created);
            state.notify(ok ? S::NoticeDuplicated : S::NoticeFileError, ok, created.c_str(), ui.time);
            if (ok) selected_ = ImMax(0, store.find(created));
            break;
        }
        case Action::Import: {
            const std::string path = state.services->openJsonDialog();
            if (path.empty()) break;
            std::string created;
            const cfg::LoadResult r = store.importFile(path, tr(S::ImportName), created);
            report(state, ui, r, S::NoticeImported, r.usable() ? created : path);
            if (r.usable()) selected_ = ImMax(0, store.find(created));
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

void BuilderScreen::drawModals(Ui& ui, AppState& state) {
    const theme::Tokens& t = ui.t;
    cfg::SlotStore& store = *state.slots;
    const std::vector<cfg::SlotInfo>& slots = store.slots();
    const bool hasSel = !slots.empty() && selected_ < static_cast<int>(slots.size());
    const float row = ui.px(t.rowHeight);

    // Löschen wird immer bestätigt.
    Modal del(ui, ui.id("builder.deleteModal"));
    if (!hasSel) deleteOpen_ = false;
    if (del.begin(deleteOpen_, tr(S::DeleteTitle), ImVec2(400, 176))) {
        const ImRect c = del.content();
        const std::string name = slots[static_cast<size_t>(selected_)].name;
        char line[128];
        std::snprintf(line, sizeof(line), "\xE2\x80\x9E%s\xE2\x80\x9C", name.c_str());
        ui.textIn(ImRect(c.Min.x, c.Min.y, c.Max.x, c.Min.y + ui.px(18)), Align::Left, t.text, Font::Title, line);
        ui.textIn(ImRect(c.Min.x, c.Min.y + ui.px(22), c.Max.x, c.Min.y + ui.px(40)), Align::Left, t.textMuted, Font::Body, tr(S::DeleteText));
        const float bw = ui.px(120);
        const ImRect cancel(c.Max.x - bw * 2 - ui.px(8), c.Max.y - row, c.Max.x - bw - ui.px(8), c.Max.y);
        const ImRect confirm(c.Max.x - bw, c.Max.y - row, c.Max.x, c.Max.y);
        if (Button(ui, ui.id("builder.deleteCancel")).draw(cancel, tr(S::Cancel))) deleteOpen_ = false;
        if (Button(ui, ui.id("builder.deleteConfirm")).kind(Button::Kind::Danger).icon(Icon::Trash).draw(confirm, tr(S::Delete))) {
            const bool ok = store.remove(name);
            if (ok && state.prefs.activeSlot == name) state.prefs.activeSlot.clear();
            state.notify(ok ? S::NoticeDeleted : S::NoticeFileError, ok, name.c_str(), ui.time);
            deleteOpen_ = false;
        }
        del.end();
    }

    // Name für neuen Slot oder Umbenennen.
    Modal nm(ui, ui.id("builder.nameModal"));
    if (nm.begin(nameOpen_, tr(nameMode_ == NameMode::Create ? S::NewSlotTitle : S::RenameTitle), ImVec2(400, 196))) {
        const ImRect c = nm.content();
        const ImGuiID fieldId = ui.id("builder.nameField");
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
        if (Button(ui, ui.id("builder.nameCancel")).draw(cancel, tr(S::Cancel))) nameOpen_ = false;
        const bool go = Button(ui, ui.id("builder.nameConfirm")).kind(Button::Kind::Primary).draw(confirm, tr(nameMode_ == NameMode::Create ? S::Save : S::Rename)) || field.submitted();
        if (go) {
            const std::string name = name_;
            const std::string current = hasSel ? slots[static_cast<size_t>(selected_)].name : std::string();
            const bool taken = store.find(name) >= 0 && !(nameMode_ == NameMode::Rename && name == current);
            if (!cfg::SlotStore::validName(name) || taken) {
                nameInvalid_ = true;
            } else if (nameMode_ == NameMode::Create) {
                const bool ok = store.save(name, state.profile);
                if (ok) {
                    state.prefs.activeSlot = name;
                    state.dirty = false;
                    selected_ = ImMax(0, store.find(name));
                }
                state.notify(ok ? S::NoticeSaved : S::NoticeFileError, ok, name.c_str(), ui.time);
                nameOpen_ = false;
            } else {
                const bool ok = name == current || store.rename(current, name);
                if (ok && state.prefs.activeSlot == current) state.prefs.activeSlot = name;
                if (ok) selected_ = ImMax(0, store.find(name));
                state.notify(ok ? S::NoticeRenamed : S::NoticeFileError, ok, name.c_str(), ui.time);
                nameOpen_ = false;
            }
        }
        nm.end();
    }
}

}  // namespace ui
