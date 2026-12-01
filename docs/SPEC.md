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
| accent | `#4C6EF5` | aktiv, Wert, Fokus |
| accentMuted | `#2A3B7A` | gewählter Chip, Textauswahl |
| warning | `#E0A458` | Warnungen, Fehler |
| success | `#4FA97A` | gültig, Health-Balken |
| onAccent | `#06070A` | Schrift auf Akzentfläche, 4,66:1 |
| focusRing | `#4C6EF5` | Fokusring, 4,03:1 auf cardHigh |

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

## Maße der Hauptansicht bei 1600 x 1000

| Element | x | y | Breite | Höhe |
| --- | --- | --- | --- | --- |
| Topbar | 360 | 16 | 880 | 56 |
| Icon-Pill (6 Tabs je 36 x 28) | 544 | 28 | 230 | 32 |
| Avatar (Durchmesser 26), Badge 48 x 14 darunter | 1176 | 22 | 48 | 44 |
| Große Karte | 24 | 88 | 1552 | 608 |
| Tab-Reihe | 24 | 88 | 1552 | 40 |
| Suchfeld | 1324 | 94 | 240 | 28 |
| Karte Boxes / Filters | 36 / 563 | 140 | 515 | 260 |
| Karte Others / Loot | 36 / 563 | 412 | 515 | 272 |
| Viewport | 1091 | 140 | 473 | 544 |

Kartenaufbau: 12 Polster, 24 Kopf (Versaltitel, Hairline), dann Zeilen zu 28, 12 Polster.
Controls: Schalter 36 x 18, Kästchen 16 x 16, Zahlenfeld 80 x 22, Dropdown 160 x 22, Chip 24 hoch,
Regler 44 hoch (Spur 2, Griff 10 x 16, Kerben 4 und 7, Beschriftung 11).

## Verhalten und Grenzwerte

**Hauptansicht (ESP)**
- Schalter: Klick auf die ganze Zeile, Leertaste/Enter, Pfeil links = aus, rechts = an. 160 ms.
- `Boxes` aus sperrt Filled, Corner, Line Width, Fill Opacity, Color und Name Bar.
- Line Width 0,5 bis 4,0 px in 0,5-Schritten. Fill Opacity 0 bis 60 % in 2er-Schritten.
- Distance 50 bis 1200 m, Rastung 10. Der Regler rastet beim Ziehen an den Hauptkerben (alle 200 m) ein,
  Alt hebt das auf. Zahlenfeld: 4 px Ziehen = ein Schritt, Umschalt = zehn Schritte, Doppelklick oder Enter
  öffnet die Direkteingabe, Werte außerhalb werden auf die Grenze gesetzt, Esc verwirft.
- Weapon Tiers: fünf Chips, mehrere wählbar. Die Waffe im Viewport erscheint nur, wenn ihr Tier gewählt ist.
- „Alle Kategorien" ist an, aus oder gemischt und schaltet alle acht Chips gemeinsam.
- Suchfeld: nicht passende Zeilen werden abgedunkelt und gesperrt, das Layout bleibt stehen.
- Viewport: Ziehen dreht die Kamera (gedämpft, Nachlauf), Umschalt+Ziehen dreht das Modell, Rad zoomt
  (2,6 bis 8 m), Doppelklick oder Pos1 setzt zurück. Box-Stil, Füllung, Linienstärke, Farbe, Skelett, Name,
  Distanz, Health-Balken, Kopfpunkt und Snaplines wirken sofort. Liegt das Ziel (184 m) jenseits der
  eingestellten Distanz, verschwindet das Overlay und ein Hinweis erscheint.

**Radar**
- Quadratische Karte, drei Entfernungsringe, Zoom 50 bis 1200 m (Rastung 10) bis zum Rand.
- „Mit Blick drehen" dreht die Karte animiert auf die Blickrichtung; die Nordmarke wandert mit.
- Blips: groß = Spieler und Fahrzeuge, klein = Infizierte, Tiere, Loot. Die Art steckt in der Form.
- Höhenindikator: Pfeil und Differenz ab 3 m Höhenunterschied.
- Kartenauswahl als Dropdown mit Suchfilter (ab sieben Einträgen).

**Builder**
- Slot-Liste mit Name, Datum, Schema-Version und Status. Pfeile wählen, Enter lädt, Entf löscht, F2 benennt um.
- Namen: 1 bis 40 Zeichen, ohne `\ / : * ? " < > |`, nicht doppelt.
- Löschen immer über das Bestätigungsmodal. Esc und „Abbrechen" lassen die Datei unberührt.
- Laden: ältere Stände (v1, v2) werden angehoben und im aktuellen Format zurückgeschrieben. Defekte,
  schemawidrige und zu neue Dateien werden nicht geladen; die Meldung nennt den betroffenen Schlüssel.
- Schreiben geht zuerst in eine temporäre Datei, dann wird ersetzt.

**Profil**: Avatar, Rollen-Badge, Statistik, Verlauf (rollt mit Pfeilen und Rad), Aktionen für den geladenen Slot.

**Anmeldung**: 360 x 424, zentriert. Zustände bereit, lädt (0,9 s, Eingaben gesperrt, Ring im Knopf), Fehler
(Warnfarbe an Feld und Statuszeile, Fokus zurück im Passwortfeld). Keine echte Anmeldung: der Stub lehnt leere
Felder und Passwörter unter vier Zeichen ab.

**System**: Sprache, Skalierung (automatisch, 100, 125, 150 %), Hochkontrast, Bewegung reduzieren, Korn,
Backend (Direct3D 11 oder 12, sofort umgeschaltet), Bildrate 30 bis 240 fps.

**Warnungen**: Leerzustand, solange der Provider nichts meldet. **Liste**: Tabelle mit Suche und Scrollbar.
**Bausteine**: jedes Control in jedem Zustand, darunter der Schalter bei 50 % und der gegriffene Regler.

## Abweichungen und bekannte Grenzen

- **Maßhaltigkeit zum Bild:** Das Canvas-Bild aus dem Vorlauf zeigt Verläufe, Schatten, 42-px-Zeilen und
  Radius 12. Diese Umsetzung folgt den schriftlichen Tokens (flach, 28 px, Radius 6/2). Bild und Code stimmen
  in Aufbau und Inhalt überein, nicht in diesen Maßen.
- **Akzent als Schrift:** Kartenüberschriften in `#4C6EF5` erreichen auf der Karte 4,30:1.
- **Gedämpfter Text auf cardHigh:** 4,43:1. Hinweise in Hover-Zeilen wechseln deshalb auf die Textfarbe.
- **Schrift auf Akzent:** `#0B0D11` käme auf 4,497:1, deshalb `onAccent = #06070A`.
- **Alle Zustände in einem Bild:** Fokus im Suchfeld, offenes Dropdown und gegriffener Regler schließen sich
  in einer laufenden Anwendung aus. Sie sind einzeln erreichbar; die Ansicht Bausteine zeigt sie nebeneinander.
- **Gamma:** Die Glyphendeckung wird beim Rastern mit einer Kurve (1,45) angehoben. Das Blending selbst
  bleibt im sRGB-Raum.

## Prüfstand und offene Punkte

Geprüft in dieser Abgabe (Linux, `tests/snapshot`, sowie Kreuzübersetzung mit MinGW-w64 gegen Dear ImGui
1.93.0 docking):

- Das vollständige Programm übersetzt und linkt als Windows-x64-EXE ohne Warnungen (`-Wall -Wextra`).
- UI-Schicht: 43 Tab-Stopps der ESP-Ansicht zyklisch und ohne Dopplung, Umschalt+Tab, Esc-Ebenen, Fokusfalle
  im Modal, Dropdown per Tastatur, Zeilenklick, Regler-Rastung, Anmeldezustände.
- Konfiguration: Migration v1 und v2, defekte Datei, Schema-Verletzung, zu neue Version, unbekannter Schlüssel.
- Null Allokationen in 120 eingeschwungenen Frames der UI; UI-Aufbau im Mittel 0,04 ms.
- Layout bei 100, 125 und 150 % sowie bei 1280 x 720.

**Nicht geprüft**, weil hier weder Windows noch eine GPU zur Verfügung stand:

- Übersetzung mit MSVC und den geforderten Schaltern, Auflösung der vcpkg-Pakete.
- Jeder Direct3D-11- und Direct3D-12-Pfad zur Laufzeit, DirectComposition, WARP, Shader-Übersetzung.
- `WM_DPICHANGED` am echten Monitorwechsel, Größenziehen ohne Flackern, Tearing, Bildrate.
- CJK-Fallback (Systemschriften), IME, Dateidialoge.
