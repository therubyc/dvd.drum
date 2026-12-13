# dvd. Design-Gesetze (Entwurf, gilt für alle Instrumente)

Status: **Vorschlag zur Entscheidung**, nichts davon ist beschlossen. Abgeleitet aus dem Polar-Phi-Sheet (Kapsel φ = 1,618, Polargitter N = 6 / 60°, Fase 30°, 3 Sektionen), den Studien 01–04 in `docs/design/` und den Interviews von Teenage Engineering (Einschränkungen als Werkzeug).

## 0. Leitsatz

> There are no inferior tasks. There are only inferior solutions.

Gemeint ist: Auch die unscheinbarste Funktion bekommt eine **entworfene Lösung in der Sprache des Geräts**, nicht den Standard-Dialog des Betriebssystems.

Drei Arbeitsregeln daraus:

1. **Langweilig zuerst.** Die Aufgaben, die man gern auf später schiebt, werden zuerst entworfen: Preset laden und speichern, MIDI-Zuordnung, Fehler, Einstellungen, Fenstergröße, leerer Zustand, „Über“.
2. **Keine Notausgänge.** Keine Systemdialoge, keine Standard-Widgets, keine Tooltips im Systemstil. Was das Gerät nicht kann, kann es nicht, oder wir erfinden die Lösung.
3. **Zwei Lösungen.** Vor dem Bauen die naheliegende *und* die geräteeigene Lösung skizzieren. Die schwächere wird gestrichen.

Beispiele, wie die Lore die „langweiligen“ Aufgaben löst:

| Aufgabe | Geräteeigene Lösung |
|---|---|
| Preset laden | Disc wechseln: Auswurf, Einlegen, Lesen (Display: `READING...`) |
| Preset speichern | Disc beschreiben: `WRITE`, Fortschritt im Display |
| Fehler | `READ ERROR` in Alarm-Rot, darunter die Ursache in Klartext |
| Leerer Zustand | `NO DISC`, Schlitz leer, Amber-Lampe aus |
| MIDI zuordnen | `LINK`: Taste halten, Regler bewegen, Display zeigt `LINK CC 74` |
| Einstellungen | Service-Leiste unten (`DOCK / SYSTEM LINK`), keine Dialogfenster |
| Fenstergröße | Ganzzahliger Zoom (1×, 2×, 3×), das Gerät wird nie frei gestreckt |

## 1. Einschränkungen (Zahlenbudget, wie bei Teenage Engineering)

| Thema | Gesetz |
|---|---|
| **Form** | Nur Kapsel (Breite : Höhe = φ) mit Oktagon-Fase. Polare Ordnung nur mit 6 Sektoren (60°). In der Pixel-Fassung ersetzt die 1:2-Steigung (26,6°) die 30°-Fase, weil 30° im Pixelraster unsauber läuft. |
| **Silhouette** | Familien-DNA: Bogen/Griff, Disc-Schlitz, zwei Fußkerben mit Amber-LED. Jedes Instrument darf **eines** davon abwandeln (z. B. anderes Medium), die anderen bleiben. |
| **Raster** | 12 Spalten, eine Spalte = eine Einheit (Stimme). 1 logischer Pixel = 1 Einheit. Nur ganzzahlige Skalierung. |
| **Gesicht** | Zwei **gleiche** Augen auf **gleicher** Höhe: links 2D-Vektorsteuerung, rechts Energie (Master). Mund in der Mitte: Display plus Steps. Instrumentenspezifisches sitzt darüber oder darunter. |
| **Größenklassen** | Genau vier: Hero (Auge), Groß (Encoder), Taste, Klein. |
| **Farbe** | Entschieden: **keine Bedeutungsregel**. Stil, Material und Licht wie im Metall-Mockup (gebürstetes Metall aus Dither-Streifen, Licht von oben links, CGA-Blau als Tisch, schwarzes Glas). Genau **ein Akzent: Rot** für „spielt jetzt“. Dazu die **Bankfarben** A braun, B magenta, C cyan, D grün (Stimmen 1–3, 4–6, 7–9, 10–12) als Identität der Stimmen, nicht als Bedeutung. |
| **Schrift** | Genau zwei: Gehäuse (eine Grotesk, Großbuchstaben, gesperrt) und Display (Pixelschrift). Höchstens drei Größen je Schrift. |
| **Displays** | Genau drei Technologien, jede Information hat ihre feste Heimat: Zustand = Polar-Phi-Segmente, Zahlen = Ziffern, Text und Grafik = Pixel-Display (nearest neighbor, kein Anti-Aliasing, höchstens 20 FPS). |
| **Bedienung** | Höchstens zwei Ebenen (direkt und SHIFT). Kein Menü tiefer als eine Stufe. Jeder Regler macht eine Sache. |
| **Bewegung** | Masse, Trägheit, Einrasten, Rückstellfeder. Kein Bounce, keine Überblendungen ohne Funktion. Displays ≤ 20 FPS, Mechanik 60 FPS. |
| **Lore-Test** | Jede sichtbare Funktion lässt sich auf Lesen, Extrahieren, Manipulieren oder Rekonstruieren von Daten zurückführen. Der Name bleibt ehrlich: Pitch heißt Pitch. |
| **Familie** | Jedes Instrument bringt **genau eine** neue Idee oder ein neues Bauteil mit. Alles andere kommt aus dem Bauteilkasten. |
| **Verbote** | Verläufe (außer in gerenderten Materialien), Schlagschatten auf Bedienflächen, Systemschrift, modale Dialoge, Animation ohne Funktion. |

## 2. Bauteilkasten (`dvd.device`)

Instrumente sind **Layouts aus diesen Teilen**, keine Einzelentwürfe:

- Kapsel-Taste (3 Größen), Oktagon-Encoder, Fader (senkrecht/waagerecht), Vektor-Joystick (Auge), Display-Mund (Pixel plus Steps), Polar-Phi-Minidisplay, Ziffernanzeige, Disc-Schlitz, Bogen, Fußkerbe mit LED, Zonentitel.
- Jedes Teil hat feste Zustände (Ruhe, aktiv, deaktiviert, Alarm), eine Größenklasse und eine Parameterbindung.

## 3. Prüfliste für jedes neue Layout

1. **Parameter-Ledger:** Jedes Bedienelement ↔ Parameter ↔ Ort ↔ Größenklasse. Kein Element ohne Parameter, kein Parameter ohne Element (oder bewusst verbannt).
2. Liegt alles auf dem 12-Spalten-Raster?
3. Sind die Augen gleich groß und auf gleicher Höhe?
4. Ist die Silhouette in Daumennagel-Größe erkennbar?
5. Ist die „Langweilig-zuerst“-Liste (Abschnitt 0) durchgegangen?
6. Hat jede Farbe eine Bedeutung?

## 4. Technische Umsetzung

- Die Plugin-Oberfläche ist eine **WebView mit Canvas** (`plugin/ui/src/draw.js`: eigener Pixelpainter, Bayer-Dither, prozedural). Pixelgeräte brauchen damit keine Bild-Assets und skalieren ganzzahlig.
- Der Bauteilkasten wird eine gemeinsame JS-Bibliothek (`dvd.device`) für dvd.drum, dvd.bass, dvd.fx.
- Der gerenderte 3D-Look (Glas, Regenbogen-Disc) ist ein **zweiter Weg** für Reel und Marketing (Blender) und kann bei Bedarf als vorgerenderte Hero-Teile (Disc, Joystick-Kugel, Kappen) ins Plugin kommen.

## 5. Offene Entscheidungen

- ~~Bankfarben gegen „Farbe = Bedeutung“~~ **Entschieden:** Bankfarben bleiben, die Bedeutungsregel ist gestrichen (siehe Abschnitt 1, Farbe).
- **Bestehendes Chassis** (Hellgrau, Griffe, Schrauben, Titelleisten, siehe `LAYOUT-V4.md`) gegen das Polar-Phi-Gehäuse: Migrationsweg klären.
- **Bogen:** Vorschlag ist „Laserschiene“ (Studie `metall-v4.html`), alternativ Disc im Schlitz mit 16 LEDs. Die Entscheidung hängt an der Fensterhöhe des Plugins.
- **Reihenfolge:** In `LAYOUT-V4.md` steht „UI ruht, Funktionen zuerst“. Wenn die Gesetze gelten sollen, muss das neu entschieden werden.
- **Display-Bedienung:** Studie `metall-v5.html` zeigt die echten Edit-Seiten (VOICE, FX, CHAIN, MASTER plus TWIST und DISC) im Amiga-Workbench-Stil. Umschalten über sechs Seitentasten, Kachel antippen = auswählen, großer Knopf mit Ziel MST / TWS / ASN. Entscheidung nötig, ob TWIST und DISC als eigene Seiten bleiben.
- **Stimmenzahl:** Das Plugin hat 16 Stimmen (MIDI 36–51), die Entwürfe 12 (4 Bänke × 3). Muss vor dem Bau geklärt werden.
- **Pixel-Fassung:** `pixel-v3b.html` = V3 mit Eck-Monitoren am Joystick, ALL-Knopf mit Zielwahl und Mini-Displays über den Steps.

## 6. MDVD-Design-Bible v0.1 (Einarbeitung in Studie `metall-v6.html`)

- **REGEL, Herkunft:** dvd.drum ist ein zweckentfremdetes Raumschiffmodul, eine multidimensionale DVD (MDVD) macht andere Realitäten hörbar. Jedes Element hat zwei Lesarten: *an Bord* und *heute*. Im Prototyp erscheinen beide beim Hovern in der Statuszeile des Displays (Lesarten, noch offen).
- **REGEL, Polar Phi:** Keine Rechtecke und keine Pfeile. Formen bestehen aus Kapsel, Ring, Ringsektor und Polygon mit 60°-Fase (45° nur lokal bei Icons, offen).
- **REGEL, Beschriftung:** Keine Textlabels auf dem Gehäuse, nur ein eigenes Glyphenset (`GLY` in der Studie). Text steht nur im Display. Hilfe über Hover.
- **REGEL, Licht und Material:** Chassis dunkel, Panels hell, Tasten und Pads in Mulden, Aufsicht für alle Regler.
- **STUDIE:** Lichtschiene verworfen, nur Disc. Der Playhead läuft als 16 Segmente am Disc-Rand, dazu Bank-Sektoren, 12 Stimm-Marker und radiale Waveform.
- **OFFEN:** Segmentinventar der Mini-LCDs (Spirale ist Favorit), Glyphen bei Zielgröße prüfen, Palette bleibt wie im Metall-Mockup (Bible nennt Ferro, Amber, Cobalt als Varianten).


## 7. Entscheidungen für V8 (Studie `metall-v8.html`)

- **12 Stimmen** (4 Bänke × 3). Das Plugin wird von 16 auf 12 umgebaut.
- **Drei Modi** über die drei breiten Tasten: VOICE (Klang der Stimme), SEQ (Muster), MASTER (Bus, Kabel, Morph, Discs). Die sechs Seitentasten wählen die Seite, ihre Bedeutung steht in der untersten Displayzeile (Softkeys). Zwei Ebenen, kein Menü tiefer.
- **Sequencer:** bis 64 Steps in vier Seiten P1 bis P4 (wie beim Octatrack), Länge pro Stimme 1 bis 64, POLAR-Ansicht mit einem Ring pro Stimme. Keine Wahrscheinlichkeit, kein Ratchet, kein Mikro-Timing pro Step: Bewegung kommt über Joystick und TWIST.
- **Stil-Presets:** Muster in vielen Stilen (Drumazone-artig, in alle Richtungen) mit einer gespeicherten 4-Takt-Joystickbewegung. Manche Takte haben bewusst keine Bewegung. Sound und Sequenz lassen sich getrennt sperren (SND / SEQ), damit sich beim Durchklicken nur eins ändert.
- **Samples:** keine Sample-Schicht in den Presets (wir liefern keine Samples mit). Stattdessen Standard-Ordner pro Rolle (KICKS, SNARES, ...): RND holt für eine Stimme ein zufälliges Sample, ALL für alle. Später: Ordner angeben und pro Stimme von Hand schnell eine Paarung wählen.
- **Fireworks:** oben ein Laufstreifen (FIRE: Funken pro Stimme in Bankfarbe, STEPS: 12 × 64). Über den Pads Mini-Displays mit SYM / TXT (Abkürzungen) / FIRE. PATCH-Kabel nur im großen Display.
- **Software-Modus:** dieselben Seitenbausteine flach, alle sechs Seiten eines Modus gleichzeitig. Jede Seite zeichnet in ein Rechteck, deshalb ist der Modus fast gratis.
