# Analyse-Overlay – UI-Schicht

Frontend eines Desktop-Overlays in C++20: Fenster, Renderer, Design-System, eigene Control-Bibliothek,
Layout, Ansichten, 3D-Viewport, Tastaturpfad und Konfigurationsdateien.

**Nicht enthalten:** Datenquelle, Update-Mechanik. Die UI läuft ausschließlich mit `stub::StubProvider`, der feste
Werte liefert. Es gibt keinen Code, der ein Spiel oder einen fremden Prozess liest. Das einzige Netzwerk ist die
Anmeldung (siehe unten).

## Voraussetzungen

| Werkzeug | Version |
| --- | --- |
| Visual Studio 2022 | 17.10 oder neuer, Workload „Desktopentwicklung mit C++" |
| Windows SDK | 10.0.26100 |
| CMake | 3.28 oder neuer |
| vcpkg | beliebig aktuell, `VCPKG_ROOT` gesetzt |

Abhängigkeiten kommen im Manifest-Modus aus `vcpkg.json`. Die `builtin-baseline` nagelt alle Versionen fest:

| Paket | Version an der Baseline | Zweck |
| --- | --- | --- |
| imgui (docking, dx11, dx12, win32, freetype) | 1.93.0 | Zeichenlisten, Eingabe, Font-Atlas mit dynamischem Glyph-Laden |
| freetype | über imgui | Rasterizer, leichtes Hinting |
| nlohmann-json | 3.12.0 | Theme und Konfiguration |
| cgltf | 1.15 | GLB-Lader für das Viewport-Modell |

## Bauen

```bat
cmake --preset msvc-x64
cmake --build --preset release
build\Release\AnalyseOverlay.exe
```

Release baut mit `/O2 /fp:fast /MT`, LTCG und PDB. Die Assets werden neben die EXE kopiert (`assets/`).
Einstellungen und Slots liegen unter `%APPDATA%\AnalyseOverlay`.

### Web-Oberfläche (WebView2-Host)

Derselbe Build erzeugt `build\Release\NexusOverlay.exe` (`src/host/WebMain.cpp`): ein randloses, durchsichtiges
Vollbildfenster mit WebView2, das `web\index.html` aus dem Ordner der EXE lädt. Die Taste aus `overlayKey`
(Vorgabe Einfg) blendet global ein und aus; ausgeblendet ist das Fenster versteckt und das WebView ruht.
Voraussetzung ist die Microsoft Edge WebView2 Runtime. Ohne Windows lässt sich der Host zur Prüfung übersetzen:

```sh
python3 -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -municode -Wl,--subsystem,windows \
  -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -I src -I <json> -I <webview2>/include -I <shim> \
  src/host/WebMain.cpp src/host/Session.cpp src/config/Config.cpp src/core/Strings.cpp src/stub/StubProvider.cpp \
  <webview2>/x64/WebView2Loader.dll.lib -lole32 -lshell32 -luuid -o NexusOverlay.exe
```

`<webview2>` ist `build/native` des NuGet-Pakets Microsoft.Web.WebView2; `<shim>` enthält ein `EventToken.h` mit
`typedef struct EventRegistrationToken { __int64 value; } EventRegistrationToken;`, das MinGW fehlt.

## Anmeldung

Ohne Anmeldung zeigt die Anwendung nur den Anmeldeschirm. Die Anmeldung läuft über den eigenen Dienst
(Cloudflare Worker `cherno-auth`, Quellen in `server/auth-worker`); die Anwendung enthält weder Client Secret noch
Bot-Token und sieht nie ein Discord-Token.

1. `POST /auth/start` liefert Sitzung, Abfrage-Token und die Adresse der Anmeldeseite.
2. Die Anwendung öffnet diese Adresse im Browser; der Dienst leitet zu Discord und tauscht den Code serverseitig.
3. Die Anwendung fragt `POST /auth/poll` ab und erhält einmalig das geprüfte Profil (ID, Name).

Die Adresse des Dienstes steht in der CMake-Variable `AUTH_ORIGIN` (Vorgabe `https://cherno-hub.com`) und muss
dem `PUBLIC_ORIGIN` des Workers entsprechen. Der Worker belegt nur `cherno-hub.com/auth/*`; die Webseite auf
derselben Domain bleibt unberührt.

```sh
cd server/auth-worker
npm install
npm test                                      # lokal in workerd, Discord als Attrappe
npx wrangler deploy                           # Worker, Variablen und Route aus wrangler.toml
npx wrangler secret put DISCORD_CLIENT_SECRET # Wert nur hier eingeben, nie ins Repository
```

Zusätzlich im Discord Developer Portal bei der Anwendung aus `DISCORD_CLIENT_ID` die Redirect-URI
`https://cherno-hub.com/auth/callback` eintragen. `GET /auth/health` zeigt, ob der Dienst vollständig
eingerichtet ist (`configured`).

Die Anmeldung gilt für die laufende Sitzung; nach einem Neustart wird erneut angemeldet. Die Sperre sitzt in der
Anwendung selbst. Sie schützt keine Daten, die nicht vom Dienst kommen.

## Sprache

Vorgabe ist Englisch. Der Flaggenschalter in der Topbar und im Anmeldeschirm wechselt zwischen Englisch und
Deutsch; die Wahl wird in `prefs.json` gespeichert.

## Projektbaum

```
CMakeLists.txt  CMakePresets.json  vcpkg.json  res/app.manifest
assets/
  fonts/      Inter (Regular, SemiBold), JetBrains Mono, jeweils mit OFL-Lizenz
  models/     operator.glb, erzeugt von tools/make_model.py
  theme/      default.json, high_contrast.json
  samples/    alte, defekte und schemawidrige Konfigurationen zum Importieren
docs/SPEC.md  Tokens, Maße, Verhalten und Grenzwerte je Tab
docs/snapshots/  Bilder aus dem Prüfstand
src/
  core/       Math.h, Strings.h/.cpp, Strings.def (alle Texte, Deutsch und Englisch)
  theme/      Tokens.h, Theme.cpp (eingebaute Werte, JSON-Lader, Kontrast)
  data/       IDataProvider.h (Schnittstelle)
  stub/       StubProvider (einzige Implementierung, feste Werte)
  auth/       Auth (Anmeldeablauf gegen den eigenen Dienst, plattformneutral)
  config/     Config.h/.cpp (versioniertes JSON, Schema-Prüfung, Migration, Slots)
  assets/     Icons (Vektordefinitionen), Effects (Atlas-Sprites), Fonts, Model
  platform/   Window (Win32, DPI, Dateidialoge, Bildratenbegrenzer), Net (HTTPS über WinHTTP, Browserstart)
  render/     IRenderer.h, Scene, Composition, Dx11Renderer, Dx12Renderer
  ui/         Ui (Kern), TextEdit, Layout, AppState
    controls/ Controls.h und je Gruppe eine .cpp
    Options   Tabellen der Optionen je Tab (eine Quelle für Karten, Suche und Prüfung)
    screens/  Shell (Topbar, Raster), Login (Anmeldeschirm), PreviewPanel (Rechts-Panel), ConfigTab
  app/        App (verdrahtet die Schichten)
tests/snapshot/  Headless-Prüfung der UI-Schicht mit Software-Rasterizer
tools/make_model.py
server/auth-worker/  Anmeldedienst (Cloudflare Worker): src/, test/, wrangler.toml
```

Schichtregeln: `ui/` bindet weder `windows.h` noch Direct3D ein und spricht mit dem Renderer nur über
`render/IRenderer.h`, mit den Daten nur über `data/IDataProvider.h`.

## Aufbau

Sechs Tabs, jeder mit genau einer Aufgabe: Spieler, Infizierte, Loot, Welt, Radar, Konfiguration. Die Topbar
trägt Breadcrumb, die sechs Icon-Tabs, die globale Distanz (50 bis 1200 m) und die Suche über alle Tabs. Das
Rechts-Panel bleibt in jedem Tab stehen und zeigt, was zum Tab gehört: Modell, Loot-Objekt, Szene,
Radar-Vorschau oder Slot-Details.

Alle Werte kommen aus `stub::StubProvider`. Eine Datenquelle, die ein Spiel oder einen anderen Prozess liest,
ist nicht enthalten und nicht vorgesehen.

## Bedienung

| Taste | Wirkung |
| --- | --- |
| Tab / Umschalt+Tab | Fokus weiter und zurück, innerhalb der obersten Ebene |
| Leertaste / Enter | auslösen; im Zahlenfeld Direkteingabe öffnen |
| Pfeiltasten | Wert ändern, Tab wechseln, in Listen bewegen, Viewport drehen |
| Esc | innerste Ebene schließen: Direkteingabe, Dropdown, Farbfeld, Modal; ohne Ebene Fokus lösen |
| Strg+K oder F3 | Suchfeld |
| F6 / F4 | nächster / vorheriger Tab |
| F8 | Bewegung reduzieren umschalten |

F3, F4, F6 und F8 sind Vorgaben und im Tab Konfiguration frei belegbar.

Theme tauschen ohne Neubau: `assets/theme/default.json` neben der EXE ändern; es wird beim Start und beim
Umschalten von Hochkontrast neu gelesen.

## Prüfstand

`tests/snapshot` baut die UI-Schicht ohne Windows und zeichnet sie mit einem Software-Rasterizer. Der Lauf
prüft Tab-Reihenfolge, Esc-Ebenen, Schema und Migration, Kontraste, Allokationen und CPU-Zeit, den Anmeldeschirm
und den Anmeldeablauf gegen eine Attrappe des Dienstes und schreibt
Bilder aller Tabs. Beispiele liegen in `docs/snapshots/`.

```sh
cmake -S tests/snapshot -B build-snapshot -DIMGUI_DIR=<imgui> -DJSON_INCLUDE_DIR=<dir> -DCGLTF_INCLUDE_DIR=<dir>
cmake --build build-snapshot && ./build-snapshot/ui_snapshot assets snapshots
```

Was der Prüfstand nicht abdeckt, steht in `docs/SPEC.md` unter „Prüfstand und offene Punkte".
