# Crypt interaction and gain-stage audit — 2026-11-29

Base ceefc733. Owner reports that the previous EQ correction is still unsatisfactory, vocal does not cut through a beat, limiter knob at +12 dB. Treat this as an unresolved sound quality issue, not a request for more treble or a higher limiter gain.

## Findings and experimental factory revision
Four original owner FL float exports analyzed previously. Owner reference -9.61 LUFS, estimated +8.3 dBTP, RMS -15.52, sample crest 22.91 dB. Those overs cannot be simultaneously reproduced with the original crest and loudness while enforcing a sub-full-scale ceiling; do not silently turn off peak protection. Available dry archive does not align reliably to supplied full exports. Beat unavailable. No actual FL listening or matched reference claim.

Trace 3 archived dry vocals through the actual portable module stack. Five-second excerpts (1–6s), 44.1k stereo, 512 samples, 120 BPM, zero global gains, existing main recording calibration and peak guard on. Previous Clean Studio/Forward Rap FET stage attenuated about 7 dB on average. Low level before limiter and little average old limiter gain reduction indicate that +12 dB was mainly makeup, not proof of kernel failure. Revised main factory recipes distribute makeup through Level, 76 and Opto (retain EQ, de-esser, space, pitch algorithms); final limiter +3 dB, ceiling -2.5 dB, release 35 ms. Explicit factory reload only, adlibs and existing serialized parameter values retained.

| Preset | Old LUFS | Candidate LUFS | Old pre-limiter RMS | New pre-limiter RMS | Candidate worst estimated dBTP |
|---|---:|---:|---:|---:|---:|
| Clean Studio | -11.87 | -9.62 | -27.79 | -15.40 | -1.62 |
| Forward Rap | -11.82 | -9.51 | -27.99 | -15.96 | -1.35 |
| Bright Pop | -10.73 | -10.90 | -24.66 | -17.17 | -1.48 |
| Velvet R&B | -11.03 | -10.71 | -26.22 | -16.93 | -1.89 |
| Underground Rap | -11.25 | -10.78 | -20.66 | -16.64 | -1.34 |
| Intimate Vocal | -11.00 | -10.16 | -24.47 | -15.93 | -1.28 |
| Wide Melodic | -11.51 | -10.72 | -27.07 | -16.55 | -1.44 |

21 final renders match selected variant sample-for-sample. Mean LUFS -11.32 -> -10.34, worst individual regression -0.40 LU. Max estimated 4x true peak -1.28 dBTP. Important: actual limiter energy-equivalent attenuation rises on average from 0.633 to 1.155 dB despite lower gain knob. Not a claim of less limiting or better mix; dynamic headroom needs listening evaluation. A second +0 dB limiter gain research-only sweep on the same 21 excerpts averages -12.35 LUFS, max estimated TP -1.90 dBTP. Do not promote without owner listening. Need aligned dry + own processed vocal + instrumental for matched-source and beat-context comparison. Offline optional SKELL_STAGE_TRACE_PREFIX emits per-stage raw data; no private audio or audio-thread file I/O committed.

## Interface
Crypt numbering and messages, 4 visible empty crypts with library, 5 without; right-rail plus exposes additional existing banks. Occupied slots always exposed. The twelve predeclared VST3 automatable slot banks remain a real cap: no false claim of unlimited. Preserve all stable parameter identities, slot state and host automation; dynamic extension would require new architecture/migration and resource bounds. Unoccupied expansion count is editor-only. Widen rail (28px button on 1260 canvas), reduce each panel width 4px, verify no viewport overlap. Hide advanced engine buttons, retain Glitch Pattern editor. Keep engine state/DSP. Named rotary choices left-drag, right-click menu; binary switches retain direct labeled choice; MixHead speed/bias also drag horizontally. Seam drop routing and more generous central replacement region; existing Alt-copy, swap, undo semantics preserved.

## Verification
Pinned offline JUCE 8.0.12 and source archive checksums verified; local Linux native renderer compiled. Existing Windows screenshot CI failure at renderer std::max fixed by undef min/max after Windows headers; exact Windows CI not yet tested.
Full portable test suite passed, milestone ASan/UBSan 166 module settings and 17 factory renders passed. Revised geometry strict standalone test 153055431 cases passed.
Real AudioProcessor comparison synthetic 3s stereo 44100/257 samples for Clean/Forward: exact zero relative error. Actual native processor rendering of Nobody Here excerpt for all seven mains at 44100/512: bit-identical to standalone portable outputs, aligned 132-sample latency. Not physical FL wrapper.
Local native Quick4 first capture exposed too narrow plus, widened and rebuilt. Updated old rail assertion for intended new geometry and explicit non-overlap; full quick test exit 0. 36 validated PNGs, 70 motion frames. Inspected fresh, controls, last rack and recapture. Crypt expand to 5, seam insert/undo, occupied replacement, swap, drop rejection, recall and automation regression passed. Pointer behavior on physical FL desktop remains unverified; named rotary and horizontal drag paths implemented, not a claim of exhaustive native pointer simulation.
No stable release, no merge, no new VST3 distribution before Windows verification and listening approval.
