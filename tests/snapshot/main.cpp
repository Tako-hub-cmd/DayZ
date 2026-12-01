// Headless-Prüfung der UI-Schicht ohne Windows und ohne GPU.
// Baut dieselben Quellen aus src/ui, src/theme, src/assets, src/config und src/stub, zeichnet die ImGui-Daten
// mit einem kleinen Software-Rasterizer und schreibt Bilder (PPM). Zusätzlich: Tastaturpfad, Esc-Ebenen,
// Allokationen und CPU-Zeit je Frame. Der Direct3D-Pfad und die Fensterschicht werden hier NICHT geprüft.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "assets/Fonts.h"
#include "assets/Model.h"
#include "auth/Auth.h"
#include "ui/controls/Controls.h"
#include "render/Scene.h"
#include "stub/StubProvider.h"
#include "ui/AppState.h"
#include "ui/Options.h"
#include "ui/Ui.h"
#include "ui/screens/Screens.h"

static long long g_allocations = 0;
void* operator new(std::size_t n) {
    ++g_allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace {

struct Image {
    int w = 0, h = 0;
    std::vector<unsigned char> px;  // RGBA
    void resize(int width, int height) {
        w = width;
        h = height;
        px.assign(static_cast<size_t>(w) * h * 4, 0);
    }
};

// Software-Fassung des 3D-Viewports: dieselben Netze, dieselbe Objektliste, flach schattiert mit Tiefenpuffer.
class SoftViewport final : public render::IViewport3D {
public:
    explicit SoftViewport(const assets::ModelData& model) : model_(model), scene_(render::buildScene(model)) {}
    void submit(const render::ViewportFrame& f) override {
        frame_ = f;
        valid_ = true;
    }
    ImTextureID texture() const override { return static_cast<ImTextureID>(reinterpret_cast<intptr_t>(this)); }

    void render() {
        if (!valid_) return;
        const render::ViewportFrame& f = frame_;
        image.resize(f.width, f.height);
        std::vector<float> depth(static_cast<size_t>(f.width) * f.height, 1e9f);
        for (size_t i = 0; i < image.px.size(); i += 4) {
            for (int k = 0; k < 3; ++k) image.px[i + k] = static_cast<unsigned char>(f.background[k] * 255.0f);
            image.px[i + 3] = 255;
        }
        const core::Mat4 viewProj = core::mul(f.view, f.proj);
        const core::Vec3 light = core::normalize({0.45f, -0.80f, 0.40f});
        for (int item = 0; item < f.itemCount; ++item) {
            const render::ViewportItem& it = f.items[item];
            const render::MeshRange range = scene_.ranges[static_cast<int>(it.mesh)];
            for (unsigned t = range.first; t + 2 < range.first + range.count; t += 3) {
                float sx[3], sy[3], sz[3];
                core::Vec3 world[3];
                bool ok = true;
                for (int k = 0; k < 3; ++k) {
                    world[k] = core::transformPoint(scene_.mesh[t + k].position, it.model);
                    const core::Vec4 c = core::transform({world[k].x, world[k].y, world[k].z, 1.0f}, viewProj);
                    if (c.w <= 1e-4f) ok = false;
                    sx[k] = (c.x / c.w * 0.5f + 0.5f) * f.width;
                    sy[k] = (1.0f - (c.y / c.w * 0.5f + 0.5f)) * f.height;
                    sz[k] = c.z / c.w;
                }
                if (!ok) continue;
                const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
                if (area <= 0) continue;  // Rückseite (im Uhrzeigersinn = vorn, y zeigt nach unten)
                const core::Vec3 n = core::normalize(core::transformDir(scene_.mesh[t].normal, it.model));
                const core::Vec3 v = core::normalize(f.eye - world[0]);
                const float shade = (0.42f + 0.58f * core::clampf(-core::dot(n, light), 0, 1)) * f.light;
                const float rim = std::pow(1.0f - core::clampf(core::dot(n, v), 0, 1), 2.6f) * f.rim[3] * f.light;
                const float fog = core::clampf(1.0f - std::exp(-core::length(f.eye - world[0]) * f.fog), 0, 1);
                unsigned char col[3];
                for (int k = 0; k < 3; ++k) {
                    const float lit = core::clampf(it.color[k] * shade + f.rim[k] * rim, 0, 1);
                    col[k] = static_cast<unsigned char>((lit + (f.background[k] - lit) * fog) * 255.0f);
                }
                const int x0 = std::max(0, static_cast<int>(std::floor(std::min({sx[0], sx[1], sx[2]}))));
                const int x1 = std::min(f.width - 1, static_cast<int>(std::ceil(std::max({sx[0], sx[1], sx[2]}))));
                const int y0 = std::max(0, static_cast<int>(std::floor(std::min({sy[0], sy[1], sy[2]}))));
                const int y1 = std::min(f.height - 1, static_cast<int>(std::ceil(std::max({sy[0], sy[1], sy[2]}))));
                for (int y = y0; y <= y1; ++y) {
                    for (int x = x0; x <= x1; ++x) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        const float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
                        const float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
                        const float w2 = 1.0f - w0 - w1;
                        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                        const float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
                        float& d = depth[static_cast<size_t>(y) * f.width + x];
                        if (z >= d) continue;
                        d = z;
                        unsigned char* p = &image.px[(static_cast<size_t>(y) * f.width + x) * 4];
                        p[0] = col[0];
                        p[1] = col[1];
                        p[2] = col[2];
                    }
                }
            }
        }
        if (f.skeleton) {
            for (const assets::Joint& j : model_.joints) {
                if (j.parent < 0) continue;
                float ax, ay, bx, by;
                if (!core::project(core::transformPoint(model_.joints[static_cast<size_t>(j.parent)].position, f.skeletonModel), viewProj, f.width, f.height, ax, ay)) continue;
                if (!core::project(core::transformPoint(j.position, f.skeletonModel), viewProj, f.width, f.height, bx, by)) continue;
                const int steps = static_cast<int>(std::max(std::fabs(bx - ax), std::fabs(by - ay))) + 1;
                for (int s = 0; s <= steps; ++s) {
                    const int x = static_cast<int>(ax + (bx - ax) * s / steps), y = static_cast<int>(ay + (by - ay) * s / steps);
                    if (x < 0 || y < 0 || x >= f.width || y >= f.height) continue;
                    unsigned char* p = &image.px[(static_cast<size_t>(y) * f.width + x) * 4];
                    for (int k = 0; k < 3; ++k) p[k] = static_cast<unsigned char>(f.bone[k] * 255.0f);
                }
            }
        }
    }
    Image image;

private:
    const assets::ModelData& model_;
    render::SceneGeometry scene_;
    render::ViewportFrame frame_;
    bool valid_ = false;
};

class FakeServices final : public ui::Services {
public:
    std::string openJsonDialog() override { return importPath; }
    std::string saveJsonDialog(const std::string&) override { return {}; }
    const char* adapterName() const override { return "Software-Rasterizer (Test)"; }
    bool softwareRenderer() const override { return true; }
    float frameMs() const override { return lastMs; }
    void prefsChanged() override { ++prefsChanges; }
    void signIn() override { ++signIns; }
    void cancelSignIn() override { ++cancels; }
    void signOut() override { ++signOuts; }
    int signIns = 0, cancels = 0, signOuts = 0;
    std::string importPath;
    float lastMs = 0;
    int prefsChanges = 0;
};

// Anmeldedienst als Attrappe: beantwortet /auth/start und /auth/poll nach Skript, ohne Netzwerk.
class FakeTransport final : public auth::Transport {
public:
    auth::HttpResponse postJson(const std::string& path, const std::string& body) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (path == "/auth/start") return start;
        ++polls;
        lastPollBody = body;
        return onPoll ? onPoll(polls) : auth::HttpResponse{};
    }
    bool openBrowser(const std::string& url) override {
        std::lock_guard<std::mutex> lock(mutex);
        opened = url;
        return browserOk;
    }
    std::mutex mutex;
    auth::HttpResponse start;
    std::function<auth::HttpResponse(int)> onPoll;
    std::string opened, lastPollBody;
    int polls = 0;
    bool browserOk = true;
};

auth::Status waitFor(auth::Session& session, auth::Phase a, auth::Phase b) {
    for (int i = 0; i < 2000; ++i) {
        const auth::Status s = session.status();
        if (s.phase == a || s.phase == b) return s;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return session.status();
}

// Zeichnet ImDrawData in ein RGBA-Bild. Texturen: Atlas (ImTextureData) oder der Software-Viewport.
void rasterize(const ImDrawData* dd, Image& out, const SoftViewport* viewport) {
    for (const ImDrawList* list : dd->CmdLists) {
        const ImDrawVert* vtx = list->VtxBuffer.Data;
        const ImDrawIdx* idx = list->IdxBuffer.Data;
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            const int cx0 = std::max(0, static_cast<int>(cmd.ClipRect.x)), cy0 = std::max(0, static_cast<int>(cmd.ClipRect.y));
            const int cx1 = std::min(out.w, static_cast<int>(cmd.ClipRect.z)), cy1 = std::min(out.h, static_cast<int>(cmd.ClipRect.w));
            const ImTextureID id = cmd.GetTexID();
            const unsigned char* tex = nullptr;
            int tw = 0, th = 0, bpp = 4;
            if (viewport && id == viewport->texture()) {
                tex = viewport->image.px.data();
                tw = viewport->image.w;
                th = viewport->image.h;
            } else if (id != ImTextureID_Invalid) {
                const ImTextureData* td = reinterpret_cast<const ImTextureData*>(static_cast<intptr_t>(id));
                tex = td->Pixels;
                tw = td->Width;
                th = td->Height;
                bpp = td->BytesPerPixel;
            }
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawVert& a = vtx[cmd.VtxOffset + idx[cmd.IdxOffset + i]];
                const ImDrawVert& b = vtx[cmd.VtxOffset + idx[cmd.IdxOffset + i + 1]];
                const ImDrawVert& c = vtx[cmd.VtxOffset + idx[cmd.IdxOffset + i + 2]];
                const float area = (b.pos.x - a.pos.x) * (c.pos.y - a.pos.y) - (c.pos.x - a.pos.x) * (b.pos.y - a.pos.y);
                if (area == 0.0f) continue;
                const int x0 = std::max(cx0, static_cast<int>(std::floor(std::min({a.pos.x, b.pos.x, c.pos.x}))));
                const int x1 = std::min(cx1 - 1, static_cast<int>(std::ceil(std::max({a.pos.x, b.pos.x, c.pos.x}))));
                const int y0 = std::max(cy0, static_cast<int>(std::floor(std::min({a.pos.y, b.pos.y, c.pos.y}))));
                const int y1 = std::min(cy1 - 1, static_cast<int>(std::ceil(std::max({a.pos.y, b.pos.y, c.pos.y}))));
                for (int y = y0; y <= y1; ++y) {
                    for (int x = x0; x <= x1; ++x) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        const float w0 = ((b.pos.x - px) * (c.pos.y - py) - (c.pos.x - px) * (b.pos.y - py)) / area;
                        const float w1 = ((c.pos.x - px) * (a.pos.y - py) - (a.pos.x - px) * (c.pos.y - py)) / area;
                        const float w2 = 1.0f - w0 - w1;
                        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                        float col[4];
                        for (int k = 0; k < 4; ++k)
                            col[k] = (w0 * ((a.col >> (k * 8)) & 0xFF) + w1 * ((b.col >> (k * 8)) & 0xFF) + w2 * ((c.col >> (k * 8)) & 0xFF)) / 255.0f;
                        if (tex && tw > 0) {
                            const float u = w0 * a.uv.x + w1 * b.uv.x + w2 * c.uv.x, v = w0 * a.uv.y + w1 * b.uv.y + w2 * c.uv.y;
                            // Bilinear, wie der Sampler der Backends.
                            const float fx = u * tw - 0.5f, fy = v * th - 0.5f;
                            const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
                            const float tx = fx - ix, ty = fy - iy;
                            float texel[4] = {0, 0, 0, 0};
                            for (int j = 0; j < 2; ++j) {
                                for (int k = 0; k < 2; ++k) {
                                    const int sxp = std::clamp(ix + k, 0, tw - 1), syp = std::clamp(iy + j, 0, th - 1);
                                    const unsigned char* t = tex + (static_cast<size_t>(syp) * tw + sxp) * bpp;
                                    const float wgt = (k ? tx : 1 - tx) * (j ? ty : 1 - ty);
                                    if (bpp == 4) {
                                        for (int q = 0; q < 4; ++q) texel[q] += t[q] / 255.0f * wgt;
                                    } else {
                                        for (int q = 0; q < 3; ++q) texel[q] += wgt;
                                        texel[3] += t[0] / 255.0f * wgt;
                                    }
                                }
                            }
                            for (int q = 0; q < 4; ++q) col[q] *= texel[q];
                        }
                        unsigned char* p = &out.px[(static_cast<size_t>(y) * out.w + x) * 4];
                        for (int k = 0; k < 3; ++k) p[k] = static_cast<unsigned char>((col[k] * col[3] + p[k] / 255.0f * (1 - col[3])) * 255.0f + 0.5f);
                        p[3] = 255;
                    }
                }
            }
        }
    }
}

struct Harness {
    ui::Ui ui;
    ui::AppState state;
    ui::Shell shell;
    stub::StubProvider provider;
    FakeServices services;
    assets::ModelData model;
    SoftViewport* viewport = nullptr;
    std::unique_ptr<cfg::SlotStore> slots;
    std::string outDir;
    double time = 0;
    int width = 1600, height = 1000;
    float scale = 1.0f;
    int failures = 0;

    void check(bool ok, const char* what) {
        std::printf("%s  %s\n", ok ? "[ok]  " : "[FAIL]", what);
        if (!ok) ++failures;
    }

    void applyScale(float s, int w, int h) {
        scale = s;
        width = w;
        height = h;
        ui.s = s;
        theme::applyToImGui(ui.t, s, ImGui::GetStyle());
        ui.fx.rebuild(ImGui::GetIO().Fonts, s, std::floor(ui.t.radiusOuter * s + 0.5f), std::floor(ui.t.radiusControl * s + 0.5f));
    }

    void updateTextures() {
        for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
            if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates) {
                tex->SetTexID(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(tex)));
                tex->SetStatus(ImTextureStatus_OK);
            } else if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0) {
                tex->SetTexID(ImTextureID_Invalid);
                tex->SetStatus(ImTextureStatus_Destroyed);
            }
        }
    }

    double frame() {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        io.DeltaTime = 1.0f / 60.0f;
        time += 1.0 / 60.0;
        const auto t0 = std::chrono::steady_clock::now();
        ImGui::NewFrame();
        ui.beginFrame(io.DeltaTime, time);
        shell.draw(ui, state);
        ui.endFrame();
        ImGui::Render();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        updateTextures();
        services.lastMs = static_cast<float>(ms);
        return ms;
    }
    void frames(int n) {
        for (int i = 0; i < n; ++i) frame();
    }
    void key(ImGuiKey k, bool ctrl = false, bool shift = false) {
        ImGuiIO& io = ImGui::GetIO();
        if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl, true);
        if (shift) io.AddKeyEvent(ImGuiMod_Shift, true);
        io.AddKeyEvent(k, true);
        frame();
        io.AddKeyEvent(k, false);
        if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl, false);
        if (shift) io.AddKeyEvent(ImGuiMod_Shift, false);
        frame();
    }
    void mouseMove(float x, float y) {
        ImGui::GetIO().AddMousePosEvent(x * scale, y * scale);
        frames(2);
    }
    void mouseDown() {
        ImGui::GetIO().AddMouseButtonEvent(0, true);
        frame();
    }
    void mouseUp() {
        ImGui::GetIO().AddMouseButtonEvent(0, false);
        frame();
    }
    void click(float x, float y) {
        mouseMove(x, y);
        mouseDown();
        mouseUp();
    }
    void type(const char* text) {
        ImGui::GetIO().AddInputCharactersUTF8(text);
        frame();
    }

    void shot(const char* name) {
        frame();
        Image img;
        img.resize(width, height);
        const ImU32 base = ui.t.base;
        for (size_t i = 0; i < img.px.size(); i += 4) {
            img.px[i] = base & 0xFF;
            img.px[i + 1] = (base >> 8) & 0xFF;
            img.px[i + 2] = (base >> 16) & 0xFF;
            img.px[i + 3] = 255;
        }
        viewport->render();
        rasterize(ImGui::GetDrawData(), img, viewport);
        const std::string path = outDir + "/" + name + ".ppm";
        std::ofstream out(path, std::ios::binary);
        out << "P6\n" << img.w << " " << img.h << "\n255\n";
        for (size_t i = 0; i < img.px.size(); i += 4) out.write(reinterpret_cast<const char*>(&img.px[i]), 3);
        std::printf("       Bild %s (%dx%d)\n", path.c_str(), img.w, img.h);
    }
};

}  // namespace

int main(int argc, char** argv) {
    const std::string assetDir = argc > 1 ? argv[1] : "assets";
    Harness h;
    h.outDir = argc > 2 ? argv[2] : "snapshots";
    std::filesystem::create_directories(h.outDir);
    const std::string work = h.outDir + "/work";
    std::filesystem::remove_all(work);

    std::string error;
    h.check(assets::loadModel(assetDir + "/models/operator.glb", h.model, error), "Modell (GLB) geladen");
    std::printf("       %zu Dreiecke, %zu Gelenke, Höhe %.2f m\n", h.model.vertices.size() / 3, h.model.joints.size(), static_cast<double>(h.model.boundsMax.y - h.model.boundsMin.y));
    SoftViewport viewport(h.model);
    h.viewport = &viewport;

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DisplaySize = ImVec2(1600, 1000);

    h.ui.t = theme::defaults();
    h.check(theme::loadFromFile(assetDir + "/theme/default.json", h.ui.t, error), "Theme default.json gültig");
    theme::Tokens hc = theme::highContrast();
    h.check(theme::loadFromFile(assetDir + "/theme/high_contrast.json", hc, error), "Theme high_contrast.json gültig");
    h.check(theme::contrast(h.ui.t.text, h.ui.t.card) >= 7.0f, "Kontrast Text/Karte >= 7:1");
    h.check(theme::contrast(h.ui.t.textMuted, h.ui.t.card) >= 4.5f, "Kontrast muted/Karte >= 4.5:1");
    h.check(theme::contrast(h.ui.t.onAccent, h.ui.t.accent) >= 4.5f, "Kontrast Schrift auf Akzent >= 4.5:1");
    h.check(theme::contrast(h.ui.t.focusRing, h.ui.t.cardHigh) >= 3.0f, "Fokusring auf hellster Karte >= 3:1");
    h.check(h.ui.t.focusRing != h.ui.t.accent, "Fokusring nicht in der Akzentfarbe");
    std::printf("       Text/Karte %.2f, muted/Karte %.2f, muted/Karte hoch %.2f, Ring/Karte hoch %.2f\n", static_cast<double>(theme::contrast(h.ui.t.text, h.ui.t.card)),
                static_cast<double>(theme::contrast(h.ui.t.textMuted, h.ui.t.card)), static_cast<double>(theme::contrast(h.ui.t.textMuted, h.ui.t.cardHigh)),
                static_cast<double>(theme::contrast(h.ui.t.focusRing, h.ui.t.cardHigh)));

    std::string fontLog;
    h.ui.fonts = assets::loadFonts(io.Fonts, assetDir, h.ui.t.textGamma, fontLog);
    h.check(h.ui.fonts.regular && h.ui.fonts.semibold && h.ui.fonts.mono, "Schriften geladen (FreeType)");
    h.applyScale(1.0f, 1600, 1000);

    // Konfiguration: Migration, Schema-Prüfung, defekte Dateien.
    h.slots = std::make_unique<cfg::SlotStore>(work + "/slots");
    cfg::Profile p;
    cfg::LoadResult r = cfg::loadProfile(assetDir + "/samples/Legacy-v1.json", p);
    h.check(r.status == cfg::LoadStatus::Migrated && r.fromVersion == 1 && p.players.box.corner == 2 && p.distance == 600.0f && p.loot.cats[2] && !p.loot.cats[3] && !p.players.name, "Migration v1 -> v4");
    r = cfg::loadProfile(assetDir + "/samples/Legacy-v2.json", p);
    h.check(r.status == cfg::LoadStatus::Migrated && p.distance == 820.0f && p.loot.cats[0] && p.loot.cats[2] && p.loot.cats[5] && !p.loot.cats[1], "Migration v2 -> v4");
    r = cfg::loadProfile(assetDir + "/samples/Legacy-v3.json", p);
    h.check(r.status == cfg::LoadStatus::Migrated && r.fromVersion == 3 && p.distance == 480.0f && p.players.box.color == cfg::rgb(0xE0A458) && p.players.box.lineWidth == 2.0f && p.players.snaplines &&
                !p.players.skeleton && p.loot.minTier == 3 && p.loot.cats[7] && !p.world.vehicles && p.radar.zoom == 450.0f && !p.radar.rotate,
            "Migration v3 -> v4 (Farbe, Distanz global, Tier, Radar)");
    h.check(cfg::loadProfile(assetDir + "/samples/Defekt.json", p).status == cfg::LoadStatus::Corrupt, "Defekte Datei abgefangen");
    h.check(cfg::parseProfile("{\"version\":4,\"distance\":5000}", p).status == cfg::LoadStatus::Invalid, "Schema-Verletzung erkannt (distance)");
    h.check(cfg::parseProfile("{\"version\":4,\"players\":{\"color\":\"blau\"}}", p).status == cfg::LoadStatus::Invalid, "Ungültige Farbe abgelehnt");
    h.check(cfg::parseProfile("{\"version\":99}", p).status == cfg::LoadStatus::TooNew, "Neuere Version abgelehnt");
    h.check(cfg::parseProfile("{\"version\":4,\"players\":{\"unbekannt\":1}}", p).status == cfg::LoadStatus::Invalid, "Unbekannter Schlüssel abgelehnt");
    cfg::Profile round;
    round.distance = 770;
    round.radar.zoom = 120;
    round.players.box.color = cfg::rgb(0x56B6C2);
    std::snprintf(round.loot.filter, sizeof(round.loot.filter), "7.62 -mm");
    cfg::Profile back;
    h.check(cfg::parseProfile(cfg::serializeProfile(round), back).status == cfg::LoadStatus::Ok && back.distance == 770.0f && back.radar.zoom == 120.0f && back.players.box.color == round.players.box.color &&
                std::strcmp(back.loot.filter, "7.62 -mm") == 0,
            "Schreiben und Lesen verlustfrei");
    h.slots->save("Standard", cfg::Profile{});
    h.slots->save("Nachts", round);
    std::string created;
    h.slots->importFile(assetDir + "/samples/Legacy-v3.json", "Import", created);
    std::filesystem::copy_file(assetDir + "/samples/Defekt.json", work + "/slots/Defekt.json");
    h.slots->refresh();
    h.check(h.slots->slots().size() == 4, "Slot-Liste: 4 Einträge, einer defekt");

    h.state.slots = h.slots.get();
    h.state.data = &h.provider;
    h.state.services = &h.services;
    h.state.viewport = &viewport;
    h.state.modelMin = h.model.boundsMin;
    h.state.modelMax = h.model.boundsMax;
    h.state.modelHead = h.model.head;
    h.state.prefs.activeSlot = "Standard";

    // Vorgabe ist Englisch. Die übrigen Prüfungen laufen wie bisher auf Deutsch und angemeldet.
    h.check(core::language() == core::Lang::En && cfg::Prefs{}.language == 1, "Standardsprache ist Englisch");
    h.check(h.state.auth.phase == ui::AuthPhase::SignedOut, "Ohne Anmeldung startet die UI abgemeldet");

    // ---- Anmeldeschirm: sperrt die Shell, bis ein Profil vorliegt.
    {
        h.frames(10);
        h.shot("00_anmeldung_englisch");
        std::set<ImGuiID> stops;
        for (int i = 0; i < 12; ++i) {
            h.key(ImGuiKey_Tab);
            stops.insert(h.ui.focus.current());
        }
        h.check(stops.size() == 2 && stops.count(0) == 0, "Abgemeldet: nur Sprachschalter und Anmelden erreichbar");
        h.ui.focus.clear();
        h.key(ImGuiKey_F6);
        h.check(h.state.tab == 0, "Abgemeldet: Hotkeys wirkungslos");
        h.click(800, 500);
        h.click(60, 44);
        h.check(h.state.tab == 0 && !h.state.dirty, "Abgemeldet: Topbar und Raster nicht bedienbar");
        h.ui.focus.set(h.ui.id("login.start"), true);
        h.key(ImGuiKey_Enter);
        h.check(h.services.signIns == 1, "Anmelden-Knopf startet die Anmeldung");
        h.state.auth.phase = ui::AuthPhase::Waiting;
        h.frames(10);
        h.shot("00_anmeldung_wartet");
        h.key(ImGuiKey_Enter);
        h.check(h.services.signIns == 1, "Während des Wartens startet keine zweite Anmeldung");
        h.ui.focus.set(h.ui.id("login.cancel"), true);
        h.key(ImGuiKey_Enter);
        h.check(h.services.cancels == 1, "Abbrechen verwirft die laufende Anmeldung");
        h.state.auth.phase = ui::AuthPhase::Failed;
        h.state.auth.error = core::S::LoginErrNetwork;
        h.frames(10);
        h.shot("00_anmeldung_fehler");
        h.ui.focus.set(h.ui.id("login.language"), true);
        const int changes = h.services.prefsChanges;
        h.key(ImGuiKey_RightArrow);
        h.check(h.state.prefs.language == 0 && h.services.prefsChanges == changes + 1, "Sprachschalter im Anmeldeschirm: Pfeil rechts wählt Deutsch");
        core::setLanguage(core::Lang::De);
        h.frames(10);
        h.shot("00_anmeldung_deutsch");
        h.ui.focus.clear();
        h.state.auth = ui::AuthView{};
        h.state.auth.phase = ui::AuthPhase::SignedIn;
        std::snprintf(h.state.auth.name, sizeof(h.state.auth.name), "Test Nutzer");
        std::snprintf(h.state.auth.initials, sizeof(h.state.auth.initials), "%s", auth::initials("Test Nutzer").c_str());
        h.frames(10);
    }

    // ---- Anmeldeablauf gegen eine Attrappe des Dienstes.
    {
        const std::string origin = "https://auth.example";
        const std::string sid(64, 'a'), tok(64, 'b');
        const std::string startOk = "{\"sessionId\":\"" + sid + "\",\"pollToken\":\"" + tok + "\",\"authorizationUrl\":\"" + origin + "/auth/authorize?state=" + sid + "\",\"expiresIn\":600,\"pollInterval\":2}";
        const std::string profile = "{\"status\":\"complete\",\"profile\":{\"id\":\"123456789012345678\",\"username\":\"tester\",\"displayName\":\"Test Nutzer\",\"avatarUrl\":\"\"}}";
        auth::Options fast;
        fast.timeScale = 0.001;
        {
            auto t = std::make_shared<FakeTransport>();
            t->start = {201, startOk};
            t->onPoll = [&](int n) { return n < 3 ? auth::HttpResponse{200, "{\"status\":\"pending\"}"} : auth::HttpResponse{200, profile}; };
            auth::Session session(t, origin, fast);
            h.check(session.status().phase == auth::Phase::SignedOut, "Anmeldung: Startzustand abgemeldet");
            session.start();
            const auth::Status s = waitFor(session, auth::Phase::SignedIn, auth::Phase::Failed);
            h.check(s.phase == auth::Phase::SignedIn && s.userId == "123456789012345678" && s.username == "tester" && s.displayName == "Test Nutzer", "Anmeldung: Profil nach drei Abfragen übernommen");
            h.check(t->opened == origin + "/auth/authorize?state=" + sid, "Anmeldung: Browser öffnet nur die eigene Anmeldeseite");
            h.check(t->lastPollBody.find(sid) != std::string::npos && t->lastPollBody.find(tok) != std::string::npos, "Anmeldung: Abfrage trägt Sitzung und Token");
            session.signOut();
            h.check(session.status().phase == auth::Phase::SignedOut && session.status().userId.empty(), "Abmelden verwirft das Profil");
        }
        const auto failsWith = [&](auth::HttpResponse start, std::function<auth::HttpResponse(int)> poll, bool browserOk) {
            auto t = std::make_shared<FakeTransport>();
            t->start = std::move(start);
            t->onPoll = std::move(poll);
            t->browserOk = browserOk;
            auth::Session session(t, origin, fast);
            session.start();
            const auth::Status s = waitFor(session, auth::Phase::SignedIn, auth::Phase::Failed);
            return s.phase == auth::Phase::Failed ? s.error : auth::Error::None;
        };
        h.check(failsWith({0, ""}, nullptr, true) == auth::Error::Network, "Anmeldung: Dienst nicht erreichbar");
        h.check(failsWith({503, "{}"}, nullptr, true) == auth::Error::NotConfigured, "Anmeldung: Dienst ohne Client Secret gemeldet");
        h.check(failsWith({429, "{}"}, nullptr, true) == auth::Error::RateLimited, "Anmeldung: Ratenbegrenzung gemeldet");
        const std::string foreign = "{\"sessionId\":\"" + sid + "\",\"pollToken\":\"" + tok + "\",\"authorizationUrl\":\"https://evil.example/auth/authorize?state=" + sid + "\"}";
        {
            auto t = std::make_shared<FakeTransport>();
            t->start = {201, foreign};
            auth::Session session(t, origin, fast);
            session.start();
            const auth::Status s = waitFor(session, auth::Phase::SignedIn, auth::Phase::Failed);
            h.check(s.phase == auth::Phase::Failed && s.error == auth::Error::Protocol && t->opened.empty(), "Anmeldung: fremde Adresse wird nicht geöffnet");
        }
        h.check(failsWith({201, "kein json"}, nullptr, true) == auth::Error::Protocol, "Anmeldung: defekte Antwort abgelehnt");
        h.check(failsWith({201, startOk}, nullptr, false) == auth::Error::Browser, "Anmeldung: Browserstart fehlgeschlagen");
        h.check(failsWith({201, startOk}, [](int) { return auth::HttpResponse{200, "{\"status\":\"denied\"}"}; }, true) == auth::Error::Denied, "Anmeldung: Abbruch bei Discord");
        h.check(failsWith({201, startOk}, [](int) { return auth::HttpResponse{410, "{\"status\":\"expired\"}"}; }, true) == auth::Error::Expired, "Anmeldung: abgelaufene Sitzung");
        h.check(failsWith({201, startOk}, [](int) { return auth::HttpResponse{403, "{\"status\":\"forbidden\"}"}; }, true) == auth::Error::Protocol, "Anmeldung: falsches Token abgelehnt");
        h.check(failsWith({201, startOk}, [](int) { return auth::HttpResponse{200, "{\"status\":\"complete\",\"profile\":{\"id\":\"abc\",\"username\":\"x\"}}"}; }, true) == auth::Error::Protocol,
                "Anmeldung: Profil ohne gültige ID abgelehnt");
        h.check(failsWith({201, startOk}, [](int) { return auth::HttpResponse{}; }, true) == auth::Error::Network, "Anmeldung: Verbindungsabbruch beim Abfragen");
        {
            auto t = std::make_shared<FakeTransport>();
            t->start = {201, startOk};
            t->onPoll = [](int) { return auth::HttpResponse{200, "{\"status\":\"pending\"}"}; };
            auth::Session session(t, origin, fast);
            session.start();
            waitFor(session, auth::Phase::Waiting, auth::Phase::Failed);
            session.cancel();
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            h.check(session.status().phase == auth::Phase::SignedOut, "Anmeldung: Abbrechen bleibt abgemeldet, kein spätes Ergebnis");
        }
        h.check(auth::initials("Test Nutzer") == "TN" && auth::initials("x_y.z") == "XY" && auth::initials("") == "?" && auth::initials("\xD0\x92\xD1\x8B") == "\xD0\x92", "Initialen aus dem Anzeigenamen");
    }

    // Sechs Tabs, jede Option genau einmal, in genau einem Tab.
    {
        std::set<size_t> offsets;
        std::set<std::pair<int, int>> labels;
        bool unique = true;
        int options = 0;
        for (int t = 0; t < ui::kTabCount; ++t) {
            const ui::TabDef& def = ui::tabDef(t);
            for (int c = 0; c < def.cardCount; ++c) {
                for (int o = 0; o < def.cards[c].count; ++o) {
                    const ui::Option& opt = def.cards[c].options[o];
                    ++options;
                    if (opt.value != ui::kNone && !offsets.insert(opt.value).second) unique = false;
                    if (opt.color != ui::kNone && !offsets.insert(opt.color).second) unique = false;
                    if (!labels.insert({t, static_cast<int>(opt.label)}).second) unique = false;
                }
            }
        }
        std::printf("       %d Optionen in 5 Tabs, dazu der Tab Konfiguration\n", options);
        h.check(ui::kTabCount == 6 && unique, "Sechs Tabs; kein Wert und kein Label doppelt oder im falschen Tab");
    }

    // Jeder Tab: Bild, Tab-Reihenfolge, Allokationen, CPU-Zeit.
    static const char* const names[6] = {"01_spieler", "02_infizierte", "03_loot", "04_welt", "05_radar", "06_konfiguration"};
    double worst = 0;
    long long allocs = 0;
    bool tabOrderOk = true;
    for (int t = 0; t < ui::kTabCount; ++t) {
        h.state.tab = t;
        h.frames(30);
        h.shot(names[t]);
        std::vector<ImGuiID> visited;
        for (int i = 0; i < 90; ++i) {
            h.key(ImGuiKey_Tab);
            const ImGuiID id = h.ui.focus.current();
            if (!visited.empty() && id == visited.front()) break;
            visited.push_back(id);
        }
        const std::set<ImGuiID> unique(visited.begin(), visited.end());
        std::printf("       Tab %d: %zu Tab-Stopps\n", t + 1, visited.size());
        if (visited.size() < 8 || unique.size() != visited.size() || unique.count(0) != 0 || visited.size() >= 90) tabOrderOk = false;
        h.key(ImGuiKey_Escape);
        h.frames(20);
        const long long before = g_allocations;
        for (int i = 0; i < 120; ++i) worst = std::max(worst, h.frame());
        allocs += g_allocations - before;
    }
    h.check(tabOrderOk, "Tab-Reihenfolge in allen sechs Tabs vollständig, ohne Dopplung, zyklisch");
    std::printf("       UI-Aufbau: Maximum %.3f ms, Allokationen in 6 x 120 Frames: %lld\n", worst, allocs);
    h.check(allocs == 0, "Keine Allokation im Frame-Pfad der UI (alle Tabs)");
    h.check(worst < 16.0, "UI-Aufbau unter 16 ms (nur CPU-Anteil der UI)");

    // ---- Spieler: Abhängigkeit, Dropdown, Farbfeld
    h.state.tab = 0;
    h.frames(10);
    h.key(ImGuiKey_Tab);  // Icon-Tabs
    h.key(ImGuiKey_Tab);  // Distanzregler
    const float d0 = h.state.profile.distance;
    h.key(ImGuiKey_RightArrow);
    h.check(h.state.profile.distance == d0 + 10.0f, "Distanz in der Topbar: Pfeil rechts = +10 m");
    h.key(ImGuiKey_Tab);  // Zahlenfeld
    h.key(ImGuiKey_Tab);  // Suche
    h.key(ImGuiKey_Tab);  // Sprachschalter
    h.key(ImGuiKey_Tab);  // Abmelden
    h.key(ImGuiKey_Tab);  // Avatar
    h.key(ImGuiKey_Tab);  // Boxes
    h.key(ImGuiKey_Space);
    h.frames(20);
    h.check(!h.state.profile.players.box.enabled, "Leertaste schaltet Boxes");
    h.shot("07_spieler_unteroptionen_deaktiviert");
    const ImGuiID atBoxes = h.ui.focus.current();
    h.key(ImGuiKey_Tab);
    const ImGuiID afterDisabled = h.ui.focus.current();
    h.key(ImGuiKey_Tab, false, true);
    h.check(h.ui.focus.current() == atBoxes && afterDisabled != atBoxes, "Deaktivierte Unteroptionen werden beim Tabben übersprungen");
    h.key(ImGuiKey_Space);
    h.frames(20);
    h.key(ImGuiKey_Tab);  // Filled
    h.key(ImGuiKey_Tab);  // Ecken-Stil
    h.key(ImGuiKey_Enter);
    h.frames(20);
    h.check(h.ui.drop.id != 0, "Dropdown offen (Enter)");
    h.shot("08_spieler_dropdown_offen");
    h.key(ImGuiKey_DownArrow);
    h.key(ImGuiKey_Enter);
    h.check(h.ui.drop.id == 0 && h.state.profile.players.box.corner == 2, "Dropdown: Pfeil + Enter wählt Bracket, Liste schließt");
    h.key(ImGuiKey_Enter);
    h.frames(5);
    const bool reopened = h.ui.drop.id != 0;
    h.key(ImGuiKey_Escape);
    h.check(reopened && h.ui.drop.id == 0 && h.ui.focus.current() != 0, "Esc schließt das Dropdown, Fokus bleibt auf dem Feld");
    for (int i = 0; i < 5; ++i) h.key(ImGuiKey_Tab);  // Linienstärke (2), Fülltransparenz (2), Farbe
    h.key(ImGuiKey_Enter);
    h.frames(20);
    h.check(h.ui.color.id != 0, "Farbfeld offen (Enter)");
    h.shot("09_spieler_farbfeld_offen");
    h.key(ImGuiKey_RightArrow);
    h.key(ImGuiKey_RightArrow);
    h.key(ImGuiKey_Enter);
    h.check(h.ui.color.id == 0 && h.state.profile.players.box.color == IM_COL32(0xE0, 0xA4, 0x58, 255), "Farbfeld: Pfeile + Enter wählen die Farbe");
    h.key(ImGuiKey_Escape);

    // Distanz unter die Entfernung des Vorschauziels: Overlay verschwindet, Hinweis erscheint.
    h.state.profile.distance = 120;
    h.frames(30);
    h.shot("10_spieler_ausser_distanz");
    h.state.profile.distance = 350;

    // ---- Suche: Treffer springt in den Tab und markiert die Zeile.
    h.key(ImGuiKey_K, true);
    h.type("nebel");
    h.frames(10);
    h.shot("11_suche_treffer");
    h.key(ImGuiKey_Enter);
    h.frames(10);
    h.check(h.state.tab == static_cast<int>(ui::Tab::World) && h.ui.markId == ui::rowId(3, core::S::Fog) && h.state.search[0] == 0, "Suche springt in den Tab Welt und markiert die Zeile Nebel");
    h.shot("12_welt_zeile_markiert");

    // ---- Loot: Zähler kommen live aus dem Filter.
    h.state.tab = static_cast<int>(ui::Tab::Loot);
    const ui::LootStats s1 = ui::lootStats(h.state);
    h.state.profile.loot.minTier = 3;
    const ui::LootStats s3 = ui::lootStats(h.state);
    int manual = 0;
    for (const data::LootItem& it : h.provider.lootItems())
        if (it.category == 0 && it.tier >= 3 && it.distanceM <= h.state.profile.distance && !it.onCorpse) ++manual;
    h.check(s3.perCategory[0] == manual && s3.perCategory[0] < s1.perCategory[0], "Chip-Zähler folgen dem Filter (Tier >= 3)");
    std::snprintf(h.state.profile.loot.filter, sizeof(h.state.profile.loot.filter), "-mm");
    h.check(ui::lootStats(h.state).perCategory[1] < s3.perCategory[1] || s3.perCategory[1] == 0, "Ausschluss im Loot-Suchfeld wirkt auf die Zähler");
    h.frames(30);
    h.shot("13_loot_gefiltert");
    h.state.profile.loot.filter[0] = 0;
    h.state.profile.loot.minTier = 1;

    // ---- Konfiguration: Löschmodal, Esc bricht ab.
    h.state.tab = static_cast<int>(ui::Tab::Config);
    h.frames(20);
    h.key(ImGuiKey_Escape);
    for (int i = 0; i < 14; ++i) {
        h.key(ImGuiKey_Tab);
        if (h.ui.focus.current() == h.ui.id("cfg.list")) break;
    }
    h.key(ImGuiKey_Delete);
    h.frames(20);
    h.shot("14_konfiguration_loeschmodal");
    const size_t slotsBefore = h.slots->slots().size();
    for (int i = 0; i < 6; ++i) h.key(ImGuiKey_Tab);  // Fokus bleibt im Modal gefangen
    h.key(ImGuiKey_Escape);
    h.frames(20);
    h.check(h.slots->slots().size() == slotsBefore, "Esc im Löschmodal bricht ab, nichts gelöscht");

    // ---- Topbar: Sprachschalter und Abmelden
    {
        h.state.tab = 0;
        h.frames(10);
        const int changes = h.services.prefsChanges;
        h.ui.focus.set(h.ui.id("language"), true);
        h.key(ImGuiKey_LeftArrow);
        h.check(h.state.prefs.language == 1 && h.services.prefsChanges == changes + 1, "Sprachschalter in der Topbar: Pfeil links wählt Englisch");
        core::setLanguage(core::Lang::En);
        h.frames(20);
        h.shot("19_spieler_englisch");
        h.key(ImGuiKey_Enter);
        h.check(h.state.prefs.language == 0, "Sprachschalter: Enter wechselt zurück auf Deutsch");
        core::setLanguage(core::Lang::De);
        h.ui.focus.set(h.ui.id("signout"), true);
        h.key(ImGuiKey_Enter);
        h.check(h.services.signOuts == 1, "Abmelden in der Topbar");
        h.ui.focus.clear();
        h.frames(10);
    }

    // ---- Skalierung, Mindestgröße, Hochkontrast
    h.state.tab = 0;
    h.applyScale(1.25f, 2000, 1250);
    h.frames(30);
    h.shot("15_spieler_125");
    h.applyScale(1.5f, 2400, 1500);
    h.frames(30);
    h.shot("16_spieler_150");
    h.applyScale(1.0f, 1280, 720);
    h.frames(30);
    h.shot("17_spieler_mindestgroesse");
    h.ui.t = hc;
    h.applyScale(1.0f, 1600, 1000);
    h.frames(30);
    h.shot("18_spieler_hochkontrast");

    // Bewegung reduzieren: eine Animation springt ohne Zwischenwerte.
    h.ui.reduceMotion = true;
    const float v0 = h.ui.anim(4242, 0.0f, 160.0f);
    const float v1 = h.ui.anim(4242, 1.0f, 160.0f);
    h.check(v0 == 0.0f && v1 == 1.0f, "Bewegung reduzieren: Animation springt direkt zum Ziel");

    std::printf("\n%s (%d Fehler)\n", h.failures == 0 ? "ALLE PRÜFUNGEN BESTANDEN" : "PRÜFUNGEN FEHLGESCHLAGEN", h.failures);
    h.ui.fx.release();
    ImGui::DestroyContext();
    return h.failures == 0 ? 0 : 1;
}
