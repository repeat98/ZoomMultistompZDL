# T-Res

Two cross-coupled 24 dB ladder filters woven into a stereo delay network, for the Zoom MS-70CDR by Jannik Aßfalg. The idea is
the Jomox T-Resonator's, taken from its public manual only: no code, circuit or recording of it is used, it has not been
compared with one, and Jomox has no part in this. Delay group, ID 8/445, version 1.02.

| Knob | Range | Default | |
| --- | --- | --- | --- |
| CUT | 0-100 | 62 | Both cutoffs, 30 Hz to 16 kHz |
| RESO | -100 to +100 | +30 | Right: resonance, whistling by itself near the top. Left: positive feedback, first more bass, then a deep tone by itself |
| TIME | 0-100 | 70 | See the programs |
| PROG | 8 programs | DLY 1 | See below |
| WEAVE | -100 to +100 | +45 | Delay into the filters and filters back into the delay, in phase or against it. From about 80 it howls by itself in most programs, REV 1 and 2 from about 60 to 80 |
| CROSS | -100 to +100 | 0 | Right: each filter into the other in opposite phase, a narrow band that screams near the top. Left: each filter shakes the other's cutoff (FM) |
| SPLIT | -100 to +100 | +25 | Right side's cutoff up to 3 octaves away, and its time up to half or double |
| MOD | -100 to +100 | 0 | Left: envelope times LFO, restarted by each attack; opens both filters. Right: the LFO alone, moving the two apart |
| RATE | 0.15-22 Hz | 0.5 Hz | LFO speed |

| PROG | | TIME |
| --- | --- | --- |
| CHOR | Chorus and a little reverb | 0.1-8 Hz |
| FLANG | Flanger and a little reverb | 0.05-5 Hz |
| PIPE4 | Two short tuned pipes a side, one of them moved by MOD | 0.6-30 ms |
| PIPE6 | Three a side: pipe, octave and fifth, the right side an octave up | 0.6-30 ms |
| DLY 1 | Two equal delays | 3-500 ms |
| DLY 2 | A long delay left, a very short one right | 3-1000 ms, 0.5-60 ms |
| REV 1 | Smaller, brighter reverb | 0.3-6 s |
| REV 2 | Large, dark reverb | 0.8-20 s |

- At WEAVE 0 there is no delay at all, only the two filters. The output is the filters' sound, there is no dry/wet knob.
- Every loop passes a tanh and a 12 Hz high-pass, so it can howl for ever but not grow without end. It does get loud, about as loud as
  a full-scale input: **turn the level down before you explore RESO, CROSS and WEAVE near their ends.**
- Switching the effect off cuts straight to dry. That is also the way to stop a howl.
- Left out of the hardware's 20 controls: separate left and right cutoff, feedback, delay level and envelope amount, the
  in-phase side of the filter mix, and input gain. The hardware has no tempo sync, and neither has this.

Built with [Ziddle](https://berbasoft.com/ziddle/)'s C effect SDK (release 1796941187, 0BSD), not with this repository's
linker. It needs TI cl6x 8.5 and your own copy of Zoom's 2.10 updater:

    ziddle effect compile tres.c TRES.ZDL --model ms-70cdr --firmware MS-70CDR_v2.10_Mac_E.zip

Check: `python3 check.py ZIDDLE/crates/4-make/effect-contract/include` (needs numpy; add `sound`, `screams`, `moves` or `safety` for one part).
Picture: `python3 picture.py T-Res pic.pbm`, then `ziddle effect icon pic.pbm` into `tres_picture.h`.

## Version 1.02

T-Res now reserves 145 DSP units per slot, down from 160. Fixed reverb lines read a single sample. Moving lines keep linear interpolation. Delay coefficients only need refreshing after a program, TIME or SPLIT change.

Start with one T-Res. Two fit the MIDISTOMP budget but a test with the same processing code recorded two late audio blocks. Check your patch before playing live.

The control layout and defaults are unchanged. The compiled A/B renders matched 1.00 sample for sample in the tested settings. On 29 December 2026 the effect ran in a chain on an MS-70CDR with MIDISTOMP 2.0.5. The USB readback matched the published file. The author confirmed playing it and checking saved patches after restarting the pedal.

## Version 1.00 · Load

This version on a real MS-70CDR with MIDISTOMP 2.0.5, 28 December 2026, average alone in a patch: 9.1 % DLY 1 and DLY 2, 10.6 % PIPE4,
12.2 % PIPE6, 15.0 to 15.5 % chorus, flanger and both reverbs, 0.3 % when off. Second in a chain of three: up to 16.5 %. Longest single
block 24.5 % with the knobs still, 35.9 % while TIME is turned over MIDI. The same reading gives Ferric 6.1 %. Declared cost: 160 of 225.
