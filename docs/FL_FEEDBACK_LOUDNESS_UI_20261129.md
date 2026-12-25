# FL feedback: main loudness and native rack interaction pass (2026-11-29)

Baseline 5a0b007 all four CI workflows passed. Exact source and Quick4 artifact checksums verified, previous images inspected. This pass retains the stronger Hush Gate settings and all prior compatibility safeguards.

## Loudness
Four user-provided full-chain FL exports established a substantial output-level discrepancy (owner preset -9.6 LUFS, +8.3 dBTP estimated, other mains -15.3 to -16.3 LUFS). No paired dry of that full recording was supplied; do not claim exact FL match. No normalization to the over-range reference. Use three archived 14-second dry vocals, 44.1 kHz, 512 samples, 120 BPM, portable native-Flang rack, zero global Input/Output, default Auto mode, peak guard on. 84 first sweep + 63 gain/release candidates, then 21 actual final recipe renders, bit-identical to selected candidates. Main final limiter gain/release changes only; ceiling stays -2 dB, all seven use 65 ms release. Adlibs and other modules' sound recipes unchanged. Saved old project states retain their explicit parameter values. Quad EQ coefficient helper refactors existing coefficients without altering filter topology.

| Main | Old limiter gain | New gain | Old avg LUFS | New avg LUFS | New worst estimated dBTP | Mean band-shape error dB vs old |
|---|---:|---:|---:|---:|---:|---:|
| Clean Studio | 8 | 12 | -15.561 | -11.660 | -1.829 | .030 |
| Forward Rap | 8.5 | 12 | -15.032 | -11.612 | -1.480 | .067 |
| Bright Pop | 4.5 | 10.5 | -16.129 | -10.755 | -1.724 | .202 |
| Velvet R&B | 6.5 | 12 | -15.559 | -10.784 | -1.789 | .248 |
| Underground Rap | .6 | 6.1 | -15.762 | -11.120 | -1.801 | .302 |
| Intimate Vocal | 4.7 | 10.2 | -15.772 | -11.010 | -1.765 | .242 |
| Wide Melodic | 7 | 12 | -15.831 | -11.298 | -1.795 | .169 |

Band-shape metric is relative band-energy deviation after global level removal. More limiter drive necessarily changes dynamics; not a claim of unchanged sound or independent listening approval. All measured peaks below full scale; not a guarantee of true-peak limiting in every situation.

## UI / interaction
Hide per-effect S, move arrows and Finish footer controls; context-menu functionality retained. Edit > Theme applies one existing finish to the chassis and rack, with undo/redo and old individual finishes retained in old state. Four direct native Flang mode hit targets control existing parameter, hide redundant mode knob; binary and named multi-mode controls get direct switch/menu handling. Quad EQ response uses same five biquad coefficients and HP dry/wet blend as actual audio. Static when controls are unchanged; parameter changes redraw actual curve. Native 144 sine-response comparisons at six sample rates pass within 0.075 dB, optimized and ASan/UBSan. Rack drag edge timer scrolls horizontal viewport, geometry helper tested. Physical pointer drag not tested in FL. Edit no longer relayouts/rebuilds each slot's face; reuse width-specific raster caches when toggling library. Native delay service timer uses try-lock to avoid waiting on preparation/release lock. No unsafe async destruction. All 18 code/test blobs matched local source hashes.

## Actual native verification
Reused checksum-verified SKELLY_QUICK4_OFFLINE_KIT_2026-11-26, pinned JUCE 8.0.12, matching sysroot, cached offline config; CMake configured and Linux native real-editor target built successfully, no compiler warnings observed. Complete portable test suite passed. Native processor regression and real UI checks passed, including theme state/undo, Flang parameter bindings, drag/replace/insert, preset menus, rack layout, animation stability, and recall. Corrected obsolete test expecting EQ to animate: actual response changed 2114 pixels after knob edits, then zero idle pixel changes. Recaptured 30 PNGs (6 manifest and 23 interactions plus contact sheet); inventory validation and its four unit tests passed. Opened actual 63% Quad/Flang, Demon search, Theme menu, and contact sheet, no observed overlap or skewed knob geometry in these captures. Library-wide visual/mode audit is not exhaustive. On two-effect warmed native fixture, 12 toggles each: Edit handler p50 .010/p95 .012 ms, snapshot p50 27.307/p95 28.760 ms; Library handler p50 .041/p95 .086 ms, snapshot p50 27.480/p95 33.399 ms. These offscreen software snapshots are not physical UI input latency. Separate prepared 48k/512 Clean Studio lifecycle: editor destructor .488 ms, releaseResources .319 ms, processor destruction 1.262 ms. Single run, no paired baseline timing, not FL wrapper timing; no claim that FL removal lag is eliminated.

Exact Windows build/pluginval/Quick4 pending, actual FL Studio playback and physical interaction pending. No VST3 delivered, no merge, no private audio committed.
