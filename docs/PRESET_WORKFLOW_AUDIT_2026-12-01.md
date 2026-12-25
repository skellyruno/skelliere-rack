# Preset workflow follow-up — December 1, 2026

Baseline: `f5effdda5a7c0f4dafd328d73d4f848060fda91b` (noble Crypt housing). All four baseline CI workflows passed. The plugin identity and all factory recipes are unchanged in this pass.

## Implemented

- Both rack and effect menus have **Save to User presets...**, a name-only dialog in the actual rack. No native or embedded file browser is opened by this command. Separate file save/load commands remain available for arbitrary locations.
- Names are sanitized, blank/dot/device names rejected, known preset extensions stripped, and existing names get numbered copies rather than intentional replacement. The existing portable XML format and folders remain unchanged. The action is local filesystem I/O on the message thread; cross-process filename races and network-mounted application-data folders have not been eliminated.
- An effect save checks the original Crypt type and revision before writing; canceled saves and replacement of a same-type module do not write a file.
- The periodic selected-preset check compares a fixed-size in-memory state (all exported fields, conditional advanced fields, artwork, guard and recording calibration) instead of constructing portable XML on each refresh. Global input/output remain excluded. Exact XML is still used for saving and existing state history. No host automation parameter was added or renamed.
- Added native event-loop regression covering a real rack name dialog, first save, duplicate-name copy, effect save, cancellation and stale revision. The Windows UI workflow now runs it independently and retains the capture.

## Verification and caveats

Offline JUCE 8.0.12 restored from the original verified Quick4 kit; no dependencies downloaded. Linux editor compiled with `-O1 -DNDEBUG` for resource-constrained local validation. The first offscreen interaction test hit X11 BadAtom; starting the existing Openbox window manager in Xvfb resolved it without changing JUCE. The native name-dialog test passed before and after matching the dialog finish to the charcoal/bronze rack, and both real captures were inspected. Windows/FL Studio validation remains necessary; this does not prove that the earlier reported 90-second save freeze is resolved in the host. Menu-open enumeration is still synchronous.

## Manual-gain audio audit (no factory edits)

The main recording recipes already omit Phrase Rider and Level Rider mode. The processor also has a separate, optional bounded recording-calibration stage, enabled by current recording recipes. To determine whether it is essential, tested Clean Studio, Forward Rap, and Intimate Vocal on held-out six-second excerpts from Overtime, Wait, and Plan. A fixed manual trim was calculated from the disjoint initial six seconds (target -4 dBFS peak, capped to +12 dB); the first second of each test render was excluded from active-RMS scoring. Three paths per preset/take: current calibration, disabled calibration at unity input, disabled calibration with that manual trim. These are 27 portable real-DSP renders, not independent human listening or new performances. All outputs finite. Disabling calibration produced mean active RMS change -0.470 dB and worst -2.397 dB. Fixed trim produced mean change +0.499 dB and worst overshoot +2.887 dB, with mean absolute difference 0.505 dB (versus 0.470 dB with calibration off at unity). Both disabled paths remained at or below approximately -1.5 dBFS sample peak. Fixed trim was not consistently closer, so the current factory voicings/calibration defaults were preserved rather than introducing another gain-dependent recipe. Further listening and calibration-free gain staging remain priorities.
