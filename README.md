# dvd.drum

Ein digitales Drum-Instrument für das DVD-Liveset: perkussive Synthese mit klassischem Drumcomputer- und Analog-Charakter,
modulare Verschaltung der Voices und eine direkte Verbindung zu TouchDesigner.

> Eigene Namen, eigene Optik, eigene Klangerzeugung. Keine Samples, keine fremden Wellenformen.

**Stand: Phase 0.** Das Grundgerüst steht und klingt. Details und nächste Schritte stehen in [docs/ROADMAP.md](docs/ROADMAP.md).

## Was schon da ist

- **12 Voices** in vier Bänken à 3 auf den MIDI-Noten **C1–B1** (36–47).
- **Machines:**
  - `PULSE BD`: harter synthetischer Kick
  - `DEEP BD`: analoger Kick mit langem, weichem Pitch-Sweep
  - `METAL`: FM-Percussion mit rückgekoppeltem Modulator, zwei Trägern und Sweep nach oben oder unten
  - `SKIN`: angeschlagene Membran mit sechs Resonatoren, Spannungs-Bend, Übergang von Fell zu Platte und Snare-Teppich
  - `BOOM`: langer Sub mit Slide, Accent, Hold und Drive (Typen SUB, LONG)
  - `SIX`: Hi-Hats aus sechs Rechtecken durch einen Bandpass (CLOSED, PEDAL, OPEN)
  - `CYM`: Becken aus Rechtecken, Glocken-Partialen, Rauschen und Schimmern (RIDE, CRASH, CHINA, SPLASH, BELL)
  - `HAT RIDE`: Hi-Hats und Ride aus sieben Quellen (SQUARES, METAL, GLASS, VOICE, ERROR, WHIP, RIDE), OPEN geht stufenlos
    von geschlossen bis offen, BITS von grob bis sauber. Die geschlossene schneidet die offene ab (`CH CUTS OH`)
  - `CLAP`: Rausch-Bursts plus Raum (CLAP, SNAP, CROWD)
  - `CHIP`: SID-artige Puls-, Dreieck-, Sägezahn- und Rauschwelle mit PWM, Akkord-Arpeggio, Ringmod, Tiefpass (ARP, ZAP, BASS)
  - `GND SIN`, `GND NOISE`, `GND IMP`: Grundbausteine, z. B. Klick zum Anregen des Filters
  - **Typen:** `SKIN` als TOM, SNARE, CONGA, BONGO, TABLA, TIMPANI, FRAME; `METAL` als FM, COWBELL, TONG, TICK
- **MASTER** mit sechs Charakteren: CLEAN, TAPE, CONSOLE, BIT, SPACE, RIOT. Dazu **POLISH** (die Endkette in einem Zug),
  DRIVE, GLUE, AIR, WIDTH, VOL. CLEAN mit allem auf neutral ist bitgenau durchlässig.
- **Kette pro Voice** mit zwei frei belegbaren FX-Slots:
  `FX1 → AMD → EQ → FILTER → FX2 → SRR → DIST → VOL/PAN`.
- **FX-Typen:** `DRIVE` (harte Zwei-Stufen-Distortion), `FUZZ` (mit Gleichrichter-Oktave), `FOLD` (Wavefolder),
  `CRUSH` (Bit-Reduktion), `COMB` (metallische Resonanz), `RING` (Ringmodulation), `ECHO` (kurzes, dreckiges Delay),
  `XMOD` (Ringmodulation mit der Machine einer anderen Voice). Jeder Typ hat zwei Regler, A und B.
- **Alle Parameter 0–127**, wie bei MIDI-Controllern.
- **OSC an TouchDesigner:** Trigger und Pegel jeder Voice.
- **Plugin:** VST3 (Win/Mac/Linux), AU (Mac), Standalone.
- **Oberfläche:** ein Gerät aus Bildschirmen (Beton-Gehäuse, Bildschirme einfarbig mit Bankfarben als Akzent).
  Vier Bänke à vier Stimmen mit Bild und PITCH/DECAY/MODIFY, MASTER mit POLISH, ein Feuerwerk-Streifen, der aus
  den Schlägen Bilder macht, EDIT als Hauptbildschirm (VOICE, FX, CHAIN, MOD; acht Kacheln, eine große Zahl,
  Spielfeld HIT/MORPH/GRAB), MORPH (Kit-Szenen) und TWIST (sechs stapelbare Modi, ALLE, Ribbon), 16 Pads.
  Werte ziehen, Alt = fein, Shift = Bewegung aufnehmen, Cmd/Strg = LFO, Doppelklick = Standard. TWIST wirkt bei RATCHET, GHOST, DROP und MADNESS schon
  auf den Klang (automatisierbar); FILL, SHATTER, MOD und MORPH-PLAY folgen.
  Läuft im System-Webview (WebView2 unter Windows, WKWebView auf dem Mac); fehlt er, kommt der generische Editor.
- **Einzelne Ausgänge:** ein Stereo-Mix und zwölf Stereo-Ausgänge, einer pro Stimme. AMP-Seite, `OUT: MIX` schaltet das
  gewählte Pad auf seinen eigenen Ausgang (`ALL` = alle). Dort ohne MASTER; hört in der DAW niemand zu, bleibt es im Mix.
- **DRAG ME:** Leiste unter dem Gerät. Zieht das gewählte Pad als 24-Bit-WAV in die DAW: ein Schlag oder die letzten 1, 2
  oder 4 ganzen Takte, genau auf den Taktstrichen und ohne MASTER. Die Dateien liegen in `Musik/dvd.drum`.
- **`dvd-render`:** rendert Sounds und Patterns als WAV, ohne DAW.

## Projektaufbau

```
dsp/              Klangkern, reines C++17 ohne JUCE (Machines, Kette, Voices, Engine)
plugin/           JUCE-Plugin: Parameter, MIDI, OSC-Bridge, Editor
plugin/ui/        Oberfläche: src/ (shell.html, draw.js, art.js, model.js, app.js) -> index.html via tools/build_ui.py
tools/render/     dvd-render (Kommandozeile)
tests/            DSP-Tests und Plugin-Host-Test
presets/          Beispiel-Presets für dvd-render
reference/        eigene Vergleichs-Samples (lokal, wird nicht committet)
```

Der Klangkern ist bewusst unabhängig von JUCE: Er lässt sich schnell testen und
Rendern, und das Plugin ist nur eine dünne Hülle darum.

## Bauen

Voraussetzungen: CMake ≥ 3.22, ein C++17-Compiler (Visual Studio 2022, Xcode oder GCC/Clang).
JUCE 9.0.6 wird beim ersten Konfigurieren automatisch geladen.

- **Windows:** das WebView2-SDK als NuGet-Paket (wird statisch gelinkt, der Nutzer braucht nichts extra):
  `nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory C:\nuget`, dann beim Konfigurieren
  `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=C:\nuget` angeben.
- **Linux:** `libwebkit2gtk-4.1-dev` und `libgtk-3-dev`.
- Nach Änderungen an `plugin/ui/src/`: `python3 tools/build_ui.py` (schreibt `plugin/ui/index.html`).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release --parallel
```

```bash
ctest --test-dir build -C Release --output-on-failure
```

Das Plugin liegt danach unter `build/DVDMachine_artefacts/Release/` (`VST3/`, auf dem Mac zusätzlich `AU/`).
Für Ableton:

- **Windows:** `dvd.drum.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren.
- **Mac:** Im Artefakt **dvd-drum-macos** liegt `dvd-drum-macos.zip`. Entpacken und
  **`install-mac.command` doppelklicken**. Das Skript verschiebt das VST3 nach `/Library/Audio/Plug-Ins/VST3`
  (oder `~/Library/...`, falls der Systemordner nicht beschreibbar ist) und die AU nach
  `~/Library/Audio/Plug-Ins/Components`, entfernt die Quarantäne (`xattr`) und signiert ad hoc (`codesign`).
  Die Anleitung für Hand-Installation (Ordner finden, Terminal, `xattr`, `codesign`) liegt als
  `LIES-MICH-MAC.txt` im Zip. Falls macOS den Doppelklick blockiert: Rechtsklick → Öffnen, oder im Terminal:

```bash
bash install-mac.command
```

Nur den Klangkern und die Tools bauen (schnell, ohne JUCE):

```bash
cmake -S . -B build-tools -DDVD_BUILD_PLUGIN=OFF && cmake --build build-tools
```

**GitHub Actions** baut auf Knopfdruck (Actions → build → Run workflow) oder bei einem Tag `v*` für Windows, macOS (Universal: Apple Silicon + Intel) und Linux,
führt die Tests aus, prüft das Plugin mit [pluginval](https://github.com/Tracktion/pluginval) und lädt die
fertigen Plugins als Artefakte hoch.

## Sounds rendern

```bash
build/dvd-render --list
```

```bash
build/dvd-render --out kick.wav --set ramp=90 --set dist=60 --set srr=20
```

```bash
build/dvd-render --preset presets/pulse-kick-dirty.txt --out dirty.wav
```

```bash
build/dvd-render --preset presets/kick/deep-round.txt --set fx1t=drive --set fx1a=110 --set fx1b=60 --out deep-drive.wav
```

```bash
build/dvd-render --out beat.wav --seconds 8 --bpm 118 --pattern 1:x.....x...x..... --pattern 2:..x...x...x...xo
```

`machine=...` lädt die Grundeinstellung der Machine, `type=...` wählt den Typ (z. B. `type=conga`), danach folgen die Parameter. Namen wie `ptch`, `ramp`
oder `rdec` gelten für die jeweils gewählte Machine, `syn1`–`syn8` für jede Machine.

## TouchDesigner (OSC)

Im Plugin `OSC Out` einschalten und den Port wählen (Standard **7000**). Gesendet wird an `127.0.0.1`.

| Adresse | Argumente | Wann |
|---|---|---|
| `/dvd/trig` | `int voice (1–8)`, `float velocity` | bei jedem Trigger |
| `/dvd/levels` | 8 × `float` (Pegel pro Voice) | 60× pro Sekunde |

In TouchDesigner: `OSC In CHOP` auf denselben Port für `/dvd/levels`, `OSC In DAT` für die Trigger.

## Lizenzen

- JUCE ist dual lizenziert: AGPLv3 oder kommerzielle JUCE-Lizenz. Für eine Veröffentlichung oder einen Verkauf
  müssen wir eine der beiden wählen, siehe [juce.com](https://juce.com/get-juce/#licensing-faq).
- Die echten Hi-Hats und das Ride der `HAT RIDE` stammen aus [Virtuosity Drums](https://github.com/sfzinstruments/virtuosity_drums)
  (CC0 1.0, gemeinfrei), umgerechnet mit `tools/hats/make_rom.py`.
- Sonst keine fremden Samples, ROM-Inhalte, Namen oder Grafiken ins Repo. Vergleichs-Samples bleiben lokal in `reference/`.
