# Dusk24 0.10

DUSK24.ZDL for MS-70CDR 2.10, 18,520 bytes. SHA-256 `4baae52bc86b07d4a9b75eee7ff98a88612b48b03f1d435a3bd2ab54e2faa696`. Ziddle 1796941187 and TI cl6x 8.5.0.LTS. Declared patch cost 110 is provisional.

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

## Physical units

No pedal was written or tested. No physical SST-282 was measured. Before release, verify identity, available patch resources, dry and wet stereo, motion, all three control pages, clicks during changes, bypass tails, high-feedback levels, saved settings and recall after power cycling. Check headroom in a full patch.
