# SweepFlt

A stereo sweeping filter for the Zoom MS-70CDR by Jannik Aßfalg, inspired by the auto filter in Ableton Live (from its
public manual only; no code or data of it is used, and Ableton has no part in it). It has never been compared with that
device. Its target is `ref.c`, an exact model written for this effect. Delay group, ID 8/442, version 1.02.

| Knob | Range | Default | |
| --- | --- | --- | --- |
| FREQ | 27.5 Hz to 18 kHz | 880 Hz | One step is one semitone; the last two steps, 18.8k and 19.9k, both play 18 kHz |
| RESO | 0-100 | 35 | Limits itself on loud notes, but quiet notes and hiss at the cutoff get up to 28 dB louder at 100 (up to 37 dB with DRIVE at 100). It never oscillates by itself |
| TYPE | GRIT, LADR, LP24 ... | LP24 | GRIT: rough 12 dB low-pass. LADR: ladder, loses more bass with RESO than the others. Then low, band, high, notch and back to low at 24 dB, with three steps between each pair (`LB50` = halfway from low to band), then the same at 12 dB (small letters) |
| ENV | -100 to +100 | +35 | How far the input's level moves the cutoff |
| LFO | 0-100 | 20 | 4 octaves each way at 100 |
| RATE | 0.05-20 Hz, then 1/16 to 1/4 x8 | 1/4 x4 | The notes follow tap tempo, the same 15 as Ferric. The LFO never jumps when RATE or the tempo changes |
| DRIVE | 0-100 | 40 | Up to 24 dB into soft clipping; adds nothing at 0 (GRIT still distorts when RESO is up) |
| DECAY | 0-100 | 40 | Follower release 10 ms to 3 s; the attack goes with it, 0.5 to 86 ms |
| SHAPE | SINE TRI UP DOWN SQR S&H, each also `W` | SINE | W: the right side runs half a turn away (S&H: its own steps) |

Stereo in and out; the envelope follows the louder side and moves both. Only the W shapes make a mono sound stereo. The
output is the filtered sound alone, there is no dry/wet knob. Switching off cuts straight to dry with no tail, and the
LFO keeps time while off. Band and high are much quieter than bypass on bass-heavy sounds.

Built with [Ziddle](https://berbasoft.com/ziddle/)'s C effect SDK (release 1796941187, 0BSD), not with this repository's
linker. It needs TI cl6x 8.5 and your own copy of Zoom's 2.10 updater, and takes about 5 minutes:

    ziddle effect compile sweepflt.c SWEEPFLT.ZDL --model ms-70cdr --firmware MS-70CDR_v2.10_Mac_E.zip

Check: `python3 check.py ZIDDLE/crates/4-make/effect-contract/include` (needs numpy, scipy, soundfile; about 90 seconds).
Picture: `python3 picture.py SweepFlt pic.pbm`, then `ziddle effect icon pic.pbm` into `sweepflt_picture.h`.

## Known limits

- With the filter wide open and DRIVE at 100, loud single notes above 5 kHz alias (-33 dB at 5 kHz, -26 dB at 7 kHz, for
  -6 dBFS in). At DRIVE 50 it is -64 dB or better there.
- At DRIVE 0 a full-scale sine still gets 2.75 % distortion from the output ceiling; at -3 dBFS it is 0.02 %.

## Version 1.02

SweepFlt now reserves 86 DSP units per slot, down from 90. Once a whole block of control ramps has settled, the next block can reuse those values. Tempo, the envelope and both filters keep moving.

Check the load in your patch before playing live. The patch budget alone cannot guarantee uninterrupted audio.

The control layout and defaults are unchanged. The compiled A/B renders matched 1.00 sample for sample in the tested settings. On 29 December 2026 the effect ran in a chain on an MS-70CDR with MIDISTOMP 2.0.5. The USB readback matched the published file. The author confirmed playing it and checking saved patches after restarting the pedal.

## Version 1.00 · On a real MS-70CDR (MIDISTOMP 2.0.5, 28 Dec 2026)

Measured on this exact 1.00 file unless a line says otherwise.

| | SweepFlt | TapeEcho3 |
| --- | --- | --- |
| Average DSP load, defaults | 8.9 % (7.5 % with RATE in Hz) | 10.5 % |
| Longest single block | 15.0 % | 14.7 % |

- Tone against the Mac build, 60 Hz to 12 kHz at a fixed cutoff, GRIT, LADR, LP24, BP24, HP24, NT24 and LP12: within 0.2 dB.
- LFO on a USB MIDI clock at 120 BPM: 0.500 s for 1/4, 0.250 s for 1/8.
- Every knob end to end while playing: no dropout, no late block.
- **Unexplained:** the first three load readings after one restart were wrong, the third with single blocks up to 97 % and 18 late
  blocks over two of them. More than 15 readings since were steady with none, also right after another
  restart.
- In one patch with the other three of Ferric, SweepFlt, Gloaming and FLNGR-21: 51 % on average at the defaults, 57 % with heavy
  settings, single blocks up to 87 %, and now and then a late audio block. Effects cost about twice as much in a chain as alone.
- A saved patch came back with every knob after a power cycle.

Not tested on a pedal: tapping the tempo with the footswitch, the sound in a chain,
Zoom's 2.10 without MIDISTOMP, and the MS-50G and MS-60B.
