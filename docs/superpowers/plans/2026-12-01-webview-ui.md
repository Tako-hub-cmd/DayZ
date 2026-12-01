# Web-Oberfläche (WebView2) – Plan

> Löst den ImGui-Plan `2026-12-01-neon-redesign.md` ab Aufgabe 9 ab. Entscheidung des Nutzers vom 2026-12-01:
> echtes CSS über WebView2; das Programm bleibt C++, das Menü wird HTML/CSS/JS.

**Ziel:** Das Menü läuft als Web-Oberfläche in einem eingebetteten Chromium (WebView2) über dem Bildschirm:
Kopfleiste oben angedockt, Tab-Fenster mittig, verschiebbar und 2/5 kleiner als bisher, mit Einfg ein- und ausblendbar.

**Vorgaben des Nutzers (wörtlich zusammengefasst):** Vollbild-Overlay, mit Einfg sichtbar/ausgeblendet; Header oben am
Bildschirm angedockt; Tab-Fenster zentral, verschiebbar, 2/5 kleiner; „richtiges CSS-Design, moderner“; Neon-Rot,
einstellbare Akzentfarbe, Glow, Partikel, eigene Regler/Buttons/Icons, Logo, eigene Schrift; echtes 3D-Modell in der Vorschau.

## Aufbau

| Teil | Ort | Aufgabe |
|---|---|---|
| Oberfläche | `web/` | HTML/CSS/JS ohne Fremdbibliotheken; läuft auch im Browser mit Beispieldaten (`js/mock.js`) |
| Tests | `web/tests/ui.test.mjs` | Playwright in Chromium (gleiche Engine wie WebView2), schreibt Bilder nach `web/tests/shots/` |
| Texte | `src/core/Strings.def` → `tools/gen_web_strings.py` → `web/js/strings.js` | eine Quelle für DE/EN |
| Standardwerte | `tools/dump_defaults.cpp` → `web/dev/defaults.json` | Profil/Einstellungen aus dem C++-Code |
| Host | `src/` (C++) | Vollbildfenster, WebView2, globale Einfg-Taste, Profile/Slots/Einstellungen, Nachrichtenbrücke |

Nachrichten zwischen Oberfläche und Host: siehe Kopf von `web/js/bridge.js`.

## Phasen

- [x] **A1 – Oberfläche:** Kopfleiste, Fenster (ziehen, zentrieren), 8 Tabs mit allen 104 Einstellungen, Controls,
      Suche, Akzent/Glow/Unschärfe/Partikel, Einfg, DE/EN, Vorschau mit 3D-Modell (GLB, WebGL), 16 Tests.
- [ ] **B – Host:** WebView2 im randlosen, transparenten Vollbildfenster; globale Taste (Einfg) blendet ein/aus und
      legt WebView schlafen; Brücke `ready/init/set/slot/window/visible`; Skalierung über den Zoomfaktor;
      `Prefs` um `blurStrength`, `menuX`, `menuY` erweitern; `character.glb` hat Vorrang vor `operator.glb`.
- [ ] **C – Aufräumen:** ImGui-Oberfläche (`src/ui`, Snapshot-Test) entfernen, sobald der Host die Web-Oberfläche lädt;
      `docs/SPEC.md` nachziehen; Bilder aller Tabs.

## Grenzen der Prüfung hier

Die Oberfläche wird in Chromium vollständig getestet. WebView2 selbst läuft nicht unter Wine: der Host wird hier
nur übersetzt (MinGW), gestartet werden muss er auf einem Windows-PC.
