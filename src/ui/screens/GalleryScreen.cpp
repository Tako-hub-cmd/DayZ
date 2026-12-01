#include "ui/screens/Screens.h"

namespace ui {
namespace {

// Zeile der Zustandsübersicht: Zustandsname links (klein, gedämpft), Control rechts.
ImRect stateRow(Ui& ui, Column& c, const char* label, float width, float height) {
    const ImRect r = c.take(ui.px(ui.t.rowHeight));
    if (c.rows++ > 0) ui.hline(r.Min.x, r.Max.x, r.Min.y, ui.t.hairline);
    ui.textIn(ImRect(r.Min.x, r.Min.y, r.Max.x - width - ui.px(8), r.Max.y), Align::Left, ui.t.textMuted, Font::Small, label);
    const float y = ImFloor(r.Min.y + (r.GetHeight() - height) * 0.5f);
    return ImRect(r.Max.x - width, y, r.Max.x, y + height);
}

}  // namespace

void GalleryScreen::draw(Ui& ui, AppState&, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const float gap = ui.px(t.gap), row = ui.px(t.rowHeight);
    const float colW = ImFloor((area.GetWidth() - gap * 2) / 3.0f);
    const ImVec2 tg = Toggle::size(ui), cb = Checkbox::size(ui), nf = NumberField::size(ui);
    bool scratchOn = true, scratchOff = false;

    // ---- Spalte 1: Schalter und Kästchen
    {
        const float h1 = Card::height(ui, row * 5);
        Card card(ui, ImRect(area.Min.x, area.Min.y, area.Min.x + colW, area.Min.y + h1), tr(S::GalToggle));
        Column& c = card.body;
        Toggle(ui, ui.id("gal.t0")).draw(stateRow(ui, c, tr(S::StateOff), tg.x, tg.y), off_);
        Toggle(ui, ui.id("gal.t1")).draw(stateRow(ui, c, tr(S::StateOn), tg.x, tg.y), on_);
        // Mitten in der Animation eingefroren: Knopf auf halbem Weg, Füllung halb.
        Toggle(ui, ui.id("gal.t2")).frozen(0.5f).draw(stateRow(ui, c, tr(S::StateMid), tg.x, tg.y), mid_);
        Toggle(ui, ui.id("gal.t3")).disabled().draw(stateRow(ui, c, tr(S::StateDisabledOff), tg.x, tg.y), scratchOff);
        Toggle(ui, ui.id("gal.t4")).disabled().draw(stateRow(ui, c, tr(S::StateDisabledOn), tg.x, tg.y), scratchOn);

        const float y2 = area.Min.y + h1 + gap, h2 = Card::height(ui, row * 4);
        Card card2(ui, ImRect(area.Min.x, y2, area.Min.x + colW, y2 + h2), tr(S::GalCheckbox));
        Column& c2 = card2.body;
        Checkbox(ui, ui.id("gal.c0")).draw(stateRow(ui, c2, tr(S::StateOff), cb.x, cb.y), checks_[0]);
        Checkbox(ui, ui.id("gal.c1")).draw(stateRow(ui, c2, tr(S::StateOn), cb.x, cb.y), checks_[1]);
        Checkbox(ui, ui.id("gal.c2")).draw(stateRow(ui, c2, tr(S::StateMixed), cb.x, cb.y), checks_[2]);
        Check disabledCheck = Check::On;
        Checkbox(ui, ui.id("gal.c3")).disabled().draw(stateRow(ui, c2, tr(S::StateDisabled), cb.x, cb.y), disabledCheck);

        const float y3 = y2 + h2 + gap, h3 = Card::height(ui, row * 3);
        Card card3(ui, ImRect(area.Min.x, y3, area.Min.x + colW, y3 + h3), tr(S::GalChips));
        Column& c3 = card3.body;
        const float w1 = Chip::width(ui, tr(S::CatWeapons), "12"), ch = Chip::height(ui);
        Chip(ui, ui.id("gal.k0")).draw(stateRow(ui, c3, tr(S::StateOn), w1, ch), tr(S::CatWeapons), "12", chipA_);
        Chip(ui, ui.id("gal.k1")).draw(stateRow(ui, c3, tr(S::StateOff), w1, ch), tr(S::CatWeapons), "12", chipB_);
        const ImU32 colors[5] = {t.accent, t.text, t.warning, t.success, t.textMuted};
        Swatches(ui, ui.id("gal.sw")).draw(stateRow(ui, c3, tr(S::Color), Swatches::width(ui, 5) + ui.px(3), ui.px(22)), colors, swatch_);
    }

    // ---- Spalte 2: Regler, Zahlenfeld, Textfeld, Auswahlliste
    {
        const float x = area.Min.x + colW + gap;
        const float h1 = Card::height(ui, (ui.px(20) + Slider::height(ui)) * 3);
        Card card(ui, ImRect(x, area.Min.y, x + colW, area.Min.y + h1), tr(S::GalSlider));
        Column& c = card.body;
        ui.textIn(c.take(ui.px(20)), Align::Left, t.textMuted, Font::Small, tr(S::StateIdle));
        Slider(ui, ui.id("gal.s0")).range(50, 1200, 10).notches(50, 200).draw(c.take(Slider::height(ui)), slider_);
        // Gegriffen: Griff größer, Akzentrahmen und zwei Rillen.
        ui.textIn(c.take(ui.px(20)), Align::Left, t.textMuted, Font::Small, tr(S::StateGrabbed));
        Slider(ui, ui.id("gal.s1")).range(50, 1200, 10).notches(50, 200).grabbed(true).draw(c.take(Slider::height(ui)), sliderGrab_);
        ui.textIn(c.take(ui.px(20)), Align::Left, t.textMuted, Font::Small, tr(S::StateDisabled));
        float frozen = 600;
        Slider(ui, ui.id("gal.s2")).range(50, 1200, 10).notches(50, 200).disabled().draw(c.take(Slider::height(ui)), frozen);

        const float y2 = area.Min.y + h1 + gap, h2 = Card::height(ui, row * 6);
        Card card2(ui, ImRect(x, y2, x + colW, y2 + h2), tr(S::GalFields));
        Column& c2 = card2.body;
        const float fw = ui.px(180);
        NumberField(ui, ui.id("gal.n0")).range(50, 1200, 10).unit("m").tip(tr(S::NumberTip)).draw(stateRow(ui, c2, tr(S::GalNumber), nf.x, nf.y), number_);
        float disabledNumber = 350;
        NumberField(ui, ui.id("gal.n1")).range(50, 1200, 10).unit("m").disabled().draw(stateRow(ui, c2, tr(S::StateDisabled), nf.x, nf.y), disabledNumber);
        TextField(ui, ui.id("gal.f0")).placeholder(tr(S::SlotNamePlaceholder)).draw(stateRow(ui, c2, tr(S::GalText), fw, ui.px(22)), text_, static_cast<int>(sizeof(text_)));
        TextField(ui, ui.id("gal.f1")).error(true).draw(stateRow(ui, c2, tr(S::StateError), fw, ui.px(22)), textError_, static_cast<int>(sizeof(textError_)));
        char locked[8] = "350";
        TextField(ui, ui.id("gal.f2")).disabled().draw(stateRow(ui, c2, tr(S::StateDisabled), fw, ui.px(22)), locked, static_cast<int>(sizeof(locked)));
        const char* items[3] = {tr(S::CornerSquare), tr(S::CornerRound), tr(S::CornerCut)};
        Dropdown(ui, ui.id("gal.d0")).draw(stateRow(ui, c2, tr(S::GalDropdown), fw, Dropdown::height(ui)), items, dropdown_);
    }

    // ---- Spalte 3: Buttons, Tooltip, Modal, Scrollbar, Leerzustand
    {
        const float x = area.Min.x + (colW + gap) * 2;
        const float h1 = Card::height(ui, row * 7);
        Card card(ui, ImRect(x, area.Min.y, area.Max.x, area.Min.y + h1), tr(S::GalButtons));
        Column& c = card.body;
        const float bw = ui.px(160), bh = ui.px(22);
        Button(ui, ui.id("gal.b0")).kind(Button::Kind::Primary).draw(stateRow(ui, c, tr(S::GalPrimary), bw, bh), tr(S::Save));
        Button(ui, ui.id("gal.b1")).icon(Icon::Folder).draw(stateRow(ui, c, tr(S::GalSecondary), bw, bh), tr(S::Load));
        Button(ui, ui.id("gal.b2")).kind(Button::Kind::Ghost).draw(stateRow(ui, c, tr(S::GalGhost), bw, bh), tr(S::Cancel));
        Button(ui, ui.id("gal.b3")).kind(Button::Kind::Danger).icon(Icon::Trash).draw(stateRow(ui, c, tr(S::GalDanger), bw, bh), tr(S::Delete));
        Button(ui, ui.id("gal.b4")).disabled().draw(stateRow(ui, c, tr(S::StateDisabled), bw, bh), tr(S::Load));
        Button(ui, ui.id("gal.b5")).kind(Button::Kind::Primary).loading(true).draw(stateRow(ui, c, tr(S::StateLoading), bw, bh), tr(S::SignIn));
        if (Button(ui, ui.id("gal.b6")).tip(tr(S::GalTooltipText)).draw(stateRow(ui, c, tr(S::GalTooltip), bw, bh), tr(S::GalOpenModal))) modal_ = true;

        const float y2 = area.Min.y + h1 + gap;
        const float h2 = ImMin(Card::height(ui, row * 5), area.Max.y - y2);
        Card card2(ui, ImRect(x, y2, area.Max.x, y2 + h2), tr(S::GalScroll));
        const ImRect listArea(card2.body.r.Min.x, card2.body.y, card2.body.r.Max.x, card2.body.r.Max.y);
        const ImGuiID listId = ui.id("gal.list");
        const bool focused = ui.focus.add(listId, false);
        if (focused && !ui.typing()) {
            if (ui.key(ImGuiKey_DownArrow)) scroll_ += row;
            if (ui.key(ImGuiKey_UpArrow)) scroll_ -= row;
        }
        {
            const int n = 14;
            ScrollArea scroll(ui, listId, listArea, row * n, scroll_);
            const ImRect content = scroll.content();
            char line[16];
            for (int i = 0; i < n; ++i) {
                const ImRect r(content.Min.x, content.Min.y + row * static_cast<float>(i), content.Max.x, content.Min.y + row * static_cast<float>(i + 1));
                if (!scroll.visible(r)) continue;
                if (i > 0) ui.hline(r.Min.x, r.Max.x, r.Min.y, t.hairline);
                ImFormatString(line, sizeof(line), "%02d", i + 1);
                ui.textIn(ImRect(r.Min.x, r.Min.y, r.Min.x + ui.px(32), r.Max.y), Align::Left, t.textMuted, Font::MonoSmall, line);
                ui.textIn(ImRect(r.Min.x + ui.px(32), r.Min.y, r.Max.x, r.Max.y), Align::Left, t.text, Font::Body, tr(S::GalRow));
            }
        }
        if (focused && ui.focus.keyboard()) ui.ring(listArea, ui.px(t.radiusControl));

        const float y3 = y2 + h2 + gap;
        if (area.Max.y - y3 > ui.px(120)) {
            Card card3(ui, ImRect(x, y3, area.Max.x, area.Max.y), tr(S::GalEmpty));
            emptyState(ui, ImRect(card3.body.r.Min.x, card3.body.y, card3.body.r.Max.x, card3.body.r.Max.y), Icon::Inbox, tr(S::NoSlotsTitle), tr(S::NoSlotsText));
        }
    }

    Modal modal(ui, ui.id("gal.modal"));
    if (modal.begin(modal_, tr(S::GalModalTitle), ImVec2(400, 168))) {
        const ImRect c = modal.content();
        ui.textIn(ImRect(c.Min.x, c.Min.y, c.Max.x, c.Min.y + ui.px(18)), Align::Left, t.textMuted, Font::Body, tr(S::GalModalText));
        const float bw = ui.px(120);
        if (Button(ui, ui.id("gal.modalClose")).kind(Button::Kind::Primary).draw(ImRect(c.Max.x - bw, c.Max.y - row, c.Max.x, c.Max.y), tr(S::Close))) modal_ = false;
        modal.end();
    }
}

}  // namespace ui
