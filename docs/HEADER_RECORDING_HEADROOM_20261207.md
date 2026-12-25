# December 7 header and recording headroom refinement

The owner requested a slim integrated faceplate preset strip, a visible X, retention of the approved knobs, and removal of the distracting Tape Echo Legacy faceplate suffix. Header hit targets are 16x16 for lamp/remove, preset is 13 units high with 24-unit side insets. Close actuator is a dark recessed cap with a permanently visible X; keyboard-focus/hover remains distinct. The original four-control Tape Echo and the newer six-control engine keep their separate saved identities. Only the faceplate title for the former is shortened, not its host choice or preset identity.

## Audio selection

Exact ef0c09d source and pinned JUCE 8.0.12, verified offline cache. Five archived dry/processed vocal pairs and a separate dry vocal take. Private audio remains outside Git. 192 initial excerpt renders, 144 second-pass excerpt renders, 48 completed full-length first-pass renders, 60 additional full-length renders and 90 final checks. All 14 recording recipes screened at 44.1 kHz. The three loud lead recipes had the largest overshoots.

Lowering the limiter ceiling alone increased energy-equivalent attenuation; rejected. The selected paired adjustment reduces drive from +3 to +0.4 dB and ceiling from -1.5 to -4.1 dB, so the ratio of the limiter input scaling and threshold is maintained. A 0.6 dB reduction in each recipe's existing RubyQ low-mid bell and upper shelf further reduces excessive energy without adding stages. No algorithm, compressor timing, latency, APVTS ID, factory index, or existing serialized value is changed. Other recipes unchanged.

| Recipe | Maximum estimated TP before/after (dBTP) | Mean LU delta | Limiter energy attenuation delta (dB) | 150–350 Hz relative delta (dB) |
|---|---|---|---|---|
| Clean Studio | +2.032 / -0.688 | -2.736 | -0.118 | -0.430 |
| Forward Rap | +1.650 / -0.984 | -2.772 | -0.069 | -0.428 |
| Underground Rap | +1.636 / -1.045 | -2.754 | -0.081 | -0.444 |

Six full takes, 44.1 kHz/512, stereo 120 BPM, calibration and sample guard enabled. Peaks are eightfold Kaiser-window polyphase estimates, not an absolute true-peak safety guarantee. For five paired full recordings, reference loudness MAE improved from 3.97 to 2.73 LU, 3.10 to 2.48 LU and 2.95 to 2.38 LU respectively. Three-band relative spectral RMSE improved 3.387 to 3.206, 3.163 to 3.059, and 3.074 to 3.010 dB. Reference stems are not assumed to be the same intended preset/chain, and several reference stems contain overshoots. This is directional evidence, not subjective approval. The roughly 2.7 LU raw-level decrease is intentional headroom and not equal loudness. Do not compensate with additional limiter drive. No claim of exact perceived similarity.

Final unmodified portable renderer reproduced all 18 selected full-length peak estimates. Across 18 additional excerpts per rate/version (48/96 kHz, odd block 257), maximum estimated TP improved +1.117 to -1.696 dBTP at 48 kHz and -0.737 to -3.311 dBTP at 96 kHz. Recording level suite 126 cases passed; milestone suite 198 settings/17 factory renders passed. Native diagnostic JUCE editor build passed and targeted 10 real screenshots at 70/100/125% passed, including bypass state and Soother geometry. Inspected actual 70/100/125% frames. Full Quick4 run and exact Windows CI tracked separately. Original sample guard remains sample-peak-only; sustained high-rate timing, physical FL Studio, independent listening, commercial redistribution remain open. No release or merge.
