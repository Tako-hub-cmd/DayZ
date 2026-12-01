# Spezifikation: Tokens, Maße, Verhalten

Alle Maße in Pixeln bei 100 %. Bei 125 % und 150 % wird jedes Maß einzeln auf ganze Pixel gerundet
(`Ui::px`). Quelle der Werte: `src/theme/Tokens.h`, überschreibbar durch `assets/theme/default.json`.

## Design-Tokens

| Token | Wert | Verwendung |
| --- | --- | --- |
| base | `#0B0D11` | Fenstergrund, eingesenkte Flächen (Pill, Eingabefelder) |
| card | `#101318` | Topbar, große Karte |
| cardHigh | `#161A21` | Hover-Zeile, Popup, Tooltip, aktiver Icon-Tab |
| hairline | `#1F2430` | Trenner, Kartenrahmen |
| hairlineActive | `#2C3444` | Rahmen von Eingabefeldern, Spur des Reglers |
| text | `#E4E8EF` | Text, 15,1:1 auf Karte |
| textMuted | `#78818F` | Nebentext, 4,73:1 auf Karte |
| textDisabled | `#4A5261` | deaktivierte Controls |
| accent | `#4C6EF5` | aktiv, Wert |
| accentMuted | `#2A3B7A` | gewählter Chip, Textauswahl |
| warning | `#E0A458` | Warnungen, Fehler |
| success | `#4FA97A` | gültig, Health-Balken |
| onAccent | `#06070A` | Schrift auf Akzentfläche, 4,66:1 |
| focusRing | `#E4E8EF` | Fokusring in der Textfarbe, nicht im Akzent; 14,19:1 auf cardHigh |

| Maß | Wert |
| --- | --- |
| Raster | 8 |
| Radius außen / Control / Zeile | 6 / 2 / 0 |
| Zeilenhöhe | 28 |
| Kartenpolster | 12 |
| Abstand zwischen Karten | 12 |
| Hairline | 1 |
| Schrift | 13 und 11, Kartenüberschrift 10 Versal, Sperrung 0,06 em (auf ganze Pixel) |
| Animation | 120 / 160 / 200 ms, ease-out kubisch |
| Korn | 3,5 % Deckkraft, eine Kachel 128 x 128 |
| Fokusring | 2 breit, 2 Abstand |

## Maße bei 1600 x 1000

| Element | x | y | Breite | Höhe |
| --- | --- | --- | --- | --- |
| Topbar | 24 | 16 | 1552 | 56 |
| Breadcrumb (Modul, darunter „Modul > Gruppe" in Mono, gedämpft) | 40 | 28 | 160 | 32 |
| Icon-Pill (6 Zellen je 48 x 40, Abstand 2, Polster 2) | 216 | 22 | 302 | 44 |
| Distanz: Regler und Zahlenfeld mit Einheit | 862 / 1184 | 30 | 308 / 72 | 28 |
| Suchfeld | 1276 | 30 | 220 | 28 |
| Avatar (Durchmesser 26), Rollen-Badge darunter | 1512 | 22 | 48 | 44 |
| Große Karte (bis zum unteren Fensterrand, 16 Rand) | 24 | 88 | 1552 | 896 |
| Spalte 1 / Spalte 2 | 36 / 563 | 100 | 515 | bis 972 |
| Rechts-Panel | 1091 | 100 | 473 | 872 |

Icon-Tabs: Icon 22 px, Strich 2,4 px. Jedes Icon wird auf die Mitte seiner gezeichneten Form zentriert und so
skaliert, dass die Form 86 % der Kantenlänge füllt; damit wirken alle sechs gleich groß. Aktiv: Akzentfarbe,
hellere Zelle, Unterstrich 2 px. Die Position des Unterstrichs trägt den Zustand, nicht nur die Farbe.

Kartenaufbau: 12 Polster, 24 Kopf (Versaltitel, Hairline), dann Zeilen zu 28, 12 Polster. Die jeweils letzte
Karte einer Spalte reicht bis zum unteren Rand. Unteroptionen sind 20 eingerückt und mit einer Führungslinie
an die Elternzeile gebunden.
Controls: Schalter 36 x 18, Farbfeld 28 x 18, Zahlenfeld 72 x 22, Dropdown 160 x 22, Chip 24 hoch,
Segment-Reihe 22 hoch, Regler kompakt 28 hoch (Spur 2, Griff 10 x 14, Kerben).

## Verhalten und Grenzwerte

**Überall**
- Ein Schalter-System: der Knopf ist immer gefüllt, seine Lage trägt den Zustand (links aus, rechts an, Mitte
  gemischt), dazu Marke im Knopf. Klick auf die ganze Zeile, Leertaste/Enter, Pfeil links = aus, rechts = an.
- Abhängige Unteroptionen sind gesperrt, solange die Elternoption aus ist, und werden beim Tabben übersprungen.
- Farbfeld: öffnet eine Palette aus den Theme-Farben; Pfeile wählen, Enter übernimmt, Esc verwirft.
- Fokusring in der Textfarbe (`#E4E8EF`), nicht in der Akzentfarbe.
- Distanz (Topbar): 50 bis 1200 m, Rastung 10, Vorgabe 350. Doppelklick oder Enter im Zahlenfeld öffnet die
  Direkteingabe; Werte außerhalb werden auf die Grenze gesetzt, Esc verwirft. Sie gilt für alle Tabs, das
  Panel zeigt denselben Wert oben rechts.
- Suche (Topbar, Strg+K): durchsucht die Optionen aller Tabs. Enter oder Klick springt in den Tab und markiert
  die Zeile für kurze Zeit.

**Spieler**: Boxen (Boxes, Filled, Ecken-Stil eckig/abgerundet/Bracket, Linienstärke 1 bis 4 px, Fülltransparenz
0 bis 100 %, Farbe), Elemente (Skelett, Name, Health-Balken, Waffe in Hand, Distanz-Label, Head Dot, SnapLines,
je mit Farbe), Genauigkeit (Sichtlinie prüfen, Nur lebende, Nur bewaffnete, Team-Markierung).

**Infizierte**: Boxen wie oben, Elemente (Skelett, Typ-Label, Health-Balken), Filter (Typen Normal, Runner,
Brute, Screamer als Kästchenraster, Nur aggressive, Anzahl-Limit 1 bis 200).

**Loot**: Kategorien (Hauptschalter an/aus/gemischt, acht Chips mit Zählern), Qualität (Nur Tier >= 1 bis 5 als
Segment-Reihe, Nur mit Zustand, Mindestwert 0 bis 1000), Darstellung (Entfernung, Name, Container, Leichen),
Filter (Suchfeld, „-wort" schließt aus; Maximale Trefferzahl 10 bis 500). Die Zähler der Chips werden in jedem
Frame aus den Stub-Einträgen und den aktuellen Filtern samt Distanz berechnet.

**Welt**: Umgebung (Gras, Tageszeit 0 bis 24 h in 0,5-Schritten, Wetter, Nebel 0 bis 100 %), Objekte (Fahrzeuge,
Tiere, Leichen, Container, Türen, Basen), Kamera (Freecam, Sichtweite 500 bis 5000 m, Sichtfeld 60 bis 120 Grad).

**Radar**: Karte, Zoom 50 bis 1200 m, Mit Blick drehen, Ebenen Spieler/Infizierte/Loot/Fahrzeuge je mit Farbe,
Höhenindikator, Hintergrund 0 bis 100 %.

**Konfiguration**: Slots (speichern, laden, umbenennen, duplizieren, löschen nur über Bestätigung, Import und
Export; Namen 1 bis 40 Zeichen ohne `\ / : * ? " < > |`), Profilblock, Sprache, Skalierung (automatisch, 100,
125, 150 %), Bewegung reduzieren, Hochkontrast, Korn, Backend, Bildrate 30 bis 240 fps, vier Hotkeys (Feld
anklicken, Taste drücken, Esc bricht ab). Ältere Stände (v1 bis v3) werden beim Laden angehoben; defekte,
schemawidrige und zu neue Dateien werden nicht geladen, die Meldung nennt den betroffenen Schlüssel.

**Rechts-Panel**
- Spieler, Infizierte: Modell im Viewport mit Orbit-Kamera (Ziehen dreht gedämpft mit Nachlauf, Umschalt+Ziehen
  dreht das Modell, Rad zoomt, Doppelklick oder Pos1 setzt zurück), Bodenraster, Vignette, Achsenkreuz unten
  links. Alle Optionen des Tabs wirken sofort. Health-Balken in vier Stufen nach Blutwert; der Regler darunter
  stellt den Blutwert der Vorschau. Liegt das Ziel jenseits der Distanz, verschwindet das Overlay und ein
  Hinweis nennt den Grund.
- Loot: Objekt im Viewport, darunter die nächsten Treffer nach den aktuellen Filtern.
- Welt: Szene; Tageszeit, Wetter, Nebel, Objekte und Sichtfeld wirken sofort.
- Radar: Radar-Vorschau mit den gewählten Ebenen. Konfiguration: Details des gewählten Slots.

## Abweichungen und bekannte Grenzen

- **Maßhaltigkeit zum Bild:** Das Canvas-Bild aus dem Vorlauf zeigt Verläufe, Schatten, 42-px-Zeilen und
  Radius 12. Diese Umsetzung folgt den schriftlichen Tokens (flach, 28 px, Radius 6/2). Bild und Code stimmen
  in Aufbau und Inhalt überein, nicht in diesen Maßen.
- **Akzent als Schrift:** Kartenüberschriften in `#4C6EF5` erreichen auf der Karte 4,30:1.
- **Gedämpfter Text auf cardHigh:** 4,43:1. Hinweise in Hover-Zeilen wechseln deshalb auf die Textfarbe.
- **Schrift auf Akzent:** `#0B0D11` käme auf 4,497:1, deshalb `onAccent = #06070A`.
- **Health-Farben:** Der Balken nutzt nur Farben der Palette (Erfolg, Warnung, gedämpft); ein eigenes Rot
  gibt es im Theme nicht. Die Stufe steckt zusätzlich in der Zahl der gefüllten Segmente.
- **Theme neu laden:** nur beim Start und beim Umschalten von Hochkontrast, nicht mehr per Taste.
- **Canvas-Bild:** Das Bild aus dem Vorlauf zeigt noch die alte Tab-Struktur und wurde nicht nachgezogen.
  Maßgeblich sind die Bilder in `docs/snapshots/`.
- **Gamma:** Die Glyphendeckung wird beim Rastern mit einer Kurve (1,45) angehoben. Das Blending selbst
  bleibt im sRGB-Raum.

## Prüfstand und offene Punkte

Geprüft in dieser Abgabe (Linux, `tests/snapshot`, sowie Kreuzübersetzung mit MinGW-w64 gegen Dear ImGui
1.93.0 docking):

- Das vollständige Programm übersetzt und linkt als Windows-x64-EXE ohne Warnungen (`-Wall -Wextra`).
- UI-Schicht: Tab-Reihenfolge in allen sechs Tabs zyklisch und ohne Dopplung (19 bis 33 Stopps), gesperrte
  Unteroptionen übersprungen, Esc-Ebenen, Fokusfalle im Modal, Dropdown und Farbfeld per Tastatur, Distanz
  in der Topbar, Suche mit Sprung und Markierung, Chip-Zähler gegen eine Handzählung.
- Jede Option und jeder Wert kommt in genau einem Tab vor (62 Optionen, aus den Tabellen geprüft).
- Konfiguration: Migration v1, v2 und v3, defekte Datei, Schema-Verletzung, ungültige Farbe, zu neue Version,
  unbekannter Schlüssel, verlustfreies Schreiben und Lesen.
- Null Allokationen in 6 x 120 eingeschwungenen Frames der UI; UI-Aufbau höchstens 0,1 ms (nur CPU-Anteil).
- Layout bei 100, 125 und 150 % sowie bei 1280 x 720, dazu Hochkontrast.

**Nicht geprüft**, weil hier weder Windows noch eine GPU zur Verfügung stand:

- Übersetzung mit MSVC und den geforderten Schaltern, Auflösung der vcpkg-Pakete.
- Jeder Direct3D-11- und Direct3D-12-Pfad zur Laufzeit, DirectComposition, WARP, Shader-Übersetzung.
- `WM_DPICHANGED` am echten Monitorwechsel, Größenziehen ohne Flackern, Tearing, Bildrate.
- CJK-Fallback (Systemschriften), IME, Dateidialoge.
