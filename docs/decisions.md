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
| D9 | 2026-10-05 | The user chooses service or on-demand at first launch; service is the default (amends D6) | Superseded by D11 |
| D10 | 2026-10-05 | C++ and Qt 6 Widgets on the KDE Flatpak runtime | Accepted |
| D11 | 2026-10-05 | Service vs on demand is the "Run at startup" switch in Settings and the tray menu (replaces D9's first-launch question) | Accepted |
| D12 | 2026-10-05 | Run at startup is on by default | Superseded by D13 |
| D13 | 2026-10-05 | Nothing runs without the user's permission; update presets; three run options that follow the permission | Accepted |
| D14 | 2026-10-05 | Undo keeps every past version | Superseded by D16 |
| D15 | 2026-10-06 | Libraries come from the vendors' GitHub SDK repositories, kept only if vendor-signed; no source choice in Settings for now | Accepted |
| D16 | 2026-10-06 | Undo becomes a per-game version choice (Latest by default, any release down to the launch version, Original); only originals are kept | Accepted (direction) |
| D17 | 2026-10-07 | Swapping files is the only upgrade method; Proton's and NVIDIA's launch-option upgrades are only noticed; GPU-aware has no switch | Accepted |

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
**Date:** 2026-10-05. **Status:** Superseded by D11. **Amends** D6.

The first-launch confirmation also asks whether SSU runs as a background service or only on demand. Service is the default, so accepting the default takes no extra step. In on-demand mode, **Update All** and the Settings **Run now** buttons do the work.

Why: Daniel wants users who don't want a background process to be able to opt out. It is consistent with D7 (overridable defaults) and costs D2 nothing as long as the question shares the first-launch screen.

## D10: Language and UI toolkit
**Date:** 2026-10-05. **Status:** Accepted. Daniel delegated the choice (spec 01, P7), judged by the stability, simplicity and speed of the end product.

**C++ (latest standard the runtime's compiler supports) with Qt 6 Widgets, on the KDE Flatpak runtime.** One binary: the window and the background service are the same program, and the service runs without a window.

Options considered:
- *C++ / Qt 6 Widgets (chosen).* Native look on KDE (Daniel's desktop, Bazzite's default). Everything the spec needs is built in or in KDE Frameworks: table view with hideable columns, tray icon (StatusNotifierItem), notifications, file watching, thread pool for parallel tasks, D-Bus for the portals. The KDE runtime ships it, so the Flatpak stays small. Fast start and low memory for an always-running service. Mature and stable. Daniel can read the code.
- *C++ / Qt Quick + Kirigami.* KDE's modern look, but its table views are weaker than Widgets' for the Games table, and the extra QML layer adds complexity for no gain here.
- *Python + PySide6.* Simple to write, but slower to start and heavier for a process that runs all day, and errors show up at run time, not at compile time.
- *Rust + GTK4/libadwaita.* Looks foreign on KDE, and libadwaita has no tray icon.
- *Rust + Qt (cxx-qt), Slint, Tauri, egui.* Bindings or immature tray/table support add risk without a benefit we need.

Risk: C++ memory errors. Mitigated by Qt's object ownership, avoiding manual memory management, and running the tests under sanitizers.

## D11: Run at startup replaces the first-launch service question
**Date:** 2026-10-05. **Status:** Accepted. **Supersedes** D9.

First launch opens on the Settings tab (Daniel). Whether SSU runs as a service is the **Run at startup** switch, in Settings and in the tray menu. When it is off, SSU works only while it's open. It uses the desktop's background portal. If the desktop doesn't allow that, the switch opens a dialog explaining how to turn autostart on or off by hand.

## D12: Run at startup defaults to on
**Date:** 2026-10-05. **Status:** Superseded by D13. **Completes** D11.

Run at startup is on by default (Daniel, on recommendation).

Why: D2 and D6. With it off, the default schedules only run while the window is open, so most users would never get automatic upkeep, and a game update could silently undo an upgrade. Turning it off is one click in Settings or the tray menu (D7). Cost: the first launch may show the desktop's background-permission prompt once (whether KDE prompts is to verify).

## D13: Nothing runs without permission
**Date:** 2026-10-05. **Status:** Accepted. **Supersedes** D12, **amends** D11.

From Daniel, for the end user's peace of mind: SSU does nothing automatically until the user allows it. Before that it doesn't even read game folders (the Games table starts empty).
- An **Update preset** dropdown at the top of Settings gives reasonable presets in one choice. The default is *Manual only*. Each task has its own **Automatic** box (with a frequency) and **Manual** box (included in Update All).
- Three **run options**: *Run at startup*, *Run at startup in the background* (only when both others are on), *Run in the background* (close to tray). They start off and turn on together when the user first makes a task automatic.
- A pause lasts across restarts.

Options considered: a single master "Automatic updates" switch, or per-task boxes starting unticked; Daniel chose presets. D12 (startup on from first launch) was itself an action taken without permission.

Why it still serves D2: one dropdown choice gives the permission and sets everything, the run options follow by themselves, and the user never has to wonder what SSU is doing behind their back.

## D14: Undo keeps every past version
**Date:** 2026-10-05. **Status:** Superseded by D16.

For each library file, SSU keeps a list of every version the game has used, not only the original, and Undo can go back to any of them. DLSS Updater keeps only the original (one `.dlsss` per file); its backups become the first entry of the list (spec 03 L6).

Later refinement (Daniel): a thumbs up or thumbs down for each version in the list. To decide in the backup spec, judged by D2: rating is never a required step, and SSU uses the ratings itself (e.g. never upgrading back to a thumbs-down version, or going back to the last thumbs-up one), so a rating saves the user work later.

## D15: Library sources are the vendors' repositories, checked by signature
**Date:** 2026-10-06. **Status:** Accepted (Daniel, spec 05 Q1). **Amends** spec 01's *Upscaler Library Source* setting.

SSU downloads upscaler libraries from NVIDIA's, AMD's and Intel's own GitHub SDK repositories, and keeps a file only if it carries a valid code signature from the brand's vendor (spec 05 S4). There is no per-manufacturer source choice in Settings for now.

Options considered: a source dropdown per manufacturer with community collections (DLSS Swapper's, DLSS Updater's) as alternatives; an SSU-maintained signed list of files (puts ongoing upkeep on SSU's maintainer, and SSU breaks if it lapses).

Why: D2. Because every file must be vendor-signed whatever its source, another source could only add versions the vendor didn't publish in its SDK; today the community collections' newest equal the SDKs. A choice nobody has a reason to make is left out. Sources are designed so one can be added later behind the same checks.

## D16: Version choice replaces undo; only originals are kept
**Date:** 2026-10-06. **Status:** Accepted as a direction (Daniel, spec 06 round 1). **Supersedes** D14, **amends** spec 01 items 10 and 12 and its *Backup* line.

Instead of *Undo this game* and a history of every version, each upscaler in a game's panel has a version selector: *Latest* (default, follows the newest version), any vendor release down to and including the game's launch version, and *Original*. Picking a version locks the game to it, downloading it if needed. Notes and thumbs up/down sit beside the selector, per game and version, for reference only (they never change what SSU does). Files that must be paired share one selector (no FSR FG column). The only files SSU keeps from a game are its original upscaler files, removed when the game is uninstalled. SSU never deletes, moves or changes other tools' files.

Options considered: D14's full version history with Undo (spec 06 round 1). Daniel: versions older than the game's launch version have no use, and a history of every file the game ever had is more than is needed.

Why it serves D2: one control per upscaler does undo, pinning and rollback, and *Latest* needs no action at all. Keeping originals matters more than it first seemed: 10 of Daniel's library folders have DLSS 310.7.128 as original, a build NVIDIA never published (spec 06 facts).

## D17: Swapping files is the only upgrade method
**Date:** 2026-10-07. **Status:** Accepted (Daniel, spec 07 round 1). **Amends** spec 01 items 4, 5, 6 and 10, its *Upgrade method (was P1)* and *GPU-aware* lines and its Settings table.

SSU upgrades games only by swapping files in the game folder (method A, through spec 06's safe write). It never writes launch options and never changes a game's Proton. Methods B (`PROTON_*_UPGRADE`) and C (`PROTON_ENABLE_NGX_UPDATER` with driver overrides) are dropped. When a game's launch options already use one of them, SSU says so in the game panel (spec 07 U3a). The per-game *method* override goes away. GPU-aware skipping (DLSS only with an NVIDIA card) is always on, with no switch.

Options considered: spec 01's rule (B, or C for DLSS, on GE-Proton or Proton-CachyOS; A otherwise).

Why: D2 and D15. Valve's Proton has none of the `PROTON_*_UPGRADE` options; only GE-Proton, Proton-CachyOS and Proton-EM do, and none of Daniel's games runs on them. Launch options can only be written safely with Steam closed. Neither method can be locked to an exact version, so *Original*, locking and the version shown would no longer describe what runs. B's files come from a community list checked only by MD5, not by vendor signature. Method A works on every Proton and on native games and is already verified. A GPU-aware switch would only serve someone who wants DLSS files for a card they don't have.

<!-- Still to decide with Daniel: implementation language and UI toolkit,
     packaging/service start-up, backup model (spec 01 P1-P7). -->
