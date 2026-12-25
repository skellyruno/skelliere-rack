# Learn input release audit — 2026-11-29

Release HOLD remains in force. No binary distribution or merge.

## Verified integrated baseline
13d60d2ef6b33886c1a4b8192cefc70f90925cf3 passed all four workflows: source archive, portable SkellCore, Windows build including production DSP sanitizers and pluginval, real JUCE screenshot workflow including processor regression. Exact Quick4 artifact 15320856829 SHA256 044f3d31da421a85bce75349c3f211846d9c57787c8d89f7f7463d437022a2ba verified and extracted. Inspected 882x609 output_options.png and rack_70.png: ready menu shows Set Input to +8.1 dB (stop first), no visible clipping or overlap. Actual Windows build artifact 15320438508 and pluginval artifact 15320657744 associated with exact baseline; not distributed. New patch does not change layout or preset recipes.

## Correctness fixes
1. Learn Apply used to change the global Input and Auto settings but did not create a paired undo action. A/B saved Auto without Input. Add scoped internal history Input field to learned apply and A/B only; undo/redo capture counterpart Input only if the entry restores it. Ordinary rack edits keep old trim-free behavior. Portable rack/strip XML remains trim-free and does not restore the internal history field, even if supplied externally. Existing host session state and parameter identities unchanged. Snapshot switching now intentionally recalls Input together with Auto (Output remains unchanged).
2. Previous callback could measure a later loud peak while the UI consumed the old recommendation before publication. Reserve the packed atomic while observing, reject consumption of an in-flight result, publish only if the capture generation still matches. Begin/cancel can invalidate an in-flight callback. Invalid captures skip further measurement. User should still stop playback and measure the entire isolated take before applying; this is not a live automatic gain change. No new allocations, locks, parameter IDs, preset changes, or latency. Audio-thread callback uses single CAS attempts only.

## Verification of this patch
- Local six-rate optimized strict warnings and ASan/UBSan measurement tests passed. The new concurrent callback test observed the in-flight state in both builds and rejected the previous +12 dB recommendation; the late 0.8 peak revised it to +0.9 dB.
- 36 real-source measurements (four previous additional dry-labelled takes, 0/-6/-12 dB, 1/257/1024 buffers, 44.1 kHz) exactly match previous recommendations. This is recommendation equivalence, not a new audio listening test.
- Added actual processor regressions for settled manual gain equality, raw measurement with non-unity Input, apply undo/redo of both settings, A/B, ordinary undo preserving Input, and portable export/import not changing Input. Exact new JUCE integration tests and Windows/pluginval and Quick4 checks pending.
- Existing verified pinned JUCE cache reused; local juceaide build advanced from 7 to 8 objects before 15-second timeout. No successful new local editor build claimed.

## Release gates
Reference-free Learn remains explicit, +12 dB limited, and based on a representative isolated vocal playback, not a unique recovery of unknown original gain. Previous held-out real audio results include naturally quiet sources that still miss loudness target and small spectral regressions. No new algorithm promotion or subjective quality claim. Physical FL Studio is not installed in this environment and cannot be validated by GitHub pluginval. No VST3 distribution until owner's release criteria are satisfied.
