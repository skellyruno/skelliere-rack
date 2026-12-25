# Simplified effect panels, measured vocal dynamics and EQ response — 2026-11-30

Base b9608fa: all four exact Windows CI workflows green. 21-slot rack preserved.

- Removed Crypt numbers from occupied effect panel engravings; empty slots, navigation and accessibility retain identity. Compact monitor label identifies the selected slot.
- Right-click effect: Bypass/Enable, Replace, Duplicate, Mix & Gain, Monitor, Settings, Remove. Nested Settings retains solo, move, copy, paste, reset and module presets. Monitor offers Levels, Dynamics, Off.
- Level view: input/output window RMS and sample peak, stereo correlation. Dynamics view: net RMS change, output crest factor and last-block gain reduction when supported; RMS and GR are distinct measurements. Not LUFS or oversampled true peak.
- Added separate zero-added-latency Vocal Comp with linked peak/RMS detector, soft knee, filtered internal detector, adaptive release memory and smoothed parameters. Three presets. Appended type ID 54; old FET/opto algorithms and factory recipes unchanged, no new parameter banks. Sidechain HP is internal, not external routing.
- RubyQ graph uses identical coefficients to the actual DSP. Existing filter math retained.

## Local verification
Reused checksum-verified SKELLY_QUICK4_OFFLINE_KIT_2026-11-26; recovered exact source and prior Windows captures. Prior local build cache unavailable. Initial parallel native build hit container memory limit; resumed completed objects serially, successfully built JUCE processor/editor. Native Quick4 run at 1 MiB stack passed, inspected actual panel/menu/monitor images, adjusted monitor identifier and negative-zero formatting, rebuilt and recaptured. Final inventory: 41 PNGs, six manifest scenes and 34 interaction captures. RubyQ graph changed 2593 pixels under control changes, stable at idle. Portable full suite and six-rate compressor/RubyQ ASan/UBSan passed. 128 randomized 21-slot chains: zero pre-guard overs, zero nearly silent, maximum sample peak 0.10131 in bounded test. Recording calibration: 21 quiet gain-only pairs and 21 hot headroom renders passed. Compressor 3:1 test at 32–192 kHz: 6.02 dB input rise -> 1.993 dB output, steady GR 6.311–6.358 dB, exact block invariance 1/257/1024, bypass and unity identity. RubyQ 168 measured/predicted comparisons within 0.02 dB.

## Audio experiment
Offline-only SKELL_TRY_VOCAL_COMP=1 substitutes Vocal Comp for Program Opto with same real-unit controls. 42 full-chain renders: 7 main recipes x 3 archived vocal excerpts x 2 engines. Old mean -10.342 LUFS; new -10.352 LUFS; new worst estimated true peak -1.282 dBTP. Mean crest 12.662 -> 12.672 dB. Average residual -39.984 dB. This establishes near-equivalence at these settings, not perceptual superiority, not beat-context listening approval. No factory substitution, no private audio committed. The user's FL Studio sound complaint remains unresolved; same-take reference plus instrumental not available for controlled mix validation.

## Remaining
Exact new Windows VST3 CI, physical FL Studio listening, sustained high-rate multi-instance profiling, external sidechain routing, deeper compressor character comparisons, broader EQ design, spectrum and loudness metering. No merge or release until verified.
