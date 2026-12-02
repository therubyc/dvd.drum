# Layout v4 (nach der Vorlage „Gerät mit Einfassung“) – Planung

## Was übernommen wird
- Einfassung mit Metall-Griffen links und rechts, Schrauben, Kopfzeile mit Logo „dvd.drum“ und Badge „dvd. instruments“.
- Oben: großer EDIT-Bildschirm + Maschinen-Raster (statt SYNTH/SAMPLE/FM: unsere Maschinen) + großer Regler + Kit-Tasten.
- Darunter: FEUERWERK, dann die 16 Stimmen als Auswahlreihe mit Bild und Bankfarbe.
- Unten: EDIT-Details, PLAY (MORPH), TWIST mit Ribbon und ALLE-Regler, Master-Leiste.

## Prinzip „Lupe“
Alles Kleine ist anklickbar und erscheint groß im Hauptbildschirm, mit den reichen Visualisierungen
(Master-Charaktere, Kette, Filterkurve, TWIST-Modi, Bus-Filter). Die Stimmenreihe wählt, der Bildschirm zeigt.

## Weglassen / später
SAMPLE, DISK, Sequencer, Transport, Pattern-Leiste A/B (der Host sequenziert). BUS A/B später.
BROWSE / SAVE / INIT bleiben (Kits und Presets).

## Feuerwerk
Direkt über/unter der Stimmenreihe, jede Stimme genau über ihrem Knopf. Umschalter KUNST / SPUREN:
KUNST = freie Überlagerung, SPUREN = 16 getrennte Felder mit Trennlinien. Keine Dropdowns.

## Look
Gehäuse, Griffe und Regler prozedural gezeichnet (Canvas) mit geordnetem Dithering: Gerät + Pixel-Look,
scharf in jeder Größe, keine Bild-Assets nötig. Vom Nutzer: Logo (SVG) und finaler Schriftzug.

## Logo und Schriftzug (vom Nutzer geliefert)
`docs/design/dvd-glyphenprobe.svg`: 9 Vektor-Glyphen (d v . b a s r u m), Rot #e62b25, Raster 11,6 hoch (Oberlänge -5,3).
Positionen (x-Vorschub): `dvd.` = d 0, v 15.8, d 29.8, . 44.9; `dvd.drum` danach d 50.7, r 66.5, u 76.9, m 91.4;
`dvd.bass` danach b 50.7, a 66.2, s 81.6, s 95.3. Die Kopfzeile (Schritt 1) zeichnet den Namen als inline-SVG aus diesen Pfaden,
ohne Schriftdatei, scharf in jeder Größe.

## Richtung (Nutzerentscheidung): nah an der Referenz, Familie mit dvd.fx
Blauer Hintergrund mit Top-Leiste (Name, Kit-Wahl, Demo, Out), Chassis in Hellgrau mit abgeschrägten Oberecken und Halbton-Raster,
große dunkle Seitengriffe, Schrauben an den Sektionsecken, schwarze Titelleisten mit rotem Quadrat, Pixelschrift. Dieses
Chassis (Tokens in shell.html: --page, --body, .ch, .hdl, .screw, .bar) ist die gemeinsame Basis für dvd.fx-Plugins.

## Stand Dezember 2026: UI ruht, Funktionen zuerst
Die UI wird vorerst nicht umgebaut; Funktionen kommen in die bestehende UI. Gesammelt für später:
- Ziel: eine gemeinsame Bildsprache für alle dvd.-Geräte (dvd.drum, dvd.bass, dvd.fx), die nach **Maschine** aussieht, nicht nach Software.
- Look-Prototyp: `docs/design/proto/look-proto.html` (im Browser öffnen). Erkenntnisse daraus:
  - volle Auflösung, saubere Linien; Charakter über **variierende Strichstärke** (1 px Lichtkante, 2 px Kontur, 3–4 px Schattenseite), nicht über wackelige Linien
  - Dithering (4×4 Bayer, 1 px) **nur in Schattierungen**: Schatten, Knopf-Wölbung, Kurvenflächen, Schrauben, Griffe
  - 3D über Höhenkarten mit Licht von oben links: Chassis-Fase + sichtbare Gehäusedicke, Griffe als Zylinder auf Halterungen, Knöpfe als Zylinder mit Riffelwand und gewölbter Kappe
  - Schrift VT323 mit harten Pixelkanten (Vergleich mit Silkscreen, Pixelify, Jersey, Tiny5, DotGothic: VT323 am nächsten an der Referenz)
  - Feuerwerk: 16 getrennte Felder mit Trennlinien, keine Rauschflächen
- Offen: Die Dopplung LCD oben / EDIT unten links ist unerwünscht. Idee: **ein Fenster für die Drumstimme, ein Fenster für Details zu allem anderen**.
