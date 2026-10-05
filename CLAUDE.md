# Smart Scaler Updater (SSU): working rules

Applies to all work under `~/Documents/SSU`.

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
| (none yet: the language and toolkit are chosen in the spec phase, see `docs/decisions.md`) | | |

## Layout

| Path | What |
|---|---|
| `docs/specs/` | Specs, index and status in `docs/specs/README.md`; template in `00-template.md` |
| `docs/decisions.md` | Cross-cutting decisions (ADR-style log) |
| `CHANGES.md` | Human-readable summary of what has been built, with status |
| `README.md` | What SSU is, for someone landing on the repo |

## Pitfalls learned

(none yet)
