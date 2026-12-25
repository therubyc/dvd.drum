#!/usr/bin/env python3
"""Builds dsp/src/HatRom.inc, the hi-hat and ride recordings of the HAT RIDE machine.

Source: Virtuosity Drums (Versilian Studios / Karoryfer Samples), CC0 1.0,
https://github.com/sfzinstruments/virtuosity_drums - one stick hit on a half-open pair (three takes, two microphones) and a ride, three takes with some of its bell.

    python3 tools/hats/make_rom.py path/to/virtuosity_drums

Needs numpy and ffmpeg. What happens to each take: the recording's own fade is taken out (the machine has its own
envelope), a broad EQ, then 32 kHz and 8 bits. "ring" keeps the peaks and lifts the lines that go on ringing (open
hats); "body" is pressed flat and dense (closed hats). The ride gets a loop at its end and its stick on top."""
import os, subprocess, sys
import numpy as np

SR, RATE = 48000, 32000


def load(path):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    x = np.frombuffer(raw, '<f4').astype(float)
    a = np.abs(x)
    return x[max(0, np.argmax(a > .02 * a.max()) - 24):] / a.max()


def biquad(x, f, high):  # Butterworth, 12 dB per octave
    w = 2 * np.pi * f / SR
    al, c = np.sin(w) / (2 * .707), np.cos(w)
    b = [(1 + c) / 2, -(1 + c), (1 + c) / 2] if high else [(1 - c) / 2, 1 - c, (1 - c) / 2]
    n = 2 * len(x)
    z = np.exp(-2j * np.pi * np.arange(n // 2 + 1) / n)
    return np.fft.irfft(np.fft.rfft(x, n) * (b[0] + b[1] * z + b[2] * z * z) / (1 + al - 2 * c * z + (1 - al) * z * z), n)[:len(x)]


def level(x, ms):  # running RMS
    k = np.hanning(2 * int(ms * SR / 1000))
    return np.sqrt(np.convolve(x ** 2, k / k.sum(), 'same'))


def eq(x, points):
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / SR), 20)
    hz, db = zip(*points)
    return np.fft.irfft(np.fft.rfft(x) * 10 ** (np.interp(np.log2(f), np.log2(hz), db) / 20), len(x))


def faster(x, r):
    return np.interp(np.arange(int((len(x) - 2) / r)) * r, np.arange(len(x)), x)


def ring(x, amount=.32):  # spectral lines above their surroundings are lifted, the floor between them goes down; the colour stays
    s = np.fft.rfft(x)
    box = lambda v, n: np.convolve(np.pad(v, n // 2, 'edge'), np.ones(n) / n, 'valid')
    line = np.convolve(20 * np.log10(abs(s) + 1e-9), np.ones(9) / 9, 'same')
    g = 10 ** (np.clip((line - box(line, 801)) * amount, -30, 15) / 20)
    return np.fft.irfft(s * g * np.sqrt(box(abs(s) ** 2, 801) / box(abs(s * g) ** 2, 801)), len(x))


COLOUR = [(200, -8), (700, -1), (1500, 1), (3000, 1), (5000, 3), (8000, 6), (11000, 7), (15000, 5)]
OPEN = [(300, -5), (900, -4), (2000, -2), (4000, 1), (7000, 6), (10000, 9), (15000, 9)]


RIDE = [(200, -4), (700, 0), (1500, 1), (3000, 1), (5000, 3), (8000, 4), (12000, 2), (16000, -2)]
LOOP, FADE = 16000, 3200  # the ride's loop start and crossfade, in samples of the ROM


def main(root):
    def ride(r):
        f = lambda kind, r: load(os.path.join(root, 'Samples', 'oh', 'ride', f'oh_ride_{kind}_vl3_rr{r}.flac'))[:int(2.2 * SR)]
        a, b = f('ride', r), f('bell', 1)
        n = min(len(a), len(b))
        return biquad(a[:n] + .45 * b[:n], 350, True)

    def take(r):
        f = lambda mic: load(os.path.join(root, 'Samples', mic, 'hh', f'{mic}_hh_half_vl4_rr{r}.flac'))[:int(.8 * SR)]
        return biquad(f('oh') + .6 * f('snaremic'), 250, True)

    rows = []
    for r in (1, 2, 3):
        x = take(r)
        n, e = int(22 * SR / 1000) * 2, level(x, 22)
        e[:n] = np.maximum(e[:n], e[n])
        y = ring(eq(eq(faster(x / np.maximum(e, e.max() * .01), 1.12), COLOUR), OPEN))
        y = biquad(biquad(y, 14500, False), 15500, False)
        rows.append(('kRing', y, .6))
        e = level(x, 12)
        y = eq(faster(np.tanh(.42 * x / np.maximum(e, e.max() * .004)), 1.12), COLOUR)
        rows.append(('kBody', np.tanh(.6 * y / np.sqrt((y ** 2).mean())), .2))
        x = ride(r)
        rows.append(('kStick', x, .04))
        e = level(x, 25)
        y = eq(faster(np.tanh(.42 * x / np.maximum(e, e.max() * .004)), 1.06), RIDE)
        rows.append(('kRide', np.tanh(.45 * y / y.std()), 1.2))
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, '..', '..', 'dsp', 'src', 'HatRom.inc'), 'w') as out:
        out.write('// Made by tools/hats/make_rom.py from Virtuosity Drums (Versilian Studios / Karoryfer Samples), CC0 1.0. 32 kHz, 8 bits.\n')
        for name in ('kRing', 'kBody', 'kRide', 'kStick'):
            sel = [(y, s) for n, y, s in rows if n == name]
            count = int(sel[0][1] * RATE)
            out.write(f'constexpr int {name}Size = {count};\nconstexpr int8_t {name}[3][{name}Size] = {{\n')
            for y, _ in sel:
                i = np.arange(count) * SR / RATE
                z = np.interp(i, np.arange(len(y)), y) if name in ('kRing', 'kStick') else y[np.floor(i).astype(int)]
                if name == 'kRide':  # the end runs into the start of the loop
                    w = np.linspace(0, 1, FADE)
                    z = z.copy()
                    z[-FADE:] = z[-FADE:] * np.sqrt(1 - w) + z[LOOP - FADE:LOOP] * np.sqrt(w)
                z = np.round(z / np.abs(z).max() * 127).astype(int)
                out.write('{' + ',\n'.join(','.join(map(str, z[k:k + 40])) for k in range(0, count, 40)) + '},\n')
            out.write('};\n')
        out.write(f'constexpr int kRideLoop = {LOOP};\n')


if __name__ == '__main__':
    main(sys.argv[1])
