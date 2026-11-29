# Reference-level input calibration and transition headroom — 2026-11-29

Release HOLD remains in force. No binary delivery or merge.

## Confirmed production bug fix
Baseline dc6a850 clears stale held peaks when disabled. A second reproduced failure: after learning quiet audio, disabling automatic calibration (including solo) with a simultaneous hot input left a decaying gain capable of overdriving the input. The first input-only cap also failed a combined input/output trim headroom assertion. Final disabled-path cap conservatively bounds (1+trim)*(1+outputSlope*trim) for the current input sample. This prevents additional over-range in an otherwise transparent rack, including with peak guard disabled. It is not a guarantee against clipping caused by downstream effects or manual gains. Enabled calibration's gain law is unchanged. No new parameters, preset changes or added latency.

Before-fix and input-only-cap assertions both reproduced. Final strict optimized and ASan/UBSan detector suite passed at 32/44.1/48/88.2/96/192 kHz. Added checks at .26/.5/.95/1/1.25 peak, asymmetric stereo, first disabled sample and following 50 ms. Added exact-processor regression for empty rack, guard disabled, oversized host buffer, unity manual gains and .98/-.49 input during disable; actual JUCE test not yet executed. Local isolated detector benchmark 10.852 ns/sample (not whole rack CPU).

## Deterministic paired-reference workflow
New optional offline Python utility tools/measure_recording_trim.py estimates only a constant, positive gain difference between aligned versions of the SAME dry recording. Requires NumPy and soundfile (development-only, no plugin dependency). Run:
```
python tools/measure_recording_trim.py reference.wav incoming.wav
```
Both files must have identical sample rate, duration, alignment and channel layout. It rejects full-scale/nonfinite/silent or insufficient signals, polarity changes, unequal channels, variable gain, and mismatched recordings exceeding -40 dB residual or 0.15 dB active-window gain spread; tolerances do not prove absence of all processing. It refuses values outside the existing Input control range (-24 to +12 dB). Select the factory main, disable Auto level calibration in Edit > Levels, set Input to the reported knob value and Output to 0 dB before playback. Save the rack/project as usual. This uses the existing 0.1 dB Input control and does not add UI, live latency, automation IDs or new runtime settings. A deliberately quiet reference paired with itself receives 0 dB correction.

Local Python unit tests: four passed (known gain, quiet-at-source, PCM16 quantization, rejection cases). Run python -m unittest discover -s tests -p test_reference_trim.py -v.

## Real audio evidence
Ten existing source excerpts, seven mains, 44.1 kHz, 512 block, 120 BPM, actual portable rack factory including native shared Flang; independent attenuation applied as float32 audio and measured against unattenuated paired source, then rendered with measured/quantized fixed Input trim, auto OFF. Compare against cached same-take, original-level portable references. These are controlled known-offset tests, not unknown-level generalization, not a new blind dataset, not actual FL Studio recordings. One further full-scale source refused at all three offsets (full-scale alone does not prove clipping). All ten unchanged pairs return 0 dB. 210 completed full-chain renders.

| Input offset | Pairs | Mean absolute loudness error LU | Mean spectral error dB | Mean gain-matched waveform residual dB |
| --- | ---: | ---: | ---: | ---: |
| -12 | 70 | 0.000000118 | 0.0000166 | -138.00 |
| -6 | 70 | 0.000000257 | 0.0000174 | -136.97 |
| -7.35 | 70 | 0.01744 | 0.002326 | -65.60 |

Worst absolute loudness error at fractional offset 0.04024 LU; worst spectral error 0.01253 dB; estimated worst true peak across all 210 -0.795 dBTP. Fractional correction rounded to 0.1 dB host control. Very low residuals indicate known scalar compensation restores effect drive; no claim of exact audio equality, unknown-reference recovery or subjective parity. No private audio committed.

## Outstanding
Automatic unfamiliar-source calibration remains unresolved: previous V13 research candidate failed the final set. This separate fixed-reference workflow is available only when a paired reference exists. Prior dc6a850 portable and production DSP sanitizer CI passed, Windows/real-editor still building when checked. New exact-commit processor/Windows/pluginval/Quick4 checks pending. Physical FL Studio unavailable in this environment. Retain release hold until every owner release gate passes. No VST3 distributed.
