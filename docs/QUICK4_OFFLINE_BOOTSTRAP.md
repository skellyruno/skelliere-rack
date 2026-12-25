# Offline Quick4 dependency bootstrap

Reuse the verified Library source/dependency cache first. The historical [offline exporter run](https://github.com/skellyruno/skelliere-rack/actions/runs/45877507953) already provides JUCE 8.0.12 (`29396c22c93392d6738e021b83196283d6e4d850`) and Debian 13 development package artifacts. Only manually dispatch `.github/workflows/quick4-offline.yml` if a matching recovery artifact is actually missing. It is not a routine CI build.

1. Verify the JUCE archive SHA256SUMS.txt and JUCE_COMMIT.txt; extract the pinned source and pass its absolute path as JUCE_PATH. Preserve the JUCE license.
2. Verify the Debian kit outer hash, inner SHA256SUMS.txt, architecture, and package versions. Use matching development packages in a disposable compatible machine or a selective private overlay. Never replace system glibc, DNS, compiler libraries or core system headers to force a build. Runtime libraries and development header versions must be reviewed before use.
3. Configure the real rack using `cmake -S . -B build-quick4 -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_PATH=/absolute/path/JUCE-8.0.12 -DSKELLIERE_BUILD_UI_RENDERER=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON`. Resume the matching build cache; build SkelliereRackUIRenderer and SkellierRack_VST3.
4. Run the pinned current Quick4 contract, `--output <fresh-folder>` and `--full` captures, `--consolidated`, and `--preset-save-test`. Run `tools/validate_editor_captures.py`, inspect the actual captures, repair and recapture. Test the actual VST3 with independent native hosting and state/timing checks. Windows and physical FL Studio validation remain separate gates.

Do not modify system DNS, hardcode GitHub IPs or disable TLS. An archive or successful configuration is not proof of native compilation, timing, or release approval.
