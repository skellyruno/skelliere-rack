# Stability audit — 2026-11-30

Base: local Skelliere-Expansion-Source.zip; public branch `fix/fl-studio-rack-workflow-20261128` at `af267246d7045950d79147db44310ae8bf8d6e0d`, draft PR #5.

## Changes and evidence
- Shared FDN history storage uses the existing per-slot arena. Logical reset invalidates history rather than clearing buffers in a callback. Original FDN reference output matched exactly across six sample rates, four dirty-arena reuse cycles per rate, automated decay and tails. Targeted ASan/UBSan passed.
- Randomized chain test now replays any nearly silent chain with only its gates bypassed. Both cases recovered (78.05 and 83.15 dB energy ratio); 128 chains, zero unexplained quiet chains, zero pre-guard overs, no nonfinite samples. No gate recipe or behavior changed.
- Mirrored causal pitch-analysis ring and four independent YIN lag accumulators preserve per-lag summation order and analysis schedule. Six-rate synthetic before/after pitch estimate stream byte-identical (SHA256 b898a7312970f1f05aa68b6285ef08f4cc581013ba1dfe16a34da05d874f5834). Targeted ASan/UBSan passed. Two isolated runs at 192 kHz showed 22.020→18.521 and 21.083→19.051 ms total thread CPU time for 3 seconds of tracker input; not a full-rack CPU improvement claim. Added 16 KiB per tracker to mirror history.
- Whole-catalog allocation probe, Linux mallinfo2, all module types prepared for 21 slots plus Tune: 48 kHz one instance 95,989,584→93,576,864 bytes; 96 kHz 136,776,560→131,795,408; 192 kHz 218,032,944→207,916,752. Two at 192 kHz 436,061,760→415,829,248. This probe was performed after FDN changes and before mirrored pitch history and public Flang restoration; final exact total allocation may differ slightly. Dedicated reverb history eliminated 10,269,336 bytes per rack at 192 kHz. No DAW RSS or memory guarantee.

## Provenance and synchronization
The three recovered Flang-dependent files are replaced in this candidate by exact existing public blobs at af26724, checked through GitHub connector:
- Source/NativeRackEngines.h: 67431252f99f0c3308d3523cddf1d450a8f2ece7
- Source/SharedFlang/NativeFlangus/FlangusRT.cpp: 76a933c50257b3411bf96674d2698a9eaeeb8cc7
- Source/SharedFlang/NativeFlangus/SkellFlangusAdapter.h: 24bb6d6a25cf09b01bf7a7a3195562b2151ad4c8
The SharedFlang directory is byte-identical to the public snapshot. Private versions remain in the prior archive and local isolated copy; not included in this candidate. Restoring the public revision may sacrifice some isolated Flang performance. No claim that underlying provisional notices have been resolved. Direct git transport failed DNS. No new commit, push or merge.

## Final candidate verification
- All 14 same-source factory renders at 44.1 kHz/512 frames, 617400 frames, compared with private expansion baseline: byte-identical. No private audio included. Not independent subjective listening approval.
- Full portable regression suite passed (includes six-rate shared FDN test, random rack gate replay, 177 settings, 17 factory renders). Native Linux VST3 and Quick4 renderer rebuilt from checksum-verified offline JUCE kit; build exit 0. Previous native cache was absent at start of this session, reconstructed offline. Native processor regression and 43 validated PNGs, inspected RubyQ and spectrum panel. No UI modifications.
- Final actual processor stress, CPU 4, 21 effects, one/two serial processors, buffers 128/257/512, spectrum on/off: 48 kHz 2/6000 wall, 2 CPU misses; 96 kHz 13/6000 wall, 12 CPU misses; 192 kHz 10/6000 wall, 7 CPU misses. Total 25/18000 wall misses, 21 CPU misses; earlier expansion had 17/18000 wall misses. Not a matched before/after or improvement claim. Rapid replacement: 186 switch callbacks, 0 missed switch deadlines; 1 other miss in 3000 windows at 192 kHz.
- Release hold: no zero-overrun guarantee, Windows exact build, physical FL Studio, independent listening and private Flang redistribution approval outstanding. Do not merge or distribute new Windows VST3.
