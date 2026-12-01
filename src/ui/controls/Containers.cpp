#include "ui/controls/Controls.h"

namespace ui {

bool Scrollbar::draw(const ImRect& track, float contentHeight, float viewHeight, float& scroll) {
    const theme::Tokens& t = ui_.t;
    const float maxScroll = ImMax(0.0f, contentHeight - viewHeight);
    if (maxScroll <= 0.0f) return false;
    const float thumbH = ImMax(ui_.px(24), ImFloor(track.GetHeight() * viewHeight / contentHeight));
    const float travel = ImMax(1.0f, track.GetHeight() - thumbH);
    const Hit h = hit(track, false);
    const ImGuiIO& io = ImGui::GetIO();
    ImGuiStorage* storage = ImGui::GetStateStorage();
    const float before = scroll;

    float thumbY = track.Min.y + travel * (scroll / maxScroll);
    if (h.pressed) {
        // Klick auf den Griff zieht, Klick in die Spur setzt den Griff mittig unter die Maus.
        const bool onThumb = io.MousePos.y >= thumbY && io.MousePos.y <= thumbY + thumbH;
        storage->SetFloat(id_, onThumb ? io.MousePos.y - thumbY : thumbH * 0.5f);
    }
    if (h.held) {
        const float grab = storage->GetFloat(id_, thumbH * 0.5f);
        scroll = ImClamp((io.MousePos.y - grab - track.Min.y) / travel, 0.0f, 1.0f) * maxScroll;
        thumbY = track.Min.y + travel * (scroll / maxScroll);
    }

    // Die Spur ist immer 8 px breit; nur der Griff wird bei Hover breiter. Kein Layoutsprung.
    const float act = anim(0, h.hovered || h.held ? 1.0f : 0.0f, t.animFast);
    const float w = ui_.px(4) + ImFloor(act * ui_.px(2));
    const float x = ImFloor(track.Min.x + (track.GetWidth() - w) * 0.5f);
    ui_.fill(ImRect(x, ImFloor(thumbY), x + w, ImFloor(thumbY + thumbH)), Ui::mix(t.hairlineActive, t.textMuted, act), ui_.px(t.radiusControl));
    return scroll != before;
}

ScrollArea::ScrollArea(Ui& ui, ImGuiID id, const ImRect& r, float contentHeight, float& scroll) : ui_(ui), view_(r), scroll_(scroll), max_(ImMax(0.0f, contentHeight - r.GetHeight())) {
    if (max_ > 0.0f && ui.hovering(r)) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) scroll -= wheel * ui.px(ui.t.rowHeight) * 2.0f;
    }
    scroll = ImClamp(scroll, 0.0f, max_);
    const float barSpace = max_ > 0.0f ? Scrollbar::width(ui) + ui.px(4) : 0.0f;
    if (max_ > 0.0f) Scrollbar(ui, ui.id(9, id)).draw(ImRect(r.Max.x - Scrollbar::width(ui), r.Min.y, r.Max.x, r.Max.y), contentHeight, r.GetHeight(), scroll);
    const float top = r.Min.y - ImFloor(scroll);
    content_ = ImRect(r.Min.x, top, r.Max.x - barSpace, top + contentHeight);
    ImGui::PushClipRect(r.Min, ImVec2(r.Max.x - barSpace, r.Max.y), true);
}

ScrollArea::~ScrollArea() { ImGui::PopClipRect(); }

void ScrollArea::reveal(const ImRect& row) {
    if (row.Min.y < view_.Min.y) scroll_ -= view_.Min.y - row.Min.y;
    if (row.Max.y > view_.Max.y) scroll_ += row.Max.y - view_.Max.y;
    scroll_ = ImClamp(scroll_, 0.0f, max_);
}

bool Modal::begin(bool& open, const char* title, ImVec2 size) {
    const theme::Tokens& t = ui_.t;
    const ImGuiID fadeId = ui_.id(1, id_);
    if (!open) {
        ui_.anim(fadeId, 0.0f, 0.0f);
        return false;
    }
    const float a = ui_.anim(fadeId, 1.0f, t.animSlow);

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ui_.beginOverlay("##modal", ImRect(0, 0, display.x, display.y), false);
    ui_.focus.pushScope(id_);
    if (ui_.layers.open(id_)) open = false;
    savedAlpha_ = ui_.alpha;
    ui_.alpha *= a;

    ui_.fill(ImRect(0, 0, display.x, display.y), t.scrim);
    const float w = ui_.px(size.x), h = ui_.px(size.y);
    const float x = ImFloor((display.x - w) * 0.5f), y = ImFloor((display.y - h) * 0.5f + (1.0f - a) * ui_.px(8));
    const ImRect card(x, y, x + w, y + h);
    ui_.fill(card, t.card, ui_.px(t.radiusOuter));
    ui_.frame(card, t.hairlineActive);

    const float pad = ui_.px(16), headH = ui_.px(44);
    ui_.textIn(ImRect(card.Min.x + pad, card.Min.y, card.Max.x - ui_.px(44), card.Min.y + headH), Align::Left, t.text, Font::Title, title);
    const ImRect closeRect(card.Max.x - ui_.px(36), card.Min.y + ui_.px(8), card.Max.x - ui_.px(8), card.Min.y + ui_.px(36));
    if (Button(ui_, ui_.id(3, id_)).kind(Button::Kind::Ghost).icon(Icon::Close).tip(tr(S::Close)).draw(closeRect, nullptr)) open = false;
    ui_.hline(card.Min.x + ui_.px(1), card.Max.x - ui_.px(1), card.Min.y + headH, t.hairline);
    content_ = ImRect(card.Min.x + pad, card.Min.y + headH + pad, card.Max.x - pad, card.Max.y - pad);
    return true;
}

void Modal::end() {
    ui_.alpha = savedAlpha_;
    ui_.focus.popScope();
    ui_.endOverlay();
}

void emptyState(Ui& ui, const ImRect& area, Icon icon, const char* title, const char* text) {
    const theme::Tokens& t = ui.t;
    const float blockH = ui.px(32) + ui.px(12) + ui.px(16) + ui.px(4) + ui.px(14);
    float y = ImFloor(area.Min.y + (area.GetHeight() - blockH) * 0.5f);
    ui.icon(icon, ImRect(area.Min.x, y, area.Max.x, y + ui.px(32)), t.textMuted, 28);
    y += ui.px(32) + ui.px(12);
    ui.textIn(ImRect(area.Min.x, y, area.Max.x, y + ui.px(16)), Align::Center, t.text, Font::Title, title);
    y += ui.px(16) + ui.px(4);
    ui.textIn(ImRect(area.Min.x, y, area.Max.x, y + ui.px(14)), Align::Center, t.textMuted, Font::Small, text);
}

}  // namespace ui
