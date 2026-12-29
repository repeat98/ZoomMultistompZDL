# FLNGR-21

A stereo BBD flanger and double tracker for the Zoom MS-70CDR by Jannik Aßfalg, voiced after the Dynacord TAM-21 through the
author's own circuit model. Dynacord has no part in it, and none of its code or data is used. Delay group, ID 8/444,
version 1.02. The file is `FLNGR21.ZDL`, because the pedal allows no hyphen in a file name.

| Knob | Range | |
| --- | --- | --- |
| RATE | 0-100 | 0.1 to 10 Hz, used while SYNC is off; 30 is 0.4 Hz |
| DEPTH | 0-100 | How far the triangle swoops |
| F.B | 0-100 | Regeneration. **From about 93 it howls by itself** in FL1 and DT2, at or above full scale even on a quiet patch, and goes on when you stop playing: turn your monitors down. FL2, DT1 and JET do so mostly when the sweep is still (DEPTH 0) |
| MIX | 0-100 | Dry and effect equal at 50, effect alone at 100 |
| MANU | 0-100 | Moves the resting point to longer delays, up to 56 ms (14 ms on SHRT) from about 88. In FL2, DT1 and JET only the left line gets longer; the right one stays at its shortest, about 2 ms |
| MODE | FL1, FL2, DT1, DT2, JET | Two flangers, two double trackers, and FL1 with the two lines moving against each other. FL1 and JET have the same effect on both sides; FL2, DT1 and DT2 are wide. DT2 plays the effect in opposite phase left and right: with a mono source it cancels completely when both outputs are summed to mono |
| SYNC | off, 1/16 to 1/4 x8 | One full sweep per note at the tapped tempo, same steps as TapeEcho3 |
| DELAY | LONG, SHRT, LNG+, SHR+ | Long or short line; + adds the effect instead of subtracting it. In DT2 the two sides always have opposite signs, and + swaps them |

Switching the effect off cuts it within 6 ms, with no tail. That also stops a howl; turning F.B down does too. At the
defaults it is about 1 to 2 dB louder than bypass, just below the howl up to 8 dB louder.

Built with [Ziddle](https://berbasoft.com/ziddle/)'s C effect SDK (release 1796941187, 0BSD), not with this repository's
linker. It needs TI cl6x 8.5 and your own copy of Zoom's 2.10 updater, and takes about 5 minutes:

    ziddle effect compile flngr21.c FLNGR21.ZDL --model ms-70cdr --firmware MS-70CDR_v2.10_Mac_E.zip

Check: `python3 check.py ZIDDLE/crates/4-make/effect-contract/include` (needs numpy and scipy).
Picture: `python3 picture.py pic.pbm`, then `ziddle effect icon pic.pbm` into `flngr21_picture.h`.

Against the circuit model at 44.1 kHz: wet response within 0.4 dB up to 10 kHz (1.1 dB brighter at 12 kHz), delay within
1 %, pitch swing within 1 %. The model's compander is replaced by a fixed gain, so some faint low harmonics are missing.
Whether a real unit adds or subtracts the effect, and whether its lines move together or apart, is not settled: that is what
LNG+ and JET are for.

## Version 1.02

FLNGR-21 now reserves 29 DSP units per slot, down from 30. Only the version and the reservation change. The flanger runs the same algorithm.

Check the load in your patch before playing live. The patch budget alone cannot guarantee uninterrupted audio.

The control layout and defaults are unchanged. The compiled A/B renders matched 1.00 sample for sample in the tested settings. On 29 December 2026 the effect ran in a chain on an MS-70CDR with MIDISTOMP 2.0.5. The USB readback matched the published file. The author confirmed playing it and checking saved patches after restarting the pedal.

## Version 1.00 · On a real MS-70CDR (MIDISTOMP 2.0.5, 28 Dec 2026)

Measured on this exact 1.00 file unless a line says otherwise.

| | FLNGR-21 | TapeEcho3 |
| --- | --- | --- |
| Average DSP load, defaults | 2.2 % (2.7 to 2.8 % in the other modes) | 10.5 % |
| Longest single block | 10.3 % | 14.7 % |

- Tone against the Mac build with the sweep still, 60 Hz to 12 kHz: 90 % of it within 0.7 dB, up to 5 dB off in the deepest notches.
- SYNC on a USB MIDI clock at 120 BPM: one sweep in 0.500 s for 1/4 and 1.000 s for 1/4 x2.
- Every knob end to end while playing, F.B up to 85: no dropout, 3 to 4 late blocks in 7 seconds (TapeEcho3: 1 to 2).
- In one patch with the other three of Ferric, SweepFlt, Gloaming and FLNGR-21: 51 % on average at the defaults, 57 % with heavy
  settings, single blocks up to 87 %, and now and then a late audio block. Effects cost about twice as much in a chain as alone.

Not tested on a pedal: a saved patch after a power cycle, tapping the tempo with the footswitch, the sound in a chain,
Zoom's 2.10 without MIDISTOMP, and the MS-50G and MS-60B.
