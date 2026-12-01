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
#include "ui/Particles.h"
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
    theme::Tokens base;  // default.json, zum Zurücksetzen nach Theme-Wechseln im Test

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

    // Zeichnet nur den übergebenen Inhalt auf schwarzem Grund. ui.dl zeigt auf die Vordergrund-Liste.
    template <typename Fn>
    Image paint(Fn&& fn) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        io.DeltaTime = 1.0f / 60.0f;
        time += 1.0 / 60.0;
        ImGui::NewFrame();
        ui.beginFrame(io.DeltaTime, time);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("##paint", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDocking);
        ui.dl = ImGui::GetWindowDrawList();
        fn(ui.dl);
        ui.dl = nullptr;
        ImGui::End();
        ui.endFrame();
        ImGui::Render();
        updateTextures();
        Image img;
        img.resize(width, height);
        for (size_t i = 3; i < img.px.size(); i += 4) img.px[i] = 255;
        rasterize(ImGui::GetDrawData(), img, nullptr);
        return img;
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

// Sucht die Mitte eines Tab-Icons über das Verhalten: Klick, bis der Tab wechselt. Kennt keine Layoutmaße.
ImVec2 findTabIcon(Harness& h, int index) {
    const int other = index == 0 ? 1 : 0;
    for (float y = 20; y <= 84; y += 8) {
        for (float x = 100; x <= 900; x += 8) {
            h.state.tab = other;
            h.frame();
            h.click(x, y);
            if (h.state.tab == index) return ImVec2(x + 8, y);
        }
    }
    return ImVec2(-1, -1);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string assetDir = argc > 1 ? argv[1] : "assets";
    const std::string fixtureDir = argc > 3 ? argv[3] : "tests/snapshot/fixtures";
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
    h.base = h.ui.t;
    h.check(theme::loadFromFile(assetDir + "/theme/high_contrast.json", hc, error), "Theme high_contrast.json gültig");
    h.check(theme::contrast(h.ui.t.text, h.ui.t.card) >= 7.0f, "Kontrast Text/Karte >= 7:1");
    h.check(theme::contrast(h.ui.t.textMuted, h.ui.t.card) >= 4.5f, "Kontrast muted/Karte >= 4.5:1");
    h.check(theme::contrast(h.ui.t.onAccent, h.ui.t.accent) >= 4.5f, "Kontrast Schrift auf Akzent >= 4.5:1");
    h.check(theme::contrast(h.ui.t.focusRing, h.ui.t.cardHigh) >= 3.0f, "Fokusring auf hellster Karte >= 3:1");
    h.check(h.ui.t.focusRing != h.ui.t.accent, "Fokusring nicht in der Akzentfarbe");
    h.check(h.ui.t.accent == theme::rgb(0xFF3355) && h.ui.t.radiusOuter == 12 && h.ui.t.radiusControl == 8, "Neon-Palette und runde Radien aus default.json");
    h.check(theme::contrast(h.ui.t.accent, h.ui.t.card) >= 3.0f, "Kontrast Akzent/Karte >= 3:1");
    {
        bool presetsOk = true;
        for (const theme::Color preset : theme::kAccentPresets) {
            const theme::Tokens a = theme::withAccent(h.ui.t, preset);
            presetsOk &= a.accent == preset && theme::contrast(a.onAccent, a.accent) >= 4.5f && theme::contrast(a.accent, a.card) >= 3.0f;
        }
        h.check(presetsOk, "Alle acht Akzent-Presets: Schrift >= 4,5:1, Akzent/Karte >= 3:1");
        const theme::Tokens dark = theme::withAccent(h.ui.t, theme::rgb(0x300008));
        h.check(theme::contrast(dark.accent, dark.card) >= 3.0f && theme::contrast(dark.onAccent, dark.accent) >= 4.5f, "Dunkler Eigen-Akzent wird aufgehellt");
        bool sweepOk = true;  // jede Helligkeit: Schrift auf Akzent bleibt lesbar
        for (std::uint32_t g = 0; g < 256; g += 5) {
            const theme::Tokens a = theme::withAccent(h.ui.t, theme::rgb((g << 16) | (g << 8) | g));
            sweepOk &= theme::contrast(a.onAccent, a.accent) >= 4.5f;
        }
        h.check(sweepOk, "Eigen-Akzent jeder Helligkeit: Schrift >= 4,5:1");
        const theme::Tokens cyan = theme::withAccent(h.ui.t, theme::rgb(0x00E5FF));
        h.check(cyan.accentMuted != h.ui.t.accentMuted && cyan.accentBright != h.ui.t.accentBright && cyan.modelRim != h.ui.t.modelRim, "Abgeleitete Farben folgen dem Akzent");
        h.check(hc.glowStrength == 0.0f && theme::contrast(hc.onAccent, hc.accent) >= 7.0f, "Hochkontrast: kein Glow, Schrift auf Akzent >= 7:1");
    }
    {
        cfg::Prefs pr;
        h.check(cfg::parsePrefs("{\"version\":4,\"accentColor\":\"rot\"}", pr).status == cfg::LoadStatus::Invalid, "Ungültige Akzentfarbe in prefs.json abgelehnt");
        h.check(cfg::parsePrefs("{\"version\":4,\"glowIntensity\":3}", pr).status == cfg::LoadStatus::Invalid, "Glow-Intensität außerhalb 0..1 abgelehnt");
        cfg::Prefs custom;
        custom.accentColor = cfg::rgb(0x00E5FF);
        custom.particles = false;
        custom.glowIntensity = 0.25f;
        const cfg::LoadResult rt = cfg::parsePrefs(cfg::serializePrefs(custom), pr);
        h.check(rt.status == cfg::LoadStatus::Ok && pr.accentColor == custom.accentColor && !pr.particles && pr.glowIntensity == 0.25f, "Akzent, Partikel, Glow: Round-Trip in prefs.json");
        h.check(cfg::Prefs{}.accentColor == theme::rgb(0xFF3355), "Standard-Akzent ist Neon-Rot");
    }
    std::printf("       Text/Karte %.2f, muted/Karte %.2f, muted/Karte hoch %.2f, Ring/Karte hoch %.2f\n", static_cast<double>(theme::contrast(h.ui.t.text, h.ui.t.card)),
                static_cast<double>(theme::contrast(h.ui.t.textMuted, h.ui.t.card)), static_cast<double>(theme::contrast(h.ui.t.textMuted, h.ui.t.cardHigh)),
                static_cast<double>(theme::contrast(h.ui.t.focusRing, h.ui.t.cardHigh)));

    std::string fontLog;
    h.ui.fonts = assets::loadFonts(io.Fonts, assetDir, h.ui.t.textGamma, fontLog);
    h.check(h.ui.fonts.regular && h.ui.fonts.semibold && h.ui.fonts.mono, "Schriften geladen (FreeType)");
    h.check(h.ui.fonts.display && h.ui.fonts.displayBold && fontLog.find("Rajdhani") == std::string::npos, "Display-Schrift geladen (Rajdhani), kein Fallback");
    h.check(h.ui.font(ui::Font::Caps) == h.ui.fonts.display && h.ui.font(ui::Font::Display) == h.ui.fonts.display && h.ui.font(ui::Font::DisplayLarge) == h.ui.fonts.displayBold, "Kartenköpfe und Titel nutzen die Display-Schrift");
    h.check(h.ui.font(ui::Font::Body) == h.ui.fonts.regular && h.ui.font(ui::Font::Mono) == h.ui.fonts.mono, "Fließtext bleibt Inter, Zahlen bleiben JetBrains Mono");
    h.check(h.ui.fontSize(ui::Font::Display) == 15.0f && h.ui.fontSize(ui::Font::DisplayLarge) == 22.0f && h.ui.fontSize(ui::Font::Caps) == 12.0f, "Display-Größen 15 / 22 px, Kartenköpfe 12 px");
    {
        const float tight = h.ui.fonts.display->CalcTextSizeA(15.0f, FLT_MAX, 0.0f, "NEXUS").x;
        h.check(h.ui.measure(ui::Font::Display, "NEXUS").x > tight, "Display-Schrift ist gesperrt gesetzt");
    }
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

    // Acht Tabs, jede Option genau einmal, in genau einem Tab.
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
        std::printf("       %d Optionen in 5 Tabs, dazu Zielen, Sonstiges und Konfiguration\n", options);
        h.check(ui::kTabCount == 8 && unique, "Acht Tabs; kein Wert und kein Label doppelt oder im falschen Tab");
    }

    // Jeder Tab: Bild, Tab-Reihenfolge, Allokationen, CPU-Zeit.
    static const char* const names[8] = {"01_spieler", "02_infizierte", "03_loot", "04_welt", "05_zielen", "06_radar", "07_sonstiges", "08_konfiguration"};
    static_assert(ui::kTabCount == 8);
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
    h.check(tabOrderOk, "Tab-Reihenfolge in allen acht Tabs vollständig, ohne Dopplung, zyklisch");
    std::printf("       UI-Aufbau: Maximum %.3f ms, Allokationen in 8 x 120 Frames: %lld\n", worst, allocs);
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
    const int sparksOff = h.ui.particles.alive();
    h.key(ImGuiKey_Space);
    h.check(h.ui.particles.alive() <= sparksOff + 1, "Ausschalten löst keine Funken aus");
    h.frames(20);
    h.check(!h.state.profile.players.box.enabled, "Leertaste schaltet Boxes");
    h.shot("07_spieler_unteroptionen_deaktiviert");
    const ImGuiID atBoxes = h.ui.focus.current();
    h.key(ImGuiKey_Tab);
    const ImGuiID afterDisabled = h.ui.focus.current();
    h.key(ImGuiKey_Tab, false, true);
    h.check(h.ui.focus.current() == atBoxes && afterDisabled != atBoxes, "Deaktivierte Unteroptionen werden beim Tabben übersprungen");
    const int sparksOn = h.ui.particles.alive();
    h.key(ImGuiKey_Space);
    h.check(h.ui.particles.alive() >= sparksOn + 6, "Einschalten löst Funken aus");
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

    // ---- Bewegung: Feder, Easing, Tab-Übergang
    {
        h.ui.t = h.base;
        h.ui.reduceMotion = false;
        h.applyScale(1.0f, 1600, 1000);
        h.frame();
        float v = h.ui.spring(777, 0.0f);
        for (int i = 0; i < 60; ++i) v = h.ui.spring(777, 1.0f);
        h.check(std::fabs(v - 1.0f) < 0.01f, "Feder erreicht das Ziel in 1 s");
        h.ui.spring(771, 0.0f);
        const float early = h.ui.spring(771, 1.0f);  // ein Frame bei 60 fps
        h.check(early > 0.0f && early < 0.5f, "Feder läuft an, statt zu springen");
        float peak = h.ui.spring(778, 0.0f, 6.0f, 0.5f);
        for (int i = 0; i < 60; ++i) peak = std::max(peak, h.ui.spring(778, 1.0f, 6.0f, 0.5f));
        h.check(peak > 1.05f && peak < 1.3f, "Feder mit Dämpfung 0,5 schwingt leicht über");
        h.ui.spring(779, 0.0f);
        const float savedDt = h.ui.dt;
        h.ui.dt = 2.0f;
        const float jump = h.ui.spring(779, 1.0f);
        h.ui.dt = savedDt;
        h.check(std::isfinite(jump) && jump >= 0.0f && jump <= 1.3f, "Feder bleibt bei einem Frame-Sprung von 2 s stabil");
        h.ui.spring(780, 0.0f);
        h.ui.reduceMotion = true;
        h.check(h.ui.spring(780, 5.0f) == 5.0f, "Bewegung reduzieren: Feder springt direkt zum Ziel");
        h.ui.reduceMotion = false;
        bool easeOk = true;
        for (const ui::Ease e : {ui::Ease::OutCubic, ui::Ease::OutBack, ui::Ease::InOutQuint})
            easeOk &= ui::Ui::ease(e, 0.0f) == 0.0f && ui::Ui::ease(e, 1.0f) == 1.0f && ui::Ui::ease(e, -1.0f) == 0.0f && ui::Ui::ease(e, 2.0f) == 1.0f;
        h.check(easeOk && ui::Ui::ease(ui::Ease::OutBack, 0.7f) > 1.0f && ui::Ui::ease(ui::Ease::OutCubic, 0.5f) == 0.875f, "Easing: Endpunkte exakt, OutBack schwingt über");

        h.state.tab = 0;
        h.frames(90);
        h.check(h.ui.enterProgress(0) == 1.0f && h.ui.enterProgress(5) == 1.0f, "Ohne Tabwechsel sind alle Karten voll sichtbar");
        h.state.tab = 2;
        h.frame();
        h.check(h.ui.enterProgress(0) < 0.3f && h.ui.enterProgress(2) == 0.0f, "Tabwechsel: Karten starten ausgeblendet");
        h.frames(5);
        h.check(h.ui.enterProgress(0) > h.ui.enterProgress(1) && h.ui.enterProgress(1) > h.ui.enterProgress(2) && h.ui.enterProgress(2) > 0.0f, "Tabwechsel: Karten erscheinen gestaffelt");
        h.frames(60);
        h.check(h.ui.enterProgress(0) == 1.0f && h.ui.enterProgress(5) == 1.0f, "Tabwechsel: nach dem Übergang voll sichtbar");
        h.ui.reduceMotion = true;
        h.state.tab = 3;
        h.frame();
        h.check(h.ui.enterProgress(0) == 1.0f && h.ui.enterProgress(3) == 1.0f, "Bewegung reduzieren: Tabwechsel ohne Übergang");
        h.ui.reduceMotion = false;
        h.state.tab = 0;
        h.frames(60);
    }

    // ---- Partikel
    {
        h.ui.t = h.base;
        h.applyScale(1.0f, 1600, 1000);
        struct Probe {
            int count = 0;
            bool finite = true;
            float sumX = 0, sumY = 0;
            static void visit(ImVec2 pos, void* ctx) {
                Probe& pr = *static_cast<Probe*>(ctx);
                ++pr.count;
                pr.finite &= std::isfinite(pos.x) && std::isfinite(pos.y);
                pr.sumX += pos.x;
                pr.sumY += pos.y;
            }
        };
        const long long allocsBefore = g_allocations;
        ui::Particles p;
        h.check(p.alive() == 0, "Partikel: leerer Pool am Anfang");
        p.burst(ImVec2(300, 300), IM_COL32_WHITE, 10);
        h.check(p.alive() == 10, "Burst erzeugt die verlangte Anzahl");
        p.burst(ImVec2(300, 300), IM_COL32_WHITE, 500);
        h.check(p.alive() == ui::Particles::kMax, "Partikel-Pool ist auf 128 begrenzt");
        p.update(2.0f);
        Probe probe;
        p.forEach(&Probe::visit, &probe);
        h.check(probe.finite && probe.count == p.alive() && std::fabs(probe.sumX / static_cast<float>(std::max(1, probe.count)) - 300.0f) < 40.0f, "Partikel bleiben bei einem Frame-Sprung endlich und in der Nähe");
        for (int i = 0; i < 60; ++i) p.update(1.0f / 60.0f);
        h.check(p.alive() == 0, "Bursts verlöschen nach spätestens 1 s");

        ui::Particles a, b;
        const ImRect area(0, 0, 1600, 1000);
        for (int i = 0; i < 600; ++i) {
            a.ambient(area, 1.0f / 60.0f, IM_COL32_WHITE);
            a.update(1.0f / 60.0f);
            b.ambient(area, 1.0f / 60.0f, IM_COL32_WHITE);
            b.update(1.0f / 60.0f);
        }
        Probe pa, pb;
        a.forEach(&Probe::visit, &pa);
        b.forEach(&Probe::visit, &pb);
        h.check(a.alive() > 20 && a.alive() <= 96, "Hintergrund-Glut: nach 10 s zwischen 20 und 96 Partikeln");
        h.check(pa.count == pb.count && pa.sumX == pb.sumX && pa.sumY == pb.sumY, "Partikel sind deterministisch (fester Startwert)");
        ui::Particles rise;  // frisch erzeugte Glut, in 0,5 s stirbt noch nichts
        for (int i = 0; i < 60; ++i) rise.ambient(area, 1.0f / 60.0f, IM_COL32_WHITE);
        Probe start, later;
        rise.forEach(&Probe::visit, &start);
        for (int i = 0; i < 30; ++i) rise.update(1.0f / 60.0f);
        rise.forEach(&Probe::visit, &later);
        h.check(start.count > 5 && later.count == start.count && later.sumY < start.sumY - 5.0f * static_cast<float>(start.count), "Glut steigt auf");
        h.check(g_allocations == allocsBefore, "Partikel allokieren nichts");

        ui::Particles shown;
        shown.burst(ImVec2(300, 300), IM_COL32_WHITE, 10);
        const Image img = h.paint([&](ImDrawList* dl) { shown.draw(dl, h.ui.fx, ui::Particles::Layer::Burst, 1.0f); });
        int lit = 0;
        for (int y = 290; y < 310; ++y)
            for (int x = 290; x < 310; ++x) lit += img.px[(static_cast<size_t>(y) * img.w + x) * 4] > 40 ? 1 : 0;
        h.check(lit > 10, "Burst ist am Auslöseort sichtbar");
        const Image none = h.paint([&](ImDrawList* dl) { shown.draw(dl, h.ui.fx, ui::Particles::Layer::Ambient, 1.0f); });
        h.check(none.px[(static_cast<size_t>(300) * none.w + 300) * 4] == 0, "Burst-Partikel liegen nicht in der Hintergrund-Ebene");

        // Zeit für vollen Pool: Update + Zeichnen.
        ui::Particles full;
        double best = 1e9;
        h.paint([&](ImDrawList* dl) {
            for (int run = 0; run < 20; ++run) {
                full.burst(ImVec2(800, 500), IM_COL32_WHITE, 128);
                const auto t0 = std::chrono::steady_clock::now();
                full.update(1.0f / 60.0f);
                full.draw(dl, h.ui.fx, ui::Particles::Layer::Burst, 1.0f);
                best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            }
        });
        std::printf("       Partikel: %.4f ms für 128 Stück (Update + Zeichnen)\n", best);
        h.check(best < 0.05, "Partikel: voller Pool unter 0,05 ms");

        // In der Shell: aus -> leer, an -> Glut.
        h.state.tab = 0;
        h.ui.particlesOn = false;
        h.frames(30);
        h.check(h.ui.particles.alive() == 0, "Partikel aus: Pool leer");
        h.ui.particlesOn = true;
        h.frames(600);
        h.check(h.ui.particles.alive() > 0, "Partikel an: Hintergrund-Glut läuft");
        h.ui.reduceMotion = true;
        h.frames(5);
        h.check(h.ui.particles.alive() == 0, "Bewegung reduzieren: keine Partikel");
        h.ui.reduceMotion = false;
    }

    // ---- Toggle und Checkbox
    {
        h.ui.t = h.base;
        h.ui.reduceMotion = false;
        h.applyScale(1.0f, 1600, 1000);
        bool on = true, off = false;
        const ImRect r1(200, 200, 236, 220), r2(200, 260, 236, 280);
        h.check(ui::Toggle::size(h.ui).x == 36.0f && ui::Toggle::size(h.ui).y == 20.0f, "Toggle misst 36 x 20");
        Image img;
        auto drawBoth = [&] {
            img = h.paint([&](ImDrawList*) {
                ui::Toggle(h.ui, 9101).draw(r1, on);
                ui::Toggle(h.ui, 9102).draw(r2, off);
            });
        };
        auto px = [&](int x, int y, int c) { return static_cast<int>(img.px[(static_cast<size_t>(y) * img.w + x) * 4 + c]); };
        for (int i = 0; i < 60; ++i) drawBoth();
        h.check(px(218, 195, 0) > 12 && px(218, 255, 0) == 0, "Toggle an glüht, aus nicht");
        h.check(px(230, 210, 1) > 200 && px(207, 210, 0) > 200 && px(207, 210, 1) < 150, "Toggle an: heller Knopf rechts auf Akzentspur");
        h.check(px(206, 270, 1) > 90 && px(206, 270, 1) < 190 && px(228, 270, 1) < 48, "Toggle aus: gedämpfter Knopf links auf dunkler Spur");
        h.check(px(201, 261, 0) == 0 && px(235, 279, 0) == 0 && px(205, 270, 1) > 60, "Toggle ist eine Pille (Ecken frei)");
        on = false;
        drawBoth();
        h.check(px(224, 210, 1) > 150 && px(206, 210, 1) < 90, "Toggle-Knopf fährt, statt zu springen");  // nach einem Frame noch rechts der Mitte
        for (int i = 0; i < 60; ++i) drawBoth();
        h.check(px(206, 210, 1) > 90 && px(230, 210, 1) < 48 && px(218, 195, 0) == 0, "Toggle-Knopf erreicht die Endlage, Glow erlischt");

        ui::Check checked = ui::Check::On, empty = ui::Check::Off;
        const ImRect c1(300, 200, 316, 216), c2(300, 260, 316, 276);
        for (int i = 0; i < 40; ++i)
            img = h.paint([&](ImDrawList*) {
                ui::Checkbox(h.ui, 9103).draw(c1, checked);
                ui::Checkbox(h.ui, 9104).draw(c2, empty);
            });
        h.check(px(303, 203, 0) > 200 && px(303, 203, 1) < 150 && px(303, 263, 0) < 48 && px(300, 200, 0) == 0, "Checkbox: an in Akzent, aus dunkel, runde Ecken");
    }

    // ---- Logo und Icons
    {
        h.ui.t = h.base;
        h.applyScale(1.0f, 1600, 1000);
        // Referenz: das gelieferte Logo (PAM, RGBA, 64 x 64).
        std::vector<unsigned char> ref;
        {
            std::ifstream in(fixtureDir + "/nexus-mark-64.pam", std::ios::binary);
            std::string line;
            while (std::getline(in, line) && line != "ENDHDR") {
            }
            ref.resize(64 * 64 * 4);
            in.read(reinterpret_cast<char*>(ref.data()), static_cast<std::streamsize>(ref.size()));
            h.check(static_cast<bool>(in), "Logo-Referenz gelesen");
        }
        const Image logo = h.paint([&](ImDrawList* dl) { assets::drawLogo(dl, ImVec2(100, 100), 64.0f, IM_COL32(0, 255, 0, 255), IM_COL32(255, 0, 0, 255)); });
        int inkBoth = 0, inkAny = 0, lineBoth = 0, lineAny = 0;
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                const unsigned char* r = &ref[static_cast<size_t>(y * 64 + x) * 4];
                const unsigned char* d = &logo.px[(static_cast<size_t>(y + 100) * logo.w + static_cast<size_t>(x + 100)) * 4];
                const bool refLine = r[3] > 128 && r[0] > 190 && r[1] < 120;
                const bool refInk = r[3] > 128 && !refLine && std::abs(r[0] - r[1]) < 16;
                const bool gotLine = d[0] > 128 && d[1] < 128;
                const bool gotInk = d[1] > 128 && d[0] < 128;
                inkBoth += refInk && gotInk;
                inkAny += refInk || gotInk;
                lineBoth += refLine && gotLine;
                lineAny += refLine || gotLine;
            }
        }
        const float inkIou = static_cast<float>(inkBoth) / static_cast<float>(std::max(1, inkAny)), lineIou = static_cast<float>(lineBoth) / static_cast<float>(std::max(1, lineAny));
        std::printf("       Logo: IoU N/Rahmen %.3f, Linie %.3f\n", inkIou, lineIou);
        h.check(inkIou >= 0.85f, "Logo: N und Rahmen decken sich mit nexus-mark-64.png (IoU >= 0,85)");
        h.check(lineIou >= 0.75f, "Logo: Linie deckt sich (IoU >= 0,75)");

        bool inside = true, visible = true;
        for (int i = 0; i < static_cast<int>(assets::Icon::Count_); ++i) {
            const Image img = h.paint([&](ImDrawList* dl) { assets::drawIcon(dl, static_cast<assets::Icon>(i), ImVec2(100, 100), 48.0f, IM_COL32_WHITE, 3.5f); });
            int lit = 0;
            for (int y = 80; y < 170; ++y) {
                for (int x = 80; x < 170; ++x) {
                    if (img.px[(static_cast<size_t>(y) * img.w + x) * 4] < 24) continue;
                    ++lit;
                    if (x < 99 || y < 99 || x > 148 || y > 148) inside = false;
                }
            }
            visible &= lit > 60;
        }
        h.check(inside, "Alle Icons bleiben im 24er-Raster");
        h.check(visible, "Jedes Icon zeichnet etwas");
        const Image minus = h.paint([&](ImDrawList* dl) { assets::drawIcon(dl, assets::Icon::Minus, ImVec2(100, 100), 48.0f, IM_COL32_WHITE, 6.0f); });
        auto lum = [&](int x, int y) { return minus.px[(static_cast<size_t>(y) * minus.w + x) * 4]; };
        h.check(lum(139, 124) > 128 && lum(142, 124) == 0 && lum(141, 121) == 0, "Icons haben runde Strichenden");
        h.check(ui::tabDef(6).icon == assets::Icon::Tiles, "Tab Sonstiges nutzt das Kachel-Icon");
    }

    // ---- Glow, weicher Punkt, Verlauf
    {
        h.ui.t = h.base;
        h.applyScale(1.0f, 1600, 1000);
        const ImRect box(200, 200, 300, 240);
        auto red = [](const Image& img, float x, float y) { return img.px[(static_cast<size_t>(y) * img.w + static_cast<size_t>(x)) * 4] / 255.0f; };
        const Image raw = h.paint([&](ImDrawList* dl) { h.ui.fx.glow(dl, box.Min, box.Max, IM_COL32_WHITE, 8.0f, 16.0f); });
        const float mid = red(raw, 250, 248), far = red(raw, 250, 258);
        h.check(mid > 0.10f && mid < 0.60f && far == 0.0f, "Glow fällt über den Spread ab und endet danach");
        h.check(red(raw, 250, 241) > mid && mid > red(raw, 250, 253) && red(raw, 250, 253) > 0.0f, "Glow nimmt nach außen monoton ab");
        h.check(red(raw, 314, 254) == 0.0f && red(raw, 304, 244) > 0.0f, "Glow folgt der Eckenrundung");
        h.check(red(raw, 250, 220) == 0.0f, "Glow lässt das Innere frei");

        const Image themed = h.paint([&](ImDrawList*) { h.ui.glow(box, IM_COL32_WHITE, 8.0f); });
        h.check(red(themed, 250, 248) > 0.03f && red(themed, 250, 248) < mid && red(themed, 250, 258) == 0.0f, "Ui::glow nutzt Spread und Stärke des Themes");
        h.applyScale(1.5f, 2400, 1500);
        const Image scaled = h.paint([&](ImDrawList*) { h.ui.glow(box, IM_COL32_WHITE, 8.0f); });
        h.check(red(scaled, 250, 258) > 0.0f && red(scaled, 250, 266) == 0.0f, "Glow skaliert mit DPI (Spread 24 px bei 150 %)");
        h.applyScale(1.0f, 1600, 1000);
        h.ui.t.glowStrength = 0.0f;
        const Image off = h.paint([&](ImDrawList*) { h.ui.glow(box, IM_COL32_WHITE, 8.0f); });
        h.check(red(off, 250, 244) == 0.0f, "Glow-Stärke 0 zeichnet nichts");
        h.ui.t = h.base;

        const Image dot = h.paint([&](ImDrawList* dl) { h.ui.fx.dot(dl, ImVec2(400, 400), 12.0f, IM_COL32_WHITE); });
        h.check(red(dot, 400, 400) > 0.8f && red(dot, 406, 400) < red(dot, 401, 400) && red(dot, 406, 400) > 0.0f && red(dot, 413, 400) == 0.0f, "Weicher Punkt: Mitte hell, Rand aus");

        const ImRect g(500, 200, 600, 300);
        const Image grad = h.paint([&](ImDrawList*) { h.ui.gradient(g, IM_COL32(255, 0, 0, 255), IM_COL32(0, 0, 0, 255), 12.0f); });
        h.check(red(grad, 550, 203) > 0.9f && red(grad, 550, 250) > 0.35f && red(grad, 550, 250) < 0.65f && red(grad, 550, 297) < 0.1f, "Verlauf läuft von oben nach unten");
        const Image hgrad = h.paint([&](ImDrawList*) { h.ui.gradient(g, IM_COL32(255, 0, 0, 255), IM_COL32(0, 0, 0, 255), 0.0f, true); });
        h.check(red(hgrad, 503, 250) > 0.9f && red(hgrad, 597, 250) < 0.1f, "Verlauf waagerecht");
    }

    // Hotkey bei offenem Tooltip über einem Tab-Icon.
    h.ui.reduceMotion = false;
    {
        h.state.tab = 0;
        h.frames(10);
        const ImVec2 icon0 = findTabIcon(h, 0);
        h.check(icon0.x > 0, "Tab-Icon 1 per Klick gefunden");
        h.state.tab = 0;
        h.mouseMove(icon0.x, icon0.y);
        h.frames(90);
        h.key(ImGuiKey_F6);
        h.check(h.state.tab == 1, "F6 wechselt den Tab auch bei offenem Tooltip");
        h.mouseMove(800, 600);
        // Nach einem Klick auf ein Tab-Icon haben die Icon-Tabs den Fokus.
        h.click(icon0.x, icon0.y);
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);  // Zeiger verlässt das Fenster
        h.frames(60);
        h.key(ImGuiKey_F6);
        h.check(h.state.tab == 1, "F6 wechselt den Tab, wenn die Icon-Tabs den Fokus haben");
        h.key(ImGuiKey_F4);
        h.check(h.state.tab == 0, "F4 wechselt zurück");
        h.mouseMove(800, 600);
    }

    std::printf("\n%s (%d Fehler)\n", h.failures == 0 ? "ALLE PRÜFUNGEN BESTANDEN" : "PRÜFUNGEN FEHLGESCHLAGEN", h.failures);
    h.ui.fx.release();
    ImGui::DestroyContext();
    return h.failures == 0 ? 0 : 1;
}
