#pragma once
#include <string>

#include "auth/Auth.h"

namespace platform {

// HTTPS über WinHTTP mit Zertifikatsprüfung des Systems, ohne Weiterleitungen. Jede Anfrage baut ihre
// eigene Verbindung auf, das Objekt hält nur den Hostnamen.
class HttpsTransport final : public auth::Transport {
public:
    // origin: "https://host" ohne Pfad. Andere Schemata werden abgelehnt (jede Anfrage scheitert).
    explicit HttpsTransport(const std::string& origin);
    auth::HttpResponse postJson(const std::string& path, const std::string& body) override;
    bool openBrowser(const std::string& url) override;

private:
    std::wstring host_;
    std::string origin_;
};

}  // namespace platform
