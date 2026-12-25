# Families rebuild (2026-12, branch claude/project-thread-to0dqt)

- Families ANLG, FM, PHYS, BIT, SMPL, DISC, MOD, GND; voices are named FAMILY·ROLE (roles BD B2 SD | CP TM PC | CH OH RD | CY CB FX).
- New machines (dsp/src/Families.cpp): FM DRUM, PLATE (modal), ROM12 (12-bit ROMs), DISC (EFM/C2/servo), MOD (VCO + LFO on pitch).
- Jomox-style ANALOG stage per voice in the chain: AM ratio, noise mix with own envelope, ladder 24 dB / saturating SVF morph
  with envelope, VCA decay. Neutral defaults keep old projects bit-identical.
- 7 family kits replace the 32 genre kits (levels measured per voice).
- TWIST: one mode at a time (tw_mode), the old per-mode switches are ignored.
- Internal sequencer parked (kSequencerEnabled = false); the host sequences.
- Demos: dvd-render --kit NAME [--sample V:FILE].
- Panel (2026-12-23): 8 knobs under the display, one coloured bar above each; every field in the display carries the number and
  colour of its knob. The window over the big knob names what it turns. Kit rail on top (click, arrows, wheel), kit loading picture.
  Drags are relative; mouse test: `dvd-plugin-tests --preview full.json && node tests/ui/panel_test.js full.json [picture folder]`.
- Highs: FM/MOD oscillators run 4x oversampled, FM hats never decay into bare sines, PLATE has 20 dense modes and NOIS no longer
  raises its level, resonance eases above 1.5 kHz, kit levels are set by peak plus a cap on the 2-9 kHz band.

- LIFE and DNA (2026-12-24, dsp/src/Life.cpp): LIFE = the player (two-bar accents, slow drift, small differences per hit), DNA = the
  machine (tolerances, wander, tiring on fast hits). Both follow the song position, so a bounce equals playback. New instances start
  at 40 % / 20 %, older projects load with 0 / 0. dvd-render: --life N --dna N.
- SMPL has twelve built-in recordings (dsp/src/Factory.cpp), so the kit sounds without files; a file on a pad replaces them.
- Panel (2026-12-24): sides 84 px, display 376 x 170. One large picture per master character (charArt), per machine (machScene), per
  TWIST mode (twArt) and per pad role x family (roleArt). Two help lines: value, and what the knob does (EXPL in device.html; the
  mouse test fails when a parameter has no sentence). Keys 1-6 = pages, 7 = MASTER, arrows = kits. Pads muted by DROP say MUTED.
- VOLT (2026-12-24): eighth family and kit, two machines (VOLT, VOLT NOISE in dsp/src/Families.cpp): voltage-controlled oscillator with
  FM, curved VCA, noise through a resonant filter, spring. DEEP BD has a DIODE type; decays of all kits are longer and re-levelled.
- MOVES (plugin/Moves.h): knob movements per voice, recorded in the plugin and looped over 1, 2 or 4 bars, stored as the distance from
  the knob (the knob still shifts the whole movement). 48 lanes, saved with the project. Panel: hold Shift (or click REC) and drag, X or the cross in MOTION clears, Backspace brings it back.
- LFOS (plugin/Lfos.h): Cmd / Ctrl + drag puts one on a knob (SINE, S+H, SMOOTH or the envelope of a pad; depth; speed). They follow the song
  position, 32 lanes, saved with the project. Moves and LFOs also reach MASTER, TWIST, LIFE and DNA (group 12, see globalId() in the processor).
- PATCH rules per cable: pt_knob, pt_every, pt_chance, pt_delay, pt_len, pt_curve (at the end of the parameter list, defaults = the old plain cable),
  new types ENV and RAND turn a knob of the target. Decided in linksBefore / linksAfter, only for played hits, so cables never loop.
- Shift = record, Cmd / Ctrl = LFO, Alt = fine. Open: does every host pass these keys on with the mouse? REC and LFO keys are the way around it.
- RND KIT (Shift + F) varies all 12 pads in one undo step; RND on PATCH lays 3 to 5 cables from a list of useful pairs (RECIPES).
- MUTE / SOLO per pad (host notes and TRIG cables; a click on the pad still sounds). RND per voice, undo / redo in the panel.
- Panel: big knob = TWIST only, DRIVE sits on MASTER / CHAR. FX and MASTER pages have new drawings (technical, few lines). H lists all keys.
- Signal path in the display header (SYN > FX1 > AM > NOIS > FILT > VCA > EQ > FX2 > SRR > DIST > PAN): lit = does something, click = its page.
  Page keys follow it (SYN AMP ANLG FX TWST SMPL); SMPL stays grey until the pad plays a file. Said twice and removed: kit display, HIT
  lamp, voice name above MORPH, kit name in the display. Colours stay as they are (David, 2026-12-24).
- Idea, not decided: one control surface per family on the SYN page. Machines inside one family have different knobs, so try PHYS and SMPL first.

# Next steps (agreed plan)

Layers: event layer in the processor (TWIST, PATCH event links TRIG/CHOKE) -> 12 voices (4 banks of 3) in the DSP
engine (machine -> chain; PATCH links driven by audio or by source hits: DUCK/LFO/XMOD/FM/SYNC/STEAL) -> MASTER (9 modes, CIRCUIT bus filter).

Each step: engine + test, then a plain UI, then commit + push. Mouse-playable. CI only via tag.

1. TWIST complete: FILL (extra hits towards the bar end, rising velocity), SHATTER (a hit breaks into
   stutter repeats falling in pitch). Both through the existing pending queue in PluginProcessor.
1b. PITCH per hit (done; SHATTER uses it): `Engine::noteOn/triggerVoice` get a semitone offset (machine pitch scaled per trigger).
   SHATTER then really falls in pitch (now: velocity + accelerating gaps), RATCHET/GHOST/FILL can use it too.
2. (done) PATCH engine, all 8 types (definitions in dsp/include/dvd/Engine.h): TRIG triggers along, CHOKE chokes,
   DUCK ducks away, LFO wobbles a target parameter in time with the source's hits (for now: level), XMOD ring-modulates,
   FM frequency-modulates, SYNC resets the target's phase on a source hit (hard sync), STEAL borrows the target's FX
   chain (the source also runs through it; audio link). 8 link slots (source, target, type, amount = 32 automatable params). First TRIG, CHOKE,
   DUCK; then XMOD, FM, SYNC, LFO, STEAL.
3. (done) PATCH page in the UI: click a pad, drag to another -> cable; right click cycles the type. No matrix.
4. (done) MODULAR SWAMP kit: preset kit using TWIST + PATCH.
5. (done) Synthetic snare: new SKIN type SYNTH (tonal body with sweep + noise).
6. Layout v4: paused (see docs/design/LAYOUT-V4.md). Functions first, in the current UI.
7. Later: MOD engine, multicore, ANALOG path.

## Backlog from the test round (December 2026), in this order
Functions:
- [x] HIT: repeats synced to the host tempo; the drag distance picks the division (1/4 ... 1/32, triplets).
- [x] MORPH everywhere: the centre is always the current setting, the four corners are four states to morph into.
- [x] RIBBON: if all TWIST modes are off / at 0, the ribbon pulls all of them up.
- [x] TWIST per voice: in EDIT, per voice on/off and strength.
- [x] Bar gate: per TWIST mode four dots = bars 1-4 of a 4-bar cycle (all on = every bar). Per-sixteenth gate: later.
- [x] MORPH corners raise TWIST automatically (option).
- [x] At least 20 kits, kit bar that folds out.
- [~] CLASSIC character mode for all machine types, hi-hats first (done: TIN machine (ROM hats, closed/open), SIX CL CLOSED / CL OPEN, CYM CL RIDE / CL CRASH, DEEP CL kick, kit OLD SCHOOL with SKIN SYNTH snare/toms; next: tune by ear, CLAP CL, rim): the sound of classic drum machines in the
      spirit of 909- and Jomox-style hats/cymbals (square-bank metal through band-pass, short sample-like
      attack, open/closed choke). Own implementation, our own names in the UI. Could live as a per-voice switch
      or as one more variant per machine; the ANALOG path (docs/ANALOG-PATH.md) can share the filters.
Look (current UI, small steps):
- [x] FIREWORKS: one box per voice with connecting lines; only loud moments may leave the box, drawn with a
      difference (XOR) effect so it is clear they come from elsewhere. Rendering variety after dvd.layer
      (polar patterns per type, Bayer-dithered fills, dashed strokes, accent highlights, per-parameter displays)
      and dvd.vox (to check once it is pushed).
- [ ] TYPE as icons instead of text; machine icon opens a picker window with all machines as icons, grouped.
- [ ] Shape language of the dvd. plugins (dvd.layer / dvd.fx) for icons and displays.
- [ ] ALLE and RIBBON visibly linked.
Also done: TWIST panel laid out like the reference (list with checkboxes, RIBBON column, ALL with knob); a mode's
row flashes red when it actually acts; double-click resets MORPH to the centre; fireworks fields sit right under
the voices, a MASTER field mixes all figures by XOR; badge set like the reference; first Higgsfield hardware assets
in docs/design/assets.
Next:
- [x] Icons inverted (bank colour as background, figure in grey/white/red) - preview: docs/design/icons-inverted-preview.png
- [x] PATCH made readable: cables drawn between the voices themselves (in the voice row and the fireworks), coloured
      and labelled by type, arrows source -> target; hovering a row highlights its cable.
- [x] Per-step variation = the MOD page, now in the engine (per step per parameter, random spread, step ratchet; saved with the project).
- [ ] Font: Inter instead of VT323? Preview: docs/design/font-inter-preview.png (a few tight spots to fix first).
- [ ] Parameter icons everywhere (tiles, EDIT): the bank cells now use icons for pitch/decay/volume.
Done in this round: ANALOG instead of ALPHA, tooltip bar, VOL per voice, unusable pages hidden, handles/screws removed.

- SAMPLE machine (done): drop WAV/AIFF/FLAC onto a voice cell or pad; PTCH, DEC, STRT, LEN, TONE, BITS, DRIV; FORWARD/REVERSE; file saved in the project. Later: slices, loop, choke groups.
- Gain staging (done): machine DRIV softer (cubic curve, soft knee, lower defaults), master modes clean at DRIVE 0 (saturation follows DRIVE/POLISH), limiter linear to -6 dBFS, SPACE amount (VERB, shown instead of OS in SPACE mode).
- Cymbals (done): per-variant recipe (body/wash bands with own envelopes, ring products, stick click, bloom); every kit has its own cymbal settings. Next: display prototype metall-v8 (VOICE/SEQ/MASTER modes, 12 voices, software-only mode), internal sequencer with pattern presets, sample folders.
- 12 voices (done) + SEQUENCER (done): 64 steps, length per voice, swing, 16 styles with 4-bar MORPH moves (still bars), DICE variations; SEQ page in EDIT, style box in the top bar. Morph moves currently play through the editor (UI open). Next: morph playback in the processor, sample folders (RND / ALL), port to the v8 device UI.
- Plugin UI is now the V8 device (plugin/ui/src8/device.html, built by tools/build_ui.py; the old panel stays in plugin/ui/src, build with --old). Open: sample folders (RND / ALL), MOD rnd / ratchet rows, recording the joystick, morph moves without the editor open.
