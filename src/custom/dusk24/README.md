# Dusk24

A moving stereo reverb and multi-tap echo for the original Zoom MS-70CDR, inspired by the Ursa Major SST-282. Version 0.10 uses one Delay slot, group 8, ID 924. Tested on the original MS-70CDR with MIDISTOMP 2.0.5. Reserves 80 DSP units.

Play one short chord through Cloud. Switch to Late before the chord fades. The same reverb continues inside the delay memory, but the sound reaches your ears about a quarter second later. Try Repeat 4 on a snare and turn up the feedback. Bypass cuts the send and lets the tail ring out. Leave headroom for the return. The dry path stays at unity.

## Controls

| Page | Knob | Default | What it does |
|---|---|---|---|
| 1 | PAT | Room4 | Chooses one of 16 stereo tap patterns. Room 1–4 spread out the reflections. The four combs color sustained notes. Thick, Cloud, Slap 1, Slap 2 and Late cluster the taps. Repeat 2–4 use small differences in arrival time for stereo movement. |
| 1 | FDBK | 89 | Feeds the selected path back into the input. At zero you hear only the fixed taps over the dry sound. |
| 1 | RTN | 65 | Adds the wet sound to the original stereo pair. |
| 2 | LOcut | 12 | Takes bass out of both the send and the recirculating sound. |
| 2 | HIcut | 12 | Darkens the initial reflections and each successive pass. |
| 2 | TAPS | 25 | Balances the four pairs. At 0 or 100 only the first or last pair sounds. At 50 they are equal. At 25 they taper by about 3 dB per pair. |
| 3 | MOVE | 50 | Sets reverb tap speed. 50 uses the patent's example periods. 100 runs four times faster. Slow settings reduce loop gain to avoid ringing. |
| 3 | MODE | Long | Med builds up more quickly. Long has a slower, uneven decay. Echo replaces the moving return with one fixed tap. |
| 3 | TIME | 185 | Sets the Echo feedback interval in milliseconds, 1–255. The lowest two positions both select 1 ms. The two reverb modes ignore this knob. |

Continuous controls run from 0 to 100 except TIME. No extra button gesture. The rack's direct control is replaced by a stereo dry path and RTN. TAPS replaces four independent pair levels. MOVE is an extension.

## Starting sounds

| Pattern | FDBK | RTN | LOcut | HIcut | TAPS | MOVE | Mode | TIME |
|---|---|---|---|---|---|---|---|---|
| Room4 | 100 | 86 | 8 | 7 | 25 | 50 | Long | — |
| Cloud | 97 | 77 | 32 | 14 | 55 | 66 | Long | — |
| Late | 100 | 83 | 4 | 0 | 50 | 50 | Long | — |
| Rpt4 | 83 | 63 | 38 | 33 | 50 | — | Echo | 217 |
| Cb22 | 99 | 69 | 12 | 14 | 47 | 83 | Med | — |

## Model

- The [SST-282 owner's manual](https://civade.com/AudioPro/Ursa/Space_Station_Owners_Manual.pdf) gives the pattern families, shelf ranges, comb spacing, stereo assignment and a maximum decay specification. The [service manual](https://therackofages.com/Ursa%20Major/1978%20SST-282/Space_Station_Service_Manual.pdf#page=31) shows one 4,096-word memory, eight fixed audition taps, 15 reverb taps and one echo tap. The send averages the input channels. Odd audition taps go left and even taps go right.
- The memory advances at 16 kHz, exactly 160 ticks for 441 frames of 44.1 kHz audio. Cubic interpolation only crosses sample rates. The internal taps step in whole cells. Two range bits, a sign and eight mantissa bits approximate the ADA-1 converter. Gain boundaries are inferred from the overload indicators and converter drawing. Equivalent elliptic filters and treble compensation approximate the measured bandwidth. The two shelves affect both the input and the loop. The Echo path loses about half a converter step per pass so the last code can decay.
- [Christopher H. Moore's US4268717A](https://patents.google.com/patent/US4268717A/en) describes complementary triangular address offsets and example timings. Long uses the first 15 of the 16 example modulated delays with a separate echo tap as on the rack. Seven pairs move in opposite directions and one tap moves on its own. Room 3 uses the example fixed delays. These are engineering starting points. Exact production patterns, phase offsets and Medium timing were unavailable. The remaining layouts are original approximations of the published behavior.
- This is an independent effect. No vendor firmware, preset dumps, schematics, recordings or built effects are distributed. The runtime is Berbasoft's [Ziddle C effect SDK](https://berbasoft.com/ziddle/) under 0BSD. Ursa Major and Zoom are unaffiliated.

## Reproduce

Use Ziddle 1796941187, TI cl6x 8.5.0.LTS on PATH, your local Zoom firmware archive FW and a local STOCK_DIR for the stock-code comparison. Set ZIDDLE to the SDK checkout. The desktop checks require a C11 compiler, NumPy and SciPy.

```sh
ziddle effect compile dusk24.c DUSK24.ZDL --model ms-70cdr --firmware "$FW"
ziddle effect check DUSK24.ZDL
python3 -B ../../../build/check_no_stock.py DUSK24.ZDL --stock-dir "$STOCK_DIR"
INC="$ZIDDLE/crates/4-make/effect-contract/include"
python3 -B check.py "$INC"
python3 -B check.py "$INC" --sanitize
cc -std=c11 -O2 -ffp-contract=off -Wno-pointer-to-int-cast -DZFX_HOST \
  -DZFX_HAS_NOTE_GLYPHS=0 -DZFX_HAS_FOOTSWITCH_MODES=0 -I "$INC" stress.c -lm -o /tmp/dusk24-stress
/tmp/dusk24-stress
```

The header for the original panel is included. To recreate it, run picture.py with a PBM output path, then ziddle effect icon on that PBM. See [the test record](TESTING.md) for measurements and pedal tests.
