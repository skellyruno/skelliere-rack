# Recording preset gain correction — 2026-11-29

Owner reported quieter and less satisfying presets in FL Studio than the listening lab. Baseline e38e2c7 (includes final 61033df recipe settings). Original audition default was per-take -20 LUFS playback normalization, not plugin DSP. The earlier Windows 4410c91 archive also predated the final five limiter refinements.

## Measured correction
Three archived dry vocal takes, 14-second clips, 44.1 kHz stereo, 512-sample blocks, 120 BPM. Portable harness used the actual rack factory, mandatory shared native Flang, Tune latency compensation, and OutputPeakGuard. Baseline correlation against the archived listening WAVs was >= .9998 after 3 seconds; two loud lead examples differ from V5 due to the already-approved final limiter changes. This is not a Windows host capture.

189 final renders: 14 recipes at 0/-6/-12 dB input offsets, plus seven adlib candidates across all inputs and takes. All leads at original level averaged -15.04 to -16.23 LUFS, so leave the seven lead recipes unchanged. No automatic makeup, global input/output changes, tone/engine changes, slot changes, or added latency.

| Adlib | Old limiter gain | New limiter gain | Increase |
|---|---:|---:|---:|
| Clean Doubles | 3 | 7 | 4 |
| Rap Throws | 4 | 7.5 | 3.5 |
| Pop Sparkle | 4 | 7.5 | 3.5 |
| Velvet Harmony | 3 | 6.2 | 3.2 |
| Underground Wraith | 0 | 3.5 | 3.5 |
| Intimate Whisper | 0 | 3 | 3 |
| Wide Halo | 1.5 | 5.5 | 4 |

Velvet Harmony +4 produced additional limiting; reduced to +3.2. Final original-level adlib worst estimated true peak -3.15 dBTP (4x resampling). Separate 28 paired renders on a five-second excerpt at 48 and 96 kHz, 257/1024 blocks, input 0/+6 dB: maximum estimated true peak -3.27 dBTP at +6 dB; worst gain-matched residual -141.3 dB. Broader rate sweep timed out; no full claim. New dedicated portable regression passed 21 quiet stereo comparisons and 21 hot-input renders across 44.1/48/96 kHz. No private audio committed.

Host recall regression added: old serialized gains are preserved, explicit factory loading uses corrected gains. Windows build, full CI, exact real FL Studio A/B and independent vocals pending. For a quieter FL input, compare pre-plugin vocal level against original dry recordings (do not automatically normalize every source or boost already-hot lead presets). A matched-volume tonal mismatch in FL remains unverified.
