#include "auth/Auth.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <nlohmann/json.hpp>

namespace auth {
namespace {

using json = nlohmann::json;

bool isHex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (const char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

bool isSnowflake(const std::string& s) {
    if (s.size() < 16 || s.size() > 22) return false;
    for (const char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

std::string text(const json& j, const char* key) {
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

int number(const json& j, const char* key, int fallback, int lo, int hi) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) return fallback;
    const long long v = it->get<long long>();
    return static_cast<int>(v < lo ? lo : (v > hi ? hi : v));
}

json parse(const std::string& body) {
    json j = json::parse(body, nullptr, false);
    return j.is_object() ? j : json::object();
}

}  // namespace

struct Session::Shared {
    mutable std::mutex mutex;
    std::condition_variable wake;
    Status status;
    unsigned generation = 0;  // jede neue Anmeldung und jeder Abbruch zählt hoch; alte Threads verwerfen ihr Ergebnis

    bool current(unsigned gen) {
        std::lock_guard<std::mutex> lock(mutex);
        return generation == gen;
    }
    void set(unsigned gen, const Status& s) {
        std::lock_guard<std::mutex> lock(mutex);
        if (generation == gen) status = s;
    }
    void fail(unsigned gen, Error e) {
        Status s;
        s.phase = Phase::Failed;
        s.error = e;
        set(gen, s);
    }
    // false, sobald die Anmeldung verworfen wurde.
    bool sleep(unsigned gen, double seconds) {
        std::unique_lock<std::mutex> lock(mutex);
        wake.wait_for(lock, std::chrono::duration<double>(seconds), [&] { return generation != gen; });
        return generation == gen;
    }
};

namespace {

void run(std::shared_ptr<Session::Shared> shared, std::shared_ptr<Transport> transport, std::string origin, Options options, unsigned gen);

}  // namespace

Session::Session(std::shared_ptr<Transport> transport, std::string origin, Options options)
    : shared_(std::make_shared<Shared>()), transport_(std::move(transport)), origin_(std::move(origin)), options_(options) {}

Session::~Session() { cancel(); }

Status Session::status() const {
    std::lock_guard<std::mutex> lock(shared_->mutex);
    return shared_->status;
}

void Session::cancel() {
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        ++shared_->generation;
        shared_->status = Status{};
    }
    shared_->wake.notify_all();
}

void Session::signOut() { cancel(); }

void Session::start() {
    unsigned gen;
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        gen = ++shared_->generation;
        shared_->status = Status{};
        shared_->status.phase = Phase::Starting;
    }
    shared_->wake.notify_all();
    // Der Thread hält Zustand und Transport selbst am Leben; er endet spätestens mit Ablauf der Sitzung.
    std::thread(run, shared_, transport_, origin_, options_, gen).detach();
}

namespace {

void run(std::shared_ptr<Session::Shared> shared, std::shared_ptr<Transport> transport, std::string origin, Options options, unsigned gen) {
    const HttpResponse started = transport->postJson("/auth/start", "{}");
    if (!shared->current(gen)) return;
    if (started.status != 201) {
        shared->fail(gen, started.status == 0 ? Error::Network : started.status == 503 ? Error::NotConfigured : started.status == 429 ? Error::RateLimited : Error::Protocol);
        return;
    }
    const json first = parse(started.body);
    const std::string sessionId = text(first, "sessionId"), pollToken = text(first, "pollToken");
    // Die Adresse für den Browser wird nicht ungeprüft übernommen: nur die eigene Anmeldeseite mit dieser Sitzung.
    if (!isHex64(sessionId) || !isHex64(pollToken) || text(first, "authorizationUrl") != origin + "/auth/authorize?state=" + sessionId) {
        shared->fail(gen, Error::Protocol);
        return;
    }
    const int expiresIn = number(first, "expiresIn", 600, 30, 600);
    const int interval = number(first, "pollInterval", 2, 1, 10);

    if (!transport->openBrowser(origin + "/auth/authorize?state=" + sessionId)) {
        shared->fail(gen, Error::Browser);
        return;
    }
    Status waiting;
    waiting.phase = Phase::Waiting;
    shared->set(gen, waiting);

    const std::string pollBody = json{{"sessionId", sessionId}, {"pollToken", pollToken}}.dump();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(expiresIn * options.timeScale);
    int transportFailures = 0;
    while (std::chrono::steady_clock::now() < deadline) {
        if (!shared->sleep(gen, interval * options.timeScale)) return;
        const HttpResponse polled = transport->postJson("/auth/poll", pollBody);
        if (!shared->current(gen)) return;
        if (polled.status == 0) {
            // Kurze Aussetzer überbrücken; die Sitzung beim Dienst läuft weiter.
            if (++transportFailures >= 5) {
                shared->fail(gen, Error::Network);
                return;
            }
            continue;
        }
        transportFailures = 0;
        if (polled.status == 410) {
            shared->fail(gen, Error::Expired);
            return;
        }
        if (polled.status != 200) {
            shared->fail(gen, Error::Protocol);
            return;
        }
        const json answer = parse(polled.body);
        const std::string state = text(answer, "status");
        if (state == "pending") continue;
        if (state == "denied") {
            shared->fail(gen, Error::Denied);
            return;
        }
        if (state != "complete" || !answer.contains("profile") || !answer["profile"].is_object()) {
            shared->fail(gen, Error::Protocol);
            return;
        }
        const json& profile = answer["profile"];
        Status done;
        done.phase = Phase::SignedIn;
        done.userId = text(profile, "id");
        done.username = text(profile, "username");
        done.displayName = text(profile, "displayName");
        if (!isSnowflake(done.userId) || done.username.empty() || done.username.size() > 320 || done.displayName.size() > 320) {
            shared->fail(gen, Error::Protocol);
            return;
        }
        if (done.displayName.empty()) done.displayName = done.username;
        // Nur Bilder von Discords eigenem Server übernehmen; alles andere bleibt leer (Initialen statt Bild).
        const std::string avatar = text(profile, "avatarUrl");
        if (avatar.rfind("https://cdn.discordapp.com/avatars/", 0) == 0 && avatar.size() <= 200 && avatar.find_first_of("\"'<> ") == std::string::npos) done.avatarUrl = avatar;
        shared->set(gen, done);
        return;
    }
    shared->fail(gen, Error::Expired);
}

}  // namespace

std::string initials(const std::string& name) {
    std::string out;
    int letters = 0;
    bool wordStart = true;
    for (size_t i = 0; i < name.size() && letters < 2;) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (i + len > name.size()) break;
        const bool separator = c == ' ' || c == '_' || c == '-' || c == '.';
        if (separator) {
            wordStart = true;
        } else if (wordStart) {
            if (len == 1)
                out.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : static_cast<char>(c));
            else
                out.append(name, i, len);
            ++letters;
            wordStart = false;
        }
        i += len;
    }
    return out.empty() ? "?" : out;
}

}  // namespace auth
