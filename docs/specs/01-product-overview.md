# 01 Product overview

**Status:** 📝 Draft (2026-10-05, round 2). Daniel's decisions are recorded under *Decided*. The items marked **P#** are Claude's proposals, waiting for his decision. **Not buildable yet.**
**Depends on:** D2 (guiding principle), D3 (platforms), D5 (scope), D6 (service), D7 (overridable defaults), D8 (game discovery).

## Problem
Games ship with the version of DLSS, FSR or XeSS that existed when they were built. Newer versions often look better or fix artifacts, but games rarely update them. Upgrading by hand means finding each game's folder, identifying the right DLL, finding a trusted newer version, backing up and replacing it, and redoing it after every game update. On Linux there are also Proton's upgrade options, which need a suitable Proton build and launch options set for each game.

On Bazzite, DLSS Swapper doesn't run, and DLSS Updater works but its workflow and UI are unintuitive. SSU does the job with as little user effort as possible (D2).

## Decided (from Daniel, 2026-10-05)
- **Platform:** Bazzite first and best. Other targets only where nearly free (D3).
- **Scope:** every upscaler brand and every feature: super resolution, frame generation, ray reconstruction, … (D5).
- **Runs as a service** (D6, replaces "on demand" in D4). SSU keeps installed games upgraded in the background. The GUI configures the service and shows what it has done. **Upgrade all** stays: it runs a pass immediately.
- **Every automatic choice can be overridden** by the user (D7).
- **Library sources:** default to the vendors' official releases; the user can pick another suggested source in Settings (was P2).
- **Game discovery:** Steam plus the usual locations of other launchers (Heroic, Lutris, Bottles, …), even though Daniel mainly uses Steam (D8).
- **Interface:** GUI first; CLI if nearly free (D4). The service doesn't need a window, so the CLI likely comes almost free.
- **Differentiator:** simplicity (D2).

## Proposals (for Daniel's decision)
**P1. Upgrade method: SSU picks a default for each game, the user can override it.** Linux has three ways to upgrade a Proton game:
  - *A. Swap the files* in the game folder. Works with any Proton and with native games. A game update undoes it, but the service puts it back (P5).
  - *B. Proton upgrade options* (`PROTON_DLSS_UPGRADE`, `PROTON_FSR4_UPGRADE`, `PROTON_XESS_UPGRADE`). Proton downloads and loads the newer DLLs itself, and a game update doesn't undo it. Needs GE-Proton or Proton-CachyOS. Whether Valve's own Proton supports these options is **to verify**.
  - *C. NVIDIA's own updater (NGX) plus driver overrides* (`PROTON_ENABLE_NGX_UPDATER=1`, `DXVK_NVAPI_DRS_NGX_DLSS_*_OVERRIDE`). This is what Bazzite's built-in `dlss-swapper` script sets. DLSS only, NVIDIA only.

  Daniel's rule: when a game has no per-game Proton override (it runs on the default Proton), the user can choose the method. To fit D2 and D7, that choice should be an override, not a required step:
  - If the game already runs on GE-Proton or CachyOS, the default is B (C for DLSS). Nothing is changed that the game doesn't already use.
  - Otherwise the default is A. SSU never switches a game's Proton on its own. The user can change that game's method, for example to B by moving it to GE-Proton, in the game's details.
  - **Known constraint (to verify):** launch options are stored in Steam's `localconfig.vdf`, and Steam overwrites that file while it runs. Methods B and C can then only be written while Steam is closed. File swaps (A) don't have this problem. This is a further reason to default to A.

**P3. The GUI is a status page plus settings.** Opening SSU shows one summary: what the service has upgraded, what it's waiting on, and anything that needs attention. It also has **Upgrade all** (run a pass now) and **Undo**, per game or for everything. Per-game details and exclusions are available but never required.

**P4. Act only where it helps, decided automatically.**
  - *GPU-aware:* by default SSU only upgrades what the installed GPU can use. Daniel's RTX 4080 SUPER gets DLSS (all features) and XeSS. FSR 4 needs a recent AMD card.
  - *Anti-cheat:* games whose anti-cheat may reject changed files are skipped by default, with a short explanation.

**P5. What the service does.**
  - Starts at login and stays idle. It watches Steam's per-game manifest files (`appmanifest_*.acf`), and the other launchers' equivalents, for game installs and updates. No polling or scanning loop.
  - It acts only once an update has finished and the game isn't running. It never changes files during a download or while the game is playing.
  - Separately, it checks for new upscaler versions about once a day. When one comes out, it upgrades the games that use that upscaler.
  - It shows a desktop notification when it changes something (e.g. "Cyberpunk 2077: DLSS 3.5 → 310.4"). This can be turned down to errors only.

**P6. Distribution: Flatpak, starting the service through the background portal.** On Bazzite, apps are normally installed as Flatpaks (through Bazaar/Flathub). That also covers other desktop Linux and Steam Deck desktop mode for free. A Flatpak can't install its own system service. Instead it asks the desktop's *background portal* for permission to autostart a windowless copy of itself at login (one prompt on first launch). That fits D2. The alternative is a `systemd --user` service installed to the home folder. It is more robust, but it isn't a normal Bazzite install. Steam Deck gaming mode and Steam Frame stay out for now.

**P7. Language and UI toolkit** (to become a decision):
  - *C++ with Qt 6 (QML UI)*: recommended. It is Daniel's own language. Qt is native to KDE, Bazzite's default desktop. The same core serves the service, the GUI and a CLI, and Windows/Mac builds are nearly free.
  - *Rust with GTK 4/libadwaita*: the most native look on GNOME, but further from Daniel's experience and less natural on KDE.
  - *Python with Qt*: the fastest to write, but harder to package well and less robust for a background service that runs all day.

## Required behaviour
To be written once P1 and P3–P7 are settled. Themes: discover games · detect upscaler libraries and versions · get newer versions · upgrade methods A/B/C · back up / upgrade / undo · the service's triggers and safety (never during updates or play) · GPU and anti-cheat rules · notifications · GUI status and settings.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade methods · Backup and undo · Background service · Main window and settings · Packaging (Flatpak).

## Open questions
1. P1–P7: accept, change or reject each.

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options.
- Bazzite's `dlss-swapper` scripts (CachyOS origin, GPL-3.0).
