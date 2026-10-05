# Decisions

Cross-cutting decisions that several specs depend on. Newest last. Each entry: date, the decision, options considered, why. A decision is changed by adding a new entry that supersedes the old one, not by editing it.

| # | Date | Decision | Status |
|---|---|---|---|
| D1 | 2026-10-05 | Develop SSU with spec-driven development (`docs/specs/`) | Accepted |
| D2 | 2026-10-05 | Guiding principle: as little work from the user as possible | Accepted |
| D3 | 2026-10-05 | Bazzite is the primary platform; others only where nearly free | Accepted |
| D4 | 2026-10-05 | GUI first, run on demand; CLI if nearly free | Accepted |
| D5 | 2026-10-05 | Scope: every upscaler brand and feature | Accepted |
| D6 | 2026-10-05 | SSU runs as a background service; the GUI configures it (supersedes D4's "on demand") | Accepted |
| D7 | 2026-10-05 | Every automatic choice is a default the user can override | Accepted |
| D8 | 2026-10-05 | Discover games in Steam and other launchers' usual locations | Accepted |
| D9 | 2026-10-05 | The user chooses service or on-demand at first launch; service is the default (amends D6) | Accepted |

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
**Date:** 2026-10-05. **Status:** Accepted; the run model is superseded by D6.

The GUI is the primary, and Daniel's only, use case. A CLI is added if it falls out of the design cheaply (for example, a thin front end on the same core). SSU runs on demand.

## D5: Scope
**Date:** 2026-10-05. **Status:** Accepted.

All upscaler brands (NVIDIA DLSS, AMD FSR, Intel XeSS) and all their features (super resolution, frame generation, ray reconstruction, …). Build order may be phased; scope is not reduced.

## D6: Background service
**Date:** 2026-10-05. **Status:** Accepted. **Supersedes** the "runs on demand" part of D4.

SSU runs as a service that keeps installed games upgraded without the user starting anything. The GUI configures the service and shows what it has done. *Upgrade all* remains as "run a pass now".

Why: D2. On-demand use means the user has to remember to run it, and a game update can undo an upgrade without anyone noticing. A service removes both problems. How it starts (Flatpak background portal or a `systemd --user` unit) is decided in spec 01 / P6.

## D7: Overridable defaults
**Date:** 2026-10-05. **Status:** Accepted.

SSU decides automatically (source, upgrade method, which games and features), and every one of those choices can be overridden by the user, globally or per game. An override is never a required step.

## D8: Game discovery beyond Steam
**Date:** 2026-10-05. **Status:** Accepted.

Steam is the main case, but SSU also looks in the usual locations used by other launchers (Heroic, Lutris, Bottles, …), even though Daniel doesn't use them much.

## D9: Service or on demand, chosen at first launch
**Date:** 2026-10-05. **Status:** Accepted. **Amends** D6.

The first-launch confirmation also asks whether SSU runs as a background service or only on demand. Service is the default, so accepting the default takes no extra step. In on-demand mode, **Update All** and the Settings **Run now** buttons do the work.

Why: Daniel wants users who don't want a background process to be able to opt out. It is consistent with D7 (overridable defaults) and costs D2 nothing as long as the question shares the first-launch screen.

<!-- Still to decide with Daniel: implementation language and UI toolkit,
     packaging/service start-up, backup model (spec 01 P1-P7). -->
