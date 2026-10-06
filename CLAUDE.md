# Smart Scaler Updater (SSU): working rules

Applies to all work under `~/Documents/SSU`.

## Guiding principle (overrides convenience; read first)

**SSU is a streamlined, simple process that asks as little of the user as possible.** Every decision, from product scope to a single button, is judged by this principle: fewer steps, fewer choices to make, sensible automatic defaults, nothing the user has to understand to get the good result.

- This applies to Daniel's own requests too. If something he asks for (now or later) works against the principle, or another option would serve it better, **say so and suggest the alternative** before building it. Earlier decisions are not exempt: re-raise one if the principle argues against it.
- Prefer the app deciding over the user deciding. Choices still matter, so expose them as overridable defaults rather than as required steps.
- Reason: the existing tools are either unavailable on Bazzite (DLSS Swapper) or have an unintuitive workflow and UI (DLSS Updater). Simplicity is what sets SSU apart. Recorded as decision D2 in `docs/decisions.md`.

## Rules

1. **Spec-driven development.** Every feature starts as a spec in `docs/specs/` (problem, numbered required behaviour, settings/defaults, verification, status). Get Daniel's approval before writing code. Update the spec in the same commit as any behaviour change. Verify against the spec and update its status.
2. **Co-design.** SSU's product shape (scope, platforms, UX, safety model) is designed *with* Daniel, not filled in solo. Bring options with a recommendation; mark anything not yet agreed as **open** or **draft**. Small, clearly scoped work inside an approved spec can be done without asking.
3. **Decisions are recorded.** Choices that affect several specs (language, UI toolkit, platforms, where upscaler DLLs come from) go in `docs/decisions.md` with the date, the options considered and why. Specs link to them rather than repeat them.
4. **Branches.** `main` holds approved specs and working code. Each spec (or spec phase) gets a `feature/<topic>` branch. Spec, code and status updates go there. Merge into `main` with `--no-ff` once it's verified or Daniel accepts it. Small fixes and status updates may go straight on `main`. Delete merged feature branches.
5. **Latest tools.** Use the latest stable release of every tool and library, unless something is pinned. Record pins and the reason in the table below.
6. **Never touch a real game install without a backup.** Until the backup/restore spec is built and verified, test only against copies or test fixtures, never Daniel's installed games.
7. **Context health.** Tell Daniel when `/clear` or `/compact` would help. Before suggesting either, close out the session: commit, update spec statuses, `CHANGES.md` and memory, and note next steps.

## Toolchain pins

| Tool | Version | Why |
|---|---|---|
| (none yet: C++ / Qt 6 on the latest KDE Flatpak runtime, D10; versions pinned when the first code is written) | | |

## Layout

| Path | What |
|---|---|
| `docs/specs/` | Specs, index and status in `docs/specs/README.md`; template in `00-template.md` |
| `docs/decisions.md` | Cross-cutting decisions (ADR-style log) |
| `CHANGES.md` | Human-readable summary of what has been built, with status |
| `README.md` | What SSU is, for someone landing on the repo |

## Pitfalls learned

(none yet)
