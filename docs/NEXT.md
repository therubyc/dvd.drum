# Next steps (agreed plan)

Layers: event layer in the processor (TWIST, PATCH event links TRIG/CHOKE) -> 16 voices in the DSP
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
6. Layout v4 (step 1 chassis+header done) (docs/design/LAYOUT-V4.md): chassis, Lupe, firework bar, new ALLE bar; one screen at a time.
7. Later: MOD engine, MORPH-PLAY, multicore, ANALOG path.
