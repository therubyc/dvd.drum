# CIRCUIT: die analoge Signalkette aus dvd.bass in dvd.drum

Quelle: `therubyc/dvd.bass`, `src/Synth.h` (Circuit Engine 0.2.1).
Kette dort: VCOs mit Drift → vorgespannter tanh-Mischer (PURE / IRON / FAULT mit Supply-Sag) → implizites,
nichtlineares 4-Pol-Ladder (Newton, verzögerungsfreie Rückkopplung, Bauteilstreuung) → asymmetrischer VCA →
4× Überabtastung mit 95-Tap-Decimator → DC-Blocker.

Gemessen (Container, -O2): 4× = ~6 % eines Kerns pro Stimme, 2× = ~4 %. Volle Kette auf 16 Stimmen ist zu teuer.

## Entschieden: Reihenfolge
1. **MASTER: CIRCUIT-Stufe + Bus-Filter.** Summe (2 Kanäle) durch Mischer, Ladder, VCA.
   Charaktere PURE / IRON / FAULT neben CLEAN … RIOT. Bus-Filter mit CUT und RES (Tiefpass, Resonanz bis zum
   Pfeifen), gedacht zum Performen (großer Regler oder MORPH-Feld).
2. **Maschine CIRCUIT:** Impuls/Oszillator mit Pitch-Hüllkurve in das selbstoszillierende Ladder
   (analoge Kicks, Toms, Zaps).
3. Später: Ladder pro Stimme im ANALOG-Weg (nur aktive Stimmen, 2×, schnelle tanh-Näherung, Ziel < 1,5 % pro Stimme).

## Technik
- Neues Modul `dsp/include/dvd/Circuit.h` (ohne JUCE): Ladder, Bias-Mischer, VCA, Decimator, DC-Blocker.
- Tests: Stabilität bei voller Resonanz, Selbstoszillation, kein Überschreiten von 0 dBFS, CPU pro Instanz.

## Qualität und Rechenlast (Einstellungen)
- **OVERSAMPLING 2× / 4×** umschaltbar (Einstellungsmenü), dazu **„4× beim Rendern“**: beim Export
  (Host meldet Offline-Rendering) automatisch 4×, live die gewählte Stufe.
- **MULTICORE an/aus:** Die 16 Stimmen werden pro Audio-Block auf einige Worker-Threads verteilt
  (wie die Multicore-Option mancher Software-Synthesizer). Lohnt sich nur für die teuren Teile pro Stimme
  (CIRCUIT-Maschine, ANALOG-Ladder); die Master-Stufe ist ohnehin nur 2 Kanäle.
  Risiko: bei sehr kleinen Puffern oder voll ausgelasteter DAW kann es knacken, weil der Host selbst schon
  Spuren auf Kerne verteilt. Deshalb als Schalter, Standard nach Messung festlegen.
