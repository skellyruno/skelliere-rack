# Skelliere Rack

Skell Audio's vocal mixing rack: 21 expandable hardware-style Crypts, processing left to right on the SkellCore engine. The current release candidate is developed in [draft PR #5](https://github.com/skellyruno/skelliere-rack/pull/5); main stays unchanged until all release gates pass. See the [release consolidation audit](docs/RELEASE_CONSOLIDATION_20261202.md) and [user guide](docs/USER_GUIDE.md).

## Effects and workflow

The standard build exposes 38 effects and 21 factory rack presets, including seven lead and seven adlib recording recipes. Older hidden effect identities remain available for existing states. The optional owner-source build has a different catalog; its private dependencies are not required by the standard build.

| Family | Examples |
|---|---|
| Pitch | Skelly Tune (fixed host-compensated latency; first Tune slot only) |
| Dynamics | 76, Bus C, Program Opto, Vocal Comp, Upward Comp, Multiband, Noise Gate, De-Esser, Brick 1, Lookahead Limiter |
| Tone and color | RubyQ, SSL Strip, MixHead, Dope, Demon, Air, Dynamic EQ, Resonance, Exciter, Warm Drive, Ember Clip |
| Space | Skellay (separate Delay 2 / Delay 3), Tape Echo, Plate Room, Flang, Twin Chorus, Doubler, Stereo Stage |
| Utility | Trim, Level, Phrase Rider, Jet and additional modulation and shaping effects |

Search and filter the library, double-click to add, drag to insert or replace, drag headers to reorder, and use per-Crypt power, mix and gain. Named rack/effect presets, Dream Strips, undo/redo, A/B snapshots, scalable UI, sidechain controls and live monitoring are retained. The editor defaults to 70%; saved scale is recalled. Managed presets have a name-only save dialog with distinct names for duplicates and continued discovery of old bank folders. See the user guide for exact controls and current limits.

The VST3 manufacturer and plugin identifiers (`SkAu` / `SkRk`), existing parameter IDs and factory identities must be preserved. Latency depends on the selected chain; Bypass All preserves the reported rack latency. The standard build has retired the four obsolete DSP experiment switches; historical alternatives remain recoverable from Git. A successful build or renderer snapshot alone is not evidence of real-time or listening approval.

## Build and test

Use CMake 3.22+, a C++17 toolchain, and pinned JUCE 8.0.12. The builds are plugin-only: Windows and Linux x64 VST3, and macOS universal VST3 plus AU. No standalone target or package. Windows x64 VST3 is the initial beta target; Mac/Linux remain owner QA until native validation. Linux QA targets a pinned Ubuntu 24.04 runner, with an explicit ELF ABI gate before packaging; this is not a guarantee of compatibility on every distribution. Reuse the verified local source and dependency cache instead of fetching a new JUCE copy:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DJUCE_PATH=/path/to/JUCE-8.0.12 -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DSKELLIERE_BUILD_UI_RENDERER=ON
cmake --build build --config Release --target SkellierRack_VST3 SkelliereRackUIRenderer --parallel 2
sh tests/run_tests.sh
python -m unittest discover -s tests -p test_editor_captures.py -v
```

Use [Quick4's pinned repository contract](.quick4/project.json) with the real editor renderer, `--output` and `--full` captures, `--consolidated` catalog, `--preset-save-test`, independent VST3 hosting, and sustained timing/state tests. Inspect actual captures, including menus and interaction states, and run the strict `tools/validate_editor_captures.py` inventory check. For a synchronized synthetic audio/UI demonstration, `--interaction-film --output <empty-folder>` is a separate test-only mode. See [offline bootstrap](docs/QUICK4_OFFLINE_BOOTSTRAP.md).

The Windows build workflow runs portable DSP and sanitizer tests, builds and validates the VST3 with pluginval, and uploads a test artifact. The screenshot workflow builds the actual editor. CI artifacts are not a public release. After verification, copy the complete Windows VST3 bundle to `C:\Program Files\Common Files\VST3` and rescan the DAW.

## Source layout and release gates

- `Source/Modules.h`, `Source/RackModuleFactory.h` — stable effect IDs, metadata and engine dispatch.
- `Source/PluginProcessor.*`, `Source/RackPresets.h` — serial rack processing, parameters, state and presets.
- `Source/PluginEditor.*`, `Source/OriginalPanel.h`, `Source/Look.h` — real interface and hardware artwork.
- `SkellCore/` — shared DSP and UI; see `SkellCore/SOURCE_PROVENANCE.md` and its licenses folder.
- `tools/`, `tests/`, `docs/` — diagnostics, regressions, historical research and release evidence.

Before release, verify exact-commit Windows VST3 and pluginval, native editor captures, preset/state/automation compatibility, real vocal A/B, sustained multi-instance deadline performance and physical FL Studio lifecycle/sidechain tests. Review commercial redistribution and notices for all DSP, assets and JUCE. Do not promote a candidate or merge into main while any release gate is open.
