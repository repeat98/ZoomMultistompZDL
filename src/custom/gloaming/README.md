# Gloaming

A lush, moving, 1970s-style digital reverb for the Zoom MS-70CDR by Jannik Aßfalg, stereo in and out. Own code on
Dattorro's published figure-eight reverb structure (JAES 1997), tuned by measuring only the audio output of a commercial
vintage reverb; its maker has no part in this and none of its code or data is used. Delay group, ID 8/443, version 1.02.

| Knob | Range | |
| --- | --- | --- |
| DECAY | 0.3-30 s | Time for the whole sound to fade by 60 dB. Below TONE 100 the highs fade sooner |
| MIX | 0-100 | Full dry up to 50, reverb only at 100 |
| MODE | HALL, PLATE, ROOM, SPACE | HALL answers at once, PLATE is dense, ROOM starts at once and fills up, SPACE swells in over a third of a second |
| PreD | 0-200 ms | Pre-delay while SYNC is off |
| TONE | 0-100 | Highs in the reverb; the last tenth takes the damping out |
| MOD | 0-100 | Movement in the tail; 0 is still |
| BASS | 0-100 | Decay of the lows, sloping in below about 300 Hz: 0 down to half, 50 as the rest, 100 up to twice (1.4 times at 250 Hz, 1.9 at 60 Hz) |
| SYNC | off, 1/16 to 1/4 x8 | Pre-delay as a note value at the tapped tempo, same steps as TapeEcho3 |

- A SYNC note longer than about 3.25 s plays at half its length, or a quarter if half is still too long. At 120 BPM x7 and
  x8 play half. At 60 BPM x4 to x6 play half, x7 and x8 a quarter.
- Very short settings last longer than their number: at 0.5 s HALL gives 0.8 s, SPACE 0.9 s, PLATE and ROOM 0.6 s. At 1.2 s all are
  within a quarter of it with TONE 100 and BASS 50; at the default TONE and BASS, SPACE lasts about 1.7 s.
- At the defaults the level is within about 1 dB of bypass. Long DECAY builds up on held notes: at 30 s a steady tone can come
  out more than 20 dB louder, so turn MIX or the level down first. The reverb cannot run away; it always fades.
- Switching the effect off lets the tail ring out, up to 30 s at full DECAY, including anything still in the pre-delay. New
  notes stay dry.
- Changing MODE fades the old tail out in 9 ms and starts the new one empty.

Everything wet runs at half rate (22.05 kHz). Four all-passes a side smear the input; two halves of a ring then feed each
other, each an all-pass, a slowly swaying line, damping, another all-pass and another swaying line. A mode is a row of
lengths and output taps in `modes.json`.

Built with [Ziddle](https://berbasoft.com/ziddle/)'s C effect SDK (release 1796941187, 0BSD), not with this repository's
linker. It needs TI cl6x 8.5 and your own copy of Zoom's 2.10 updater, and takes about 8 minutes:

    python3 tables.py
    ziddle effect compile gloaming.c GLOAMING.ZDL --model ms-70cdr --firmware MS-70CDR_v2.10_Mac_E.zip

Check: `python3 check.py ZIDDLE/crates/4-make/effect-contract/include` (needs numpy and scipy; add `safety` or `sound` for one half).
Picture: `python3 picture.py Gloaming pic.pbm`, then `ziddle effect icon pic.pbm` into `gloaming_picture.h`.

## Version 1.02

Gloaming now reserves 79 DSP units per slot, down from 80. The four-sample allpass runs as an unrolled loop. The reverb refreshes its settings at a mode change without repeating the calculation for the rest of the buffer clear.

Check the load in your patch before playing live. The patch budget alone cannot guarantee uninterrupted audio.

The control layout and defaults are unchanged. The compiled A/B renders matched 1.00 sample for sample in the tested settings. On 29 December 2026 the effect ran in a chain on an MS-70CDR with MIDISTOMP 2.0.5. The USB readback matched the published file. The author confirmed playing it and checking saved patches after restarting the pedal.

## Version 1.00 · On a real MS-70CDR (MIDISTOMP 2.0.5, 28 Dec 2026)

Measured on this exact 1.00 file unless a line says otherwise.

| | Gloaming | TapeEcho3 |
| --- | --- | --- |
| Average DSP load, defaults | 6.9 % (7.1 to 7.3 % in the other modes) | 10.5 % |
| Longest single block | 14.5 % (all knobs up) | 14.7 % |

- Tails against the Mac build in all four modes, 0.1 to 2.4 s after a burst: within 0.4 dB at 250 Hz and 1 kHz, 0.7 dB at 4 kHz.
- SYNC on a USB MIDI clock at 120 BPM: 1/8, 1/4 and 1/4 x4 arrive when they do in the Mac build, 7 ms after the note by a
  measure that takes 8 ms with no pre-delay at all.
- Every knob end to end while playing: no dropout, 1 to 5 late blocks in 8 seconds (TapeEcho3: 1 to 2).
- In one patch with the other three of Ferric, SweepFlt, Gloaming and FLNGR-21: 51 % on average at the defaults, 57 % with heavy
  settings, single blocks up to 87 %, and now and then a late audio block. Effects cost about twice as much in a chain as alone.
- A saved patch came back with every knob after a power cycle.

Not tested on a pedal: tapping the tempo with the footswitch, the sound in a chain,
Zoom's 2.10 without MIDISTOMP, and the MS-50G and MS-60B.
