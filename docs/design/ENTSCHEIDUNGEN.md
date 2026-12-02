# Oberfläche: Entscheidungen

Schrittweise erarbeitet (Wireframe → Stil → Bausteine). Quellen der Muster: `anordnung.html`, `stilboard.html`.

## Leitlinie
- Alles muss mit der Maus allein Spaß machen, ohne MIDI-Gerät. Controller sind ein Bonus.
- Features stehen nie im Weg: der klassische Sound geht in Sekunden.

## Anordnung (Variante B)
- Kopfzeile: Logo, Kit-Display, Optionen, MIDI/Out.
- Vier Bänke à vier Stimmen (Name, kleines Bild, Maschine, PTCH/DEC/MOD), MASTER rechts daneben
  (sechs Mode-Tasten, Bild, POLISH groß, DRIVE/GLUE/AIR/WIDTH/VOL/OSC).
- Feuerwerks-Schlitz über die ganze Breite.
- EDIT links (VOICE, FX, CHAIN, MOD, ANALOG): Artwork oben, Spielfeld unten (HIT, MORPH, GRAB), acht Kacheln,
  Tasten fluchten mit den Kacheln (Maschine unter G, TYPE/INIT/DICE unter H, E/F frei).
- Rechts MORPH (SOUND/PLAY, Szenen, REC) und TWIST: Leiste mit rundem Regler ALLE, darunter schmales Ribbon
  bündig mit FILL und sechs Modi (an/aus, Name, Stufe). Inhalt fluchtet mit den Kacheln E–H.
- 16 Pads.

## TWIST
- Modi stapeln sich, jeder mit eigener Stufe und an/aus.
- ALLE wirkt nur auf Modi, die an sind, und verstärkt deren Stufen prozentual.
- Ribbon: hochziehen = kurz mehr von allem, was an ist; loslassen federt zurück. Zeigt die Gesamtstärke.
- Momenttasten (Modus-Namen halten) werden im Prototyp getestet.
- MORPH-PLAY: Mitte normal, Ecken = TWIST-Modi, REC nimmt die Bewegung auf.

## Stil
- Gehäuse hell (H4), Labels Inter, Tasten T1 (dunkle Funktionstasten, graue Pads mit LED und Bankstreifen).
- Bankfarben aus der CGA-Palette (A braun, B magenta, C cyan, D grün) als Namensschilder und Pad-Streifen.
- Namensschilder ruhig, keine Lichter über den Fenstern. Der Anschlag zeigt sich im Display selbst.
- Alle Fenster (Bilder, Parameter-Kästen) sind reflektive LCDs (`plugin/ui/next/lcd.js`): Pixel mit Fugen,
  Geisterpixel, Schatten der Pixel auf der Spiegelfolie, Glas, mehr Kontrast, kräftige Farben.
- Balken in den Kästen als LCD-Segmente zwischen Label und Wert.
- Anschlag: kurzer Lichtblitz im Display (keine zusätzlichen LEDs, kein Leuchten der Namen).

## Bilder der Stimmen (pro Maschine entscheiden)
- Grundsatz: Mix aus den alten Artworks (mehrere Ringe, Linienstärken, schraffierte Schatten, leicht von oben)
  und den abstrakten Formen (Scheiben, Blöcke, Balken). Rot = was sich bewegt.
- Snare: Original-Zeichnung plus Stock, der wirklich aufschlägt.
- Hats (SIX): abstrakte Fassung.
- Ride: die alte Zeichnung.
- Jede Maschine und Variante bekommt ihre eigene Wahl (`ARTCHOICE` in `stilboard.html`).

## Merken für später
- COPY/PASTE pro Stimme (Platz unter E/F).
- Analog-Alternative für alle Stimmen, besonders Hats (siehe ROADMAP, ANALOG-Weg).

## Reduktion (Prototyp v3)
- Wenige Bildschirme statt vieler Fenster: EDIT ist der Hauptbildschirm (dicker Rahmen), TWIST und MORPH kleinere Bildschirme.
- Bildschirme einfarbig (Papier + Tinte), Hierarchie durch Invertieren, Größe (eine große Zahl pro Bildschirm) und Wiederholung (gleiche rechteckige Kacheln: Bild, Name, Balken).
- Akzente: Bankfarben (Namen, Bilder, Feuerwerk), Rot für Bewegung.
- Keine abgeschrägten Ecken, keine dicken Fensterrahmen.
- MORPH als Punktraster mit Kreuz.
- Feuerwerk: eine Zeichenregel pro Maschine, XOR-Überlagerung, ab und zu Figuren in Bankfarbe.

## Runde nach dem Einbau
- Große Zahl in EDIT: weiß auf schwarzem Kasten.
- EDIT-Kacheln annähernd quadratisch, Zeichnungen kleiner mit Luft; Akzent in den Kacheln = Bankfarbe statt Rot.
- Pads im Stil der Bildschirme (Papier, Tintenrahmen, Pixelschrift, Bankstreifen, Anschlag invertiert).

## Offen / merken
- ALLE oben in TWIST ist noch nicht gut und nicht sauber ausgerichtet. Lösung vermutlich über eine eigene Leiste (Bar) – Form noch offen.

## Wo die verrückten Ideen hinkommen (Vorschlag)
- **PATCH (Maschinen frei verknüpfen):** eigene Seite im EDIT-Hauptbildschirm. Alle 16 Stimmen als Knoten,
  Verbindungen (TRIG, CHOKE, DUCK, LFO, XMOD, FM, SYNC, STEAL) mit Stärke. In den Bänken zeigt ein kleines
  Zeichen an jeder Stimme, dass sie verknüpft ist; im Feuerwerk laufen Verbindungen als Linien zwischen den Stimmen.
- **Ketten-Modi (SERIAL, SPLIT, LOOP, SWAP, BRAID):** als Reiter auf der FX-Seite.
- **ANALOG-Weg** (analoger Filterweg, klassische Quellen): eigene Seite in EDIT (ist schon vorgesehen).
- **Kipppunkte / Geheimnisse:** bleiben versteckt. Ab ~85 % auf dem MODIFY-Parameter kippt Bild und Klang in einen
  anderen Zustand; keine Meldung, die Markierung im Wert bleibt, sobald man ihn einmal gefunden hat.
- **Master-Modi** (CLEAN … RIOT) und POLISH: im Master-Bildschirm (schon da).
- **MORPH PLAY, TWIST, MOD:** schon in der Oberfläche, brauchen die Engine.
- **DICE:** würfelt in der Nähe, führt nie gezielt zu Geheimnissen.
