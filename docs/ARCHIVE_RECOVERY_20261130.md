# Skelliere archive recovery — 2026-11-30

Baseline: af267246d7045950d79147db44310ae8bf8d6e0d, existing draft PR #5, fix/fl-studio-rack-workflow-20261128. All four baseline CI workflows completed successfully. This recovery batch is local; do not mistake the baseline CI for validation of this batch. Existing rack IDs, factory recipes, approved layout and effect list are preserved. No release/merge. The imported Flang storage/adapter improvements retain their original provisional licensing notice; review redistribution permission before public upload.

## Inventory and reuse decisions
537 ZIP Library metadata entries were catalogued via paginated listing. This is not a claim of extracting or testing all 537 archives. Examined selected relevant source archives, reports, and test audio; duplicate builds, assets, other projects and large reference packs remain unextracted. The offline kit was recovered and its 11 checksums verified; pinned JUCE 8.0.12 and existing native cache reused.

### FLAMEEWRLD (uploaded original, 41 KB)
Reviewed README and C++ implementation (StudioDspModules, YinPitchEngine, processor/editor). Marketing descriptions of branded emulations, true formant warping, zero-latency and true peak are not taken as measured facts.

| Old component | Disposition |
|---|---|
| Noise gate | Existing Smart Gate/Noise Gate retained. Both can now choose external detector input. |
| Vocal rider/preamp | Existing rack leveler and drive retained; old mean-absolute-value detector is not true RMS. Evaluate envelope behavior, not a wholesale replacement. |
| Subtractive EQ | Already covered by Quad, RubyQ, Dynamic EQ. Fixed mud-cut recipe not inserted into factory sounds. |
| YIN pitch/auto key | Candidate analysis-only key suggestion; old sample-wise key evidence decay depends on sample rate. Do not replace SkellyTune or claim verified key recognition. |
| Octave harmony | Potential new separately named harmony engine; original grain buffers fixed in samples and need rate scaling and anti-alias validation. |
| Split de-esser | Already available, retain modern phrase-aware detector. |
| Dynamic harshness notch | Modern precision Soother covers multi-band suppression; old fixed 3.6 kHz detector is less flexible and block-rate dependent. |
| Serial FET/opto compressor | Available by stacking existing Crypts; compare envelopes without altering factory settings. |
| Parallel smash | Existing Crypt mix and compressor character provide a starting point. Distinct upward compression research requires held-out tests. |
| Tonal character EQ | Existing RubyQ/air/bell/console curves cover this; do not substitute unverified branded models. |
| 4x saturation | Use as design reference for Exciter research; no new buffering latency or phase mismatch silently introduced. |
| Bitcrusher/megaphone | New optional character-effect opportunities; not integrated this batch. Need band-limited downsampling, alias tests, state and controls. |
| Haas doubler/flanger | Current pitch doubler and native Flang kept. Evaluate formant preservation using archived Choir methods; optimize Flang storage and control hot paths. |
| Ducking tempo delay and plate | Implemented independent external key routing for existing Tape Echo and Plate Room; key controls wet gain, feedback/dry paths unchanged. |
| Stereo/limiting/mix | Current Stereo Stage, Crypt mix and output protection retained. Old limiter claim not evidence of true-peak compliance. |

### Other archives examined
| Archive | Reusable item / decision |
|---|---|
| SKELLY_QUICK4_OFFLINE_KIT_2026-11-26 | Used pinned JUCE and offline sysroot; checksum verification and native build. |
| SkellFlang_Continuation_RC_Source | Integrated local valid-tap upper bound, interleaved adapter path; existing shared control smoother used at rack block boundary. 30 exact comparisons. Keep original provenance, do not publicly upload until license check. |
| SkellyChoir_Source_Only_Consolidation_2026-11-25 | LPC spectral envelope/tract analysis, pitch-synchronous voices, phrase and balance tests; motivates continued formant research. Existing advanced Doubler preserved. |
| SkellCore_Low_Latency_Research | 4x causal IIR color, detector cascade, stateful modulation, peak guard; group-delay and CPU trade-offs preclude direct production substitution. |
| SkellCore_Pipelined_Convolution_Research | Split FFT stages, tail-preserving bank switches; high-rate misses still present. Not installed as current plate algorithm. |
| SkellCore_Vector_Convolution_IR_Import_Research | Vector FFT, offline IR resampling; potential optional convolution module; original archive's wall deadline gate failed. |
| SkellCore_Shared_IR_Plan_State_Research | Immutable shared plans, SSE2, state import/export, memory improvements. Retain for new IR module; existing archive still has high-rate misses. |
| Skell_Heldout_DSP_Research | Independent test methodology, state and holdout models; no new production code taken. |
| Spacer-015534e-DSP | Audio and detector/CPU parity research; future frequency-selective external keying. |
| Skell_Preset_Real_Vocal_Sidechain_AB_2026-11-22 | Wet return ducking reference and attack/release comparison fixture; supports routing design. |
| Skell_Private_Real_Vocal_AB_20261126 | Two dry archive-labeled 8-second fixtures, Hop and Speakerz, actually reused for color-space evaluation and native factory comparisons. No audio in source. |
| Skelliere-Normal-Input-FL-Check | Overtime private source used for seven native factory comparisons. Prior FL reference renders retained. |
| vocal-processing-suite-main | Gain staging and processor test ideas; no foreign source imported. |
| Vocal-preset-engine-main(1) | Offline preset/analysis workflow architecture; no network/service in callback. |
| vox_cloner-master | Feature extraction and reference-matching concepts; no source copied. |
| fif-ears-master | Offline multi-layer audio analysis; not a runtime dependency. |
| suite-rack-main(1) | Modular routing/UI/state reference. GPL and unavailable dependency: do not import. |

## Implemented and tested
- Reuse existing external key parameter for five effects: Vocal Comp, EchoUnified, RoomUnified, SmartGate, NoiseGateUnified. Internal detection remains default; sidechain bus and mode state unchanged. Four additional effects x six sample rates x buffer sizes 1/257/1024; block identical; key not modified. Gate output delta 36 dB, Echo wet delta -27.563 dB, Plate wet delta -27.390 dB in test. Native actual processor tests: four compressor layouts plus eight gate/space layouts, odd oversized blocks, no bleed, zero latency, host state and undo passed.
- Spectrum: 32 log bins, K weighting, 400 ms windows with 100 ms hop, absolute -70 LUFS and relative -10 LU gates, fixed .1 LU histogram approximation. No FFT or allocation in feed; single bounded frame may be skipped when UI busy, loudness accumulation continues. Resets on monitor state/revision/sample-rate changes. Not certified BS.1770. Actual graphical header UI, original faces/layout intact.
- Flang: 30 six-rate/five-block comparisons incl automation and resets exact (SHA-256 7f312077614601dd44feca5c1d7bee383963cec7b4793d6caba45856df15356d). One isolated measurement 1348.152 -> 1301.559 ms (3.46% reduction); not whole-rack CPU reduction.
- Full portable suite passed, including 128 random 21-Crypt chains; targeted ASan/UBSan extended key and spectrum passed. Native JUCE Linux VST3 and actual renderer built. Native capture/interaction tests passed; quick validation six manifest scenes, 35 interaction captures, 42 total PNGs. Actual screenshots inspected. Native FL Studio/Windows not available in this environment.
- 13/13 actual processor factory comparisons byte-identical across Overtime (7 presets) and Hop/Speakerz (3 presets each). Private inputs, no raw audio in source or evidence. This establishes exact preservation on tested inputs, not independent subjective approval.

## Performance gate
Two preliminary A/B pairs before Flang changes: 29/36,000 overruns for both baseline and first batch. Final matched run pinned to one Linux CPU: one/two serial processors, 21 effects including advanced modes, 128/257/512 frames, spectrum enabled/disabled, 500 timed callbacks per condition. Baseline 22/18,000; new 14/18,000. Rate totals 48k 0->2, 96k 3->1, 192k 19->11 (6,000 each). Median paired p50 ratio 0.9815. Wall timing includes OS preemption; single pair not a robust speed guarantee. 48k regressed in final run; high-rate release gate remains FAILED. These tests are not physical DAW scheduling.

## Research rejected for default promotion
Independent archive audio fixtures: Hop and Speakerz, 8s each at 48k mono for research. Existing cubic wet pitch shifter compared with source-spectrum gradient, adaptive envelope, and a new gentle 35% gradient blend. Broad log-frequency Welch envelope proxy, not direct vocal formant tracking. Gentle blend gives small error changes Hop L/R 0.8955/1.0760 -> 0.8948/1.0750 dB; Speakerz 0.5947/0.7782 -> 0.5888/0.7735 dB. One hot fixture still exceeds 0 dBFS; do not activate. More held-out vocals and controlled headroom needed.
Exciter: 48 synthetic tone/drive/rate cases. Compare existing zero-buffering ADAA with compact 97-tap and existing 257-tap shaped 4x FIR. 10 measurable folded-third cases: compact median alias reduction 65.96 dB, worst 25.15 dB; full median 66.98 dB, worst 54.52 dB. BUT intended harmonic differences up to 21.68/28.09 dB, alignment latency 24/64 samples. Not sound-equivalent, not integrated. Keep existing engine. New comparison harness and metrics code included. Private RMS-matched audition ZIP is for user/listener evaluation, not subjective approval; common attenuation applied, algorithms labeled A–D, identity key separate.

## Next gate
Isolate scheduler versus DSP spikes with paired thread CPU and wall timing, target zero misses under repeated sustained 96/192 kHz small-block multi-instance stress. Expand external key modes only where behavior is clear (dynamic EQ/Soother), prove dry/wet/PDC. Improve formant and exciter candidates under stricter held-out sound/latency/headroom gates. Complete actual Windows CI for this batch and FL Studio manual routing, recall, CPU and listening. Keep the approved UI and baseline branch untouched until source provenance review. No release VST3 supplied.
