# ANALOG-Weg: ein analoger Filterweg pro Stimme

Eine **Alternative zur klassischen Kanalkette** pro Voice, für Klänge mit analoger Färbung (Hats, Claps,
Toms). Die klassische Kette bleibt Standard; der ANALOG-Weg ist ein Schalter, der einen anderen Charakter bringt.

## Signalweg (eigener Entwurf)

```
Klangquelle ──┐
              (+)──► Filter ──► VCA ──► FX2 ──► DIST ──► Out
Rauschfarbe ──┘        ▲          ▲
                Filter-Hüllkurve  VCA-Hüllkurve
                  + Stimmen-LFO
```

- **Rauschfarbe:** wird vor dem Filter zur Quelle gemischt: weiß, rosa, oder metallisch aus den
  Rechteck-Bänken der SIX-Maschine (eigene Verhältnisse, über einen Farbregler stufenlos).
- **Filter:** das Ladder aus dvd.bass (4-Pol, nichtlinear, siehe CIRCUIT-PLAN.md) oder ein
  State-Variable-Filter (LP/BP/HP stufenlos überblendbar). Hohe Resonanz darf singen und wird so selbst zur Quelle.
- **Modulation:** Filter-Hüllkurve mit Amount, LFO pro Stimme, VCA-Hüllkurve als letztes Glied.

## Klangideen
- Hats aus metallischer Rauschfarbe durch das SVF-Bandpass.
- Toms aus einem singenden Filter ohne Quelle, mit Pitch über die Filter-Hüllkurve.
- Claps aus gefärbten Rauschbursts (CLAP-Maschine) durch das Ladder.

## Parameter (Entwurf, alle 0–127)
| Kürzel | Bedeutung |
|---|---|
| `PATH` | CLASSIC / ANALOG |
| `FTYP` | LADDER / SVF |
| `FCUT` `FRES` `FMOR` | Cutoff, Resonanz, SVF-Überblendung LP→BP→HP |
| `FENV` | Hüllkurven-Amount auf den Cutoff (bipolar, 64 = 0) |
| `FATK` `FDEC` | Filter-Hüllkurve |
| `VATK` `VDEC` | VCA-Hüllkurve |
| `NCOL` `NLEV` | Rauschfarbe, Pegel |

## Tests
- Filter bei voller Resonanz ohne Quelle: stabiler Ton, Tonhöhe folgt dem Cutoff.
- PATH CLASSIC ist bitgenau die bisherige Kette.
- Alle Rauschfarben endlich und deterministisch.
