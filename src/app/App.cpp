#include "app/App.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <objbase.h>

#include "assets/Fonts.h"
#include "platform/Net.h"
#include "theme/Tokens.h"

namespace app {
namespace {

constexpr int kClientWidth = 1600, kClientHeight = 1000;
constexpr int kMinClientWidth = 1280, kMinClientHeight = 720;

std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    return w;
}

}  // namespace

void App::log(const std::string& line) {
    std::ofstream out(widen(configDir_ + "/overlay.log").c_str(), std::ios::app);
    if (out) out << line << "\n";
}

void App::fatal(core::S message, const std::string& detail) {
    log(std::string(core::tr(message)) + ": " + detail);
    const std::wstring text = widen(std::string(core::tr(message)) + "\n\n" + detail);
    MessageBoxW(static_cast<HWND>(window_.handle()), text.c_str(), widen(core::tr(core::S::AppTitle)).c_str(), MB_OK | MB_ICONERROR);
}

std::string App::openJsonDialog() { return platform::openJsonDialog(window_.handle()); }
std::string App::saveJsonDialog(const std::string& suggestedName) { return platform::saveJsonDialog(window_.handle(), suggestedName); }
const char* App::adapterName() const { return renderer_ ? renderer_->adapterName() : ""; }
bool App::softwareRenderer() const { return renderer_ && renderer_->software(); }

void App::signIn() {
    if (session_) session_->start();
}
void App::cancelSignIn() {
    if (session_) session_->cancel();
}
void App::signOut() {
    if (session_) session_->signOut();
}

// Spiegelt den Stand der Anmeldung in den UI-Zustand. Die UI kennt weder Threads noch Netzwerk.
void App::syncAuth() {
    if (!session_) return;
    const auth::Status s = session_->status();
    ui::AuthView& v = state_.auth;
    const ui::AuthPhase before = v.phase;
    switch (s.phase) {
        case auth::Phase::SignedOut: v.phase = ui::AuthPhase::SignedOut; break;
        case auth::Phase::Starting: v.phase = ui::AuthPhase::Starting; break;
        case auth::Phase::Waiting: v.phase = ui::AuthPhase::Waiting; break;
        case auth::Phase::SignedIn: v.phase = ui::AuthPhase::SignedIn; break;
        case auth::Phase::Failed: v.phase = ui::AuthPhase::Failed; break;
    }
    switch (s.error) {
        case auth::Error::None: v.error = core::S::Empty; break;
        case auth::Error::Network: v.error = core::S::LoginErrNetwork; break;
        case auth::Error::NotConfigured: v.error = core::S::LoginErrConfig; break;
        case auth::Error::RateLimited: v.error = core::S::LoginErrRate; break;
        case auth::Error::Expired: v.error = core::S::LoginErrExpired; break;
        case auth::Error::Denied: v.error = core::S::LoginErrDenied; break;
        case auth::Error::Protocol: v.error = core::S::LoginErrProtocol; break;
        case auth::Error::Browser: v.error = core::S::LoginErrBrowser; break;
    }
    if (v.phase == before) return;
    if (v.phase == ui::AuthPhase::SignedIn) {
        std::snprintf(v.name, sizeof(v.name), "%s", s.displayName.c_str());
        std::snprintf(v.initials, sizeof(v.initials), "%s", auth::initials(s.displayName).c_str());
        log("Angemeldet: " + s.username + " (" + s.userId + ")");
        // Nach der Rückkehr aus dem Browser das Fenster wieder nach vorn holen.
        SetForegroundWindow(static_cast<HWND>(window_.handle()));
    } else {
        v.name[0] = 0;
        v.initials[0] = 0;
        if (v.phase == ui::AuthPhase::Failed) log("Anmeldung fehlgeschlagen, Fehler " + std::to_string(static_cast<int>(s.error)));
    }
}

float App::effectiveScale() const {
    static const float fixed[] = {1.0f, 1.25f, 1.5f};
    if (state_.prefs.scale >= 1 && state_.prefs.scale <= 3) return fixed[state_.prefs.scale - 1];
    // Automatisch: Monitor-DPI auf Viertelschritte, unterstützt sind 100, 125 und 150 %.
    const float snapped = std::round(window_.dpiScale() * 4.0f) / 4.0f;
    return snapped < 1.0f ? 1.0f : (snapped > 1.5f ? 1.5f : snapped);
}

bool App::createRenderer(render::Backend backend) {
    std::string error;
    renderer_.reset();
    renderer_ = render::createRenderer(backend, window_.handle(), window_.clientWidth(), window_.clientHeight(), model_, error);
    if (!renderer_ && backend == render::Backend::DX12) {
        log("DX12 nicht verfügbar, Wechsel auf DX11: " + error);
        state_.prefs.backend = 0;
        renderer_ = render::createRenderer(render::Backend::DX11, window_.handle(), window_.clientWidth(), window_.clientHeight(), model_, error);
    }
    if (!renderer_) {
        fatal(core::S::FatalRenderer, error);
        return false;
    }
    state_.viewport = &renderer_->viewport();
    return true;
}

void App::applyTheme() {
    theme::Tokens tokens = state_.prefs.highContrast ? theme::highContrast() : theme::defaults();
    // Die JSON-Datei überschreibt die eingebauten Werte: Palette tauschen ohne Neubau.
    std::string error;
    const std::string file = assetDir_ + (state_.prefs.highContrast ? "/theme/high_contrast.json" : "/theme/default.json");
    if (!theme::loadFromFile(file, tokens, error)) log("Theme: " + error);
    if (!state_.prefs.grain) tokens.grainOpacity = 0.0f;
    if (!state_.prefs.highContrast) {
        tokens = theme::withAccent(tokens, state_.prefs.accentColor);
        tokens.glowStrength *= state_.prefs.glowIntensity;
    }
    ui_.t = tokens;
    scale_ = 0;  // Maße und Effekte neu aufbauen
    applyScale();
}

void App::applyScale() {
    const float scale = effectiveScale();
    if (scale == scale_) return;
    scale_ = scale;
    ui_.s = scale;
    theme::applyToImGui(ui_.t, scale, ImGui::GetStyle());
    // Atlas-Sprites einmal je DPI-Stufe; Glyphen der neuen Größe entstehen bei Bedarf, alte werden verworfen.
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    ui_.fx.rebuild(atlas, scale, std::floor(ui_.t.radiusOuter * scale + 0.5f), std::floor(ui_.t.radiusControl * scale + 0.5f));
    atlas->CompactCache();
}

void App::applyPrefs() {
    core::setLanguage(state_.prefs.language == 1 ? core::Lang::En : core::Lang::De);
    ui_.reduceMotion = state_.prefs.reduceMotion;
    ui_.particlesOn = state_.prefs.particles && !state_.prefs.highContrast;
    if (renderer_ && static_cast<int>(renderer_->backend()) != state_.prefs.backend) createRenderer(static_cast<render::Backend>(state_.prefs.backend));
    applyTheme();
}

bool App::init() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    platform::enableDpiAwareness();
    configDir_ = platform::configDirectory();
    assetDir_ = platform::executableDirectory() + "/assets";
    iniPath_ = configDir_ + "/imgui.ini";
    prefsPath_ = configDir_ + "/prefs.json";

    const cfg::LoadResult prefsResult = cfg::loadPrefs(prefsPath_, state_.prefs);
    if (prefsResult.status != cfg::LoadStatus::Ok && prefsResult.status != cfg::LoadStatus::NotFound) {
        // Defekte Einstellungsdatei: Standardwerte verwenden, Datei bleibt bis zum nächsten Speichern liegen.
        log("prefs.json verworfen: " + prefsResult.detail);
        state_.prefs = cfg::Prefs{};
    }
    core::setLanguage(state_.prefs.language == 1 ? core::Lang::En : core::Lang::De);

    platform::Placement saved;
    saved.x = state_.prefs.windowX;
    saved.y = state_.prefs.windowY;
    saved.width = state_.prefs.windowW;
    saved.height = state_.prefs.windowH;
    saved.maximized = state_.prefs.windowMaximized;
    saved.valid = saved.width > 0 && saved.height > 0;
    if (!window_.create(widen(core::tr(core::S::AppTitle)).c_str(), kClientWidth, kClientHeight, kMinClientWidth, kMinClientHeight, saved)) return false;

    std::string error;
    if (!assets::loadModel(assetDir_ + "/models/operator.glb", model_, error)) {
        fatal(core::S::FatalAssets, error);
        return false;
    }
    state_.modelMin = model_.boundsMin;
    state_.modelMax = model_.boundsMax;
    state_.modelHead = model_.head;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    imguiReady_ = true;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = iniPath_.c_str();  // nur Fensterzustand von ImGui, keine Optik
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;  // Tastaturpfad läuft über ui::Focus
    io.ConfigDpiScaleFonts = false;
    io.ConfigDpiScaleViewports = false;
    ImGui_ImplWin32_Init(window_.handle());

    if (!createRenderer(static_cast<render::Backend>(state_.prefs.backend))) return false;

    std::string fontLog;
    ui_.fonts = assets::loadFonts(io.Fonts, assetDir_, theme::defaults().textGamma, fontLog);
    if (!fontLog.empty()) log(fontLog);

    slots_ = std::make_unique<cfg::SlotStore>(configDir_ + "/slots");
    if (slots_->slots().empty()) slots_->save(core::tr(core::S::DefaultSlot), cfg::Profile{});
    {
        std::ofstream schema(widen(configDir_ + "/profile.schema.json").c_str(), std::ios::binary | std::ios::trunc);
        if (schema) schema << cfg::profileSchemaJson();
    }
    if (!state_.prefs.activeSlot.empty()) {
        cfg::Profile loaded;
        const cfg::LoadResult r = slots_->load(state_.prefs.activeSlot, loaded);
        if (r.usable())
            state_.profile = loaded;
        else
            state_.prefs.activeSlot.clear();  // defekter oder fehlender Slot: Standardwerte bleiben aktiv
    }

    state_.slots = slots_.get();
    state_.data = &provider_;
    state_.services = this;
    session_ = std::make_unique<auth::Session>(std::make_shared<platform::HttpsTransport>(AUTH_ORIGIN), AUTH_ORIGIN);
    applyPrefs();

    window_.onResize = [this](int w, int h) {
        if (renderer_) renderer_->resize(w, h);
    };
    window_.onDpiChanged = [this](float) { scaleDirty_ = true; };
    window_.onFrame = [this]() { frame(); };
    lastTime_ = platform::seconds();
    window_.show();
    return true;
}

void App::frame() {
    if (inFrame_ || !renderer_ || window_.minimized()) return;
    inFrame_ = true;
    const double start = platform::seconds();
    const float dt = static_cast<float>(start - lastTime_);
    lastTime_ = start;

    if (prefsDirty_) {
        prefsDirty_ = false;
        applyPrefs();
    }
    if (themeDirty_) {
        themeDirty_ = false;
        applyTheme();
    }
    if (scaleDirty_) {
        scaleDirty_ = false;
        applyScale();
    }
    if (renderer_->deviceLost()) {
        // Gerät entfernt (Treiberwechsel, Grafikkarte abgemeldet): Renderer neu aufbauen.
        const render::Backend backend = renderer_->backend();
        if (!createRenderer(backend)) {
            window_.close();
            inFrame_ = false;
            return;
        }
    }

    syncAuth();

    renderer_->newFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    ui_.beginFrame(dt > 0.1f ? 0.1f : dt, start);
    shell_.draw(ui_, state_);
    ui_.endFrame();
    ImGui::Render();

    const ImVec4 base = ImGui::ColorConvertU32ToFloat4(ui_.t.base);
    const float clear[4] = {base.x * base.w, base.y * base.w, base.z * base.w, base.w};
    renderer_->render(ImGui::GetDrawData(), clear);

    const float ms = static_cast<float>((platform::seconds() - start) * 1000.0);
    frameMs_ = frameMs_ <= 0.0f ? ms : frameMs_ + (ms - frameMs_) * 0.05f;
    inFrame_ = false;
}

void App::shutdown() {
    const platform::Placement p = window_.placement();
    if (p.valid) {
        state_.prefs.windowX = p.x;
        state_.prefs.windowY = p.y;
        state_.prefs.windowW = p.width;
        state_.prefs.windowH = p.height;
        state_.prefs.windowMaximized = p.maximized;
    }
    if (!configDir_.empty()) cfg::savePrefs(prefsPath_, state_.prefs);
    session_.reset();
    ui_.fx.release();
    renderer_.reset();
    if (imguiReady_) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
    window_.destroy();
    CoUninitialize();
}

int App::run() {
    if (!init()) {
        shutdown();
        return 1;
    }
    while (window_.pump()) {
        if (window_.minimized()) {
            Sleep(50);
            continue;
        }
        frame();
        limiter_.wait(static_cast<int>(state_.prefs.fpsLimit));
    }
    shutdown();
    return 0;
}

}  // namespace app
