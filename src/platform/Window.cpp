#include "platform/Window.h"

#include <windows.h>

#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <shlobj.h>
#include <shobjidl.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace platform {
namespace {

const wchar_t kClassName[] = L"AnalyseOverlayWindow";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
constexpr DWORD kExStyle = WS_EX_NOREDIRECTIONBITMAP;
constexpr UINT_PTR kMoveTimer = 1;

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

SIZE windowSizeForClient(int clientW, int clientH, UINT dpi) {
    RECT r{0, 0, clientW, clientH};
    AdjustWindowRectExForDpi(&r, kStyle, FALSE, kExStyle, dpi);
    return {r.right - r.left, r.bottom - r.top};
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    Window* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self || !self->handle()) return DefWindowProcW(hwnd, msg, wp, lp);
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
    bool handled = false;
    const LRESULT result = static_cast<LRESULT>(self->handleMessage(msg, static_cast<unsigned long long>(wp), static_cast<long long>(lp), handled));
    return handled ? result : DefWindowProcW(hwnd, msg, wp, lp);
}

std::string fileDialog(HWND owner, bool save, const std::string& suggested) {
    std::string result;
    IFileDialog* dialog = nullptr;
    const HRESULT hr = save ? CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))
                            : CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (FAILED(hr) || !dialog) return result;
    const COMDLG_FILTERSPEC filter[] = {{L"JSON", L"*.json"}};
    dialog->SetFileTypes(1, filter);
    dialog->SetDefaultExtension(L"json");
    if (!suggested.empty()) dialog->SetFileName(toWide(suggested).c_str());
    if (SUCCEEDED(dialog->Show(owner))) {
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

}  // namespace

void enableDpiAwareness() { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); }

double seconds() {
    static LARGE_INTEGER freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(freq.QuadPart);
}

std::string configDirectory() {
    PWSTR base = nullptr;
    std::wstring dir = L".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &base)) && base) {
        dir = base;
        CoTaskMemFree(base);
    }
    dir += L"\\AnalyseOverlay";
    CreateDirectoryW(dir.c_str(), nullptr);
    return toUtf8(dir.c_str());
}

std::string executableDirectory() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path, n);
    const size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir.resize(slash);
    return toUtf8(dir.c_str());
}

std::string openJsonDialog(void* owner) { return fileDialog(static_cast<HWND>(owner), false, {}); }
std::string saveJsonDialog(void* owner, const std::string& suggestedName) { return fileDialog(static_cast<HWND>(owner), true, suggestedName); }

bool Window::create(const wchar_t* title, int clientWidth, int clientHeight, int minClientWidth, int minClientHeight, const Placement& saved) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));  // res/app.rc
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.lpszClassName = kClassName;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    minWidth_ = minClientWidth;
    minHeight_ = minClientHeight;
    HWND hwnd = CreateWindowExW(kExStyle, kClassName, title, kStyle, CW_USEDEFAULT, CW_USEDEFAULT, clientWidth, clientHeight, nullptr, nullptr, instance, this);
    if (!hwnd) return false;
    hwnd_ = hwnd;

    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

    if (saved.valid && saved.width > 0 && saved.height > 0) {
        SetWindowPos(hwnd, nullptr, saved.x, saved.y, saved.width, saved.height, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        // Zielgröße für die DPI des Monitors berechnen und im Arbeitsbereich zentrieren.
        const UINT dpi = GetDpiForWindow(hwnd);
        SIZE size = windowSizeForClient(MulDiv(clientWidth, static_cast<int>(dpi), 96), MulDiv(clientHeight, static_cast<int>(dpi), 96), dpi);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        const int workW = mi.rcWork.right - mi.rcWork.left, workH = mi.rcWork.bottom - mi.rcWork.top;
        if (size.cx > workW) size.cx = workW;
        if (size.cy > workH) size.cy = workH;
        SetWindowPos(hwnd, nullptr, mi.rcWork.left + (workW - size.cx) / 2, mi.rcWork.top + (workH - size.cy) / 2, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    scale_ = static_cast<float>(GetDpiForWindow(hwnd)) / 96.0f;
    RECT rc;
    GetClientRect(hwnd, &rc);
    width_ = rc.right - rc.left;
    height_ = rc.bottom - rc.top;
    if (saved.valid && saved.maximized) ShowWindow(hwnd, SW_MAXIMIZE);
    return true;
}

void Window::show() {
    HWND hwnd = static_cast<HWND>(hwnd_);
    if (!IsWindowVisible(hwnd)) ShowWindow(hwnd, IsZoomed(hwnd) ? SW_SHOWMAXIMIZED : SW_SHOW);
    UpdateWindow(hwnd);
}

void Window::destroy() {
    if (hwnd_) DestroyWindow(static_cast<HWND>(hwnd_));
    hwnd_ = nullptr;
}

void Window::close() {
    if (hwnd_) PostMessageW(static_cast<HWND>(hwnd_), WM_CLOSE, 0, 0);
}

bool Window::pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

Placement Window::placement() const {
    Placement p;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (!hwnd_ || !GetWindowPlacement(static_cast<HWND>(hwnd_), &wp)) return p;
    p.x = wp.rcNormalPosition.left;
    p.y = wp.rcNormalPosition.top;
    p.width = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
    p.height = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
    p.maximized = wp.showCmd == SW_SHOWMAXIMIZED;
    p.valid = true;
    return p;
}

long long Window::handleMessage(unsigned msg, unsigned long long wparam, long long lparam, bool& handled) {
    HWND hwnd = static_cast<HWND>(hwnd_);
    const WPARAM wp = static_cast<WPARAM>(wparam);
    const LPARAM lp = static_cast<LPARAM>(lparam);
    handled = true;
    switch (msg) {
        case WM_SIZE:
            minimized_ = wp == SIZE_MINIMIZED;
            if (!minimized_) {
                width_ = LOWORD(lp);
                height_ = HIWORD(lp);
                if (onResize) onResize(width_, height_);
                // Sofort neu zeichnen: beim Größenziehen läuft die normale Schleife nicht.
                if (inSizeMove_ && onFrame) onFrame();
            }
            return 0;
        case WM_ENTERSIZEMOVE:
            inSizeMove_ = true;
            SetTimer(hwnd, kMoveTimer, 8, nullptr);
            return 0;
        case WM_EXITSIZEMOVE:
            inSizeMove_ = false;
            KillTimer(hwnd, kMoveTimer);
            return 0;
        case WM_TIMER:
            if (wp == kMoveTimer && onFrame) onFrame();
            return 0;
        case WM_GETMINMAXINFO: {
            const UINT dpi = GetDpiForWindow(hwnd);
            const SIZE min = windowSizeForClient(MulDiv(minWidth_, static_cast<int>(dpi), 96), MulDiv(minHeight_, static_cast<int>(dpi), 96), dpi);
            auto* info = reinterpret_cast<MINMAXINFO*>(lp);
            info->ptMinTrackSize.x = min.cx;
            info->ptMinTrackSize.y = min.cy;
            return 0;
        }
        case WM_DPICHANGED: {
            scale_ = static_cast<float>(HIWORD(wp)) / 96.0f;
            const RECT* r = reinterpret_cast<const RECT*>(lp);
            if (onDpiChanged) onDpiChanged(scale_);
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hwnd, nullptr);
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    handled = false;
    return 0;
}

FrameLimiter::FrameLimiter() {
    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer_) timer_ = CreateWaitableTimerW(nullptr, TRUE, nullptr);
}

FrameLimiter::~FrameLimiter() {
    if (timer_) CloseHandle(static_cast<HANDLE>(timer_));
}

void FrameLimiter::wait(int framesPerSecond) {
    if (framesPerSecond <= 0) return;
    const double interval = 1.0 / static_cast<double>(framesPerSecond);
    const double now = seconds();
    if (next_ < now - interval || next_ > now + interval) next_ = now;
    next_ += interval;
    const double remaining = next_ - seconds();
    if (remaining <= 0 || !timer_) return;
    LARGE_INTEGER due;
    due.QuadPart = -static_cast<LONGLONG>(remaining * 1e7);
    if (SetWaitableTimer(static_cast<HANDLE>(timer_), &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(static_cast<HANDLE>(timer_), 100);
}

}  // namespace platform
