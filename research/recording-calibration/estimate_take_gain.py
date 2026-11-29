#!/usr/bin/env python3
"""Research-only, reference-free fixed gain for an entire isolated vocal take.
This is not a voice detector, live normalizer, or an original-level estimator.
"""
import argparse
import json
import math
import numpy as np

TARGET_DBFS = -15.06  # median upper-active RMS in three existing 6s reference clips


def estimate_take_gain(audio, sample_rate):
    x = np.asarray(audio, dtype=np.float64)
    if x.ndim != 2 or x.shape[1] not in (1, 2) or not np.isfinite(x).all():
        raise ValueError('finite mono/stereo audio required')
    if not 8000 <= sample_rate <= 384000 or len(x) < sample_rate:
        raise ValueError('at least one second at a supported rate required')
    peak = float(np.max(np.abs(x)))
    if peak >= 1.0:
        raise ValueError('full-scale or over-range sample; check original export')
    frame = int(sample_rate * .05)
    y = x[:len(x)//frame*frame].reshape(-1, frame, x.shape[1])
    rms = np.sqrt(np.mean(y*y, axis=(1, 2)))
    active = rms[rms >= max(float(np.max(rms))*.1, 1e-4)]
    if len(active) < 10:
        raise ValueError('insufficient active signal for a reliable fixed trim')
    upper = 20*math.log10(float(np.percentile(active, 90)))
    peak_db = 20*math.log10(peak)
    continuous = max(0., min(12., TARGET_DBFS-upper, -1.-peak_db))
    # Round down to the existing 0.1 dB host control, never exceed a cap.
    knob = math.floor((continuous+1e-9)*10)/10
    return dict(input_knob_db=knob, continuous_gain_db=continuous,
                upper_active_rms_dbfs=upper, input_peak_dbfs=peak_db,
                predicted_sample_peak_dbfs=peak_db+knob, active_frames=len(active),
                target_dbfs=TARGET_DBFS, boost_limited=TARGET_DBFS-upper>continuous+1e-7)


def main():
    import soundfile as sf
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('isolated_vocal')
    a = p.parse_args()
    try:
        x, sr = sf.read(a.isolated_vocal, always_2d=True)
        result = estimate_take_gain(x, sr)
    except (ValueError, RuntimeError, OSError) as e:
        p.exit(2, f'Calibration refused: {e}\n')
    print(json.dumps(result, indent=2))
    print('Research only: select preset, disable Auto level calibration, set Input to input_knob_db, Output to 0 dB before playback. Use the entire isolated take, not only its beginning.')


if __name__ == '__main__':
    main()
