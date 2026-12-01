// Prüft den Anmeldeablauf gegen einen nachgestellten Anmeldedienst (ohne Netz, ohne Windows).
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "auth/Auth.h"

namespace {

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "[ok]   " : "[FEHLT]", what);
    if (!ok) ++failures;
}

const std::string kOrigin = "https://cherno-hub.com";
const std::string kId(64, 'a'), kToken(64, 'b');

struct FakeService final : auth::Transport {
    explicit FakeService(std::string pollAnswer) : answer(std::move(pollAnswer)) {}
    auth::HttpResponse postJson(const std::string& path, const std::string&) override {
        std::lock_guard<std::mutex> lock(m);
        if (path == "/auth/start")
            return {201, R"({"sessionId":")" + kId + R"(","pollToken":")" + kToken + R"(","authorizationUrl":")" + kOrigin + "/auth/authorize?state=" + kId + R"(","expiresIn":600,"pollInterval":2})"};
        return {200, answer};
    }
    bool openBrowser(const std::string& url) override {
        std::lock_guard<std::mutex> lock(m);
        opened = url;
        return true;
    }
    std::mutex m;
    std::string answer, opened;
};

auth::Status finish(auth::Session& session) {
    for (int i = 0; i < 400; ++i) {
        const auth::Status s = session.status();
        if (s.phase == auth::Phase::SignedIn || s.phase == auth::Phase::Failed) return s;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return session.status();
}

auth::Status signIn(const std::string& pollAnswer, std::string* opened = nullptr) {
    auto service = std::make_shared<FakeService>(pollAnswer);
    auth::Session session(service, kOrigin, auth::Options{0.001});
    session.start();
    const auth::Status s = finish(session);
    if (opened) *opened = service->opened;
    return s;
}

}  // namespace

int main() {
    std::string opened;
    auth::Status s = signIn(R"({"status":"complete","profile":{"id":"190558638067163226","username":"tako","displayName":"Tako","avatarUrl":"https://cdn.discordapp.com/avatars/190558638067163226/abc123.png?size=128"}})", &opened);
    check(opened == kOrigin + "/auth/authorize?state=" + kId, "Anmeldeseite wird im Browser geöffnet");
    check(s.phase == auth::Phase::SignedIn && s.userId == "190558638067163226" && s.displayName == "Tako" && s.username == "tako", "Profil nach der Anmeldung");
    check(s.avatarUrl == "https://cdn.discordapp.com/avatars/190558638067163226/abc123.png?size=128", "Avatar-Bild von Discord wird übernommen");

    s = signIn(R"({"status":"complete","profile":{"id":"190558638067163226","username":"tako","displayName":"","avatarUrl":"https://example.com/x.png"}})");
    check(s.phase == auth::Phase::SignedIn && s.avatarUrl.empty() && s.displayName == "tako", "fremde Bildadresse wird verworfen, Name fällt auf Benutzernamen zurück");

    s = signIn(R"({"status":"denied"})");
    check(s.phase == auth::Phase::Failed && s.error == auth::Error::Denied, "abgelehnte Anmeldung");

    std::printf("\n%s (%d Fehler)\n", failures ? "PRÜFUNGEN FEHLGESCHLAGEN" : "ALLE PRÜFUNGEN BESTANDEN", failures);
    return failures ? 1 : 0;
}
