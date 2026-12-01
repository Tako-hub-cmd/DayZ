#pragma once
#include <memory>
#include <string>

// Anmeldung über den eigenen Dienst (Cloudflare Worker). Die Anwendung kennt weder Client Secret noch
// Discord-Token: Sie startet eine Sitzung, öffnet die Anmeldeseite im Browser und fragt das Ergebnis ab.
// Diese Schicht ist plattformneutral; HTTPS und Browserstart kommen über Transport aus platform/.
namespace auth {

enum class Phase { SignedOut, Starting, Waiting, SignedIn, Failed };
enum class Error { None, Network, NotConfigured, RateLimited, Expired, Denied, Protocol, Browser };

struct Status {
    Phase phase = Phase::SignedOut;
    Error error = Error::None;
    std::string userId, username, displayName;  // nur bei SignedIn gefüllt
    std::string avatarUrl;  // leer oder https://cdn.discordapp.com/avatars/…
};

struct HttpResponse {
    int status = 0;  // 0: keine Verbindung oder TLS-Fehler
    std::string body;
};

// Muss ohne gemeinsamen Zustand auskommen: postJson läuft auf einem Arbeitsthread und kann das Objekt,
// das die Sitzung besitzt, überleben.
class Transport {
public:
    virtual ~Transport() = default;
    virtual HttpResponse postJson(const std::string& path, const std::string& body) = 0;
    virtual bool openBrowser(const std::string& url) = 0;
};

struct Options {
    double timeScale = 1.0;  // nur für Tests: verkürzt die Wartezeiten zwischen den Abfragen
};

class Session {
public:
    // origin ohne Schrägstrich am Ende, z. B. "https://cherno-hub.com".
    Session(std::shared_ptr<Transport> transport, std::string origin, Options options = {});
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void start();    // neue Anmeldung; eine laufende wird verworfen
    void cancel();   // laufende Anmeldung verwerfen, zurück zu SignedOut
    void signOut();  // wie cancel, auch nach erfolgreicher Anmeldung
    Status status() const;

    struct Shared;  // intern, vom Arbeitsthread geteilt

private:
    std::shared_ptr<Shared> shared_;
    std::shared_ptr<Transport> transport_;
    std::string origin_;
    Options options_;
};

// Bis zu zwei Anfangsbuchstaben für den Avatar (UTF-8, ASCII wird groß geschrieben).
std::string initials(const std::string& name);

}  // namespace auth
