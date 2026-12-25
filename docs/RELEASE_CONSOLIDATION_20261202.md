# Skelliere 0.3.0 release consolidation — 2026-12-02

**Release HOLD.** The only active integration target is draft PR #5, based on main 614e0eb. Audited baseline e17970cfaf8e09658a8535c908aa02b93be24eb3. This batch consolidates QA/infrastructure, not experimental production DSP. Main must not advance until release gates pass.

## Historical branch inventory and disposition

| Historical branch | Audited head | Disposition |
|---|---|---|
| dev/skelliere-rack-v0.1-audit | 2f224ce6b81f8f6842ddb9ad585262af67f00efb | Already ancestor |
| feature/additional-rack-artwork | cf4539132680e11ccc3735e0289edfe68b518b19 | Already ancestor |
| fix/native-delay-render-continuity-20261127 | 95778a1054d52935c441fd4663025c95ad36df31 | Already ancestor; PR #4 superseded |
| research/advanced-rack-dsp-20261127 | 6eb0951f3c6be234e7c28a52e33daf05e4e3487f | Already ancestor; research stays opt-in |
| research/hybrid-room-refinement-20261128 | f91a6b4e506c44476c0a354c5c63ac0fb8db0134 | Already ancestor; research stays opt-in |
| feature/air-lift-artwork | aedf600a78b211e63a81b5a5cce6a23c75d80e5e | Superseded by original Air faceplate; old overlay/CMake not imported; PR #2 superseded |
| feature/quick4-rollout-20261202 | 84db3e1dd48fa1ead944d8f22e3be47fe5f9a684 | Ported contract to current six-scene renderer and preset-save tests; PR #6 superseded |
| infra/quick4-offline-juce-8.0.12 | c8ddebdb640de4a76436db742c52c3d4c12251c4 | Ported verified offline exporter and instructions; manual only |
| staging/motion-native-interaction-20261127 | 965d637a40948fc447693e5eec8c7464242af230 | Ported synchronized real UI/audio capture to current renderer, separate CLI mode, manual optional video encode |

Historical refs and all commits remain recoverable. The approved original faceplates, production Source tree 242f80785856a1bc21ffa064c1143d58a5e5cd21, SkellCore tree bd5f94a04796c8df75baa57fc90713aa67c1416c, parameter IDs, recipes and CMake configuration are unchanged. Do not embed legacy artwork or promote unapproved research. No private vocal recordings added. Standard product catalog: 38 visible effects, 21 factory presets, 21 Crypts (checked against compiled catalog).

## CI and QA repairs

- e17970c Windows VST3, pluginval, portable/sanitizer checks, SkellCore and source export passed (runs 46946445123, 46946445054, 46946445083). UI run 46946444988 compiled and passed processor, timing-diagnostic and managed preset tests, then failed strict inventory on the new rack_drag_insert_seam.png. Full/catalog capture did not execute.
- Corrected required inventory (51 quick, 91 full), explicit test for missing insertion seam; existing strict unexpected-file/missing-file rules retained. Five Python tests and strict C++ capture CLI regression passed locally. CLI regression now included in portable suite. Six workflow YAML files parsed.
- One push/PR check path for active candidate; main, tags and manual builds retained. No release jobs canceled. Quick4 contract uses current renderer, preset-save enabled. Motion capture separate from regular UI smoke, manual only. Old asset branch not revived.
- Actual exact baseline source export and verified offline JUCE 8.0.12 (29396c22c93392d6738e021b83196283d6e4d850) recovered. Library Quick4 cache SHA256 635863f6d0787e7a8e86e68a7036781f08eb22c4993ba57593f2b195927a4c9d; QA V3 SHA256 ccc9cff6b7acef681275f3c8726f896de77347d0bf06e8dba72e5f3b538f9114. Matching Debian development artifact verified and used in private overlay (no system replacement); CMake offline Release native VST3 and real editor renderer both linked. Local archive excluded two legacy artwork ZIPs, not used in build; retained in repository history. Native capture/host results tracked separately in PR.
 
## Release gates

- Exact consolidated Windows build, pluginval and all required CI; current candidate checks must pass.
- Actual Quick4 quick/full/catalog and named-preset captures inspected; verify menus, scale, insertion, undo/redo, close/reopen.
- Sustained independent host active-chain stress, zero deadline misses in defined test conditions, allocation/memory and latency validation. Prior high-rate host run had 11 misses; not a pass.
- Normal-input same-take vocal A/B and owner sound approval; physical Windows FL Studio recording, project recall, sidechain, automation and lifecycle checks. Extreme-quiet recovery is not a release gate.
- Audit redistribution rights and notices: JUCE license, VoiceShift AGPL provenance, owner-provided Skellay temporary public testing permission versus commercial redistribution, and artwork/other engine licenses. No commercial permission inferred from prior test permission.
- Verify package identity, installer or bundle delivery, version and checksum, rollback reference. No stable release, distribution or merge until all gates pass.
