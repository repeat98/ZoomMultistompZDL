# Tide23 0.10 test record

The listening build targets the original MS-70CDR on firmware 2.10. The compiler is TI cl6x 8.5.0.LTS with Ziddle 1796941187. Group 8, ID 949. The declared DSP cost of 110 is provisional.

## Software evidence

| Check | Observation |
|---|---|
| SDK entry | The 8- and 16-frame runs passed with and without address and undefined behavior sanitizers. These cover silence, cancellation of an anti-phase send, stereo dry identity, L/R input exchange, zero RTN, all eight mode and range combinations, the fine control endpoints, bypass, tap resets and modulation. |
| Timing | With modulation and feedback off, Echo peaks were 50.14, 100.09, 202.31 and 404.47 ms at DELAY 0. Verb peaks were 15.62, 31.04, 100.09 and 125.08 ms on the right, then 40.70, 81.11, 261.90 and 327.30 ms on the left. These include the filter delay. |
| Frequency | Across 11 points from 50 Hz through 4 kHz, mean absolute differences from the approximate factory plots were 0.17 and 0.24 dB at the higher level and 0.60 and 0.63 dB at the lower level for short and long Echo. The comparison file extends to 5 kHz. These are calibration results. |
| Stress | Two runs of 104,428,800 frames each, including one with address and undefined behavior sanitizers. All 32 combinations passed with the delay pool initially filled with NaNs. They cover maximum return and feedback, drive extremes, clock wrap, modulation and sudden delay changes. Peak was 2.274 times full scale under deliberate overload. In the last second of silence, peak was 0.000738 FS or lower after 20 s for Verb and 0.000029 FS or lower after 120 s for Echo. There is no output limiter. |
| Listening | Five local dub inputs, each with a dry, static, modulated and isolated wet comparison. Constant gain per take for listening. The end stop adjustment at REGEN 100 left all five host renders and their depth-zero versions sample-identical. No private audio is distributed. |
| ID check | The general registry script stops on the existing Taffy manifest filename. A separate search found no matching ID among 52 source manifests, 35 Modwerk listings, 849 local effects or the external registry. A player's own effects may differ. |

## Physical units

Neither a pedal nor a rack unit was available for this test. No pedal was written. The feedback matrix, tap selection, modulation law, companders and gain scaling still need direct comparison against hardware. The factory graphs cover single-pass frequency response.

Before release, back up the pedal, confirm that the ID and filename are free, and check the exact build on a physical MS-70CDR. Verify the panel and all three pages, mono input, dry stereo, the return on each channel, bypass tails, noise and clipping, especially at high REGEN and RTN. Change modes while audio is playing. Check transitions and DSP headroom in a busy patch, save and recall it, then repeat after a power cycle.
