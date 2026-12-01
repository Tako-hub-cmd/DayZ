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
#include <new>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "assets/Fonts.h"
#include "assets/Model.h"
#include "stub/StubProvider.h"
#include "ui/AppState.h"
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

// Software-Fassung des 3D-Viewports: gleiche Kamera- und Modellmathematik, flach schattiert mit Tiefenpuffer.
class SoftViewport final : public render::IViewport3D {
public:
    explicit SoftViewport(const assets::ModelData& model) : model_(model) {}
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
        for (size_t t = 0; t + 2 < model_.vertices.size(); t += 3) {
            float sx[3], sy[3], sz[3];
            core::Vec3 world[3];
            bool ok = true;
            for (int k = 0; k < 3; ++k) {
                world[k] = core::transformPoint(model_.vertices[t + k].position, f.model);
                const core::Vec4 c = core::transform({world[k].x, world[k].y, world[k].z, 1.0f}, viewProj);
                if (c.w <= 1e-4f) ok = false;
                sx[k] = (c.x / c.w * 0.5f + 0.5f) * f.width;
                sy[k] = (1.0f - (c.y / c.w * 0.5f + 0.5f)) * f.height;
                sz[k] = c.z / c.w;
            }
            if (!ok) continue;
            const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
            if (area <= 0) continue;  // Rückseite (im Uhrzeigersinn = vorn, y zeigt nach unten)
            const core::Vec3 n = core::normalize(core::transformDir(model_.vertices[t].normal, f.model));
            const core::Vec3 v = core::normalize(f.eye - world[0]);
            const float shade = 0.42f + 0.58f * core::clampf(-core::dot(n, light), 0, 1);
            const float rim = std::pow(1.0f - core::clampf(core::dot(n, v), 0, 1), 2.6f) * f.rim[3];
            unsigned char col[3];
            for (int k = 0; k < 3; ++k) col[k] = static_cast<unsigned char>(core::clampf(f.base[k] * shade + f.rim[k] * rim, 0, 1) * 255.0f);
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
        if (f.skeleton) {
            for (const assets::Joint& j : model_.joints) {
                if (j.parent < 0) continue;
                float ax, ay, bx, by;
                if (!core::project(core::transformPoint(model_.joints[static_cast<size_t>(j.parent)].position, f.model), viewProj, f.width, f.height, ax, ay)) continue;
                if (!core::project(core::transformPoint(j.position, f.model), viewProj, f.width, f.height, bx, by)) continue;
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
    render::ViewportFrame frame_;
    bool valid_ = false;
};

class FakeServices final : public ui::Services {
public:
    std::string openJsonDialog() override { return importPath; }
    std::string saveJsonDialog(const std::string&) override { return {}; }
    const char* adapterName() const override { return "Software-Rasterizer (Test)"; }
    bool softwareRenderer() const override { return true; }
    int activeBackend() const override { return 0; }
    float frameMs() const override { return lastMs; }
    float monitorScale() const override { return 1.0f; }
    void prefsChanged() override { ++prefsChanges; }
    void reloadTheme() override {}
    std::string importPath;
    float lastMs = 0;
    int prefsChanges = 0;
};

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
    h.check(r.status == cfg::LoadStatus::Migrated && r.fromVersion == 1 && p.esp.corner == 2 && p.esp.distance == 600.0f && p.esp.lootCat[2] && !p.esp.lootCat[3], "Migration v1 -> v3");
    r = cfg::loadProfile(assetDir + "/samples/Legacy-v2.json", p);
    h.check(r.status == cfg::LoadStatus::Migrated && p.esp.distance == 820.0f && p.esp.lootCat[0] && p.esp.lootCat[2] && p.esp.lootCat[5] && !p.esp.lootCat[1], "Migration v2 -> v3");
    h.check(cfg::loadProfile(assetDir + "/samples/Defekt.json", p).status == cfg::LoadStatus::Corrupt, "Defekte Datei abgefangen");
    r = cfg::loadProfile(assetDir + "/samples/Schema-Fehler.json", p);
    h.check(r.status == cfg::LoadStatus::Invalid && r.detail == "esp.distance", "Schema-Verletzung erkannt (esp.distance)");
    h.check(cfg::parseProfile("{\"version\":99}", p).status == cfg::LoadStatus::TooNew, "Neuere Version abgelehnt");
    h.check(cfg::parseProfile("{\"version\":3,\"esp\":{\"unbekannt\":1}}", p).status == cfg::LoadStatus::Invalid, "Unbekannter Schlüssel abgelehnt");
    cfg::Profile round;
    round.esp.distance = 770;
    round.radar.zoom = 120;
    cfg::Profile back;
    h.check(cfg::parseProfile(cfg::serializeProfile(round), back).status == cfg::LoadStatus::Ok && back.esp.distance == 770.0f && back.radar.zoom == 120.0f, "Schreiben und Lesen verlustfrei");
    h.slots->save("Standard", cfg::Profile{});
    h.slots->save("Nachts", round);
    std::string created;
    h.slots->importFile(assetDir + "/samples/Legacy-v1.json", "Import", created);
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

    // ---- Hauptansicht
    h.frames(30);
    h.shot("01_esp");

    // Tastaturpfad: Tab muss alle Stopps der Ansicht erreichen und wieder am Anfang ankommen.
    std::vector<ImGuiID> visited;
    for (int i = 0; i < 80; ++i) {
        h.key(ImGuiKey_Tab);
        const ImGuiID id = h.ui.focus.current();
        if (!visited.empty() && id == visited.front()) break;
        visited.push_back(id);
    }
    const std::set<ImGuiID> unique(visited.begin(), visited.end());
    std::printf("       %zu Tab-Stopps in der ESP-Ansicht\n", visited.size());
    h.check(visited.size() >= 30 && unique.size() == visited.size() && unique.count(0) == 0, "Tab-Reihenfolge vollständig, ohne Dopplung, zyklisch");
    h.key(ImGuiKey_Tab, false, true);
    h.check(h.ui.focus.current() == visited.back(), "Umschalt+Tab geht rückwärts");
    h.key(ImGuiKey_Escape);
    h.check(h.ui.focus.current() == 0, "Esc ohne Ebene löst den Fokus");

    // Zustände: Suchfeld mit Fokusring, Zeile im Hover.
    h.key(ImGuiKey_K, true);
    h.type("box");
    h.mouseMove(200, 190);
    h.frames(20);
    h.shot("02_esp_suche_fokus_hover");
    h.key(ImGuiKey_A, true);
    h.key(ImGuiKey_Backspace);
    h.key(ImGuiKey_Escape);

    // Schalter mitten in der Animation, Slider gegriffen.
    const bool boxesBefore = h.state.profile.esp.boxes;
    h.click(200, 218);  // Zeile "Filled": die ganze Zeile ist Trefferfläche
    h.check(h.state.profile.esp.filled == false && h.state.profile.esp.boxes == boxesBefore, "Klick auf die Zeile schaltet den Schalter");
    h.frames(3);
    h.mouseMove(800, 242);
    h.mouseDown();
    h.frames(2);
    h.shot("03_esp_toggle_animation_slider_gegriffen");
    const float grabbed = h.state.profile.esp.distance;
    h.mouseUp();
    h.check(grabbed >= 50.0f && grabbed <= 1200.0f && std::fmod(grabbed, 10.0f) == 0.0f && grabbed != 350.0f, "Slider: Wert im Bereich 50-1200, Rastung 10");
    std::printf("       Slider steht auf %.0f m\n", static_cast<double>(grabbed));
    h.frames(20);
    h.check(h.state.dirty, "Änderung markiert die Einstellungen als ungespeichert");

    // Dropdown per Tastatur öffnen, Esc schließt nur das Dropdown.
    h.key(ImGuiKey_Escape);
    h.mouseMove(800, 900);
    for (int i = 0; i < 7; ++i) h.key(ImGuiKey_Tab);
    h.state.profile.esp.filled = true;
    h.key(ImGuiKey_Enter);
    h.frames(20);
    h.check(h.ui.drop.id != 0, "Dropdown offen (Enter)");
    h.shot("04_esp_dropdown_offen");
    h.key(ImGuiKey_DownArrow);
    h.key(ImGuiKey_Enter);
    h.check(h.ui.drop.id == 0 && h.state.profile.esp.corner == 2, "Dropdown: Pfeil + Enter wählt, Liste schließt");
    h.key(ImGuiKey_Enter);
    h.frames(5);
    const bool reopened = h.ui.drop.id != 0;
    h.key(ImGuiKey_Escape);
    h.check(reopened && h.ui.drop.id == 0 && h.ui.focus.current() != 0, "Esc schließt das Dropdown, Fokus bleibt auf dem Feld");
    h.key(ImGuiKey_Escape);

    // Distanz unter die Entfernung des Vorschauziels: Overlay verschwindet, Hinweis erscheint.
    h.state.profile.esp.distance = 120;
    h.state.profile.esp.corner = 1;
    h.frames(30);
    h.shot("05_esp_ausser_distanz");
    h.state.profile.esp.distance = 350;

    // Allokationen und CPU-Zeit im eingeschwungenen Zustand.
    h.frames(30);
    const long long before = g_allocations;
    double worst = 0, sum = 0;
    for (int i = 0; i < 120; ++i) {
        const double ms = h.frame();
        worst = std::max(worst, ms);
        sum += ms;
    }
    std::printf("       UI-Aufbau: Mittel %.3f ms, Maximum %.3f ms, Allokationen in 120 Frames: %lld\n", sum / 120.0, worst, g_allocations - before);
    h.check(g_allocations - before == 0, "Keine Allokation im Frame-Pfad der UI (120 Frames)");
    h.check(worst < 16.0, "UI-Aufbau unter 16 ms (nur CPU-Anteil der UI)");

    // ---- weitere Ansichten
    h.state.visualsTab = 1;
    h.frames(30);
    h.shot("06_radar");
    h.state.visualsTab = 2;
    h.frames(30);
    h.shot("07_builder");
    for (int i = 0; i < 4; ++i) h.key(ImGuiKey_Tab);  // Sektionen, Avatar, Tabs, Liste
    h.key(ImGuiKey_Delete);
    h.frames(20);
    h.shot("08_builder_loeschmodal");
    const size_t slotsBefore = h.slots->slots().size();
    h.key(ImGuiKey_Escape);
    h.frames(20);
    h.check(h.slots->slots().size() == slotsBefore, "Esc im Löschmodal bricht ab, nichts gelöscht");
    h.key(ImGuiKey_Delete);
    h.frames(5);
    int guard = 0;
    while (guard++ < 6) h.key(ImGuiKey_Tab);  // Fokus bleibt im Modal gefangen
    h.frames(5);
    h.key(ImGuiKey_Escape);
    h.frames(20);

    h.state.section = static_cast<int>(ui::Section::Profile);
    h.frames(30);
    h.shot("09_profil");
    h.state.section = static_cast<int>(ui::Section::System);
    h.frames(30);
    h.shot("10_system");
    h.state.section = static_cast<int>(ui::Section::Alerts);
    h.frames(30);
    h.shot("11_warnungen_leerzustand");
    h.state.section = static_cast<int>(ui::Section::Loot);
    h.frames(30);
    h.shot("12_liste");
    h.state.section = static_cast<int>(ui::Section::Gallery);
    h.frames(30);
    h.mouseMove(1480, 358);
    h.frames(40);
    h.shot("13_bausteine_tooltip");

    h.state.loginVisible = true;
    h.frames(30);
    h.shot("14_anmeldung");
    h.key(ImGuiKey_Tab);
    h.type("operator");
    h.key(ImGuiKey_Tab);
    h.type("ab");
    h.key(ImGuiKey_Enter);
    h.frames(10);
    h.shot("15_anmeldung_laedt");
    h.frames(70);
    h.shot("16_anmeldung_fehler");
    h.type("cdef");
    h.key(ImGuiKey_Enter);
    h.frames(80);
    h.check(!h.state.loginVisible, "Anmeldung: Stub lässt nach gültiger Eingabe durch");

    // ---- Skalierung und Mindestgröße
    h.state.section = static_cast<int>(ui::Section::Visuals);
    h.state.visualsTab = 0;
    h.applyScale(1.25f, 2000, 1250);
    h.frames(30);
    h.shot("17_esp_125");
    h.applyScale(1.5f, 2400, 1500);
    h.frames(30);
    h.shot("18_esp_150");
    h.applyScale(1.0f, 1280, 720);
    h.frames(30);
    h.shot("19_esp_mindestgroesse");
    h.ui.t = hc;
    h.applyScale(1.0f, 1600, 1000);
    h.frames(30);
    h.shot("20_esp_hochkontrast");

    // Bewegung reduzieren: ein Schalter springt ohne Zwischenwerte.
    h.ui.reduceMotion = true;
    const float v0 = h.ui.anim(4242, 0.0f, 160.0f);
    const float v1 = h.ui.anim(4242, 1.0f, 160.0f);
    h.check(v0 == 0.0f && v1 == 1.0f, "Bewegung reduzieren: Animation springt direkt zum Ziel");

    std::printf("\n%s (%d Fehler)\n", h.failures == 0 ? "ALLE PRÜFUNGEN BESTANDEN" : "PRÜFUNGEN FEHLGESCHLAGEN", h.failures);
    h.ui.fx.release();
    ImGui::DestroyContext();
    return h.failures == 0 ? 0 : 1;
}
