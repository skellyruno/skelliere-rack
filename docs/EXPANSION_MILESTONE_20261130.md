# Skelliere expansion milestone — 2026-11-30

Local continuation of `Skelliere-Recovery-Source.zip`, itself based on `af267246d7045950d79147db44310ae8bf8d6e0d`, branch `fix/fl-studio-rack-workflow-20261128`, draft PR #5. No public push or merge: recovered Flang revision still needs redistribution provenance approval. The last remote CI results are not evidence for this batch.

## Implemented
- Dynamic EQ and both Soother detectors (including precision) now use existing optional host key selection. External stereo key works with mono main. Default internal routing retained. Existing parameter IDs unchanged.
- Upward Comp and Phrase Rider appended as IDs 55 and 56, existing Vocal Comp remains 54. Independent optional effects; bounded stereo-linked gain, floor protection, no added latency, no changes to factory settings. Detector magnitude bounded to avoid squaring extreme input. 36 available modules in actual native renderer.
- External key selected / no bus status displayed on appropriate panels; no signal-active claim from bus enablement. Original rack design retained.
- Thread CPU vs wall-time timing and two-instance rapid replacement benchmark added to real processor renderer.
- Offline analysis-only key suggestion CLI `python tools/analysis/key_suggest.py input.wav`, requires numpy and soundfile; candidate margin is not calibrated confidence. No automatic tune state changes.
- Recovered archive checks: seven shared IR plan/import/state/resample tests passed. No new IR module activated. Existing SkellKey reception retained. No new harmony engine activated.

## Verification
- Pinned offline JUCE 8.0.12 kit: 11 checksums verified; reused native build cache. Final native Linux VST3 and renderer compiled, no warnings in final incremental log. Quick4 rebuilt after adding external key label, captured and inspected actual detail-dynamics and spectrum panels; 6 manifest scenes, 36 interaction captures, 43 total validated PNGs. Native tests: sidechain four compressor layouts plus eight gate/space layouts, three spectral detector modes with mono main/stereo key, oversized odd buffers, no bleed, state/undo; factory 7/8 native/portable relative error zero; slot/drag/state/UI tests passed. All 13 previous factory/private vocal comparisons byte-identical to recovery source.
- Complete portable suite passed before final detector clamp/UI polish; 128 randomized racks, zero pre-guard overs, two nearly silent diagnostic chains. Final targeted ASan/UBSan passed for both spectral key and new dynamics tests. No independent subjective listening approval; separate private randomized RMS-matched audition ZIP provided.
- 24 synthetic key progressions passed; silence and single-note abstention. Not validated against labeled real beats.
- New held-out private dry vocal: gentle formant gradient broad envelope proxy 0.38718/0.37958 -> 0.36983/0.37673 dB (L/R); not direct formant accuracy. Compact/full shaped Exciter aligned residual -66.995/-67.415 dB, peaks +0.049/+0.050 dBFS. Existing prior tone test found intended harmonic differences, buffering latency. Retain research only; no production substitution.

## Release gate
- 18,000 timing windows, 21 effects, 1/2 serial instances, 128/257/512 frames, spectrum off/on; CPU affinity 4. Wall misses 0/2/15 (48/96/192 kHz, 6000 each); thread CPU misses 0/1/11; 5 wall-only misses. Prior recovery run 14 wall misses: no speedup claim. Serial two-instance 128-frame rapid switching 3000 windows, 186 timed switch events, zero switch misses, one other 192k CPU miss. No native host scheduler/DAW claim.
- No new memory savings established, callback deadline gate failed, two near-silent random chains require audit. Doubler, harmony, Exciter, custom convolution, in-rack key interface, further archive consolidation, Windows build and physical FL Studio tests remain open. User's no-new-VST3 hold respected. No release-ready claim.
- Source archive contains no private audio and no dependency/build caches. Listening files remain private. Latest local source not pushed; existing PR unchanged.
