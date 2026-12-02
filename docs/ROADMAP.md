# Roadmap

## Idee

Ein Plugin mit 8 (später 16) Voices im Drumcomputer-Layout. Jede Voice ist ein Slot für eine **Machine**,
dahinter liegt eine **klassische Kanalkette** (AM, EQ, Filter, SRR, Distortion). Modular wird es über die **Mod-Matrix**: Der LFO einer Voice
kann jeden Parameter jeder anderen Voice modulieren, und FX-Machines bearbeiten andere Voices.
Push ist der Sequencer, das Plugin ist das Instrument.

```
Voice (×8):  [MACHINE] → AMD → EQ → FILTER → SRR → DIST → VOL/PAN  ↘ Sends (Delay, Reverb)
Mod:         LFO pro Voice (Ziel: beliebige Voice) + Mod-Matrix
Global:      MORPH · DECAY · CORRUPT · MUTATE → Finalizer → Out   +  OSC → TouchDesigner
```

## Leitlinie

**Eigener Charakter vor Originaltreue.** Klassische Drumcomputer und analoge Drum-Synths sind Inspiration,
keine Vorlagen zum Nachbauen. Ziel ist Electro-Percussion mit eigener Handschrift
und spannenden Ketten hintereinander.

## Machines

| Klangfamilie | DVD-Machine | Charakter | Phase |
|---|---|---|---|
| Grundbausteine (Sinus/Rauschen/Impuls) | `GND SIN/NOISE/IMP` | Grundbausteine, Filter-Ping | 0 ✅ |
| Synthetische Drums | `PULSE` (BD ✅, SD, HH, CP, Tom …) | harte synthetische Drums | 0–1 |
| FM-Percussion | `METAL` ✅ | tick, tong, Cowbell, Zap, Whoop | 1 |
| Analoge Kick | `DEEP` (BD ✅) | langer, weicher Pitch-Sweep | 1 |
| Membran / Resonatoren | `SKIN` ✅ | Fell bis Platte, Bend, Snare-Teppich | 1 |
| Physical Modelling | `BODY` | Resonatoren, Platten | 2 |
| Lo-Fi digital | `DUST` | 12-Bit- und SRR-Körnung | 2 |
| Externes Audio | `INPUT` | externes Audio durch die Kette | 3 |
| Steuer-Machine | `FX-Slot` | steuert und bearbeitet andere Voices | 3 |
| Resampling | `GRAB` | Resampling im Plugin | 4 |
| Analoge Schaltung | `CIRCUIT` | Ladder-Ping: analoge Kicks, Toms, Zaps | 2 |

Danach geht der **DVD-Modus** darüber hinaus.

## Phasen

### Phase 0: Gerüst ✅
- [x] Klangkern ohne JUCE, 8 Voices, MIDI C1–G1
- [x] `GND SIN/NOISE/IMP`, `PULSE BD`
- [x] Kette AMD → EQ → FILTER → SRR → DIST → VOL/PAN
- [x] `dvd-render`, Tests
- [x] JUCE-Plugin (VST3/AU/Standalone) mit generischem Editor
- [x] OSC: `/dvd/trig`, `/dvd/levels`
- [x] GitHub Actions: Windows, macOS, Linux, pluginval

### Phase 1: Erster echter Sound
- [x] `DEEP BD` mit Sweep, Hold, Drive, Click und Tone
- [x] Zwei FX-Slots pro Voice: DRIVE, FUZZ, FOLD, CRUSH, COMB, RING, ECHO, XMOD (Cross-Voice)
- [x] `METAL` (FM-Percussion) und `SKIN` (Membran) mit Presets
- [x] 16 Voices; `BOOM`, `SIX`, `CYM`, `CLAP`, `CHIP`; Typen für SKIN und METAL
- [x] MASTER: CLEAN, TAPE, CONSOLE, BIT, SPACE, RIOT + POLISH, DRIVE, GLUE, AIR, WIDTH, VOL
- [ ] PATCH: Verbindungen zwischen Voices (TRIG, CHOKE, DUCK, LFO, XMOD, FM, SYNC, STEAL)
- [ ] Chain-Modi pro Voice: SERIAL, SPLIT, LOOP, SWAP, BRAID
- [ ] Kipppunkte (MOD über ~85 %) auch klanglich
- [ ] Morph-Joystick mit vier Szenen, LFOs, Step-Mod
- [ ] `PULSE` um SD, HH, CP und Tom erweitern
- [ ] Abgleich mit dem Sample-Pack: Kurven für SRR, DIST und FILTER an die Referenzen anpassen
- [ ] 4 Macros MORPH / DECAY / CORRUPT / MUTATE, auch per OSC
- [ ] Beim Machine-Wechsel im Plugin die Standardwerte der Machine laden
- [ ] Parameter-Glättung gegen Zipper-Geräusche bei Vol und Filter

### Phase 2: Spielbar
- [ ] `DEEP`, `SKIN`, `BODY`, `DUST`
- [ ] Sends: Delay im Rhythm-Echo-Stil, Gate-Reverb
- [ ] Finalizer (Kompressor und Sättigung)
- [ ] Randomizer pro Voice innerhalb sinnvoller Grenzen (MUTATE)
- [ ] Multi-Outs (eine Spur pro Voice in Ableton)

### Phase 2b: ANALOG-Weg (analoger Filterweg)
Details: [ANALOG-PATH.md](ANALOG-PATH.md)
- [ ] Schalter pro Voice `PATH = CLASSIC | ANALOG`, CLASSIC bleibt Standard
- [ ] Filter: Ladder (aus dvd.bass) und SVF mit stufenloser LP/BP/HP-Überblendung
- [ ] Rauschfarbe vor dem Filter (weiß, rosa, metallisch)
- [ ] Filter- und VCA-Hüllkurve, LFO pro Voice
- [ ] Klangideen: metallische Hats, singende Filter-Toms, gefärbte Claps
- [ ] CHAIN-Seite mit Umschalter CLASSIC | ANALOG, Mini-Ansicht mit Filterkurve

### Phase 2c: Gerät und Spielweisen
- [ ] Oberfläche als Gerät: Gehäuse, echte Displays, vier Bänke mit Köpfen, M/S pro Voice
- [ ] **TWIST** (Zeit): ein Drehregler mit Stufen 1–10 und sechs Modi
  - FILL: Fills aus dem gespielten Pattern am Phrasenende
  - SHATTER: Schritte umstellen, stottern, rückwärts (eigene Zerlegung pro Stufe)
  - RATCHET: Wiederholungen pro Schlag
  - GHOST: leise Zwischenschläge
  - DROP: Bänke nacheinander wegnehmen (Breakdown)
  - MADNESS: pro Schlag kurz Pitch, FX und Ziel würfeln, Loslassen stellt alles zurück
  - Technik: das Plugin merkt sich die per MIDI gespielten Takte im Host-Tempo (PPQ) und spielt daraus;
    Modus, Stufe und ON als automatisierbare Parameter, per MIDI-Controller steuerbar
- [ ] **MORPH** (Klang): Joystick mit vier Szenen, gleichzeitig mit TWIST spielbar

### Phase 3: Look und Verbindung
- [x] Eigene Oberfläche nach Mockup v15: 16 Streifen, Display mit VOICE/FX/CHAIN/MASTER, Pads, DICE, INIT
- [ ] MORPH-Joystick mit vier Szenen (im Panel schon sichtbar, als SOON markiert)
- [ ] PATCH-Seite und MOD-Seite in der Oberfläche, sobald die Engine Links, LFOs und Step-Mod kann
- [ ] Kits und Presets
- [ ] TouchDesigner-Vorlage, die die OSC-Daten empfängt
- [ ] `INPUT`, `FX-Slot`, LFO pro Voice mit beliebigem Ziel

### Phase 4: Ausbau
- [ ] `GRAB` (Resampling), 16 Voices
- [ ] Optionaler Step-Sequencer mit Parameter-Locks, falls er neben Push wirklich fehlt
- [ ] Bestehende DVD-Effekte als Module einbinden
