# dvd.drum 2.5D relief study

Open [dvd-drum-gesamtstudie.html](dvd-drum-gesamtstudie.html) directly in a browser. The preview includes four voice banks, eight master mode buttons, recessed displays and a graphite Edit plate with printed parameter routes. Use **Impulse zeigen** to preview a hit across the Fireworks displays.

The preview uses demo data. The controls and visuals are independent of the plugin editor and DSP.

Regenerate the self-contained preview from the repository root with Python 3.

```sh
python docs/relief-study/lower-relief-build.py --full
```

The builder uses the existing plugin logos and Inter font. `pixel-relief.html` contains the procedural relief renderer. The three scene files define the rack, bank and lower-module geometry.
