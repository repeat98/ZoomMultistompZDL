# Fall910

A pitch-shifting echo for the original Zoom MS-70CDR, inspired by the Eventide H910. Version 0.20 uses one Delay slot, group 8, ID 925. Tested on the original MS-70CDR with MIDISTOMP 2.0.5. Reserves 85 DSP units.

Start with a short stab. The default 0.97 ratio drops the pitch a little further each time the sound comes around. Try 1.12 for a climb. Press bypass to stop feeding the loop and let the last notes ring.

**Coming from 0.10?** This replaces the earlier build at the same ID. Start a fresh patch with FDBK at 48 and RTN low. Old feedback settings like 79 can now sustain a loud tone. A test burst began growing at 68. The threshold depends on the sound, pitch and drive. Leave headroom for the mono return to add to the stereo dry signal. The send averages the two channels.

## Modes

Turn MODE on page three. FDBK, RTN and DRIVE work in every mode.

| MODE | Sound | Active time and pitch controls |
|---|---|---|
| Man | Each repeat shifts by the selected ratio. Around 1.00 a small drift makes the echoes move. | RATIO, FINE, DELAY |
| Delay | Fixed echoes. Sweep TIME down for a comb or a metallic slap. | TIME |
| A-F | Anti-feedback modulation. A fast alternation in pitch puts a spring-like edge on a stab. | AMT sets depth, DELAY adds spacing |
| Env | Hard notes pull the pitch toward the chosen ratio, soft notes return toward unison. DRIVE also affects the detector. | RATIO, FINE, DELAY, AMT for sensitivity |

A-F is a musical effect. It cannot protect a sound system from feedback.

## Controls

| Page | Knob | Default | What it does |
|---|---|---|---|
| 1 | RATIO | 0.97 | Playback rate from 0.50 to 2.00 in steps of 0.01. |
| 1 | FDBK | 48 | Sends the return back into the compressor. Zero gives one pass. |
| 1 | RTN | 65 | Adds the echo to the dry signal without changing feedback. |
| 2 | DELAY | 60ms | Adds 0, 30 or 60 ms to the pitch circuit. The first echo at unison lands around 24, 55 or 84 ms. |
| 2 | FINE | 0 | Adds −50 to +50 units of 0.0001. The combined ratio stays within 0.50–2.00. |
| 2 | DRIVE | 40 | Raises the send level into the compander and converter and trims the output to compensate. 40 is unity gain into the circuit. |
| 3 | MODE | Man | Selects one of the four modes above. |
| 3 | TIME | 105 | Delay Only has 16 nominal times from 0 to 112.5 ms in 7.5 ms steps. The clock makes the measured steps about 7.64 ms. |
| 3 | AMT | 50 | Sets A-F depth from zero to about ±15%, or Env sensitivity from low to high. |

### Starting points

Keep DRIVE at 40 and bring up RTN to taste. Dashes mark inactive controls. These settings are independent listening examples.

| Sound | MODE | RATIO | FINE | FDBK | DELAY | TIME | AMT |
|---|---|---|---|---|---|---|---|
| Falling semitone | Man | 0.94 | +39 | 48 | 60 | — | — |
| Slow detune | Man | 1.00 | −41 | 45 | 0 | — | — |
| Long echoes | Delay | — | — | 61 | — | 105 | — |
| Short comb | Delay | — | — | 58 | — | 7.5 | — |
| Spring wobble | A-F | — | — | 48 | 0 | — | 62 |
| Moving synth | A-F | — | — | 60 | 30 | — | 100 |
| Upward bend | Env | 2.00 | 0 | 53 | 60 | — | 50 |
| Downward bend | Env | 0.50 | 0 | 55 | 30 | — | 75 |

For Ziddle, RATIO takes a raw position from 0 to 150. Multiply the displayed number by 100 and subtract 50. Add 50 to signed FINE. DELAY takes 0, 1 or 2, MODE takes 0 through 3 in table order and TIME takes 0 through 15. For example, use `44 48 65 2 89 40 0 14 50` for the first row with RTN at 65.

## Design and sources

The [H910 technical manual](https://s3.amazonaws.com/com.eventide.downloads/Discontinued%2Bproducts/h910manual.pdf#page=21) describes the memory and control logic, the converter and the compressor and expander. [Eventide's design account](https://www.eventideaudio.com/blog/50th-flashback-4-2-h910-harmonizer-the-product/) explains the characteristic cancellations during splices. The target for this revision was the sound of the H910 Single Audio Unit. Test signals through an installed copy guided the choices below.

- The write clock runs at a nominal 33.5 kHz. A 4,096-word ring holds signed ten-bit samples. An independent phase accumulator issues zero, one or two read strobes per write. A ten-bit offset tracks the rate difference. Each wrap repeats or skips a piece of audio.
- The second tap trails the first by 512 reads. The splice uses complementary gains over a 1,024-read triangle. The initial offsets, length of the second tap and delay increments are engineering choices based on impulse and noise tests. Fixed delay reads directly from the ring in 256-tick steps. Mode changes briefly fade the return and clear the pitch readout while leaving the input ring running.
- The signal passes through emphasis, output-sensing compression, input and reconstruction filters, expansion and de-emphasis. Cubic interpolation crosses the two sample-rate boundaries. Internal memory accesses use whole words. A soft knee limits the loop and bypass reduces high feedback to let repeats fade. Only the return is bounded. Dry audio stays at unity.
- The automatic mode alternates read rates at 150 Hz. Env follows the rectified send before feedback with about 10 ms attack and 100 ms release. Manual uses a small deterministic drift. The model approximates splice texture, dynamics, modulation and overload. It omits the second output, keyboard input and dual-unit routing. No physical H910 has been measured.

Fall910 is independent and unaffiliated with Eventide or Zoom. The runtime uses Berbasoft's [Ziddle effect SDK](https://berbasoft.com/ziddle/) under 0BSD. No vendor code, presets, audio or firmware are included.

## Reproduce

Use Ziddle 1796941187, TI cl6x 8.5.0.LTS on PATH and your own local MS-70CDR 2.10 firmware archive. Set FW to the Mac ZIP, ZIDDLE to the SDK checkout and STOCK_DIR to a local stock library. The desktop checks require a C11 compiler and NumPy. The optional switch comparison also uses SciPy.

```sh
ziddle effect compile fall910.c FALL910.ZDL --model ms-70cdr --firmware "$FW"
ziddle effect check FALL910.ZDL
ziddle effect fit FALL910.ZDL --firmware "$FW#Main.bin"
# In the full repository
python3 -B ../../../build/check_no_stock.py FALL910.ZDL --stock-dir "$STOCK_DIR"
INC="$ZIDDLE/crates/4-make/effect-contract/include"
python3 -B check.py "$INC"
python3 -B check.py "$INC" --sanitize
work=$(mktemp -d)
for tool in stress host
do
  cc -std=c11 -O2 -ffp-contract=off -Wno-pointer-to-int-cast -DZFX_HOST \
    -DZFX_HAS_NOTE_GLYPHS=0 -DZFX_HAS_FOOTSWITCH_MODES=0 -I "$INC" "$tool.c" -lm -o "$work/$tool"
done
"$work/stress"
FW="$FW" python3 -B switches.py "$work/host" FALL910.ZDL
```

The header for the original panel is included. To recreate it, run picture.py with a PBM output path, then ziddle effect icon on that PBM. See [the test record](TESTING.md) for measurements and pedal tests.
