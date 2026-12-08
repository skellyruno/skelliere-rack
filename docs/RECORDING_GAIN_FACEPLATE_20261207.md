# December 7 faceplate correction and recording gain audit

Owner feedback: restore original knobs and toolbar Clear/Bypass; make the module header part of each effect; align Soother. Preserve approved screens and library improvements. Original rotary paint and hardware math restored from 11270be. Remove the universal strip overlay; keep the inset dark preset strip, green lens, and native faceplate. Soother uses equal columns in both edit states.

Factory changes are limited to the fourteen recording recipes. All 21 factory programs retain their names, order, effect ordering and IDs. Previous explicit project/preset values are not migrated. Maximum factory limiter input is +3 dB instead of +11 dB; manual limiter range is unchanged. Existing compressor makeup, attack/threshold/ratio where appropriate, and per-recipe EQ settings redistribute gain. No new DSP processing stages. The seven other factory recipes are unchanged.

## Measurement
Offline portable render, 44.1 kHz, 512 samples, stereo, 120 BPM; existing recording calibration enabled on lead presets, sample-peak guard enabled. Seven private excerpts used for calibration/validation, three held-out excerpts from a separate dry recording. No audio committed. 252 first-pass and 225 second-pass candidate renders; rejected lead candidates that raised attenuation or worsened tonal balance. 140 final comparisons (14 recipes x 10 excerpts); all 140 exact sample matches between the selected override renders and compiled factory recipes. Mean absolute loudness difference 0.253 LU, worst 1.142 LU; held-out mean 0.231 LU. Final sample peak maximum -1.349 dBFS.

Across ten excerpts, mean limiter attenuation differences: Clean Studio -0.796 dB; Forward Rap -0.551 dB; Underground Rap -0.346 dB. Some adlibs previously used the limiter mainly as makeup, not significant peak reduction. Mean adlib relative 150–350 Hz energy decreases 2.48–2.54 dB (normalized to 850–2500 Hz); Clean Studio relative 2.5–6 kHz decreases 0.73 dB. Low-mid changes are not identical across leads. This is objective evidence, not independent listening approval or exact sound equivalence.

Caution: fourfold interpolated true-peak estimate reveals pre-existing overshoots. Old maximum +1.397 dBTP, new +1.420 dBTP; old nine/new eight of 140 above 0 dBTP. The existing sample guard is not a true-peak limiter. No new true-peak claim or change to latency; true-peak protection needs further work. Physical FL Studio, listening, high-rate timing and redistribution gates remain open.

## Verified before submission
- Corrected diagnostic native JUCE editor: 10 actual targeted captures, 70/100/125 percent, bypass and Soother geometry.
- Final factory recipe source compiled in native editor and portable render harness.
- 126 recording level cases, 44.1/48/96 kHz, three input amplitudes, two block sizes: pass.
- Tests cover all 21 factory limiter bounds and extend explicit state recall to all fourteen recording recipes. Full native and portable suite results tracked separately.
