# Decisions

Cross-cutting decisions that several specs depend on. Newest last. Each entry: date, the decision, options considered, why. A decision is changed by adding a new entry that supersedes the old one, not by editing it.

| # | Date | Decision | Status |
|---|---|---|---|
| D1 | 2026-10-05 | Develop SSU with spec-driven development (`docs/specs/`) | Accepted |
| D2 | 2026-10-05 | Guiding principle: as little work from the user as possible | Accepted |
| D3 | 2026-10-05 | Bazzite is the primary platform; others only where nearly free | Accepted |
| D4 | 2026-10-05 | GUI first, run on demand; CLI if nearly free | Accepted |
| D5 | 2026-10-05 | Scope: every upscaler brand and feature | Accepted |

## D1: Spec-driven development
**Date:** 2026-10-05. **Status:** Accepted.

Every feature is specified and approved before it is built, then verified against its spec. Process and status key: `docs/specs/README.md`.

## D2: Guiding principle — as little work from the user as possible
**Date:** 2026-10-05. **Status:** Accepted. **Applies to every other decision, including earlier ones.**

SSU is a streamlined, simple process that requires as little work from the user as possible. This principle shapes all other decisions. When anything Daniel or an agent proposes works against it, or another option serves it better, the alternative is raised before building, even if that means revisiting an accepted decision.

Why: DLSS Swapper doesn't run on Bazzite. DLSS Updater, the main alternative, has an unintuitive workflow and UI. SSU's reason to exist is being the simple one.

## D3: Platforms
**Date:** 2026-10-05. **Status:** Accepted.

Bazzite is the primary target: the best experience must be on Bazzite, and it is what we test on. Other Linux distros, Steam Deck/SteamOS, Steam Frame, Windows and Mac are considered only where support follows almost for free from the Bazzite build. They never cost Bazzite anything.

## D4: Interface and run model
**Date:** 2026-10-05. **Status:** Accepted (run model open to revision under D2).

The GUI is the primary, and Daniel's only, use case. A CLI is added if it falls out of the design cheaply (for example, a thin front end on the same core). SSU runs on demand.

## D5: Scope
**Date:** 2026-10-05. **Status:** Accepted.

All upscaler brands (NVIDIA DLSS, AMD FSR, Intel XeSS) and all their features (super resolution, frame generation, ray reconstruction, …). Build order may be phased; scope is not reduced.

<!-- Still to decide with Daniel: library sources (user picks from suggested
     sources), implementation language and UI toolkit, packaging, backup model. -->
