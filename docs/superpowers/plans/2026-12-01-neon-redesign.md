# Neon-Redesign Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Das Overlay bekommt ein modernes, dunkles Neon-Design: Neon-Rot als (einstellbarer) Akzent, Glow, weiche Schatten, Partikel, federnde Animationen, eigene Regler/Buttons/Toggles, rundere Kanten, eigene Icons, eigene Display-Schrift und das Nexus-Logo.

**Architecture:** Alles bleibt in der bestehenden ImGui-DrawList-Schicht. Neue Effekt-Sprites (Glow/Schatten) liegen wie Korn und Rahmen als Custom-Rects im Font-Atlas, also kein zusätzlicher Draw-Call und keine Allokation pro Frame. Bewegung läuft über eine neue Feder-Animation in `Ui`, Partikel über einen festen Pool. Die Akzentfarbe ist eine Einstellung (`Prefs`), aus der `theme::withAccent()` alle abgeleiteten Farben berechnet.

**Tech Stack:** C++20, Dear ImGui 1.92+ docking mit imgui_freetype, Direct3D 11/12, nlohmann-json; Tests: `tests/snapshot` (headless, Software-Rasterizer, läuft unter Linux); Sichtprüfung der EXE: MinGW-Cross-Build + Wine/Xvfb.

**Spec:** `docs/SPEC.md` (Bestand) plus die Designvorgabe des Nutzers vom 2026-12-01 (unten wörtlich zusammengefasst). Wo beide kollidieren, gilt die Nutzervorgabe; Task 13 zieht `docs/SPEC.md` nach.

> Nutzervorgabe: „Design viel professioneller mit Animationen, Glow, Effekten, Partikeln, Custom Buttons, generelle GUI-Überarbeitung, moderner, stylischer, Custom Icons, dunkles Design mit Neon-Roten Akzenten. Custom Fonts, unser Logo einbauen (nexus-mark-64.png), Akzentfarbe einstellbar, Custom Regler, rundere Kanten und alles glatter.“

## Global Constraints

- Null Allokationen im eingeschwungenen Frame-Pfad der UI (bestehende Prüfung „Keine Allokation im Frame-Pfad“, jetzt 8 × 120 Frames).
- UI-Aufbau (CPU) im Snapshot-Test < 16 ms je Frame; Ziel laut SPEC ≤ 0,1 ms bleibt Richtwert. Partikel-Update + Zeichnen ≤ 0,05 ms bei vollem Pool.
- Kontraste (bestehende Prüfungen bleiben): Text/Karte ≥ 7:1, textMuted/Karte ≥ 4,5:1, onAccent/Akzent ≥ 4,5:1, Fokusring/cardHigh ≥ 3:1, Fokusring ≠ Akzent. Neu: Akzent/Karte ≥ 3:1 für jeden Akzent (UI-Komponenten-Kontrast).
- „Bewegung reduzieren“: jede Animation, Feder, Seitenübergang und Partikel springt bzw. ist aus. Hochkontrast: Glow = 0, Partikel aus, Korn aus.
- Maße nur über `Ui::px()`; Layout muss bei 100/125/150 % und 1280 × 720 halten.
- Keine neuen Bibliotheken. Schriften nur mit OFL-Lizenz, Lizenzdatei liegt daneben.
- Windows-Build unverändert über `CMakePresets.json` (MSVC, vcpkg); zusätzlich muss der MinGW-Build ohne Warnung durchlaufen.
- Commits auf Branch `claude/analysis-overlay-ui-chiv4e`, Commit-Text deutsch, kurz, im Stil der bestehenden Historie.

## Palette (fest, Standard-Theme)

| Token | Wert | | Token | Wert |
|---|---|---|---|---|
| base | `#08080B` | | accent (Standard) | `#FF3355` |
| card | `#0E0E12` | | warning | `#FFB347` |
| cardHigh | `#15151B` | | success | `#3DDC97` |
| hairline | `#23232C` | | focusRing | `#ECEDF2` |
| hairlineActive | `#34343F` | | viewportBg | `#0A0A0E` |
| text | `#ECEDF2` | | modelBase | `#2A2A33` |
| textMuted | `#868694` | | gridLine | `#1C1C24` |
| textDisabled | `#4E4E5A` | | skeleton | `#ECEDF2` |

Abgeleitet (nicht im JSON, aus `withAccent`): `accentMuted`, `accentBright`, `onAccent`, `modelRim`.

Metriken neu: `radiusOuter 12`, `radiusControl 8`, `radiusRow 6`, `rowHeight 30`, `cardPadding 14`, `gap 14`, `glowSpread 16`, `glowStrength 0.55`, `animFast 140`, `animBase 220`, `animSlow 320`, `staggerMs 28`.

Akzent-Presets (Reihenfolge = Anzeige): Neon Rot `#FF3355`, Blutrot `#E8263F`, Logo-Rot `#CE422B`, Magenta `#FF2BD6`, Violett `#9D6BFF`, Cyan `#00E5FF`, Toxic `#7CFF3A`, Amber `#FFB020`.

## Review Focus

1. Benutzer wählt einen sehr dunklen eigenen Akzent (z. B. `#300008`): Erwartung — `withAccent` hellt ihn auf, bis Akzent/Karte ≥ 3:1; Schrift darauf bleibt ≥ 4,5:1. (Test in Task 2.)
2. Frame-Sprung nach Alt-Tab (dt = 2 s): Federn und Partikel bleiben endlich, kein Wert schießt über Min/Max-Überschwinger hinaus. (Tests in Task 4 und 5.)
3. DPI-Wechsel 100 → 150 %: Glow-Sprites werden neu gebaut, kein Atlas-Überlauf, Glow-Abfall skaliert mit. (Test in Task 3.)
4. Hotkeys (F6/F4/F3), während der Mauszeiger auf einem Tab-Icon steht und dessen Tooltip offen ist: Erwartung — Tab wechselt trotzdem. Beim Wine-Test fiel F6 in genau dieser Lage aus. (Test in Task 1.)
5. Defekter Wert `"accentColor": "rot"` in `prefs.json`: Erwartung — Standard-Einstellungen wie bei jedem anderen Prefs-Fehler, Programm startet normal. (Test in Task 2.)

---

## Dateistruktur

| Datei | Verantwortung | Aktion |
|---|---|---|
| `tests/snapshot/main.cpp` | alle Prüfungen + Bilder | ändern (jede Task) |
| `tests/snapshot/build.sh` | nativer Linux-Build des Snapshot-Tests | neu |
| `tests/snapshot/fixtures/nexus-mark-64.pam` | Logo-Referenzmaske | neu |
| `src/theme/Tokens.h`, `src/theme/Theme.cpp`, `assets/theme/*.json` | Palette, Metriken, `withAccent`, Presets | ändern |
| `src/config/Config.h/.cpp` | `Prefs.accentColor/particles/glowIntensity` | ändern |
| `src/assets/Effects.h/.cpp` | Glow-/Schatten-Sprite | ändern |
| `src/ui/Ui.h/.cpp` | `spring`, `ease`, `glow`, `gradient`, Partikel-Besitz | ändern |
| `src/ui/Particles.h/.cpp` | fester Partikel-Pool | neu |
| `src/assets/Icons.h/.cpp` | runde Strichenden, neue Tab-Icons, `drawLogo` | ändern |
| `src/assets/Fonts.cpp`, `src/ui/Ui.h` (`Font::Display`), `assets/fonts/Rajdhani-*.ttf`, `assets/fonts/OFL-Rajdhani.txt` | Display-Schrift | ändern/neu |
| `assets/brand/nexus-mark-64.png`, `res/app.ico`, `res/app.rc`, `CMakeLists.txt` | Logo + Programm-Icon | neu/ändern |
| `src/ui/controls/*.cpp`, `Controls.h` | Toggle, Slider, Button, Dropdown, Felder | ändern |
| `src/ui/screens/Shell.cpp`, `src/ui/controls/Containers.cpp` | Topbar, Tabs, Karten, Hintergrund, Übergänge | ändern |
| `src/ui/screens/MiscTab.cpp`, `src/core/Strings.def`, `src/ui/Options.cpp` | Einstellungen Akzent/Partikel/Glow | ändern |
| `src/app/App.cpp` | Theme aus Prefs ableiten | ändern |
| `docs/SPEC.md` | Designteil nachziehen | ändern |

Test-Kommando für alle Tasks (aus Task 1):

```bash
tests/snapshot/build.sh && ./build-snapshot/ui_snapshot assets snapshots
```
Erwartet am Ende: `ALLE PRÜFUNGEN BESTANDEN (0 Fehler)`, Exit-Code 0.

---

### Task 1: Testbasis auf 8 Tabs bringen, offene Fixes sichern

**Files:**
- Create: `tests/snapshot/build.sh`
- Modify: `tests/snapshot/main.cpp:430-480` (Tab-Schleife), Ende von `main` (neue Hotkey-Prüfung)
- Commit (bereits geändert, verifiziert im MinGW-Build und unter Wine): `src/ui/screens/AimTab.cpp`, `src/ui/screens/MiscTab.cpp`, `src/ui/screens/Shell.cpp`

**Interfaces:**
- Produces: `tests/snapshot/build.sh` (Argumente optional: `IMGUI_DIR`, `JSON_INCLUDE_DIR`, `CGLTF_INCLUDE_DIR` als Umgebungsvariablen, Standard `/home/user/deps/...`), Binärdatei `build-snapshot/ui_snapshot`.

- [ ] **Step 1: Offene Fixes committen**

```bash
git add src/ui/screens/AimTab.cpp src/ui/screens/MiscTab.cpp src/ui/screens/Shell.cpp
git commit -m "fix(ui): Zielen/Sonstiges übersetzen unter GCC, Breadcrumb-Standardgruppe je Tab"
```

- [ ] **Step 2: `build.sh` anlegen** — `cmake -S tests/snapshot -B build-snapshot -G Ninja -DCMAKE_BUILD_TYPE=Release -DIMGUI_DIR=… -DJSON_INCLUDE_DIR=…/json/single_include -DCGLTF_INCLUDE_DIR=…/cgltf && cmake --build build-snapshot`. Voraussetzung `apt-get install libfreetype-dev` steht als Kommentar oben im Skript.

- [ ] **Step 3: Test auf 8 Tabs umstellen (schlägt zunächst fehl)**

```cpp
h.check(ui::kTabCount == 8 && unique, "Acht Tabs; kein Wert und kein Label doppelt oder im falschen Tab");
static const char* const names[8] = {"01_spieler", "02_infizierte", "03_loot", "04_welt",
                                     "05_zielen", "06_radar", "07_sonstiges", "08_konfiguration"};
h.check(tabOrderOk, "Tab-Reihenfolge in allen acht Tabs vollständig, ohne Dopplung, zyklisch");
// Hotkey bei offenem Tooltip über einem Tab-Icon
h.state.tab = 0; h.frames(10);
h.mouseMove(tabIconCenterX(h, 0), tabIconCenterY(h)); h.frames(90);   // Tooltip offen
h.key(ImGuiKey_F6);
h.check(h.state.tab == 1, "F6 wechselt den Tab auch bei offenem Tooltip");
```
`tabIconCenterX/Y` sind lokale Helfer in `main.cpp`, die dieselbe Geometrie wie `Shell::draw` verwenden (`IconTabs::size`, Pill-Position).

- [ ] **Step 4: Bauen und laufen lassen**

Run: `tests/snapshot/build.sh && ./build-snapshot/ui_snapshot assets snapshots`
Expected: alle Prüfungen `[ok]`, auch „Acht Tabs …“. Schlägt „F6 … bei offenem Tooltip“ fehl, Ursache mit superpowers:systematic-debugging klären und in `Shell::hotkeys` beheben; schlägt sie nicht fehl, ist der Wine-Befund ein Testartefakt (Zeiger außerhalb des Fensters) — als Ruling im Ledger festhalten.

- [ ] **Step 5: Commit** — `git add tests/snapshot && git commit -m "test(snapshot): acht Tabs, Linux-Buildskript, Hotkey bei offenem Tooltip"`

---

### Task 2: Palette, Metriken, einstellbare Akzentfarbe

**Files:**
- Modify: `src/theme/Tokens.h`, `src/theme/Theme.cpp` (Feldtabellen `kColors`/Float-Tabelle, `defaults()`, `highContrast()`), `assets/theme/default.json`, `assets/theme/high_contrast.json`
- Modify: `src/config/Config.h` (`Prefs`), `src/config/Config.cpp` (`loadPrefs`/`savePrefs`)
- Modify: `src/app/App.cpp:70-80` (`applyTheme`)
- Test: `tests/snapshot/main.cpp`

**Interfaces:**
- Produces:
  - `Tokens` neue Felder: `Color accentBright; float radiusRow; float glowSpread = 16; float glowStrength = 0.55f; float staggerMs = 28;` (bestehende Felder behalten ihre Namen; Werte laut Palette oben).
  - `theme::Tokens theme::withAccent(const Tokens& t, Color accent);` — setzt `accent` (aufgehellt, bis `contrast(accent, t.card) >= 3.0f`, Schritt: 8 % Richtung Weiß), `accentMuted = mix(t.base, accent, 0.28f)`, `accentBright = mix(accent, 0xFFFFFFFF, 0.25f)`, `onAccent` = von `#07070A`/`#FFFFFF` die mit höherem Kontrast zum Akzent, `modelRim = mix(accent, weiß, 0.2f)`.
  - `inline constexpr Color theme::kAccentPresets[8]` und `inline constexpr core::S theme::kAccentPresetNames[8]` (Werte siehe Palette).
  - `Color theme::mix(Color a, Color b, float t);` (frei, falls `Ui::mix` nicht aus `theme` erreichbar ist; `Ui::mix` ruft dann diese auf).
  - `cfg::Prefs`: `std::uint32_t accentColor = theme::rgb(0xFF3355); bool particles = true; float glowIntensity = 0.6f;` JSON: `"accentColor": "#RRGGBB"`, `"particles"`, `"glowIntensity"` (0…1).
  - `App::applyTheme()`: nach dem Laden `tokens = theme::withAccent(tokens, prefs.accentColor)` außer bei Hochkontrast; `tokens.glowStrength *= prefs.glowIntensity`; Hochkontrast: `glowStrength = 0`.

- [ ] **Step 1: Failing tests**

```cpp
for (int i = 0; i < 8; ++i) {
    const theme::Tokens a = theme::withAccent(h.ui.t, theme::kAccentPresets[i]);
    ok &= theme::contrast(a.onAccent, a.accent) >= 4.5f && theme::contrast(a.accent, a.card) >= 3.0f;
}
h.check(ok, "Alle acht Akzent-Presets: Schrift ≥ 4,5:1, Akzent/Karte ≥ 3:1");
const theme::Tokens dark = theme::withAccent(h.ui.t, theme::rgb(0x300008));
h.check(theme::contrast(dark.accent, dark.card) >= 3.0f && theme::contrast(dark.onAccent, dark.accent) >= 4.5f, "Dunkler Eigen-Akzent wird aufgehellt");
h.check(h.ui.t.accent == theme::rgb(0xFF3355) && h.ui.t.radiusOuter == 12 && h.ui.t.radiusControl == 8, "Neon-Palette und runde Radien aus default.json");
cfg::Prefs pr; h.check(cfg::parsePrefs("{\"accentColor\":\"rot\"}", pr).status == cfg::LoadStatus::Invalid, "Ungültige Akzentfarbe in prefs.json abgelehnt");
cfg::Prefs pr2; pr2.accentColor = theme::rgb(0x00E5FF);
h.check(cfg::parsePrefs(cfg::serializePrefs(pr2), pr).status == cfg::LoadStatus::Ok && pr.accentColor == pr2.accentColor, "Akzentfarbe Round-Trip");
```
Falls `parsePrefs`/`serializePrefs` (String-Varianten) noch nicht existieren, in `Config.cpp` analog zu `parseProfile`/`serializeProfile` anlegen und von `loadPrefs`/`savePrefs` nutzen lassen.

- [ ] **Step 2:** Run test → FAIL (`withAccent` unbekannt).
- [ ] **Step 3:** Implementieren wie in Interfaces. JSON-Dateien auf Palette/Metriken setzen. `high_contrast.json`: Akzent `#FF7A8C`, onAccent `#07070A`, `glowStrength 0`, `grainOpacity 0`.
- [ ] **Step 4:** Run test → PASS; bestehende Kontrastprüfungen bleiben grün.
- [ ] **Step 5:** Commit `feat(theme): Neon-Palette, runde Radien, einstellbare Akzentfarbe`

---

### Task 3: Glow- und Schatten-Sprites

**Files:**
- Modify: `src/assets/Effects.h/.cpp`, `src/ui/Ui.h/.cpp`, Aufrufer von `fx.rebuild` (`src/app/App.cpp::applyScale`, `tests/snapshot/main.cpp::applyScale`)

**Interfaces:**
- Produces:
  - `void Effects::rebuild(ImFontAtlas*, float scale, float radiusOuter, float radiusControl, float glowSpread);` (neuer letzter Parameter, Gerätepixel)
  - `void Effects::glow(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 color, float rounding) const;` — 9-Slice aus einem Sprite: abgerundetes Rechteck (Radius `radiusControl`) mit Gauß-Abfall über `glowSpread` (σ = spread/2.5), Alpha 1 an der Kante, 0 bei `spread`. Für größere `rounding` Ecken-Slices skalieren.
  - `void Effects::shadow(ImDrawList*, ImVec2 min, ImVec2 max, float alpha) const;` = `glow` mit Schwarz, um `px(4)` nach unten versetzt.
  - `void Ui::glow(const ImRect& r, ImU32 color, float strength = 1.0f);` — multipliziert Alpha mit `t.glowStrength * strength * alpha`; tut nichts, wenn Ergebnis 0.
  - `void Ui::gradient(const ImRect& r, ImU32 top, ImU32 bottom, float rounding);` — `AddRectFilled` + `ImGui::ShadeVertsLinearColorGradientKeepAlpha`.

- [ ] **Step 1: Failing test** — Hilfsfunktion `alphaAt(Image&, x, y)` und:

```cpp
// Weißer Glow um ein 100×40-Rechteck auf schwarzem Grund, Spread 16 px
h.check(a(edge + 8) > 0.10f && a(edge + 8) < 0.60f && a(edge + 17) == 0.0f && inside unverändert, "Glow fällt über den Spread ab und endet danach");
h.applyScale(1.5f, 2400, 1500); // Spread jetzt 24 px
h.check(a(edge + 12) > 0.10f && a(edge + 25) == 0.0f, "Glow skaliert mit DPI");
```
- [ ] **Step 2:** Run → FAIL.
- [ ] **Step 3:** Implementieren (Sprite wird in `rebuild` einmalig erzeugt, wie `grain_`).
- [ ] **Step 4:** Run → PASS, Allokationsprüfung weiter 0.
- [ ] **Step 5:** Commit `feat(fx): Glow- und Schatten-Sprite im Atlas`

---

### Task 4: Bewegung — Feder, Easing, Seitenübergang

**Files:** Modify `src/ui/Ui.h/.cpp`, `src/ui/screens/Shell.cpp`, `src/ui/screens/Screens.h`

**Interfaces:**
- Produces:
  - `enum class Ease { OutCubic, OutBack, InOutQuint }; static float Ui::ease(Ease e, float t);`
  - `float Ui::spring(ImGuiID id, float target, float frequencyHz = 6.0f, float damping = 0.72f);` — eigener Slot-Puffer wie `anims_` (fest, keine Allokation), halbimplizites Euler, `dt` auf ≤ 1/30 s je Teilschritt geklemmt, höchstens 8 Teilschritte; `reduceMotion` → sofort Ziel.
  - `Shell`: `double tabSince_ = 0; int lastTab_ = -1;` Inhalt des Grids beim Tabwechsel: Alpha 0→1 und Versatz `px(10)`→0 über `animBase` mit `Ease::OutCubic`; Karten erscheinen gestaffelt um `staggerMs` (Index der Karte × staggerMs).
- Animierte Positionen werden NICHT mit `ImFloor` gerundet (Subpixel = glatter); nur statische Kanten bleiben pixelgenau.

- [ ] **Step 1: Failing tests**

```cpp
float v = 0; for (int i = 0; i < 60; ++i) { h.frame(); v = h.ui.spring(777, 1.0f); }
h.check(std::fabs(v - 1.0f) < 0.01f, "Feder erreicht das Ziel in 1 s");
float peak = 0; for (int i = 0; i < 60; ++i) { h.frame(); peak = std::max(peak, h.ui.spring(778, 1.0f, 6.0f, 0.5f)); }
h.check(peak > 1.0f && peak < 1.3f, "Feder mit Dämpfung 0,5 schwingt leicht über");
h.ui.dt = 2.0f; const float s = h.ui.spring(779, 1.0f);
h.check(std::isfinite(s) && s >= 0.0f && s <= 1.3f, "Frame-Sprung (2 s) bleibt stabil");
h.ui.reduceMotion = true; h.check(h.ui.spring(780, 5.0f) == 5.0f, "Bewegung reduzieren: Feder springt"); h.ui.reduceMotion = false;
h.check(Ui::ease(Ease::OutBack, 0) == 0 && Ui::ease(Ease::OutBack, 1) == 1, "Easing-Endpunkte");
```
- [ ] **Step 2:** Run → FAIL. **Step 3:** Implementieren. **Step 4:** Run → PASS (inkl. Allokationen 0).
- [ ] **Step 5:** Commit `feat(ui): Federanimation, Easing, Tab-Übergang mit Staffelung`

---

### Task 5: Partikel

**Files:** Create `src/ui/Particles.h/.cpp`; Modify `src/ui/Ui.h` (Member `Particles particles; bool particlesOn = true;`), `CMakeLists.txt` + `tests/snapshot/CMakeLists.txt` (Glob greift bereits für `src/ui/*.cpp`), `src/ui/screens/Shell.cpp` (Hintergrund-Glut), `src/app/App.cpp` (`particlesOn = prefs.particles && !prefs.highContrast && !prefs.reduceMotion`)

**Interfaces:**
- Produces:
```cpp
namespace ui {
class Particles {
public:
    static constexpr int kMax = 128;
    void ambient(const ImRect& area, float dt, ImU32 color);   // Glut steigt langsam auf
    void burst(ImVec2 at, ImU32 color, int count);             // radial, kurz
    void update(float dt);
    void draw(ImDrawList* dl, const assets::Effects& fx, float alpha) const;
    void clear();
    int alive() const;
};
}
```
- Werte: Ambient 0,6 Partikel/s je 100 000 px², Steigen 12–30 px/s mit seitlichem Sinus-Drift ±6 px, Leben 4–8 s, Größe 1–2,5 px, Alpha ≤ 0,35 mit Ein-/Ausblenden; Burst 10 Stück, 60–140 px/s, Leben 0,35–0,6 s, Reibung 3/s. Zufall: eigener xorshift32, Seed 0x9E3779B9 (deterministisch für Snapshots). Pool überschreibt das älteste Partikel bei Überlauf. `dt` auf 0,1 s geklemmt.
- Bursts lösen aus: Toggle wird eingeschaltet, Primär-Button wird geklickt, Slot gespeichert (Tasks 8–10 rufen `ui.particles.burst(...)` nur, wenn `ui.particlesOn`).

- [ ] **Step 1: Failing tests**

```cpp
ui::Particles p; p.burst({100,100}, 0xFFFFFFFF, 500);
h.check(p.alive() <= ui::Particles::kMax, "Partikel-Pool begrenzt (128)");
p.update(2.0f); bool finite = true; /* alle Positionen endlich, über Test-Accessor */ h.check(finite, "Partikel bei dt-Sprung endlich");
h.ui.particlesOn = false; h.frames(30); h.check(h.ui.particles.alive() == 0, "Partikel aus: Pool leer");
h.ui.particlesOn = true; h.frames(600); h.check(h.ui.particles.alive() > 0, "Hintergrund-Glut aktiv");
```
(Test-Accessor: `void Particles::forEach(void (*fn)(ImVec2 pos, void* ctx), void* ctx) const;`)
- [ ] **Step 2:** Run → FAIL. **Step 3:** Implementieren. **Step 4:** Run → PASS; Allokationen 0; gemessene Zeit `update+draw` bei 128 Partikeln < 0,05 ms (als `std::printf` ausgeben, Prüfung `< 0.05`).
- [ ] **Step 5:** Commit `feat(fx): Partikel-Pool, Hintergrund-Glut und Bursts`

---

### Task 6: Icons und Nexus-Logo

**Files:**
- Create: `assets/brand/nexus-mark-64.png` (aus `/root/.claude/uploads/e79cfe12-bb36-5ddc-844b-47dd76244a0f/cdff34cc-image.png`), `tests/snapshot/fixtures/nexus-mark-64.pam` (`convert assets/brand/nexus-mark-64.png PAM:tests/snapshot/fixtures/nexus-mark-64.pam`), `res/app.ico` (`convert assets/brand/nexus-mark-64.png -define icon:auto-resize=64,48,32,24,16 res/app.ico`), `res/app.rc` (`1 ICON "app.ico"`)
- Modify: `src/assets/Icons.h/.cpp`, `CMakeLists.txt` (`res/app.rc` zur Quellliste), `src/platform/Window.cpp` (Fensterklasse `hIcon`/`hIconSm` = `LoadIconW(hinst, MAKEINTRESOURCEW(1))`)

**Interfaces:**
- Produces:
  - `void assets::drawLogo(ImDrawList* dl, ImVec2 topLeft, float size, ImU32 ink, ImU32 line);` — Vektornachbau des Logos auf einem 64er-Raster: „N“ in `ink` (Original `#E6E7EA`), Zickzack-Linie in `line` (Original `#CE422B`; im UI = Akzent). Pfad aus dem PNG abgezeichnet.
  - `drawIcon` bekommt runde Strichenden und Ecken (Kreis mit Radius stroke/2 an jedem Linienende/Knick; Kurven bleiben `PathBezierCubicCurveTo`).
  - Neue Pfade für die acht Tab-Icons im einheitlichen Stil (24er-Raster, 1,75-px-Strich bei 24 px): Spieler (Kopf + Schultern in Zielklammer), Infizierte (Biohazard vereinfacht), Loot (Kiste mit Deckel), Welt (Globus mit zwei Meridianen), Zielen (Fadenkreuz mit Lücke in der Mitte), Radar (Viertel-Sweep + 2 Ringe), Sonstiges (vier abgerundete Kacheln, eine gefüllt), Konfiguration (drei Regler). Enum-Namen bleiben; neu nur `Icon::Tiles` für Sonstiges (`Options.cpp` kTabs[6] darauf umstellen).

- [ ] **Step 1: Failing test** — Logo bei 64 px in ein Bild rastern, mit der PAM-Maske vergleichen (Alpha > 0.5):

```cpp
h.check(iou(inkMask, refInk) >= 0.85f, "Logo: N deckt sich mit nexus-mark-64.png (IoU ≥ 0,85)");
h.check(iou(lineMask, refLine) >= 0.75f, "Logo: Linie deckt sich (IoU ≥ 0,75)");
h.check(allIconsInside24Grid, "Alle Icons bleiben im 24er-Raster");
```
`refInk` = Pixel mit Farbe nahe `#E6E7EA`, `refLine` = nahe `#CE422B` (Abstand ≤ 40 je Kanal).
- [ ] **Step 2:** Run → FAIL. **Step 3:** Implementieren, Logo-Pfad iterativ gegen die Prüfung anpassen. **Step 4:** Run → PASS; MinGW-Build linkt `app.rc` (`x86_64-w64-mingw32-windres`).
- [ ] **Step 5:** Commit `feat(brand): Nexus-Logo als Vektor und Programm-Icon, neue Tab-Icons`

---

### Task 7: Display-Schrift

**Files:** Create `assets/fonts/Rajdhani-SemiBold.ttf`, `assets/fonts/Rajdhani-Bold.ttf`, `assets/fonts/OFL-Rajdhani.txt` (Quelle: `github.com/google/fonts`, Pfad `ofl/rajdhani/`); Modify `src/assets/Fonts.h/.cpp`, `src/ui/Ui.h` (`enum class Font` + `Display`, `DisplayLarge`), `src/ui/Ui.cpp` (`fontSize`)

**Interfaces:**
- Produces: `Font::Display` (Rajdhani SemiBold, 15 px, Tracking 0,04 em) für Tab-Titel in der Topbar, Kartenköpfe (Versalien, 12 px, Tracking 0,10 em statt `Font::Caps`), Logo-Wortmarke „NEXUS“; `Font::DisplayLarge` (Rajdhani Bold, 22 px) für große Werte (Profil, Slot-Details). Fließtext bleibt Inter, Zahlen bleiben JetBrains Mono. Fallback: `seguisb.ttf`.
- `assets::Fonts` bekommt `ImFont* display = nullptr; ImFont* displayBold = nullptr;`

- [ ] **Step 1: Failing test** — `h.check(h.ui.fonts.display && h.ui.fonts.displayBold, "Display-Schrift geladen (Rajdhani)");` und `h.check(h.ui.measure(Font::Display, "SPIELER").x != h.ui.measure(Font::Caps, "SPIELER").x, "Kartenköpfe nutzen die Display-Schrift");`
- [ ] **Step 2–4:** FAIL → implementieren → PASS.
- [ ] **Step 5:** Commit `feat(fonts): Rajdhani als Display-Schrift`

---

### Task 8: Toggle und Checkbox

**Files:** Modify `src/ui/controls/Toggle.cpp`, `src/ui/controls/Controls.h`

**Design:** Pille 36 × 20, voll gerundet. Aus: Spur `cardHigh`, Rand `hairlineActive`, Knopf `textMuted` 14 px. An: Spur Verlauf `accent`→`accentBright` (links→rechts), Knopf `onAccent`-weiß mit innerem Akzentpunkt, Glow um die Spur (`Ui::glow`, Stärke 0,8). Knopfweg über `spring` (Dämpfung 0,6 → leichtes Nachfedern). Hover: Rand hellt um 30 % auf. Einschalten: `particles.burst` am Knopf, 8 Stück. Checkbox: 16 × 16, Radius 5, Haken als gezeichneter Strich mit Länge-Animation (`OutCubic`, animFast).

- [ ] **Step 1: Failing tests** (Bild der Spieler-Karte, Toggle „Boxes“ an/aus):
  - Pixel 4 px außerhalb der Spur: Alpha/Helligkeit > Grund bei „an“, = Grund bei „aus“ → „Toggle an glüht, aus nicht“.
  - Knopfmitte nach 60 Frames bei „an“ rechts der Spurmitte → „Toggle-Knopf erreicht Endlage“.
  - Bestehende Prüfung „Leertaste schaltet Boxes“ bleibt grün.
- [ ] **Step 2–4:** FAIL → implementieren → PASS. **Step 5:** Commit `feat(controls): Neon-Toggle mit Federweg und Glow`

---

### Task 9: Custom Regler (Slider) und Zahlenfeld

**Files:** Modify `src/ui/controls/Slider.cpp`, `src/ui/Layout.cpp` (`sliderRow`, `numberRow`)

**Design:** Spur 4 px, voll gerundet, `hairline`; Füllung Verlauf `accentMuted`→`accent` mit Glow am Füllende. Knopf: Kreis 16 px, Füllung `text`, 2-px-Ring `accent`, bei Hover/Drag auf 20 px (Feder) + Glow. Während des Ziehens: Wert-Blase über dem Knopf (Radius 6, `cardHigh`, Rand `accent`, Mono-Schrift), Ein-/Ausblenden 140 ms. Skalenstriche nur noch an Min/Mitte/Max, `textDisabled`. Wertanzeige läuft per `spring` hinterher (glättet Tastatur-Sprünge), gespeicherter Wert bleibt exakt. Zahlenfeld: Radius 8, ±-Knöpfe als runde Ghost-Buttons links/rechts.

- [ ] **Step 1: Failing tests** — Drag auf dem Distanzregler: `h.ui.drag.id != 0` während Maus gedrückt und Blasen-Rechteck (über Test-Accessor `Ui::lastBubble`) nicht leer; nach Loslassen nach 20 Frames leer. Bestehende Prüfung „Pfeil rechts = +10 m“ bleibt grün. Pixel 3 px vor dem Füllende zeigt Akzent.
- [ ] **Step 2–4:** FAIL → implementieren → PASS. **Step 5:** Commit `feat(controls): eigene Regler mit Wert-Blase und Glow`

---

### Task 10: Buttons, Dropdown, Textfeld, Farbfeld

**Files:** Modify `src/ui/controls/Button.cpp`, `Dropdown.cpp`, `TextField.cpp`, `ColorField.cpp`, `Controls.h`

**Interfaces:**
- Produces: `enum class ButtonStyle { Primary, Secondary, Ghost, Danger };` und `Button& Button::style(ButtonStyle s);` (Standard `Secondary`, bestehende Aufrufe bleiben gültig). „Als neuen Slot speichern“ → Primary, „Löschen“ → Danger.

**Design:** Radius 8. Primary: Verlauf `accentBright`→`accent` (oben→unten), Schrift `onAccent` in `Font::Display`, Hover: Glow 0,9 + 4 % heller; Druck: Skalierung 0,97 (Feder). Secondary: `cardHigh`, Rand `hairlineActive`, Hover: Rand `accent` 60 % + schwacher Glow. Danger: wie Secondary mit `#FF3355`-Rand unabhängig vom Akzent, gefüllt beim Hover. Ghost: ohne Fläche, Hover `cardHigh`. Dropdown-Popup: Radius 10, Schatten (`Effects::shadow` α 0,6), Ein-/Ausblenden + 6 px Versatz (OutCubic), gewählter Eintrag mit 3-px-Akzentbalken links und Glow-Punkt. Textfeld: Fokus = Rand `accent` + Glow 0,5 (Fokusring für Tastatur bleibt zusätzlich in Textfarbe). Farbfeld: runde Swatches (Radius 50 %), Auswahl mit Akzentring.

- [ ] **Step 1: Failing tests** — Primary-Button hover: Glow-Pixel vorhanden, ohne Hover nicht. Danger-Rand bleibt `#FF3355` bei Akzent Cyan. Bestehende Dropdown-/Farbfeld-/Esc-Prüfungen bleiben grün.
- [ ] **Step 2–4:** FAIL → implementieren → PASS. **Step 5:** Commit `feat(controls): Button-Stile, weiche Popups, Fokus-Glow`

---

### Task 11: Shell — Topbar, Tabs, Karten, Hintergrund

**Files:** Modify `src/ui/screens/Shell.cpp`, `src/ui/controls/Containers.cpp` (Card), `src/ui/controls/Button.cpp` (IconTabs), `src/ui/screens/PreviewPanel.cpp` (Rahmen/Farben)

**Design:**
- Hintergrund: `base` + großer radialer Akzent-Schein oben links (Glow-Sprite, α 0,10) und unten rechts (α 0,05), langsam atmend (Periode 8 s, ±20 %; aus bei Bewegung reduzieren), Korn darüber, Hintergrund-Glut (Task 5).
- Topbar: Logo 28 px links (Linie = Akzent mit Glow; beim Start einmal Skalierung 0,85→1 per Feder), daneben Wortmarke „NEXUS“ in `Font::Display` und darunter der Breadcrumb in Mono. Topbar-Fläche: Verlauf `cardHigh`→`card`, Unterkante 1 px Verlauf transparent→`accent` 40 %→transparent.
- IconTabs: Indikator gleitet per Feder (statt `anim`), Indikator = `accentMuted`-Fläche mit 2-px-Unterstrich `accent` + Glow; aktives Icon bekommt Glow; Hover hebt Icon um 1 px (Feder).
- Karten: Radius 12, Verlauf `cardHigh` (oben) → `card` (unten), Hairline, Schatten α 0,35; Kopf: 3 × 12 px Akzentstrich links + Titel in `Font::Display` Versalien; Hover: Rand → `hairlineActive`, sanft (animBase).
- Zeilen: Hover-Fläche Radius `radiusRow`, `cardHigh` mit 4-%-Akzenttönung.
- PreviewPanel: Modellkante `modelRim` (folgt Akzent), Raster `gridLine`, FOV-Kreis im Zielen-Tab in Akzent mit Glow.

- [ ] **Step 1: Failing tests** — `h.shot` aller 8 Tabs (Namen aus Task 1); Prüfungen: Logo-Bereich der Topbar enthält Akzentpixel; Indikator-x nach Tabwechsel nach 60 Frames auf Zielzelle (±1 px); bei `reduceMotion` sofort. Allokationen 0, alle Tastatur-Prüfungen grün.
- [ ] **Step 2–4:** FAIL → implementieren → PASS.
- [ ] **Step 5:** Commit `feat(ui): neue Shell mit Logo, gleitenden Tabs, Glas-Karten und Hintergrundschein`

---

### Task 12: Einstellungen im Tab „Sonstiges“

**Files:** Modify `src/ui/screens/MiscTab.cpp`, `src/core/Strings.def`, `src/ui/Options.cpp` (Suchindex `kMiscEntries`), `src/ui/Layout.h/.cpp` (falls neue Zeile nötig)

**Interfaces:**
- Consumes: `theme::kAccentPresets`, `kAccentPresetNames` (Task 2), `ColorField` (Task 10), `Prefs.accentColor/particles/glowIntensity` (Task 2).
- Produces: neue Karte „Erscheinungsbild“ in der rechten Spalte über „Hotkeys“ mit Zeilen: `S::AccentColor` (Swatch-Reihe der 8 Presets + Eigenfarbe über ColorField), `S::Particles` (Toggle), `S::GlowIntensity` (Regler 0–100 %, Schritt 5). Jede Änderung → `state.services->prefsChanged()`; Theme wird sofort neu abgeleitet (App::applyTheme über prefsDirty). Strings DE/EN: „Akzentfarbe/Accent colour“, „Partikel/Particles“, „Glow-Intensität/Glow intensity“, Presetnamen.

- [ ] **Step 1: Failing tests** — Suche „Akzent“ springt in Tab 7 (Index 6) und markiert `rowId(6, S::AccentColor)`; Klick auf Preset Cyan setzt `prefs.accentColor == theme::rgb(0x00E5FF)` und nach `applyTheme`-Äquivalent im Test `ui.t.accent` = Cyan; Tab-Reihenfolge des Tabs bleibt zyklisch.
- [ ] **Step 2–4:** FAIL → implementieren → PASS. **Step 5:** Commit `feat(ui): Akzentfarbe, Partikel und Glow einstellbar`

---

### Task 13: Spezifikation, Bilder, Endprüfung

**Files:** Modify `docs/SPEC.md` (Abschnitte Farben, Metriken, Animation, Icons; Hinweis „flach, Radius 6/2“ ersetzen), Bilder nur lokal (nicht committen).

- [ ] **Step 1:** `docs/SPEC.md` an Palette/Metriken/Motion dieses Plans anpassen.
- [ ] **Step 2:** Snapshot-Lauf komplett: `ALLE PRÜFUNGEN BESTANDEN`.
- [ ] **Step 3:** MinGW-Build (`cmake --build /home/user/build-mingw`) ohne Warnung; Wine-Test-Build (Kopie mit HWND-Swapchain-Fallback, nicht im Repo) starten und alle 8 Tabs per `xdotool` abfotografieren, dazu Akzent Cyan und Hochkontrast.
- [ ] **Step 4:** Ganzbranch-Review (superpowers:requesting-code-review), Funde nach Schwere abarbeiten.
- [ ] **Step 5:** Commit `docs(spec): Neon-Design dokumentiert` und Push auf `claude/analysis-overlay-ui-chiv4e`.

---

## Rulings in diesem Plan

- Logo-Linie nutzt im UI die Akzentfarbe statt des festen `#CE422B`, damit Logo und gewählter Akzent nie kollidieren; „Logo-Rot“ ist als Preset wählbar. Kosten, falls falsch: eine Zeile in `Shell.cpp`.
- Display-Schrift Rajdhani (OFL) nur für Titel/Köpfe/große Werte; Fließtext bleibt Inter wegen Lesbarkeit bei 13 px. Kosten, falls falsch: Schriftdatei tauschen.
- Fokusring bleibt in Textfarbe (SPEC-Regel), Glow ist zusätzlich und nie der einzige Fokus-Hinweis.
- Hochkontrast ignoriert den Eigen-Akzent und Glow/Partikel bewusst.
- Programm-Icon aus der 64-px-Vorlage: 16–64 px scharf; für 256 px (Explorer-Großansicht) wäre eine größere Vorlage nötig.
