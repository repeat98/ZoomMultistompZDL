# Custom Effect Layout

This folder is for original effects that are not source-equivalent Airwindows
ports. They still use the same ZDL linker, safe DSP rules, and hardware-test
expectations as [../airwindows/](../airwindows/).

Current custom effects:

| Effect | Notes |
|---|---|
| [ott/](ott/) | OTT-style 3-band upward/downward compressor with `DryWet`, `Time`, `Output`, and `SplitFrq`. Not an Ableton port. |
| [ferric/](ferric/) | Ferric, a three-head tape echo with wow, tape age, note-value sync and nine knobs. Built with Ziddle's C effect SDK instead of this repository's linker. |
| [sweepflt/](sweepflt/) | SweepFlt, an auto filter with envelope, tap-synced LFO and drive. Built with Ziddle's SDK too. |
| [gloaming/](gloaming/) | Gloaming, a modulated 1970s-style reverb with four modes and synced pre-delay. Built with Ziddle's SDK too. |
| [flngr21/](flngr21/) | FLNGR-21, a BBD flanger and double tracker voiced after the Dynacord TAM-21. Built with Ziddle's SDK too. |
| [tres/](tres/) | T-Res, two cross-coupled ladder filters inside a stereo delay network, with eight programs. Built with Ziddle's SDK too. |

Before adding a new custom effect, read
[../../docs/SAFE-DSP-RULES.md](../../docs/SAFE-DSP-RULES.md). Keep the first
build helper-free, avoid large `.fardata`, and document any product-inspired
behavior as an approximation unless it is truly source-compatible.
