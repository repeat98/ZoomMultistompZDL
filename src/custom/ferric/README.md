# Ferric

A three-head tape echo for the Zoom MS-70CDR by Jannik Aßfalg, voiced after UA's Galaxy Tape Echo (by measuring its
audio output only; no code or data of the plugin is used, and UA has no part in it). The first six knobs follow Zoom's own TapeEcho3.
Delay group, ID 8/441, version 1.02.

| Knob | Range | |
| --- | --- | --- |
| F.B | 0-100 | Repeats. With one head they build up by themselves from about 70, with several from about 75 to 85 |
| MIX | 0-100 | Full dry up to 50, echo only at 100 |
| TIME | 10-1000 ms | Used while SYNC is off; glides like a tape motor |
| RecLv | 0-100 | Level onto the tape; 50 is Galaxy's Input 5 |
| SYNC | off, 1/16 to 1/4 x8 | Follows tap tempo, same steps as TapeEcho3. A note longer than about 4 s plays at half its length: at 120 BPM that is x8, at 60 BPM x4 and up |
| P-Amp | off, on | Warm preamp on dry and echo |
| WOW | 0-100 | 50 is Galaxy's; the rate follows the tape speed |
| AGE | 0-100 | 0, 50, 100 are Galaxy's New, Used, Old |
| HEADS | 1, 2, 3, 1+2, 2+3, 1+3, 1+2+3 | Spaced 1 : 1.89 : 2.735. The first playing head lands on TIME or SYNC, as Galaxy's Sync does. A head beyond the 4 s of tape is silent |

The echo is mono: it takes the sum of left and right and plays the same on both sides. The dry signal stays stereo.
Switching the effect off lets the repeats ring out. It does not stop repeats that build up: turn F.B or MIX down for that.

Built with [Ziddle](https://berbasoft.com/ziddle/)'s C effect SDK (release 1796941187, 0BSD), not with this repository's
linker. It needs TI cl6x 8.5 and your own copy of Zoom's 2.10 updater, and takes about 10 minutes:

    python3 tables.py
    ziddle effect compile ferric.c Ferric.ZDL --model ms-70cdr --firmware MS-70CDR_v2.10_Mac_E.zip

Check: `python3 check.py ZIDDLE/crates/4-make/effect-contract/include` (needs numpy).
Picture: `python3 picture.py Ferric pic.pbm`, then `ziddle effect icon pic.pbm` into `ferric_picture.h`.

## Against Galaxy at 44.1 kHz (same settings, both at centre)

First echo within 1 dB up to 6 kHz at most settings (1.9 dB at the slowest speed), 2.4 dB at 8 kHz; repeats within
0.2 dB each; compression within 0.8 dB; wow the same rate and within 1 cent; several heads' echo tails within 4 dB.
Known differences: at the slowest speed 4 dB more at 10-12 kHz, runaway settles at 550 Hz (Galaxy 420), hiss 3-4 dB
higher (at -121 dBFS or lower), Galaxy's level loss on old, slow tape (up to 3 dB) is left out, no spring reverb.

## Version 1.02

Ferric now reserves 66 DSP units per slot, down from 70. The gain targets update when the relevant knobs change. The motor, tempo and gain ramps keep running.

Check the load in your patch before playing live. The patch budget alone cannot guarantee uninterrupted audio.

The control layout and defaults are unchanged. The compiled A/B renders matched 1.00 sample for sample in the tested settings. On 29 December 2026 the effect ran in a chain on an MS-70CDR with MIDISTOMP 2.0.5. The USB readback matched the published file. The author confirmed playing it and checking saved patches after restarting the pedal.

## Version 1.00 · On a real MS-70CDR (MIDISTOMP 2.0.5, 28 Dec 2026)

Measured on this exact 1.00 file, except the longest block with all knobs up (version 0.20, same sound code).

| | Ferric | TapeEcho3 |
| --- | --- | --- |
| Average DSP load, defaults | 6.1 % (6.9 % with three heads) | 10.5 % |
| Longest single block | 11.0 % with three heads (10.6 % all knobs up) | 15.9 % |
| Late audio blocks | 0 | 0 |

- Declared cost: Ferric 70, TapeEcho3 43, of the 225 a patch may add up to.
- Heads: 200.2 / 378.2 / 547.2 ms measured for 200 / 378 / 547 ms.
- Tone of the first repeat matches the Mac build within 0.1 dB, 100 Hz to 8 kHz, at AGE 0, 50 and 100.

- SYNC 1/8 and 1/4 on a USB MIDI clock at 60, 90 and 140 BPM: within 0.3 ms.
- Tapping the tempo with the footswitch moves the echo; a saved patch came back with every knob after a power cycle.
- Every knob end to end while playing: no dropout, 2 late blocks in 15 seconds.
- In one patch with SweepFlt, Gloaming and FLNGR-21: 51 % on average, 57 % with heavy settings, now and then a late block.

Not tested on a pedal: Zoom's 2.10 without MIDISTOMP, and the MS-50G and MS-60B.
