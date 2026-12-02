# Skelliere Rack agent instructions

Follow the shared [`SkellWorld/AGENTS.md`](https://github.com/skellyruno/SkellWorld/blob/main/AGENTS.md) baseline. This document is additive and applies to this plugin.

- Preserve the current VST3 plugin ID (`SkAu` / `SkRk`), bundle ID, existing APVTS parameter IDs (`in`, `out`, `bypass`, `s{slot}_type`, `s{slot}_on`, `s{slot}_k{knob}`), type indices and factory preset names. Migration tests are required before incompatible changes.
- The rack contains 21 crypts; pre-release slot capacity expansion is approved. Preserve stable parameter ID strings and verify the full 1–21 range; only the first Tune module is processed. Do not silently reassign extra Tune instances or change the one-Tune latency contract.
- Any bypass path must match the pitch engine's reported latency when a Tune slot exists. Check mode transitions and both mono/stereo with odd block sizes.
- Run `sh tests/run_tests.sh` plus ASan/UBSan whenever DSP is modified. Test against real vocals and a DAW before making any sound-quality or release claims.
- Check JUCE dependency availability, real VST3 builds, pluginval/FL Studio, and SkellCore/Quick4 real editor screenshots where supported. No mockup screenshots.
- Use feature branches and draft PRs; never merge an unverified change. Only cancel superseded pull-request CI runs. Preserve successful main, release and manually triggered jobs.
- Check `SkellCore/SOURCE_PROVENANCE.md` and license terms before distributing bundled upstream source in a public repository. Do not assume that all included engines are MIT just because the Tune files are.

- Build only Windows VST3 in routine plugin CI. Retain portable DSP/sanitizer tests on Ubuntu and real Windows editor screenshot verification; do not add macOS or Linux plugin builds unless requested.

## Single release-candidate workflow

- PR #5 is the only active integration draft; main is the protected-by-policy release baseline. Keep prior refs for reproducibility, not parallel development. Consult `docs/RELEASE_CONSOLIDATION_20261202.md` for branch dispositions and gates. Never promote experimental switches or obsolete faceplate artwork simply to combine histories.
- Use the pinned [Quick4 standard](https://github.com/skellyruno/quick4/blob/da1ce7221fc81e6d1bd4658cb220a0a4a0ae81a5/docs/REPOSITORY_STANDARD.md) and `.quick4/project.json`. Run `python /local/quick4/quick4.py --quick4-tool repo_contract --project . --juce /local/verified/juce --build /local/offline-build` before the native audit. The current renderer uses the six-scene protocol with the preset-save test; do not reuse the older main-derived four-scene contract. Run the project-specific strict inventory validator, full catalog, native host timing and state recall as well. Contract readiness is not a release pass.
- Reuse offline dependencies and local build caches. The offline dependency exporter and Motion interaction take are manual QA workflows only, not automatic release jobs. Preserve all previous build artifacts and use fresh capture output directories.
