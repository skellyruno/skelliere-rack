# Skelliere Rack — user guide

December 2026 development edition. The illustrated PDF is distributed separately for the existing product website.

## Start
Install the complete Windows x64 VST3 bundle in C:\Program Files\Common Files\VST3, rescan the DAW, and insert Skelliere on a mixer track. Start with an empty rack or a factory recipe. Up to 21 Crypts process left to right.

## Library and Crypts
- Search by effect name or description; use several space-separated terms for union results. Ctrl/Cmd-click category filters to combine them; ALL resets.
- Double-click a library tile to add it to the first free Crypt. Drag to an empty slot to add, the center of an occupied slot to replace, or an edge to insert when capacity permits.
- Click an empty Crypt for the picker. Click the occupied face background for level monitoring. Right-click occupied background for management, monitor modes, balance and settings.
- Drag a header to move; Alt-drag to an empty Crypt to copy. The power switch bypasses the module and X removes it. Undo restores rack edits.
- Settings > Automation names references core host parameter labels. Automation belongs to fixed slots; review automation after rearranging effects.
- The bottom bar navigates exposed Crypts. Plus reveals another empty slot, minus hides a trailing empty slot. Hide the library for a wider rack.

## Presets
Rack presets (.skellrack) and individual compatible effect presets (.skelleffect) use separate menus. Choose **Save to User presets...** for a direct in-editor name dialog; duplicate names create separate numbered copies. Use the existing Save/Load file commands for other locations. Save or load through the embedded file chooser. Files in the managed directories appear under User presets when the menu reopens:
- %APPDATA%\Skell Audio\Skelliere Rack\Rack Presets
- %APPDATA%\Skell Audio\Skelliere Rack\Effect Presets

Use STRIPS for named quick recall and EDIT for undo/redo, A/B snapshots, copy, scaling, theme and Levels. Rack edits turn a selected saved identity into Custom Rack. Keep separate named backups before overwriting your files.

## Sound
Set input level first; avoid clipping. Conventional filtering, EQ, compression, saturation and de-essing form a complete vocal chain without automatic riding. Phrase Rider and Level's Rider mode are optional. Listen in context and compare at matched output level. Tune is off in the main recording recipes; only the first Tune is processed. Set key/scale before enabling it. Select external detector routing only for modules that support it, after routing a sidechain in the host.

Latency depends on the chain (e.g. Tune, MixHead, Emerald Clip, Demon, Lookahead). The Levels menu provides optional input measurement, calibration and sample peak protection. Report exact commit, sample rate, buffer, effects and reproduction steps for issues. Physical Windows/FL Studio verification and final sound acceptance remain release gates.
