#include "platform/Net.h"

#include <windows.h>

#include <shellapi.h>
#include <winhttp.h>

namespace platform {
namespace {

constexpr size_t kMaxBody = 16384;
constexpr int kTimeoutMs = 10000;

std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    return w;
}

struct Handle {
    HINTERNET h = nullptr;
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
};

}  // namespace

HttpsTransport::HttpsTransport(const std::string& origin) : origin_(origin) {
    static const char scheme[] = "https://";
    const size_t n = sizeof(scheme) - 1;
    if (origin.compare(0, n, scheme) != 0) return;
    const std::string host = origin.substr(n);
    // Nur ein reiner Hostname: kein Pfad, kein Port, keine Zugangsdaten.
    if (host.empty() || host.find_first_of("/:@?#") != std::string::npos) return;
    host_ = widen(host);
}

auth::HttpResponse HttpsTransport::postJson(const std::string& path, const std::string& body) {
    auth::HttpResponse out;
    if (host_.empty()) return out;
    Handle session, connection, request;
    session.h = WinHttpOpen(L"AnalyseOverlay", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.h) return out;
    WinHttpSetTimeouts(session.h, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    connection.h = WinHttpConnect(session.h, host_.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection.h) return out;
    request.h = WinHttpOpenRequest(connection.h, L"POST", widen(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request.h) return out;
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));

    const DWORD size = static_cast<DWORD>(body.size());
    if (!WinHttpSendRequest(request.h, L"Content-Type: application/json\r\n", static_cast<DWORD>(-1), size ? const_cast<char*>(body.data()) : WINHTTP_NO_REQUEST_DATA, size, size, 0)) return out;
    if (!WinHttpReceiveResponse(request.h, nullptr)) return out;

    DWORD status = 0, statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) return out;

    std::string received;
    char chunk[2048];
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(request.h, chunk, sizeof(chunk), &got)) return out;
        if (got == 0) break;
        if (received.size() + got > kMaxBody) return out;  // unerwartet große Antwort: als Fehler werten
        received.append(chunk, got);
    }
    out.status = static_cast<int>(status);
    out.body = std::move(received);
    return out;
}

bool HttpsTransport::openBrowser(const std::string& url) {
    // Nur Adressen des eigenen Dienstes an die Shell geben.
    if (host_.empty() || url.compare(0, origin_.size() + 1, origin_ + "/") != 0) return false;
    const HINSTANCE r = ShellExecuteW(nullptr, L"open", widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(r) > 32;
}

}  // namespace platform
