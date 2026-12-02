# Recording calibration — release gate audit, 2026-11-29

**Do not release or distribute a VST3.** Owner specifically requested that the latest binary be withheld until the outstanding audio, UI, and physical FL Studio tests are completed. Existing stable files remain unchanged. Draft PR #5 remains unmerged.

## Exact verified baseline

Commit 8bb5ec3837246945adf223de1c6d6a66d75fc828: all four workflows completed successfully. Windows archive artifact 15314016339 SHA256 ba1b49a76aff2050180506e83312e0c12e9d43236471ba27e21f61bcb10c9d19, pluginval artifact 15314006584 final SUCCESS; actual Quick4 archive artifact 15313448195 SHA256 0be6426934c5b8b5e199132a63b82655a6c6d219337447b97288085b81eca39d. Inspected output_options.png and rack_70.png (882 x 609); no new visible issue in these two scenes. Existing offline kit checksums passed. No new native local UI compile performed. The exact new source fix still needs its own CI and screenshot checks.

## Confirmed production bug

With no qualified audio, a complete detector frame can leave a nonzero held peak from one short transient. Turning calibration off could take its early return without clearing that peak, changing the next enabled quiet take. Added a regression comparing gain and output against a fresh detector across 1.5 seconds at all six rates. The test failed on the old code, then passed after including held in the fast-return condition. Strict -Wall -Wextra -Wpedantic -Werror optimized and ASan/UBSan tests passed. No preset recipes, IDs, UI, enabled steady-state gain law, or added latency changed. Isolated detector benchmark 6.53 ns/sample (not full rack CPU).

## Research trials: do not promote automatically

Eleven candidates (V4 through V14) were tested on the three original private recordings at 0/-6/-12 dB, seven main presets. 693 full-length candidate renders. The five additional vocal files were used as a validation set; once used for candidate decisions they are no longer a blind final holdout. Source stage is not proven to be completely dry. A final blind stress set uses two previously unused isolated vocal stems (10-second highest-energy excerpts) and one six-second reference file of unconfirmed source type. No private audio committed. Same original-level uncalibrated rack render as per-take reference, native shared Flang, 44.1 kHz/512 samples, 120 BPM, latency alignment. Spectral metric = standard deviation of relative Welch band energies after global level removal; residual = gain-matched waveform error, not a listening score.

Best quiet-spectral candidate V13 retained for research only in research/recording-calibration/ConfidenceCandidate.h. Adds a 0.8–1.2 s qualified-signal confidence ramp for the extra target, with session maximum peak disabling reclassification as quiet after stronger audio. Baseline production remains the V3 refined detector plus the stale-peak bug fix. The experimental header reproduces the candidate gain law, with the confirmed reset fix also applied; not compiled into the rack.

| Dataset / input | V3 loudness MAE (LU) | V13 MAE | V3 spectral error (dB) | V13 spectral error |
|---|---:|---:|---:|---:|
| Original 3 / -12 | 0.331 | 0.173 | 0.190 | 0.158 |
| Original 3 / -6 | 0.398 | 0.401 | 0.137 | 0.138 |
| Original 3 / 0 | 0.098 | 0.098 | 0.038 | 0.038 |
| Additional 5 / -12 | 0.381 | 0.259 | 0.237371 | 0.237024 |
| Additional 5 / -6 | 0.441 | 0.443 | 0.183724 | 0.184256 |
| Additional 5 / 0 | 0.083 | 0.083 | 0.075634 | 0.075634 |
| Final 3 / -12 | 0.692 | 0.393 | 0.701263 | 0.708673 |
| Final 3 / -6 | 1.522 | 1.522 | 0.692215 | 0.692215 |
| Final 3 / 0 | 0.928 | 1.060 | 0.390703 | 0.462369 |

Final 3 original-level result is dominated by the low-level reference file; neither input attenuation nor its original intended reference level can be inferred from amplitude alone. The two isolated stems at original level are unchanged; at -12 dB both gain-matched residuals and spectra regress slightly despite loudness improvement. Therefore V13 fails the generalization gate. Forward Rap original -12 mean overshoot on V13 ~+0.28 LU vs +0.19 LU on V3. Peak protection remained finite in all evaluated renders; final-set estimated true peak max -0.906 dBTP (4x estimate). No assertion of exact tonal match. Do not tune further against the final holdout and then call it independent.

## Release gates

1. Spectral and waveform consistency on a new, never-tuned set of genuine dry takes at known input offsets and different original recording levels; include realistic quiet-at-source takes. Compare to same dry source, not normalized listening playback. A calibrated reference input/explicit trim measurement may be necessary: no automatic detector can infer the original unknown level uniquely.
2. All exact-commit processor, state compatibility, portable DSP, sanitizer and Windows pluginval checks; inspect fresh real-editor captures.
3. Physical Windows FL Studio test: plugin load/close, old session recall, fresh seven mains and seven adlibs, same-source render with calibrated and bypassed modes, raw output and gain-matched A/B, latency, clipping, and multi-instance callback timing. Linux container has no FL Studio or Windows desktop. Windows GitHub pluginval/editor checks are not a substitute.
4. Only distribute the newest exact verified VST3 once the owner release criteria are met.

No production candidate promotion; no merge, no release. 
