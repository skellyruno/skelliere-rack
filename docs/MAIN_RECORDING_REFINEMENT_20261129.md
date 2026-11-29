# Main recording calibration refinement — 2026-11-29

Baseline 6532515 passed Windows build, portable and production DSP sanitizers, real-editor workflow, and pluginval. Inspect exact baseline Levels screenshot before changing DSP. No UI or preset recipe change in this batch.

Compared two new candidates on the same 3 private dry vocals, 7 main presets, 0/-6/-12 dB input, 44.1 kHz/512 samples, 14 seconds each. First faster candidate (63 pairs) improved quiet input but degraded original-strength preservation. Selected second candidate (63 pairs): 150 ms active qualification and 400 ms boost time constant only below 0.16 peak; stronger signals retain existing 300 ms/1.2 s behavior. Reduced makeup coefficient .045 to .015 (max approximately +0.38 dB vs +1 dB). Preserve silence gating, immediate hot peak protection, existing IDs, presets, UI, and zero added latency.

| Input offset | Previous MAE LU | Refined MAE LU | Previous gain-matched residual dB | Refined residual dB | Previous band-shape error dB | Refined band-shape error dB |
|---|---:|---:|---:|---:|---:|---:|
| -12 | 0.413 | 0.331 | -17.505 | -19.557 | 0.166 | 0.190 |
| -6 | 0.434 | 0.398 | -21.701 | -22.277 | 0.147 | 0.137 |
| 0 | 0.107 | 0.098 | -37.269 | -37.716 | 0.039 | 0.038 |

Residual is gain-matched time-domain error vs original-strength uncalibrated output (more negative is better); band-shape metric is standard deviation of relative Welch band energies. -12 dB band-shape error worsened slightly, so not exact tonal parity. Forward Rap mean overshoot +0.65 to +0.187 LU at -12; +0.003 LU at -6. Worst individual loudness error across all 63 is 1.311 LU. Highest estimated true peak -1.561 dBTP (4x resampling). No private audio committed. Earlier learning improves early 2s residual averages at every level; no instantaneous convergence claim.

Local detector strict -Wall -Wextra -Wpedantic -Werror optimized and ASan/UBSan tests pass at six rates; fixed both misleading-indentation warnings; added repeated quiet/hot transitions, asymmetric stereo peak, reset, fast quiet/slow strong qualification. Isolated detector ~7.95 ns/sample on local machine. Full updated Windows build, pluginval, real editor and DAW parity remain to be verified. Existing legacy sessions with calibration disabled are untouched; enabled sessions use refined algorithm.
