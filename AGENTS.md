# Smart Scaler Updater (SSU): instructions for coding agents

This file is for agents that read `AGENTS.md` (e.g. Codex). The project's working rules live in
[`CLAUDE.md`](CLAUDE.md): the guiding principle, the rules, toolchain pins, layout and pitfalls.
**Read it in full first; everything in it applies to you.** This file only adds what isn't written there.

## Start of every session
Read, in this order, before doing anything:
1. `CLAUDE.md`
2. `docs/specs/README.md` (spec index and statuses)
3. `docs/decisions.md`
4. `CHANGES.md`
5. The spec for the area you are working on (`docs/specs/NN-*.md`).

Project state lives in those files and in git, not in your memory. Check `git status` and
`git log --oneline -10` to see which branch you are on and what was last done.

## Working with Daniel
- **Who he is:** a veteran C++ desktop developer (hydrographic software). He knows C++, Qt-style desktop apps and
  native tooling well; he has no web or game-development background. Explain with C++/desktop concepts and avoid
  web or game-engine jargon.
- **Spec first.** No code for a new feature or behaviour change until its spec is written and Daniel has approved it.
  Update the spec in the same commit as any behaviour change.
- **Co-design.** Product shape (scope, UX, safety model) is decided *with* Daniel. Bring options with a
  recommendation, mark anything not agreed as open or draft, and don't finalise major designs alone. Ask your
  questions together, with your recommended answer first.
- **Simplicity (D2) beats convenience,** including his own requests: say so when another option asks less of the user.
- **Background and parallel work:** long builds, test runs, scans and downloads go in the background, and
  independent tasks run in parallel. Work that splits into independent parts is done by several agents at once, each in its own git worktree and build folder (CLAUDE.md rule 7).
- **Real game installs** (rule 6 in `CLAUDE.md`): change them only through SSU itself, never by hand or by script, and never
  The Elder Scrolls IV: Oblivion Remastered. New risky write paths are tried on copies first (`~/ssu-handcheck/run.sh`).
- **Close out before stopping:** commit, update the spec status, `docs/specs/README.md` and `CHANGES.md`, and
  end with a short report: what was done, where (branch, commit), and what Daniel needs to do next.
- Commit only on a `feature/*` branch (or small fixes on `main`); merge with `--no-ff` only when Daniel accepts.

## Building and running (Codex note)
Builds, tests and the app run inside the KDE Flatpak SDK (`./build.sh debug`, `./build.sh asan`; run command in
`CLAUDE.md`). **Flatpak cannot start inside Codex's sandbox** (checked 2026-10-06: bubblewrap can't create its
namespaces, and `ldconfig` can't write `/run`). Request to run these commands outside the sandbox (escalated)
rather than trying to work around it, or ask Daniel to allow them.
