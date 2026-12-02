#!/usr/bin/env python3
"""Offline same-take gain calibration. No audio is changed or uploaded.
Requires NumPy and soundfile. See docs/RECORDING_REFERENCE_TRIM.md.
"""
import argparse
import json
import math
import numpy as np


def estimate(reference, incoming, rate):
    """Both arrays must be aligned, unprocessed, frames x channels."""
    ref = np.asarray(reference, dtype=np.float64)
    inp = np.asarray(incoming, dtype=np.float64)
    if ref.shape != inp.shape or ref.ndim != 2 or ref.shape[1] not in (1, 2):
        raise ValueError('same length and mono/stereo channel layout required')
    if rate < 8000 or len(ref) < rate:
        raise ValueError('at least one second of aligned audio required')
    if not np.isfinite(ref).all() or not np.isfinite(inp).all():
        raise ValueError('non-finite audio')
    if max(np.max(np.abs(ref)), np.max(np.abs(inp))) >= 1.:
        raise ValueError('full-scale/over-range sample; use an unclipped source export')
    energy = float(np.sum(inp * inp))
    target = float(np.sum(ref * ref))
    if min(energy, target) / ref.size < 1e-8:
        raise ValueError('insufficient signal energy')
    gain = float(np.sum(ref * inp)) / energy
    if gain <= 0. or not math.isfinite(gain):
        raise ValueError('polarity mismatch or unrelated audio')
    residual = 20 * math.log10(max(1e-15, math.sqrt(float(np.sum((ref - gain * inp)**2)) / target)))
    # Reject unrelated takes, processing, shifts and varying input gain.
    if residual > -40.:
        raise ValueError(f'not a gain-only match ({residual:.1f} dB residual)')
    block = max(1, rate // 10)
    windows = []
    for start in range(0, len(ref), block):
        a, b = ref[start:start+block], inp[start:start+block]
        if len(a) < block // 2:
            continue
        e = float(np.mean(b*b))
        if e < max(1e-8, energy/inp.size*0.01):
            continue
        g = float(np.mean(a*b))/e
        if g <= 0.:
            raise ValueError('window polarity mismatch')
        windows.append(20*math.log10(g))
    if len(windows) < 5 or max(windows)-min(windows) > .15:
        raise ValueError('insufficient active windows or changing input gain')
    db = 20*math.log10(gain)
    if not -24.005 <= db <= 12.005:
        raise ValueError(f'correction {db:.3f} dB outside Input control range')
    knob = min(12., max(-24., round(db*10)/10))
    # Separate reported measurement from the quantized plugin knob value.
    return dict(measured_db=db, input_knob_db=knob, residual_db=residual,
                window_spread_db=max(windows)-min(windows), active_windows=len(windows),
                reference_peak_dbfs=20*math.log10(float(np.max(np.abs(ref)))),
                predicted_level_error_db=knob-db)


def main():
    import soundfile as sf
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference'); p.add_argument('incoming')
    args = p.parse_args()
    try:
        ref, sr = sf.read(args.reference, always_2d=True)
        inp, incoming_sr = sf.read(args.incoming, always_2d=True)
        if sr != incoming_sr:
            raise ValueError('sample rates differ; export both at the same rate')
        result = estimate(ref, inp, sr)
    except (ValueError, RuntimeError, OSError) as e:
        p.exit(2, f'Calibration refused: {e}\n')
    print(json.dumps(result, indent=2))
    print('Select the desired factory preset, turn Auto level calibration OFF, '
          'set Input to input_knob_db and Output to 0 dB before starting playback.')


if __name__ == '__main__':
    main()
