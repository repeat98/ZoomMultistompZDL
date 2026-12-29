# Tide23 0.10 test record

TIDE23.ZDL, 19,032 bytes, SHA-256 `5aad1bd060082970b596ab7ec422402a6b151e9bd522165585a3344275406370`. Delay 949, cost 89. Ziddle 1796941187 with TI cl6x 8.5.0.LTS. A clean compile matched the file read back from the pedal. The earlier listening build differs in one byte for the DSP reservation. Automated knob and bypass renders matched byte for byte.

## Software evidence

| Check | Observation |
|---|---|
| SDK entry | The 8- and 16-frame runs passed with and without address and undefined behavior sanitizers. These cover silence, cancellation of an anti-phase send, stereo dry identity, L/R input exchange, zero RTN, all eight mode and range combinations, the fine control endpoints, bypass, tap resets and modulation. |
| Timing | With modulation and feedback off, Echo peaks were 50.14, 100.09, 202.31 and 404.47 ms at DELAY 0. Verb peaks were 15.62, 31.04, 100.09 and 125.08 ms on the right, then 40.70, 81.11, 261.90 and 327.30 ms on the left. These include the filter delay. |
| Frequency | Across 11 points from 50 Hz through 4 kHz, mean absolute differences from the approximate factory plots were 0.17 and 0.24 dB at the higher level and 0.60 and 0.63 dB at the lower level for short and long Echo. The comparison file extends to 5 kHz. These are calibration results. |
| Stress | Two runs of 104,428,800 frames each, including one with address and undefined behavior sanitizers. All 32 combinations passed with the delay pool initially filled with NaNs. They cover maximum return and feedback, drive extremes, clock wrap, modulation and sudden delay changes. Peak was 2.274 times full scale under deliberate overload. In the last second of silence, peak was 0.000738 FS or lower after 20 s for Verb and 0.000029 FS or lower after 120 s for Echo. There is no output limiter. |
| Listening | Five local dub inputs, each with a dry, static, modulated and isolated wet comparison. Constant gain per take for listening. The end stop adjustment at REGEN 100 left all five host renders and their depth-zero versions sample-identical. No private audio is distributed. |
| ID check | The general registry script stops on the existing Taffy manifest filename. A separate search found no matching ID among 52 source manifests, 35 Modwerk listings, 849 local effects or the external registry. A player's own effects may differ. |

## On the MS-70CDR, 29 December 2026

Jannik Aßfalg tested the release file on an original MS-70CDR running MIDISTOMP 2.0.5 on Zoom 2.10 at 300 MHz. After a backup, the USB file service installed the file. The readback matched the SHA-256 above. The pedal ran it alone and alongside three other effects. The saved patch was read back with all four effect IDs, enabled states and knob values intact. The DSP bypass mask was clear. The author played all four and reported that they sounded good.

The effect used 13.0% CPU alone and 14.3% in the four-effect patch at Verb, RANGE 100ms, REGEN 74, RTN 26, DEPTH 35. The allocation of 89 DSP units is based on callback peaks calibrated against ten stock effects. It is a patch reservation. CPU figures come from the pedal’s timing meter, in blocks of eight samples at 44.1 kHz.

The tested order was Fall910, Dusk24 in Echo, Swirl77 and Tide23 in Verb. The meter averaged 62.04% total CPU across six readings and counted no new late blocks across 30 windows of 4,096 blocks. All four reserve 295 of 300 units together. On stock 2.10 the budget is 225, so use fewer effects. A different order with both reverbs active reached 77.6% CPU and flagged a late block. Rapid USB polling also produced late blocks on the starting patch.

Power-cycle recall, exhaustive physical control and footswitch tests, other pedals and unmodified Zoom firmware remain unverified. No reference hardware was used for a direct listening comparison.
