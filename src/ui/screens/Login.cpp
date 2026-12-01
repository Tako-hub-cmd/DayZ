#include "ui/controls/Controls.h"
#include "ui/screens/Screens.h"

namespace ui {

// Einzige Ansicht ohne Anmeldung. Kein Tab, keine Suche, keine Daten: die Shell zeichnet darunter nichts.
void LoginScreen::draw(Ui& ui, AppState& state, ImVec2 display) {
    const theme::Tokens& t = ui.t;
    const AuthPhase phase = state.auth.phase;
    const bool busy = phase == AuthPhase::Starting || phase == AuthPhase::Waiting;
    const bool failed = phase == AuthPhase::Failed && state.auth.error != S::Empty;

    // Sprache ist schon hier wählbar.
    {
        const ImVec2 sz = LangSwitch::size(ui);
        const ImRect r(display.x - ui.px(24) - sz.x, ui.px(24), display.x - ui.px(24), ui.px(24) + sz.y);
        if (LangSwitch(ui, ui.id("login.language")).tip(tr(S::Language)).draw(r, state.prefs.language)) state.services->prefsChanged();
    }

    const float pad = ui.px(32), w = ui.px(440), inner = w - pad * 2;
    const char* message = phase == AuthPhase::Waiting ? tr(S::LoginWaiting) : (phase == AuthPhase::Starting ? tr(S::LoginStarting) : tr(S::LoginBody));
    ImFont* bodyFont = ui.font(Font::Body);
    const float bodySize = ui.fontSize(Font::Body);
    const float messageH = bodyFont->CalcTextSizeA(bodySize, FLT_MAX, inner, message).y;
    const float errorH = failed ? bodyFont->CalcTextSizeA(bodySize, FLT_MAX, inner, tr(state.auth.error)).y + ui.px(12) : 0.0f;
    const float buttonH = ui.px(36), cancelH = phase == AuthPhase::Waiting ? Button::height(ui) + ui.px(8) : 0.0f;
    const float h = pad + ui.px(40) + ui.px(16) + ui.px(22) + ui.px(8) + messageH + ui.px(24) + errorH + buttonH + cancelH + ui.px(20) + ui.px(16) + pad;
    const float x = ImFloor((display.x - w) * 0.5f), y = ImFloor((display.y - h) * 0.5f);
    const ImRect card(x, y, x + w, y + h);
    ui.fill(card, t.card, ui.px(t.radiusOuter));
    ui.frame(card, t.hairline);

    float cy = card.Min.y + pad;
    const ImRect logo(card.Min.x + pad, cy, card.Min.x + pad + ui.px(40), cy + ui.px(40));
    ui.fill(logo, t.cardHigh, ui.px(t.radiusControl));
    ui.frameCtl(logo, t.hairlineActive);
    ui.icon(Icon::Logo, logo, t.text, 20);
    ui.textIn(ImRect(logo.Max.x + ui.px(12), cy, card.Max.x - pad, cy + ui.px(40)), Align::Left, t.textMuted, Font::Caps, tr(S::AppTitle));
    cy += ui.px(40) + ui.px(16);
    ui.textIn(ImRect(card.Min.x + pad, cy, card.Max.x - pad, cy + ui.px(22)), Align::Left, t.text, Font::Title, tr(S::LoginTitle));
    cy += ui.px(22) + ui.px(8);
    ui.dl->AddText(bodyFont, bodySize, ImVec2(card.Min.x + pad, ImFloor(cy)), ui.col(t.textMuted), message, nullptr, inner);
    cy += messageH + ui.px(24);
    if (failed) {
        ui.dl->AddText(bodyFont, bodySize, ImVec2(card.Min.x + pad, ImFloor(cy)), ui.col(t.warning), tr(state.auth.error), nullptr, inner);
        cy += errorH;
    }

    const ImRect button(card.Min.x + pad, cy, card.Max.x - pad, cy + buttonH);
    if (Button(ui, ui.id("login.start")).kind(Button::Kind::Primary).loading(busy).draw(button, tr(failed ? S::LoginRetry : S::LoginButton))) state.services->signIn();
    cy += buttonH;
    if (phase == AuthPhase::Waiting) {
        cy += ui.px(8);
        const ImRect cancel(card.Min.x + pad, cy, card.Max.x - pad, cy + Button::height(ui));
        if (Button(ui, ui.id("login.cancel")).kind(Button::Kind::Ghost).draw(cancel, tr(S::Cancel))) state.services->cancelSignIn();
        cy += Button::height(ui);
    }
    cy += ui.px(20);
    ui.textIn(ImRect(card.Min.x + pad, cy, card.Max.x - pad, cy + ui.px(16)), Align::Left, t.textMuted, Font::Small, tr(S::LoginFooter));
}

}  // namespace ui
