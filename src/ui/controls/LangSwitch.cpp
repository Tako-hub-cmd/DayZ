#include "ui/controls/Controls.h"

namespace ui {
namespace {

// Flaggen in ihren festen Farben, unabhängig vom Theme.
void flagUs(Ui& ui, const ImRect& r, float a) {
    const ImU32 red = Ui::withAlpha(IM_COL32(0xB2, 0x22, 0x34, 0xFF), a), white = Ui::withAlpha(IM_COL32(0xF2, 0xF2, 0xF2, 0xFF), a), blue = Ui::withAlpha(IM_COL32(0x3C, 0x3B, 0x6E, 0xFF), a);
    const float h = r.GetHeight();
    for (int i = 0; i < 7; ++i) {
        const float y0 = ImFloor(r.Min.y + h * static_cast<float>(i) / 7.0f + 0.5f), y1 = ImFloor(r.Min.y + h * static_cast<float>(i + 1) / 7.0f + 0.5f);
        ui.dl->AddRectFilled(ImVec2(r.Min.x, y0), ImVec2(r.Max.x, y1), ui.col(i % 2 == 0 ? red : white));
    }
    const ImVec2 canton(ImFloor(r.Min.x + r.GetWidth() * 0.44f + 0.5f), ImFloor(r.Min.y + h * 4.0f / 7.0f + 0.5f));
    ui.dl->AddRectFilled(r.Min, canton, ui.col(blue));
    // Sterne als Punktraster angedeutet.
    const float step = ImMax(2.0f, ImFloor((canton.x - r.Min.x) / 4.0f)), dot = ImMax(1.0f, ImFloor(ui.s + 0.5f));
    for (float y = r.Min.y + step * 0.5f; y + dot <= canton.y; y += step)
        for (float x = r.Min.x + step * 0.5f; x + dot <= canton.x; x += step) ui.dl->AddRectFilled(ImVec2(ImFloor(x), ImFloor(y)), ImVec2(ImFloor(x) + dot, ImFloor(y) + dot), ui.col(white));
}

void flagDe(Ui& ui, const ImRect& r, float a) {
    const ImU32 bands[3] = {IM_COL32(0x10, 0x10, 0x10, 0xFF), IM_COL32(0xDD, 0x00, 0x00, 0xFF), IM_COL32(0xFF, 0xCE, 0x00, 0xFF)};
    const float h = r.GetHeight();
    for (int i = 0; i < 3; ++i) {
        const float y0 = ImFloor(r.Min.y + h * static_cast<float>(i) / 3.0f + 0.5f), y1 = ImFloor(r.Min.y + h * static_cast<float>(i + 1) / 3.0f + 0.5f);
        ui.dl->AddRectFilled(ImVec2(r.Min.x, y0), ImVec2(r.Max.x, y1), ui.col(Ui::withAlpha(bands[i], a)));
    }
}

}  // namespace

bool LangSwitch::draw(const ImRect& r, int& language) {
    const theme::Tokens& t = ui_.t;
    const Hit h = hit(r);
    const float mid = ImFloor((r.Min.x + r.Max.x) * 0.5f);
    int next = language;
    if (!disabled_) {
        if (h.activated) next = h.clicked ? (ImGui::GetIO().MousePos.x < mid ? 1 : 0) : (language == 1 ? 0 : 1);
        if (h.focused && ui_.key(ImGuiKey_LeftArrow, false)) next = 1;
        if (h.focused && ui_.key(ImGuiKey_RightArrow, false)) next = 0;
    }
    const float gap = ui_.px(4), inset = ui_.px(3);
    const ImRect cells[2] = {ImRect(r.Min.x, r.Min.y, mid - gap * 0.5f, r.Max.y), ImRect(mid + gap * 0.5f, r.Min.y, r.Max.x, r.Max.y)};
    for (int i = 0; i < 2; ++i) {
        const bool active = (i == 0) == (next == 1);  // links Englisch, rechts Deutsch
        const float on = anim(i, active ? 1.0f : 0.0f, t.animFast);
        const float hov = anim(2 + i, h.hovered && ui_.hovering(cells[i]) ? 1.0f : 0.0f, t.animFast);
        const ImRect flag(cells[i].Min.x + inset, cells[i].Min.y + inset, cells[i].Max.x - inset, cells[i].Max.y - inset);
        const float a = disabled_ ? 0.25f : 0.40f + 0.60f * ImMax(on, hov * 0.6f);
        if (i == 0)
            flagUs(ui_, flag, a);
        else
            flagDe(ui_, flag, a);
        ui_.stroke(cells[i], Ui::mix(t.hairline, t.text, on), 0, 1);
    }
    if (h.ring) ui_.ring(r, ui_.px(t.radiusControl));
    if (next == language) return false;
    language = next;
    return true;
}

}  // namespace ui
