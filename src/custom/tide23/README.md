# Tide23

Tide23 is a modulated echo and stereo reverb for the original Zoom MS-70CDR. It follows the two delay lines in the Dynacord VRS-23. Version 0.10 uses one Delay slot, group 8, ID 949. Tested on the original MS-70CDR with MIDISTOMP 2.0.5. Reserves 89 DSP units.

For a dub send, play one chord in Verb mode, then bypass the effect. The tail keeps moving while the next chord stays dry. Try switching DEPTH between 0 and 61 on the same phrase. Set RTN low at first and leave input headroom. The dry path stays at unity, so a loud return can clip the next effect or the pedal output.

| Page | Control | Default | What you hear |
|---|---|---|---|
| 1 | RANGE | 100ms | Picks the 50, 100, 200 or 400 ms tap family. The numbers refer to Echo at its slowest clock. |
| 1 | DELAY | 58 | Higher values speed up the clock, shorten the delay and raise pitch while the knob moves. |
| 1 | REGEN | 90 | Raises the amount fed back. The last few positions give the longest tails. |
| 2 | MODE | Verb | Echo gives the same repeats on both sides. Verb connects two lines in series with cross feedback. |
| 2 | TONE | 78 | Opens the return filter. |
| 2 | RTN | 62 | Adds the effect to the original stereo signal. Zero leaves only dry sound. |
| 3 | RATE | 26 | Sets the speed of a common triangle oscillator from about 0.1 to 10 Hz. |
| 3 | DEPTH | 35 | Sets the amount of clock modulation. Zero stops the pitch movement. |
| 3 | DRIVE | 50 | Sets the level into the companders with inverse trim on the return. Strong transients round off first. |

All continuous controls run from 0 to 100. Changing RANGE or MODE fades the return down and starts a fresh delay. Bypass stops new sends and lets old ones decay. The oscillator runs freely. No extra button gesture is needed.

## Starting sounds

| Verb setting | RANGE | DELAY | REGEN | TONE | RTN | RATE | DEPTH | DRIVE |
|---|---|---|---|---|---|---|---|---|
| Moving chord | 200ms | 61 | 97 | 95 | 85 | 36 | 61 | 39 |
| Long stab | 200ms | 42 | 98 | 92 | 76 | 24 | 44 | 40 |
| Dense sequence | 100ms | 43 | 98 | 94 | 83 | 28 | 47 | 37 |
| Short percussion | 100ms | 24 | 99 | 90 | 90 | 38 | 51 | 43 |
| Drifting loop | 200ms | 65 | 97 | 93 | 85 | 37 | 56 | 37 |

## Circuit and approximations

The main references are the [80 207 main board](https://www.florian-anwander.de/dynacord_vrs23/vrs23_mainboard.jpg), [80 205 controls](https://www.florian-anwander.de/dynacord_vrs23/vrs23_controlboard.jpg) and [factory service manual](https://www.florian-anwander.de/dynacord_vrs23/Dynacord_VRS-23_ServiceManual.pdf), hosted by Florian Anwander. The [operating manual](https://www.polynominal.com/site/studio/gear/fx/dynacord-vrs23/dynacord-vrs23-.manual.pdf#page=17) describes the range and controls. The following is our interpretation of the drawings.

- Both input channels pass through unchanged. Their average drives the effect. On the control board, switch I006 appears to put line A on both outputs in Echo. In Verb, A feeds the right output and B the left. With a single gain g for the two loaded sections of R024, the sends are input + g(B − A) and −A − gB. The second return therefore arrives one full line later even with REGEN down. The feedback law uses a 47 kΩ control loaded by two parallel 39 kΩ paths and, in Verb, 10 kΩ in series. The pot taper is estimated. A small end stop margin keeps the maximum Verb gain at 0.574. Echo has a small series resistance in the model too.
- Each bank has five NE503s. The model interprets the Verb taps as 1, 2, 4 and 5 devices, the Echo path as 2, 4, 5 and 10. It combines the two banks into a single longer line for long Echo. It infers 768 effective transfers per device from the nominal times and [clock calibration on page 2](https://www.florian-anwander.de/dynacord_vrs23/Dynacord_VRS-23_ServiceManual.pdf#page=2). The specified 19 and 30.75 kHz calibration points set the assumed relative clock speeds. The ratio across the other ranges, fine adjustment law and modulation depth are estimates. R050 and C016/C017 inform the oscillator speed.
- Both clocks follow one triangle. The model integrates the clock rate and reads the audio that entered a fixed number of transfers earlier. Each block solves for that age from the previous clock history. Four-point interpolation reads the audio between samples. There is no separate diffusion network.
- Each bank has its own output-sensing compressor and input-sensing expander. The envelope time follows the 10 µF capacitors and the 10 kΩ rectifier resistance in the [Philips NE570 application notes](https://aionfx.com/app/files/datasheets/philips-ne570-ne571-sa571-application-notes.pdf#page=3). Input emphasis, gain floor, rounded overload, clock-dependent low-pass sections and level-dependent return tone approximate the complete signal path. This omits individual chip tolerances, noise, clock leakage and sampling aliases. It has no measurements of a particular unit's stereo decay or modulation.
- The DSP and panel are original. Dynacord and Zoom are unaffiliated. The build uses the [Ziddle C effect SDK](https://berbasoft.com/ziddle/) by Berbasoft, release 1796941187, under 0BSD. No firmware, vendor effects, schematics, recordings or built binaries are included.

## Reproduce the checks

Set FW to your local 2.10 firmware archive, ZIDDLE to the SDK checkout and STOCK_DIR to the local stock comparison directory. Put TI C6000 cl6x 8.5.0.LTS on PATH or specify its path with --cl6x. From this directory run the following commands. The desktop tests require a C11 compiler and NumPy.

```sh
ziddle effect compile tide23.c TIDE23.ZDL --model ms-70cdr --firmware "$FW"
ziddle effect check TIDE23.ZDL
python3 -B ../../../build/check_no_stock.py TIDE23.ZDL --stock-dir "$STOCK_DIR"
INC="$ZIDDLE/crates/4-make/effect-contract/include"
python3 -B check.py "$INC" --csv /tmp/tide23-response.csv
python3 -B check.py "$INC" --sanitize
cc -std=c11 -O2 -ffp-contract=off -Wno-pointer-to-int-cast -DZFX_HOST \
  -DZFX_HAS_NOTE_GLYPHS=0 -DZFX_HAS_FOOTSWITCH_MODES=0 -I "$INC" \
  stress.c -lm -o /tmp/tide23-stress
/tmp/tide23-stress
```

The generated panel header is included. To redraw it, run picture.py with a PBM output path and convert the PBM with ziddle effect icon.

[comparison.csv](comparison.csv) compares stepped sine tests against approximate readings of the [factory curves on page 6](https://www.florian-anwander.de/dynacord_vrs23/Dynacord_VRS-23_ServiceManual.pdf#page=6). For each setting, play one second per frequency in ascending order, subtract the dry signal and measure the last 200 ms. Each curve is relative to 500 Hz. The tests use Echo, full TONE and RTN, DRIVE 50, REGEN and DEPTH zero. Levels of 0.05 and 0.005 peak full scale represent the two test levels 20 dB apart. The voltage mapping is assumed. The chart guided the filter fit, so the errors describe that fit only. The quiet short setting has the largest treble discrepancy, about 4 dB at 5 kHz.

See [TESTING.md](TESTING.md) for measurements and pedal tests.
