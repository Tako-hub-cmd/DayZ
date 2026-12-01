// Host der Web-Oberfläche: randloses, durchsichtiges Vollbildfenster mit WebView2 über dem Bildschirm.
// Die globale Taste aus prefs.overlayKey blendet ein und aus; ausgeblendet ist das Fenster versteckt und das WebView ruht.
// Nachrichten der Oberfläche gehen an host::Session, deren Antworten zurück an die Seite (web/js/bridge.js).
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <WebView2.h>

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "auth/Auth.h"
#include "host/Session.h"
#include "platform/Net.h"
#include "stub/StubProvider.h"

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif
#ifndef NEXUS_VERSION
#define NEXUS_VERSION "0.0.0"
#endif
#ifndef AUTH_ORIGIN
#define AUTH_ORIGIN "https://cherno-hub.com"
#endif

namespace {

const wchar_t kClassName[] = L"NexusOverlayHost";
const wchar_t kVirtualHost[] = L"nexus.overlay";
const wchar_t kStartUrl[] = L"https://nexus.overlay/web/index.html";
const wchar_t kOrigin[] = L"https://nexus.overlay/";
constexpr int kToggleHotkey = 1;
constexpr int kQuitHotkey = 2;
constexpr UINT_PTR kHideTimer = 1;
constexpr UINT_PTR kAuthTimer = 2;  // fragt den Stand einer laufenden Anmeldung ab
constexpr UINT kHideDelayMs = 220;  // die Oberfläche blendet in 0,2 s aus, erst danach verschwindet das Fenster

std::string toUtf8(const wchar_t* w) {
    if (!w || !*w) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n > 0 ? n - 1 : 0), '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring toWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    return w;
}

std::wstring executableDirectory() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return std::filesystem::path(std::wstring(path, n)).parent_path().wstring();
}

std::wstring configDirectory() {
    PWSTR base = nullptr;
    std::wstring dir = L".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &base)) && base) {
        dir = base;
        CoTaskMemFree(base);
    }
    dir += L"\\AnalyseOverlay";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

// Tastennamen wie in web/js/controls.js (keyName) → virtuelle Taste. 0: nicht als globale Taste möglich (z. B. Maus).
UINT virtualKey(const std::string& name) {
    static const struct { const char* name; UINT vk; } kNamed[] = {
        {"Insert", VK_INSERT}, {"Delete", VK_DELETE}, {"Home", VK_HOME},     {"End", VK_END},   {"PageUp", VK_PRIOR},
        {"PageDown", VK_NEXT}, {"Pause", VK_PAUSE},   {"ScrollLock", VK_SCROLL}, {"Space", VK_SPACE}, {"Up", VK_UP},
        {"Down", VK_DOWN},     {"Left", VK_LEFT},     {"Right", VK_RIGHT},
    };
    for (const auto& k : kNamed)
        if (name == k.name) return k.vk;
    if (name.size() >= 2 && name.size() <= 3 && name[0] == 'F') {
        const int n = std::atoi(name.c_str() + 1);
        if (n >= 1 && n <= 24) return static_cast<UINT>(VK_F1 + n - 1);
    }
    if (name.size() == 1 && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= '0' && name[0] <= '9'))) return static_cast<UINT>(name[0]);
    return 0;
}

RECT monitorRect(int index) {
    std::vector<RECT> monitors;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR monitor, HDC, LPRECT, LPARAM data) -> BOOL {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info)) reinterpret_cast<std::vector<RECT>*>(data)->push_back(info.rcMonitor);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&monitors));
    if (index >= 0 && index < static_cast<int>(monitors.size())) return monitors[static_cast<size_t>(index)];
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info);
    return info.rcMonitor;
}

// Rückruf-Objekt für WebView2 ohne WRL, damit es auch mit MinGW baut. Die IID kommt als Text aus WebView2.h.
template <class I, class... Args>
class Handler final : public I {
public:
    Handler(const wchar_t* iid, std::function<HRESULT(Args...)> fn) : fn_(std::move(fn)) { IIDFromString(iid, &iid_); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, iid_)) {
            *out = static_cast<I*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refs_)); }
    ULONG STDMETHODCALLTYPE Release() override {
        const LONG n = InterlockedDecrement(&refs_);
        if (n == 0) delete this;
        return static_cast<ULONG>(n);
    }
    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override { return fn_(args...); }

private:
    std::function<HRESULT(Args...)> fn_;
    IID iid_{};
    LONG refs_ = 1;
};

template <class T>
T* query(IUnknown* from, const wchar_t* iid) {
    IID id{};
    void* out = nullptr;
    if (from && SUCCEEDED(IIDFromString(iid, &id)) && SUCCEEDED(from->QueryInterface(id, &out))) return static_cast<T*>(out);
    return nullptr;
}

// Stand der Anmeldung als Nachricht an die Oberfläche: {type:"auth", phase, error, profile}.
std::string authMessage(const auth::Status& s) {
    static const char* const kPhase[] = {"signedOut", "starting", "waiting", "signedIn", "failed"};
    static const char* const kError[] = {"", "LoginErrNetwork", "LoginErrConfig", "LoginErrRate", "LoginErrExpired", "LoginErrDenied", "LoginErrProtocol", "LoginErrBrowser"};
    nlohmann::json m = {{"type", "auth"}, {"phase", kPhase[static_cast<int>(s.phase)]}, {"error", kError[static_cast<int>(s.error)]}};
    if (s.phase == auth::Phase::SignedIn)
        m["profile"] = {{"id", s.userId}, {"username", s.username}, {"displayName", s.displayName}, {"avatarUrl", s.avatarUrl}};
    return m.dump();
}

class Overlay final : public host::Shell {
public:
    bool start(HINSTANCE instance) {
        configDir_ = configDirectory();
        auth_ = std::make_unique<auth::Session>(std::make_shared<platform::HttpsTransport>(AUTH_ORIGIN), AUTH_ORIGIN);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Overlay::windowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);
        // Ohne Redirection-Bitmap zeichnet nur das WebView; wo die Seite durchsichtig ist, bleibt der Bildschirm sichtbar.
        hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP, kClassName, L"Nexus Overlay", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                                instance, this);
        if (!hwnd_) return false;
        SetWindowRgn(hwnd_, CreateRectRgn(0, 0, 0, 0), FALSE);  // bis die Oberfläche ihre Flächen meldet, nichts abfangen

        SetEnvironmentVariableW(L"WEBVIEW2_DEFAULT_BACKGROUND_COLOR", L"00000000");  // kein weißes Aufblitzen beim Start
        const std::wstring userData = configDir_ + L"\\WebView2";
        auto* done = new Handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>(
            L"{4e8a3389-c9d8-4bd2-b6b5-124fee6cc14d}", [this](HRESULT hr, ICoreWebView2Environment* env) { return onEnvironment(hr, env); });
        const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, userData.c_str(), nullptr, done);
        done->Release();
        if (FAILED(hr)) {
            MessageBoxW(nullptr, L"Die WebView2-Laufzeit fehlt. Bitte die Microsoft Edge WebView2 Runtime installieren.", L"Nexus Overlay", MB_ICONERROR);
            return false;
        }
        return true;
    }

    // host::Shell
    void setVisible(bool visible) override { show(visible, false); }
    void prefsChanged() override { applyPrefs(); }
    std::string openJsonDialog() override { return fileDialog(false, {}); }
    std::string saveJsonDialog(const std::string& suggestedName) override { return fileDialog(true, suggestedName); }
    void openFolder(const std::string& path) override { ShellExecuteW(hwnd_, L"open", toWide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
    void quit() override { DestroyWindow(hwnd_); }

private:
    void fail(const wchar_t* text) {
        ShowWindow(hwnd_, SW_HIDE);
        MessageBoxW(nullptr, text, L"Nexus Overlay", MB_ICONERROR);
        DestroyWindow(hwnd_);
    }

    HRESULT onEnvironment(HRESULT hr, ICoreWebView2Environment* env) {
        if (FAILED(hr) || !env) {
            fail(L"WebView2 konnte nicht gestartet werden.");
            return S_OK;
        }
        LPWSTR browser = nullptr;
        std::string adapter = "WebView2";
        if (SUCCEEDED(env->get_BrowserVersionString(&browser)) && browser) {
            adapter += " " + toUtf8(browser);
            CoTaskMemFree(browser);
        }
        session_ = std::make_unique<host::Session>(toUtf8(configDir_.c_str()), data_, *this, host::SystemInfo{adapter, NEXUS_VERSION, ""});
        placeWindow();
        ShowWindow(hwnd_, SW_SHOW);

        auto* done = new Handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>(
            L"{6c4819f3-c9b7-4260-8127-c9f5bde7f68c}", [this](HRESULT result, ICoreWebView2Controller* controller) { return onController(result, controller); });
        env->CreateCoreWebView2Controller(hwnd_, done);
        done->Release();
        return S_OK;
    }

    HRESULT onController(HRESULT hr, ICoreWebView2Controller* controller) {
        if (FAILED(hr) || !controller) {
            fail(L"Das WebView-Fenster konnte nicht angelegt werden.");
            return S_OK;
        }
        controller_ = controller;
        controller_->AddRef();
        controller_->get_CoreWebView2(&webview_);
        if (auto* c2 = query<ICoreWebView2Controller2>(controller_, L"{c979903e-d4ca-4228-92eb-47ee3fa96eab}")) {
            c2->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{0, 0, 0, 0});
            c2->Release();
        }
        ICoreWebView2Settings* settings = nullptr;
        if (SUCCEEDED(webview_->get_Settings(&settings)) && settings) {
            settings->put_AreDefaultContextMenusEnabled(FALSE);
            settings->put_IsStatusBarEnabled(FALSE);
            settings->put_IsZoomControlEnabled(FALSE);
#ifdef NDEBUG
            settings->put_AreDevToolsEnabled(FALSE);
#endif
            settings->Release();
        }
        // Seite und Assets kommen aus dem Ordner der EXE (web/, assets/) unter einem eigenen Hostnamen.
        if (auto* w3 = query<ICoreWebView2_3>(webview_, L"{A0D6DF20-3B92-416D-AA0C-437A9C727857}")) {
            w3->SetVirtualHostNameToFolderMapping(kVirtualHost, executableDirectory().c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
            w3->Release();
        }
        EventRegistrationToken token{};
        auto* starting = new Handler<ICoreWebView2NavigationStartingEventHandler, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(
            L"{9adbe429-f36d-432b-9ddc-f8881fbd76e3}", [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) {
                // Nur die eigene Oberfläche darf geladen werden.
                LPWSTR uri = nullptr;
                if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                    if (std::wcsncmp(uri, kOrigin, std::wcslen(kOrigin)) != 0) args->put_Cancel(TRUE);
                    CoTaskMemFree(uri);
                }
                return S_OK;
            });
        webview_->add_NavigationStarting(starting, &token);
        starting->Release();
        // Lädt die Seite nicht, läge ein unsichtbares Fenster über allem und finge jeden Klick ab: dann melden und beenden.
        auto* completed = new Handler<ICoreWebView2NavigationCompletedEventHandler, ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*>(
            L"{d33a35bf-1c49-4f98-93ab-006e0533fe1c}", [this](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) {
                BOOL ok = FALSE;
                if (SUCCEEDED(args->get_IsSuccess(&ok)) && !ok && !loaded_) fail(L"Die Oberfläche (web\\index.html neben der EXE) konnte nicht geladen werden.");
                loaded_ = loaded_ || ok;
                return S_OK;
            });
        webview_->add_NavigationCompleted(completed, &token);
        completed->Release();
        auto* message = new Handler<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*>(
            L"{57213f19-00e6-49fa-8e07-898ea01ecbd2}", [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) { return onMessage(args); });
        webview_->add_WebMessageReceived(message, &token);
        message->Release();

        resize();
        applyPrefs();
        webview_->Navigate(kStartUrl);
        return S_OK;
    }

    HRESULT onMessage(ICoreWebView2WebMessageReceivedEventArgs* args) {
        LPWSTR source = nullptr, json = nullptr;
        const bool ours = SUCCEEDED(args->get_Source(&source)) && source && std::wcsncmp(source, kOrigin, std::wcslen(kOrigin)) == 0;
        if (source) CoTaskMemFree(source);
        if (!ours || !session_ || FAILED(args->get_WebMessageAsJson(&json)) || !json) return S_OK;
        const std::string text = toUtf8(json);
        CoTaskMemFree(json);
        // Anmeldung läuft über den Host (WinHTTP, Browser des Systems); alles andere beantwortet die Sitzung.
        const nlohmann::json message = nlohmann::json::parse(text, nullptr, false);
        const std::string type = message.is_object() ? message.value("type", "") : "";
        if (type == "login") {
            auth_->start();
            reportAuth(true);
            SetTimer(hwnd_, kAuthTimer, 250, nullptr);
        } else if (type == "logout" || type == "loginCancel") {
            auth_->signOut();
            reportAuth(true);
        } else if (type == "region") {
            applyRegion(message.value("rects", nlohmann::json::array()));
        } else {
            for (const std::string& reply : session_->handle(text)) post(reply);
        }
        return S_OK;
    }

    // Das Fenster fängt Klicks nur dort ab, wo die Oberfläche etwas zeigt; daneben bleiben Browser, Desktop und Spiel
    // bedienbar. Die Rechtecke kommen in Gerätepixeln relativ zum Fenster (siehe reportRegion in web/js/app.js).
    void applyRegion(const nlohmann::json& rects) {
        HRGN region = CreateRectRgn(0, 0, 0, 0);
        if (rects.is_array()) {
            int count = 0;
            for (const nlohmann::json& r : rects) {
                if (++count > 64 || !r.is_array() || r.size() != 4) break;
                int v[4];
                bool ok = true;
                for (int i = 0; i < 4; ++i) {
                    ok = ok && r[i].is_number_integer();
                    v[i] = ok ? std::clamp(r[i].get<int>(), 0, 100000) : 0;
                }
                if (!ok || v[2] == 0 || v[3] == 0) continue;
                HRGN part = CreateRectRgn(v[0], v[1], v[0] + v[2], v[1] + v[3]);
                CombineRgn(region, region, part, RGN_OR);
                DeleteObject(part);
            }
        }
        SetWindowRgn(hwnd_, region, TRUE);  // das System übernimmt die Region
    }

    // Meldet Änderungen der Anmeldung; mit force auch ohne Änderung. Endet die Anmeldung, endet die Abfrage.
    void reportAuth(bool force) {
        const auth::Status s = auth_->status();
        if (force || s.phase != lastAuth_.phase || s.error != lastAuth_.error) post(authMessage(s));
        lastAuth_ = s;
        if (s.phase != auth::Phase::Starting && s.phase != auth::Phase::Waiting) KillTimer(hwnd_, kAuthTimer);
    }

    void post(const std::string& json) {
        if (webview_) webview_->PostWebMessageAsJson(toWide(json).c_str());
    }

    // fromKey: über die globale Taste ausgelöst, die Oberfläche erfährt es per Nachricht. Sonst kam der Wunsch von ihr.
    void show(bool visible, bool fromKey) {
        visible_ = visible;
        if (fromKey && session_) post(session_->visibleMessage(visible));
        if (visible) {
            KillTimer(hwnd_, kHideTimer);
            if (auto* w3 = query<ICoreWebView2_3>(webview_, L"{A0D6DF20-3B92-416D-AA0C-437A9C727857}")) {
                w3->Resume();
                w3->Release();
            }
            ShowWindow(hwnd_, SW_SHOW);
            if (controller_) controller_->put_IsVisible(TRUE);
            SetForegroundWindow(hwnd_);
            if (controller_) controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        } else {
            SetTimer(hwnd_, kHideTimer, kHideDelayMs, nullptr);
        }
    }

    void finishHide() {
        KillTimer(hwnd_, kHideTimer);
        if (visible_) return;
        if (controller_) controller_->put_IsVisible(FALSE);
        ShowWindow(hwnd_, SW_HIDE);
        if (auto* w3 = query<ICoreWebView2_3>(webview_, L"{A0D6DF20-3B92-416D-AA0C-437A9C727857}")) {
            w3->TrySuspend(nullptr);  // schläft, bis die Taste das Overlay wieder einblendet
            w3->Release();
        }
    }

    void applyPrefs() {
        if (!session_) return;
        const cfg::Prefs& prefs = session_->prefs();
        UnregisterHotKey(hwnd_, kToggleHotkey);
        UnregisterHotKey(hwnd_, kQuitHotkey);
        const UINT toggle = virtualKey(prefs.overlayKey), quitKey = virtualKey(prefs.quitKey);
        if (toggle) RegisterHotKey(hwnd_, kToggleHotkey, MOD_NOREPEAT, toggle);
        if (quitKey && quitKey != toggle) RegisterHotKey(hwnd_, kQuitHotkey, MOD_NOREPEAT, quitKey);
        static const double kZoom[] = {1.0, 1.0, 1.25, 1.5};
        if (controller_) controller_->put_ZoomFactor(kZoom[prefs.scale >= 0 && prefs.scale <= 3 ? prefs.scale : 0]);
        placeWindow();
    }

    void placeWindow() {
        const RECT r = monitorRect(session_ ? session_->prefs().monitor : 0);
        SetWindowPos(hwnd_, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE);
    }

    void resize() {
        if (!controller_) return;
        RECT r;
        GetClientRect(hwnd_, &r);
        controller_->put_Bounds(r);
    }

    std::string fileDialog(bool save, const std::string& suggested) {
        std::string result;
        IFileDialog* dialog = nullptr;
        const HRESULT hr = save ? CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))
                                : CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
        if (FAILED(hr) || !dialog) return result;
        const COMDLG_FILTERSPEC filter[] = {{L"JSON", L"*.json"}};
        dialog->SetFileTypes(1, filter);
        dialog->SetDefaultExtension(L"json");
        if (!suggested.empty()) dialog->SetFileName(toWide(suggested).c_str());
        if (SUCCEEDED(dialog->Show(hwnd_))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)) && item) {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                    result = toUtf8(path);
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dialog->Release();
        return result;
    }

    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
            case WM_HOTKEY:
                if (wp == kToggleHotkey) show(!visible_, true);
                if (wp == kQuitHotkey) quit();
                return 0;
            case WM_TIMER:
                if (wp == kHideTimer) finishHide();
                if (wp == kAuthTimer) reportAuth(false);
                return 0;
            case WM_SIZE:
                resize();
                return 0;
            case WM_DISPLAYCHANGE:
                placeWindow();
                return 0;
            case WM_DESTROY:
                UnregisterHotKey(hwnd_, kToggleHotkey);
                UnregisterHotKey(hwnd_, kQuitHotkey);
                KillTimer(hwnd_, kAuthTimer);
                if (controller_) {
                    controller_->Close();
                    controller_->Release();
                    controller_ = nullptr;
                }
                if (webview_) {
                    webview_->Release();
                    webview_ = nullptr;
                }
                PostQuitMessage(0);
                return 0;
            default:
                return DefWindowProcW(hwnd_, msg, wp, lp);
        }
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE) {
            auto* self = static_cast<Overlay*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->hwnd_ = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->handle(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND hwnd_ = nullptr;
    std::wstring configDir_;
    stub::StubProvider data_;
    std::unique_ptr<host::Session> session_;
    std::unique_ptr<auth::Session> auth_;
    auth::Status lastAuth_;
    ICoreWebView2Controller* controller_ = nullptr;
    ICoreWebView2* webview_ = nullptr;
    bool visible_ = true;
    bool loaded_ = false;
};

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // Nur eine Instanz: ein zweites Overlay würde dieselbe globale Taste belegen wollen.
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\NexusOverlayHost");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    int code = 1;
    {
        Overlay overlay;
        if (overlay.start(instance)) {
            MSG msg;
            while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            code = 0;
        }
    }
    CoUninitialize();
    if (single) CloseHandle(single);
    return code;
}
