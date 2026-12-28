# Swirl77 0.10

## Software

SWIRL77.ZDL, 13,396 bytes, SHA-256 `03e78b5cb18270cdca15b4d27f569c678673a46207cc7a7238a2efba3c4ce772`. MS-70CDR 2.10 target, Ziddle 1796941187 and TI cl6x 8.5.0.LTS. Declared patch cost 50 is provisional. A second compilation using only the two source inputs in a clean folder produced a byte-identical file.

| Check | Observation |
|---|---|
| Ziddle compiler | Lifecycle passed at both simulated addresses. 3,449 cycles worst observed callback, 2,685 settled, 544 object data bytes, 132 stack bytes on observed paths. Interrupt headroom remains unverified. |
| File and loader | Ziddle effect check passed. The stock-code checker found no stock code. Delay 948, three parameters, no companion imports. |
| ID | The general registry script stops because Taffy uses manifest_pedal.json. A separate comparison found no duplicate among 52 source manifests, 35 Modwerk listings, 849 local files or the external registry. A particular pedal may contain other private effects. |
| C entry tests | Both 8- and 16-frame processing passed. Silence, stereo independence, channel symmetry, bypass and return with the sweep running, LEVEL endpoints, control changes, decay after a burst and movement of the two notches at noon. |
| Full-range stress | All 202 RATE and COLOR settings completed two cycles at LEVEL 100, including a second run with undefined behavior checks enabled. Over 141,516,464 frames, peak 6.64 full scale under deliberate overload and residual below 1e-9 after two seconds of silence. Leave headroom. There is no output limiter. |
| Audio | Rendered the same mono pad, dub sequence, drum and string loops through both compiled effects. No peak over full scale. Swirl77 matched the host renderer within 0.000004 full scale on these inputs. Applied one constant gain per clip for listening only. All audio stays local. |
| Measured sweeps | See comparison.csv and the method in README.md. Both effects rendered in Ziddle, compared against published calibration data. |

## Physical pedal

Not tested. No install or writes. Before release, back up the pedal and verify the file identity and available patch resources. Confirm the three controls, bypass and re-enable, channel isolation, noise on sustained and fading notes, transition clicks, headroom at both COLOR positions and operation with other effects. Check DSP load during control changes. Save, recall and verify after power cycling. Hardware evaluation and release remain separate from the software listening test.
