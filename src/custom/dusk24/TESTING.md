# Dusk24 0.10

DUSK24.ZDL, 18,520 bytes, SHA-256 `e5b4d1fd4d2182223a12370662590d5aa941833b60c49605f2d9d61e08ad8379`. Delay 924, cost 80. Ziddle 1796941187 with TI cl6x 8.5.0.LTS. A clean compile matched the file read back from the pedal. The earlier listening build differs in one byte for the DSP reservation. Automated knob and bypass renders matched byte for byte.

## Software evidence

| Check | Observation |
|---|---|
| Build | Ziddle certified the lifecycle at both addresses. Worst observed callback 6,776 cycles, settled 5,115. Object data 720 bytes. Observed stack depth 220 bytes. Actual interrupt headroom is unknown. File and stock-code checks passed. |
| Range and routing | Both 8- and 16-frame desktop checks passed with and without address and undefined behavior sanitizers. Tested stereo dry, anti-phase cancellation, bypass tails, mode changes, all 16 patterns and comb spacing. |
| Echo | Ziddle's default Long setting did not exercise TIME. Separate tests verified Echo spacing at 1, 53, 127 and 255 ms. A compiled 127 ms echo matched the desktop within 1e-6 FS. |
| Listening | Five local dub excerpts. The compiled effect matched the desktop within 1e-6 FS on a chord stab and a clap. No samples are included. |
| Decay | Seven independent bursts of third-octave pink noise at 500 Hz, two seconds per burst, followed by seven seconds of silence. Room 4, feedback and return at 100, both cuts at 0, balance 25, motion 50. Fit the average band energy from −5 to −35 dB, extrapolated to 60 dB. Long measured 3.54 s, Medium 1.23 s. The published 3.5 s maximum guided tuning. |
| Frequency | One stereo pair, no feedback, stepped sines at 0.5 peak full scale. At the sampled points the response relative to 1 kHz was within 1 dB through 6 kHz, about −3.2 dB at 7 kHz. Maximum bass cut removed 9.7 dB at 20 Hz and treble cut removed 9.4 dB at 7 kHz. |
| Stress | 419,097,344 frames across all 101 MOVE settings in both reverbs and all 256 TIME positions in Echo at maximum feedback. Delay memory started filled with NaNs. All runs decayed below 1e-5 FS by the last second of silence. Peak reached 3.06 times full scale under deliberate overload. There is no output limiter. |
| ID | The general registry script has an existing Taffy manifest-name issue. Independent header check found no conflict in the registry, 52 source manifests, 35 Modwerk listings or 849 local effects. Private effects may differ. |

## On the MS-70CDR, 29 December 2026

Jannik Aßfalg tested the release file on an original MS-70CDR running MIDISTOMP 2.0.5 on Zoom 2.10 at 300 MHz. After a backup, the USB file service installed the file. The readback matched the SHA-256 above. The pedal ran it alone and alongside three other effects. The saved patch was read back with all four effect IDs, enabled states and knob values intact. The DSP bypass mask was clear. The author played all four and reported that they sounded good.

The effect used 9.5% CPU alone in Long mode and 9.4% in the four-effect patch at Rpt4, Echo, TIME 217, FDBK 53, RTN 24. The allocation of 80 DSP units is based on callback peaks calibrated against ten stock effects. It is a patch reservation. CPU figures come from the pedal’s timing meter, in blocks of eight samples at 44.1 kHz.

The tested order was Fall910, Dusk24 in Echo, Swirl77 and Tide23 in Verb. The meter averaged 62.04% total CPU across six readings and counted no new late blocks across 30 windows of 4,096 blocks. All four reserve 295 of 300 units together. On stock 2.10 the budget is 225, so use fewer effects. A different order with both reverbs active reached 77.6% CPU and flagged a late block. Rapid USB polling also produced late blocks on the starting patch.

Power-cycle recall, exhaustive physical control and footswitch tests, other pedals and unmodified Zoom firmware remain unverified. No reference hardware was used for a direct listening comparison.
