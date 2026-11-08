# Smart Scaler Updater (SSU): working rules

Applies to all work under `~/Documents/SSU`.

## Guiding principle (overrides convenience; read first)

**SSU is a streamlined, simple process that asks as little of the user as possible.** Every decision, from product scope to a single button, is judged by this principle: fewer steps, fewer choices to make, sensible automatic defaults, nothing the user has to understand to get the good result.

- This applies to Daniel's own requests too. If something he asks for (now or later) works against the principle, or another option would serve it better, **say so and suggest the alternative** before building it. Earlier decisions are not exempt: re-raise one if the principle argues against it.
- Prefer the app deciding over the user deciding. Choices still matter, so expose them as overridable defaults rather than as required steps.
- Reason: the existing tools are either unavailable on Bazzite (DLSS Swapper) or have an unintuitive workflow and UI (DLSS Updater). Simplicity is what sets SSU apart. Recorded as decision D2 in `docs/decisions.md`.

## Rules

1. **Spec-driven development.** Every feature starts as a spec in `docs/specs/` (problem, numbered required behaviour, settings/defaults, verification, status). Get Daniel's approval before writing code. Update the spec in the same commit as any behaviour change. Verify against the spec and update its status. **The spec is sacred (Daniel): no spec drift, ever.** Specs are what carries the project across sessions, so they must always describe exactly what the code does. Before committing any change, search every spec (summary, proposals, required behaviour, settings, verification, open questions) and `CHANGES.md` for text the change made stale, and fix it in the same commit. When parallel agents build parts of a spec, the lead does this sweep after merging; agents' reports don't replace it.
2. **Co-design.** SSU's product shape (scope, platforms, UX, safety model) is designed *with* Daniel, not filled in solo. Bring options with a recommendation; mark anything not yet agreed as **open** or **draft**. Small, clearly scoped work inside an approved spec can be done without asking.
3. **Decisions are recorded.** Choices that affect several specs (language, UI toolkit, platforms, where upscaler DLLs come from) go in `docs/decisions.md` with the date, the options considered and why. Specs link to them rather than repeat them.
4. **Branches.** `main` holds approved specs and working code. Each spec (or spec phase) gets a `feature/<topic>` branch. Spec, code and status updates go there. Merge into `main` with `--no-ff` once it's verified or Daniel accepts it. Small fixes and status updates may go straight on `main`. Delete merged feature branches.
5. **Latest tools.** Use the latest stable release of every tool and library, unless something is pinned. Record pins and the reason in the table below.
6. **Real game installs change only through SSU's own safe path.** Since spec 06 was verified (2026-10-07, Daniel's go-ahead), Daniel's installed games may be changed by SSU itself (`GameWriter`, which keeps each original first), never by hand-written scripts or ad-hoc file copies. **Never The Elder Scrolls IV: Oblivion Remastered** (Daniel is playing it), not even a copy of its folder. Automated tests still use fixtures only. For risky new write paths (e.g. spec 07's first *Upgrade games* runs), test first on reflink copies with `~/ssu-handcheck/run.sh` (a separate home, so SSU sees only `~/ssu-handcheck/games`).
7. **Background and parallel work** (from Daniel). Run network tasks (downloads, installs, fetches) and slow tasks (compiling, long test runs, big scans) as background tasks, never in the foreground. Run independent tasks in parallel, e.g. two builds or a build and a file survey, instead of one after another. **Work that splits into independent parts is done by several agents in parallel**, not by one agent in sequence: give each agent its own git worktree (`git worktree add .claude/worktrees/<name> -b <branch>`), its own build folder and a clear list of files it owns. The lead agent then merges the branches, runs the full tests and removes the worktrees.
8. **Context health.** Tell Daniel when `/clear` or `/compact` would help. Before suggesting either, close out the session: commit, update spec statuses, `CHANGES.md` and memory, and note next steps.

## Toolchain pins

| Tool | Version | Why |
|---|---|---|
| KDE runtime and SDK | `org.kde.Sdk//6.11` | Latest KDE Flatpak runtime (D10). Builds and tests run inside it, so the compiler and Qt match what the Flatpak ships |
| Qt | 6.11.2 | Ships with the KDE 6.11 runtime |
| GCC | 15.2 | The SDK's compiler |
| C++ standard | C++23 | Latest standard GCC 15 fully supports |
| CMake, Ninja | 4.4.2, 1.13.2 | From the SDK |

## Layout

| Path | What |
|---|---|
| `docs/specs/` | Specs, index and status in `docs/specs/README.md`; template in `00-template.md` |
| `docs/decisions.md` | Cross-cutting decisions (ADR-style log) |
| `CHANGES.md` | Human-readable summary of what has been built, with status |
| `README.md` | What SSU is, for someone landing on the repo |
| `AGENTS.md` | Entry point for other coding agents (Codex): points here and adds what lives only in Claude's memory |
| `src/core/` | `ssucore` library: game discovery, library detection, the shared scan pass and saved last scan (`Scan.h`), structured logging (`Log.h`); spec 05's library sources, checks and download pass (`LibrarySources.h`), library store (`LibraryStore.h`; the scan's file records are `LibraryRecords.h`), code signature check (`Authenticode.h`, OpenSSL); spec 06's kept originals (`Originals.h`), the only writer into game folders (`GameWriter.h`), per-game choices (`GameChoices.h`), vendor release lists (`VendorVersions.h`) and applying choices (`ChoiceApplier.h`); spec 07's *Upgrade games* task (`GameUpgrader.h`) and its detectors (`AntiCheat.h`, `Gpus.h`, `SteamRunning.h`, `LaunchOptions.h`); real paths behind Flatpak document-portal paths (`PortalPaths.h`, spec 04 W10) |
| `src/app/` | `ssugui` library (window, tabs, models) and the `ssu` executable (spec 04); spec 06's game panel selectors (`VersionSelector.h`, rows in `SelectorRows.h`) and `ChoiceController.h`, which runs picks, waiting choices, game updates, uninstalls and Restore all off the GUI thread; spec 07's `UpgradeController.h` runs *Upgrade games* |
| `src/cli/` | `ssu-scan`, the command-line front end (spec 04 W12); takes discovery options as arguments, never the window's settings. `--download <dir>` runs a library download pass into that store (needs `--share=network`) |
| `tests/` | QtTest tests. Fixtures in `tests/fixtures/`, recorded GitHub responses in `tests/fixtures/github/`; real DLLs copied (and a few downloaded from the SDKs) by `tests/fetch-real-dlls.sh` into a git-ignored folder. Tests never use the network |
| `data/catalogue.json` | The built-in catalogue of known upscaler libraries (spec 03 L1) |
| `data/anticheat.json` | AreWeAntiCheatYet's list, trimmed (spec 07 U4.2; MIT, `data/anticheat.LICENSE`) |
| `data/authenticode-roots.pem` | The only root certificates trusted for vendor signatures (spec 05 S4.2) |
| `build.sh` | `./build.sh debug` or `./build.sh asan` builds and runs the tests inside the SDK (`flatpak run`). Run the window: `flatpak run --filesystem=home --socket=wayland --socket=fallback-x11 --share=ipc --share=network --device=dri --command=build-debug/src/app/ssu org.kde.Sdk//6.11` from the repo |

## Pitfalls learned

- moc can't parse raw string literals (`R"(...)"`) in a file with `Q_OBJECT`: it silently generates nothing and the link fails with "undefined reference to vtable". Put sample data in `tests/fixtures/samples/` or use escaped strings.
- Code that runs on the global thread pool must not call `scanLibraries` (it blocks on the same pool); the window's scan uses its own `QThread`.
- A `QList` shared between threads must be read with `.at()` or through a const reference: non-const `operator[]` detaches (copies) it, a data race ASan reports as use-after-free.
- GitHub's unauthenticated API allows 60 requests per hour per IP, shared with everything else on the machine. Use the recorded responses in `tests/fixtures/github/`; a real pass costs 3-7.
- `QT_NO_CAST_FROM_ASCII` is on: write string literals as `u"..."_s` (or `"..."_L1` for JSON keys).
- A fresh git worktree has no `tests/fixtures/real-dlls/` (git-ignored), and some `tst_choicecontroller` tests fail without it: copy the folder from the main checkout before building there.
- `./build.sh debug -R a|b` breaks: the arguments go into an `sh -c` string, so `|` becomes a pipe. Pass one test name, or quote the alternation twice (`-R "'a|b'"`).
