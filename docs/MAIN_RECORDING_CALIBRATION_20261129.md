# Main recording level calibration — 2026-11-29

Baseline c04906f, whose adlib correction passed Windows build, portable DSP CI and screenshot workflow. Main recipes remain exactly as before. Add an append-only automation parameter, recording_calibration, default false; explicit loads of factory mains 7–13 enable it. Legacy session/rack files missing the parameter restore OFF, including over an active calibrated rack. Adlib/legacy factory loads and clear rack turn it off. New setting saved in host state, rack files, undo and A/B snapshots. Access via Edit > Levels > Auto level calibration. Manual input/output controls remain intact. No new DSP latency; buffer allocated during prepare.

50 ms signal qualification, 300 ms accumulated active signal, -48 dBFS RMS activity threshold, stereo-linked peak estimate targeting -4 dBFS, maximum +12 dB input boost, 1.2 s boost smoothing, 25 ms reduction, 20 s active-signal peak decay; immediate cap of added trim for sudden loud peaks. No silence-derived gain; previous trim holds through silence. Modest post-effect output trim capped at +1 dB before manual output and existing optional peak guard. This is bounded level calibration, not LUFS normalization, noise removal, or a claim of exact sound matching.

## Real audio results
63 before/after full-length stereo comparisons, same three archived dry vocals, 7 mains, input at 0/-6/-12 dB, 44.1 kHz, 512 samples, actual portable rack factory with native Flang and Tune latency alignment. Mean absolute per-take error against original-strength uncalibrated output:
| Input | Previous error | Calibrated error | Worst estimated calibrated true peak |
| --- | ---: | ---: | ---: |
| -12 dB | 4.210 LU | 0.413 LU | -0.928 dBTP |
| -6 dB | 1.954 LU | 0.434 LU | -1.499 dBTP |
| 0 dB | 0.000 LU | 0.107 LU | -1.898 dBTP |

At -12 dB average loudness by main (old, corrected, original): Clean Studio (-19.31,-15.41,-15.63), Forward Rap (-15.81,-14.39,-15.04), Bright Pop (-20.29,-16.17,-16.23), Velvet R&B (-21.60,-15.83,-15.69), Underground Rap (-21.08,-15.86,-15.87), Intimate Vocal (-20.13,-16.09,-15.92), Wide Melodic (-21.58,-16.01,-15.94). Forward Rap slightly overshoots target; some gain-matched residuals worsen (notably Velvet R&B); reference input audio also changes slightly, so existing projects stay OFF and user can turn calibration off. Loudness error improvement does not prove tonal parity. No private recordings committed. Peak estimates use 4x resampling; existing guard is sample peak, not true peak.

Dedicated detector tests passed optimized and ASan/UBSan at 32/44.1/48/88.2/96/192 kHz with odd block invariance, silence, low noise, boost limits, hot onset, disabling and linked gain. Local detector-only timing about 9.2 ns/sample, not full plugin CPU. Full JUCE host, CI, UI inspection and FL Studio listening verification pending. No claim of DAW parity or release readiness. 
