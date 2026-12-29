# Fall910 0.20

FALL910.ZDL, 18,552 bytes, SHA-256 `1354d338b012ccfb0149d358aab729be3cf1090fe7d209891deb0807f06f3707`. Delay 925, cost 85. Ziddle 1796941187 with TI cl6x 8.5.0.LTS. A clean compile matched the file read back from the pedal. The earlier listening build differs in one byte for the DSP reservation. Automated knob and bypass renders matched byte for byte.

## Reference listening

Reference A was the locally installed Eventide H910 Harmonizer Single 3.11.0 Audio Unit at 44.1 kHz with the converters on. B was Fall910 0.20. Six manual settings also used 0.10 as C. A received the average of both input channels, with the left wet output centered. Fall910 keeps the dry path stereo, so subtracting that same dry input isolated its mono return. These tests target a single voice. The plug-in can also produce independent stereo motion.

Offline comparisons used five private excerpts. Each mix added the return at 80% to the same dry source. The player matched K-weighted gated loudness separately for wet and mixed playback with no time alignment. All audio stays local. The plug-in is optional and is never needed to run the effect or the tests.

### Bench measurements

Synthetic comparisons used the C host and the Audio Unit with matching controls. Times include each processor's latency. The 0.10 comparison used the same reference runs. Repeat values describe the second return relative to the first.

| Measurement | Single AU | 0.20 | 0.10 |
|---|---:|---:|---:|
| Unison wet peak, DELAY 0 | 24.24 ms | 24.24 ms | 46.03 ms |
| Unison wet peak, DELAY 30 | 54.78 ms | 54.76 ms | 76.60 ms |
| Unison wet peak, DELAY 60 | 84.33 ms | 84.29 ms | 107.17 ms |
| FDBK 50 | −2.57 dB | −2.57 dB | −7.08 dB |
| FDBK 68 | +0.11 dB | +0.11 dB | −4.41 dB |
| 12 kHz relative to 1 kHz | −9.07 dB | −9.10 dB | −0.45 dB |
| Delay Only at nominal 105 ms | 107.30 ms | 107.30 ms | — |
| A-F first sidebands vs carrier at 62 | −7.44 dB | −7.44 dB | — |
| Env 50 at 0.10 peak | 1196.4 Hz | 1197.3 Hz | — |

- Peak times used a fresh instance, an impulse after half a second, unity pitch and zero feedback. All 16 fixed delay peaks fell within one sample of the reference. In pitch modes, the latency changes with the read position.
- Feedback used a tapered 30 ms, 517 Hz burst at 0.10 peak, unity pitch and DELAY 60. The energy comparison used 68 ms windows around returns. Both units crossed from loss to gain between 67 and 68 on this burst. High feedback and louder inputs can sound different due to the soft limiter.
- Tone used one-second sine steps at 0.22 peak, unison, zero feedback, DELAY 0 and DRIVE 40. Measured RMS over 19,500 settled samples. Maximum difference in relative magnitude across 13 frequencies from 20 Hz through 12 kHz was about 0.21 dB. The dominant peaks for a 517 Hz input at ten ratios from 0.50 to 2.00 were within 0.5 Hz. This does not measure splice texture.
- A-F used a 1001 Hz sine at 0.10 peak. The average amplitude of the first sidebands around 851 and 1151 Hz relative to the carrier was within 0.03 dB of the plug-in across five depths. Env used a second per input level at RATIO 2.00 and AMT 50. Median instantaneous frequency over settled 10 ms windows came within 5.3 Hz across ten steps. The simpler spectral peak checks in check.py use separate fresh instances.
- On the 14 excerpts the unadjusted wet RMS difference stayed under 0.7 dB. Comparing the shape of the wet level in 10 ms windows, unison echoes followed the reference most closely. A sustained sequence detuned to 0.9959 showed the largest difference. The motion of a slow beat depends on the evolving phase. A level match alone does not establish an exact sonic match.

## Build and playback checks

| Check | Observation |
|---|---|
| Loader | The emulated MS-70CDR 2.10 loader admitted the file using the Main.bin member of the official Mac ZIP. 15,816 bytes remained in a 30,720 byte arena. Ziddle file and stock-code checks passed. |
| Lifecycle | Both load addresses passed. Worst observed callback 7,235 cycles, settled 5,525. Object data 624 bytes and observed stack depth 156 bytes. Compiler advisories on loop scheduling. Worst-case interrupt headroom remains unknown. |
| Controls | Checked all four labels and 16 TIME values. Default compiler probes leave TIME and AMT inactive in Man. Separate renders cover both. C host passed 8 and 16 frame routing, anti-phase cancellation, silence, bypass tails, all nine controls and edits with and without address and undefined behavior sanitizers. |
| Switches | A compiled 50,400-frame render matched the C host exactly through 18 events including all four modes, time changes, high feedback, bypass and re-engagement. Ziddle rounds seconds to a sample before advancing to a block boundary. Rounding up instead moved bypass by eight frames and gave 0.0103 FS error. The control test keeps this as a negative case. |
| Listening | At 44.1 kHz, all 14 ZDL renders agreed with the C host within 1e-6 FS. Both mix and wet comparisons stayed within 0.13 LU of their respective targets. The separate WebAssembly audition matched the desktop DSP sample for sample on five source excerpts before monitor gain. |
| Stress | 370 runs, 146,866,320 frames with maximum feedback and return. NaN-filled delay memory, hot input, all 151 coarse ratios, 16 fixed times, 101 AMT settings in each automatic mode and a rapid-edit run. Bypass after three seconds. The last second of each run was silent. Maximum summed output under overload reached 2.0 FS. Leave headroom. |
| Identity | The general registry script has a separate Taffy name mismatch. Independent header checks found no conflict among the registry entries, 52 source manifests, 35 Modwerk listings and 849 local effects. Private effects may differ. |

## On the MS-70CDR, 29 December 2026

Jannik Aßfalg tested the release file on an original MS-70CDR running MIDISTOMP 2.0.5 on Zoom 2.10 at 300 MHz. After a backup, the USB file service installed the file. The readback matched the SHA-256 above. The pedal ran it alone and alongside three other effects. The saved patch was read back with all four effect IDs, enabled states and knob values intact. The DSP bypass mask was clear. The author played all four and reported that they sounded good.

The effect used 10.1% CPU alone and 11.3% in the four-effect patch at Man, RATIO 0.97, FDBK 44, RTN 32. The allocation of 85 DSP units is based on callback peaks calibrated against ten stock effects. It is a patch reservation. CPU figures come from the pedal’s timing meter, in blocks of eight samples at 44.1 kHz.

The tested order was Fall910, Dusk24 in Echo, Swirl77 and Tide23 in Verb. The meter averaged 62.04% total CPU across six readings and counted no new late blocks across 30 windows of 4,096 blocks. All four reserve 295 of 300 units together. On stock 2.10 the budget is 225, so use fewer effects. A different order with both reverbs active reached 77.6% CPU and flagged a late block. Rapid USB polling also produced late blocks on the starting patch.

Delay, A-F and Env also ran in this patch for five measured windows each without an increase in late blocks.

Power-cycle recall, exhaustive physical control and footswitch tests, other pedals and unmodified Zoom firmware remain unverified. No reference hardware was used for a direct listening comparison.
