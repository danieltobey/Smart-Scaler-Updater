# Decisions

Cross-cutting decisions that several specs depend on. Newest last. Each entry: date, the decision, options considered, why. A decision is changed by adding a new entry that supersedes the old one, not by editing it.

| # | Date | Decision | Status |
|---|---|---|---|
| D1 | 2026-10-05 | Develop SSU with spec-driven development (`docs/specs/`) | Accepted |

## D1: Spec-driven development
**Date:** 2026-10-05. **Status:** Accepted.

Every feature is specified and approved before it is built, then verified against its spec. Process and status key: `docs/specs/README.md`.

<!-- Expected early decisions, to be made with Daniel during the spec phase:
     target platforms; implementation language and UI toolkit; where upscaler
     libraries come from (and licensing); backup/restore model. -->
