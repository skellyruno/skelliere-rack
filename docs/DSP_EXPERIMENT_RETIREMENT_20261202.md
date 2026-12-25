# DSP experiment retirement — 2026-12-02

Baseline: `7acc361fd9805e2d4e0c0ee2294d00c84322003f` (draft PR #5).

## Decision

Remove the four obsolete rack build switches and their rejected alternate implementations. Preserve existing module IDs, factory presets, parameter/state mapping, latency and approved UI. Keep the already-shipping shared Skellay epoch history. Keep only the Exciter's quiet-signal antiderivative precision improvement from Analog Audition; do not promote the full adaptive guard or other changes. Historical alternatives are recoverable at the baseline commit. The separate shared SkellCore room library and its independent tests remain, but are not selectable by the release rack.

## Measured audio comparison

Eight original dry vocal excerpts (three seconds each, highest-energy selection, original levels, resampled to 48 kHz), stereo, 257-sample blocks, actual portable rack DSP, latency-aligned. Twelve affected module types (nine Analog Audition modules, two reverb paths and Dope), default and stress settings: 192 A/B pairs, 384 output renders. All samples finite. Raw dry/processed audio is private and not included in Git. This is an objective audio comparison, not a listening preference or full-song/DAW test.

| Experiment | Observed result | Release decision |
|---|---|---|
| Hybrid Room | Default wet changes; stress level-matched residual can exceed baseline-render energy (+3.40 dB), not proof of a superior tail. | Keep production FDN. |
| Analog Audition | Multiple audible deviations, including Doubler stress +0.61 to +1.53 dB RMS, Flang stress -1.48 to -0.82 dB RMS; isolated Exciter changes near null. | Retire the bundle. |
| Corrected Dope | Default +2.56 to +3.16 dB RMS; stress up to +9.09 dB; default peak up to 1.361 FS. | Reject; preserve production Dope. |
| Native Delay Epoch | Actual shipping Skellay versus conventional vector history: matching output hashes at 32/44.1/48/96/192 kHz, no instrumented callback allocations; isolated worst reset 2844.84 vs 0.89 microseconds at 192 kHz. | Keep already-shipping epoch history, retire redundant optional owner-source switch. |

The optional older owner-only Delay source cache did not match its pinned CPP hash, so the exact historical owner build was not independently rerun. Its separate shared-storage path is unchanged. The epoch measurements above are for the current shared Skellay implementation; they are not whole-rack real-time latency guarantees.

Exciter full adaptive guard lowered two folded harmonics at 48 kHz by 1.89 and 9.64 dB; the synthetic processing loop also became substantially more expensive, and vocal A/B did not establish a meaningful benefit. Reject the guard for release. Retain only the stable quiet-region polynomial for log(cosh(x))-x²/2. Independent long-double numerical integration over 1450 intervals: mean absolute residual error 2.50356e-13 -> 2.46457e-17. No added filter state, algorithmic delay or parameter changes.

## Post-cleanup regression

Repeat all 192 pairs with the release implementation: 176 are sample-for-sample identical to the baseline, and the remaining 16 are exclusively Exciter cases (maximum absolute sample error 1.862645149230957e-9). All finite. Color hot-path checks: 36 cases, 4,655,736 bit-identical frames; opto: 12 cases, 3,088,400 bit-identical frames. Production FET, hybrid rack reverb and storage tests pass. Full `sh tests/run_tests.sh` exits 0. Six targeted ASan/UBSan executables (advanced color/space, FET, color hot path, opto hot path, rack reverb and epoch storage) exit 0 with no reported sanitizer errors. The archived source checkpoint contains the discarded code and tests; no private vocals are committed.

Release gates remain open: exact candidate Windows/pluginval CI, physical FL Studio session and preset validation, sustained CPU and latency on actual hardware, independent matched-level listening and license audit. A successful portable audit does not clear these gates.
