#include "ui/screens/Screens.h"

namespace ui {

// Anmeldeansicht: zentriert und kompakt. Es gibt keine echte Anmeldung; der Stub entscheidet nach festen Regeln.
// Zustände: bereit, lädt (Knopf mit Ladering, Eingaben gesperrt), Fehler (Statuszeile und Feldrahmen in Warnfarbe).
void LoginScreen::draw(Ui& ui, AppState& state, const ImRect& area) {
    const theme::Tokens& t = ui.t;
    const float row = ui.px(t.rowHeight), pad = ui.px(24);
    const float w = ui.px(360), h = ui.px(424);
    const float x = ImFloor(area.Min.x + (area.GetWidth() - w) * 0.5f), y = ImFloor(area.Min.y + (area.GetHeight() - h) * 0.5f);
    const ImRect card(x, y, x + w, y + h);
    ui.fill(card, t.card, ui.px(t.radiusOuter));
    ui.frame(card, t.hairline);

    if (phase_ == Phase::Loading && ui.time - started_ > 0.9) {
        const data::LoginResult res = platform_ ? state.data->loginWithPlatform() : state.data->login(user_, password_);
        if (res == data::LoginResult::Ok) {
            phase_ = Phase::Idle;
            password_[0] = 0;
            state.loginVisible = false;
            state.notify(S::NoticeSignedIn, true, state.data->profile().name, ui.time);
            return;
        }
        phase_ = Phase::Error;
        error_ = res == data::LoginResult::MissingInput ? S::LoginMissing : S::LoginRejected;
        // Nach einem Fehler steht der Fokus wieder im Passwortfeld, der Inhalt ist markiert.
        if (!platform_) ui.focus.set(ui.id("login.password"), true);
    }

    const bool loading = phase_ == Phase::Loading;
    Column c(ImRect(card.Min.x + pad, card.Min.y + pad, card.Max.x - pad, card.Max.y));
    ui.icon(Icon::Logo, c.take(ui.px(32)), t.accent, 28);
    c.space(ui.px(8));
    ui.textIn(c.take(ui.px(18)), Align::Center, t.text, Font::Title, tr(S::LoginTitle));
    ui.textIn(c.take(ui.px(16)), Align::Center, t.textMuted, Font::Small, tr(S::LoginSubtitle));
    c.space(ui.px(16));

    const bool error = phase_ == Phase::Error;
    ui.textIn(c.take(ui.px(18)), Align::Left, t.textMuted, Font::Small, tr(S::Username));
    TextField userField(ui, ui.id("login.user"));
    if (userField.placeholder(tr(S::UsernamePlaceholder)).error(error && user_[0] == 0).disabled(loading).draw(c.take(row), user_, static_cast<int>(sizeof(user_))) && error) phase_ = Phase::Idle;
    c.space(ui.px(8));
    ui.textIn(c.take(ui.px(18)), Align::Left, t.textMuted, Font::Small, tr(S::Password));
    TextField passField(ui, ui.id("login.password"));
    if (passField.password().placeholder(tr(S::PasswordPlaceholder)).error(error).disabled(loading).draw(c.take(row), password_, static_cast<int>(sizeof(password_))) && error) phase_ = Phase::Idle;
    c.space(ui.px(4));
    {
        const ImRect line = c.take(row);
        const ImVec2 cs = Checkbox::size(ui);
        const float cy = ImFloor(line.Min.y + (row - cs.y) * 0.5f);
        Checkbox(ui, ui.id("login.remember")).disabled(loading).hitArea(ImRect(line.Min.x, line.Min.y, line.Min.x + ui.px(180), line.Max.y)).draw(ImRect(line.Min.x, cy, line.Min.x + cs.x, cy + cs.y), remember_);
        ui.textIn(ImRect(line.Min.x + cs.x + ui.px(8), line.Min.y, line.Max.x, line.Max.y), Align::Left, loading ? t.textDisabled : t.text, Font::Body, tr(S::Remember));
    }
    c.space(ui.px(8));
    const bool submit = Button(ui, ui.id("login.submit")).kind(Button::Kind::Primary).loading(loading && !platform_).disabled(loading && platform_).draw(c.take(row), tr(S::SignIn));
    if ((submit || userField.submitted() || passField.submitted()) && !loading) {
        phase_ = Phase::Loading;
        platform_ = false;
        started_ = ui.time;
    }
    {
        const ImRect line = c.take(ui.px(28));
        const float mid = ImFloor((line.Min.y + line.Max.y) * 0.5f);
        const float lw = ui.measure(Font::Small, tr(S::Or)).x;
        const float cx = ImFloor((line.Min.x + line.Max.x) * 0.5f);
        ui.hline(line.Min.x, cx - lw * 0.5f - ui.px(8), mid, t.hairline);
        ui.hline(cx + lw * 0.5f + ui.px(8), line.Max.x, mid, t.hairline);
        ui.textIn(line, Align::Center, t.textMuted, Font::Small, tr(S::Or));
    }
    if (Button(ui, ui.id("login.platform")).icon(Icon::Platform).loading(loading && platform_).disabled(loading && !platform_).draw(c.take(row), tr(S::SignInPlatform))) {
        phase_ = Phase::Loading;
        platform_ = true;
        started_ = ui.time;
    }

    // Statuszeile am unteren Kartenrand.
    const ImRect status(card.Min.x, card.Max.y - ui.px(36), card.Max.x, card.Max.y);
    ui.hline(card.Min.x + ui.px(1), card.Max.x - ui.px(1), status.Min.y, t.hairline);
    const S text = loading ? S::LoginLoading : (error ? error_ : S::LoginReady);
    const ImU32 ink = error ? t.warning : (loading ? t.text : t.textMuted);
    const float m = ui.px(6), mx = status.Min.x + pad, my = ImFloor(status.Min.y + (status.GetHeight() - m) * 0.5f);
    // Marke: hohl = bereit, gefüllt = läuft oder Fehler.
    if (loading || error) ui.fill(ImRect(mx, my, mx + m, my + m), ink);
    ui.stroke(ImRect(mx, my, mx + m, my + m), ink);
    ui.textIn(ImRect(mx + m + ui.px(8), status.Min.y, status.Max.x - pad - ui.px(48), status.Max.y), Align::Left, ink, Font::Small, tr(text));
    ui.textIn(ImRect(status.Max.x - pad - ui.px(48), status.Min.y, status.Max.x - pad, status.Max.y), Align::Right, t.textMuted, Font::MonoSmall, state.data->stats().empty() ? "" : state.data->stats().back().value);
}

}  // namespace ui
