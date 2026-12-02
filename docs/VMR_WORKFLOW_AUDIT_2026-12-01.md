# VMR workflow review / Skelliere next steps

Reference: [Slate Digital Virtual Mix Rack guide](https://docs.slatedigital.com/VMR/Virtual_Mix_Rack.html), reviewed 2026-12-01. Public workflow reference only; no vendor code, artwork or DSP copied.

## Accepted in this pass
- Additive category filtering (Ctrl/Cmd-click) and multi-term union search. Single category selection and ALL reset remain available.
- Left-click occupied Crypt face background selects level monitoring without changing the audio settings; right-click retains the settings menu. Tune key controls, knob gestures and drag headers remain separate.
- Settings > Automation names lists the current core knob, power, mix and gain host labels. This is read-only, not a comprehensive advanced-parameter mapping editor.
- Preserve screwless module faces, thin upper rail, outer frame and continuous lower navigation strip.

## Existing workflow and future work
| Area | Next action |
|---|---|
| Library | Existing list and drag insertion retained; optional richer thumbnail/info view later. |
| Rack operations | Existing same-instance drag, Alt-copy, replace, undo, duplicate, 21-slot scroll and single solo retained. Audit host automation before cross-instance transfer or group solo. |
| Automation | Fixed slot parameters must remain stable. Do not assume automation follows a moved effect. Add a comprehensive mapping view before any macro system. |
| Presets | Managed rack/effect menus already exist. Prioritize nonblocking preset indexing, inline save-as, dirty indicator, overwrite confirmation, banks, rename, favorites and backup/export. Never overwrite factory files. |
| Dream Strips | Existing named quick recall retained. Evaluate favorites and reordering without losing saved strips. |
| A/B | Existing snapshots and copy retained. Consider explicit audition-only gain matching. |
| Macros | Design bounded mapping curves, conflict policy and host state migration; not implemented. |
| Quality | Per-engine oversampling and latency currently differ. Show actual latency, CPU and quality costs before introducing a global HQ override. |
| Support | Link original Skelliere PDF guide and build/diagnostic details from a future Help entry. |
| Online browsing | Optional future work; preserve fully offline local workflow. |

## Verification
Exact local source built against the verified offline JUCE 8.0.12 kit and reused native build cache. Native renderer completed full regression; 47 manifest scenes + 43 interaction captures = 90 validated PNGs. New search/filter and occupied-face click regression passed. Existing processor state/sidechain/factory parity tests passed. Automation-label submenu compiled but detailed submenu interaction and physical DAW automation remain unverified. No DSP changes, preset edits, parameter ID changes, or private audio publication in this pass. Windows build and physical FL Studio tests remain separate gates.
