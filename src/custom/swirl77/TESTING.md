# Swirl77 0.10

## Software

SWIRL77.ZDL, 13,396 bytes, SHA-256 `86af9c43d8a4244907395a665ff5636506b12a1d509f6585dbe962005bd8e9a2`. Delay 948, cost 41. Ziddle 1796941187 with TI cl6x 8.5.0.LTS. A clean compile matched the file read back from the pedal. The earlier listening build differs in one byte for the DSP reservation. Automated knob and bypass renders matched byte for byte.

| Check | Observation |
|---|---|
| Ziddle compiler | Lifecycle passed at both simulated addresses. 3,449 cycles worst observed callback, 2,685 settled, 544 object data bytes, 132 stack bytes on observed paths. Interrupt headroom remains unverified. |
| File and loader | Ziddle effect check passed. The stock-code checker found no stock code. Delay 948, three parameters, no companion imports. |
| ID | The general registry script stops because Taffy uses manifest_pedal.json. A separate comparison found no duplicate among 52 source manifests, 35 Modwerk listings, 849 local files or the external registry. A particular pedal may contain other private effects. |
| C entry tests | Both 8- and 16-frame processing passed. Silence, stereo independence, channel symmetry, bypass and return with the sweep running, LEVEL endpoints, control changes, decay after a burst and movement of the two notches at noon. |
| Full-range stress | All 202 RATE and COLOR settings completed two cycles at LEVEL 100, including a second run with undefined behavior checks enabled. Over 141,516,464 frames, peak 6.64 full scale under deliberate overload and residual below 1e-9 after two seconds of silence. Leave headroom. There is no output limiter. |
| Audio | Rendered the same mono pad, dub sequence, drum and string loops through both compiled effects. No peak over full scale. Swirl77 matched the host renderer within 0.000004 full scale on these inputs. Applied one constant gain per clip for listening only. All audio stays local. |
| Measured sweeps | See comparison.csv and the method in README.md. Both effects rendered in Ziddle, compared against published calibration data. |

## On the MS-70CDR, 29 December 2026

Jannik Aßfalg tested the release file on an original MS-70CDR running MIDISTOMP 2.0.5 on Zoom 2.10 at 300 MHz. After a backup, the USB file service installed the file. The readback matched the SHA-256 above. The pedal ran it alone and alongside three other effects. The saved patch was read back with all four effect IDs, enabled states and knob values intact. The DSP bypass mask was clear. The author played all four and reported that they sounded good.

The effect used 4.9% CPU alone and 5.6% in the four-effect patch at RATE 35, COLOR DOWN, LEVEL 41. The allocation of 41 DSP units is based on callback peaks calibrated against ten stock effects. It is a patch reservation. CPU figures come from the pedal’s timing meter, in blocks of eight samples at 44.1 kHz.

The tested order was Fall910, Dusk24 in Echo, Swirl77 and Tide23 in Verb. The meter averaged 62.04% total CPU across six readings and counted no new late blocks across 30 windows of 4,096 blocks. All four reserve 295 of 300 units together. On stock 2.10 the budget is 225, so use fewer effects. A different order with both reverbs active reached 77.6% CPU and flagged a late block. Rapid USB polling also produced late blocks on the starting patch.

Power-cycle recall, exhaustive physical control and footswitch tests, other pedals and unmodified Zoom firmware remain unverified. No reference hardware was used for a direct listening comparison.
