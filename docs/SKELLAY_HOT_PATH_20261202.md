# Skellay settled Delay 3 hot path — 2026-12-02

Base: exact remote 9463c3ee6e626c01f6e189b98616ba61755328a4. Source archive 53c4ba1 matched the affected source, engine, epoch line, DSP, module table and test/stub blobs on the active draft. Local candidate batches only the settled Delay 3 wet path in 64-frame stack tiles, avoids redundant wet smoothing when already at target, and retains the original Classic and mixed-mode transition loop. No parameter, preset, state, latency or UI changes.

## Focused portable verification

- Original versus candidate: 108 sample-equal mono/stereo synthetic audio comparisons at 32/44.1/48/96/192/384 kHz, blocks 1/63/64/65/257/1024; automation, mode changes, tempo, resets and bypass. Not a real-recording listening result.
- Expanded existing rack regression: optimized and ASan/UBSan passes at 32/44.1/48/96/192 kHz. Full suite and new native VST3 build not yet run.
- AMD EPYC 9V74, g++ -O2, 256 frames, single module, seven alternating 4-second runs per version, median average ns/frame (timed processing only, not a host deadline test):

| Rate | Mode | Baseline | Candidate | Change |
|---|---|---:|---:|---:|
| 48 kHz | Delay 2 | 39.439 | 40.082 | +1.63% |
| 48 kHz | Delay 3 | 90.687 | 83.823 | -7.57% |
| 192 kHz | Delay 2 | 40.260 | 40.972 | +1.77% |
| 192 kHz | Delay 3 | 92.437 | 85.805 | -7.17% |

Small Classic timing regression/variation remains; no broad rack CPU claim.

## Native baseline evidence only

Restored V3 QA kit (SHA256 ccc9cff6b7acef681275f3c8726f896de77347d0bf06e8dba72e5f3b538f9114) and Linux VST3 binary (SHA256 5244750bb64ffdfa962b252758848afd6b78bbae2ec097f0cbde97267ec0eb07). First Xvfb attempt failed with BadAtom; Openbox retry completed. Two active Delay 3 instances at 192 kHz/256/8 seconds: 6000 callbacks, 5 editor cycles, 3933/3933 state parameters, zero nonfinite or overrange samples, zero reported latency, 11 deadline misses (8 while editor closed), p95 135.885 us, p99 323.408 us, max 3589.365 us vs 1333.333 us budget. Audio-thread CPU times approximately equal the observed miss durations; not solely scheduler/UI. A separate six-second 48 kHz/512 baseline run completed 563 callbacks, 3 editor cycles, all state parameters and zero misses. This is not evidence of a candidate native improvement.

Next: exact-source native build with matching offline dependencies, repeat long two-instance high-rate and normal-rate runs, inspect actual Quick4 captures, run full DSP suite, real audio A/B, Windows VST3/pluginval and physical FL Studio. Do not merge or label release-ready.
