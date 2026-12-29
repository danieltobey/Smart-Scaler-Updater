# SSU specs

## Process

1. **Spec first.** A new feature starts as a spec in this folder, copied from [`00-template.md`](00-template.md): the problem, numbered required behaviour, settings and defaults, and how it will be verified. It is reviewed and approved before any code is written.
2. **Build to the spec.** Changes to a feature's behaviour update its spec in the same commit.
3. **Verify against the spec.** Each spec's *Verification* steps are run (automated tests where possible, by hand otherwise), then its status is updated here and in the spec.

Specs are numbered in the order they're started; numbers are never reused. Decisions that span specs live in [`../decisions.md`](../decisions.md).

## Status key

| Status | Meaning |
|---|---|
| ✅ Verified | Built, and every verification step passed |
| 🟡 Built | Implemented, not yet (fully) verified |
| 🟢 Approved | Spec approved; ready to build |
| 📝 Draft | Being written; open questions remain |
| ⬜ To be specified | Identified, nothing written yet |

## Specs

| Spec | Status |
|---|---|
| [01 Product overview](01-product-overview.md) | 🟢 Approved (round 10; built through follow-on specs) |
| [02 Game discovery](02-game-discovery.md) | ✅ Verified (phase 1, including R9 *Update pending*) |
| [03 Library detection and versioning](03-library-detection.md) | ✅ Verified (phase 1; cold-disk timing still to measure) |
| [04 Main window and settings](04-main-window.md) | ✅ Verified (phase 1, with task-controls and Update pending refinements) |
| [05 Library sources and integrity](05-library-sources.md) | ✅ Verified (phase 1) |
| [06 Version choice and originals](06-version-choice.md) | ✅ Verified (phases 1 and 2) |
| [07 Upgrading games](07-upgrading-games.md) | 🟡 Phase 1 built; by-hand re-check of the anti-cheat display (round 3) pending |
| [08 DLSS presets](08-dlss-presets.md) | 📝 Draft (problem and options only) |
| [09 Games from launchers inside Wine prefixes](09-prefix-launchers.md) | 📝 Draft (options and proposed behaviour; open questions for Daniel) |
