# 01 Product overview

**Status:** 📝 Draft (2026-10-05). Daniel's first answers are recorded. The proposals marked **P#** are Claude's suggestions, waiting for his decision. **Not buildable yet.**
**Depends on:** D2 (guiding principle), D3 (platforms), D4 (interface), D5 (scope).

## Problem
Games ship with the version of DLSS, FSR or XeSS that existed when they were built. Newer versions often look better or fix artifacts, but games rarely update them. Upgrading by hand means finding each game's folder, identifying the right DLL, finding a trusted newer version, backing up and replacing it, and redoing it after every game update. On Linux there is a second route, Proton's upgrade options, which needs a suitable Proton build and per-game launch options.

On Bazzite, DLSS Swapper doesn't run, and DLSS Updater works but its workflow and UI are unintuitive. SSU does the job with as little user effort as possible (D2).

## Decided (from Daniel, 2026-10-05)
- **Platform:** Bazzite first and best. Other targets only where nearly free (D3).
- **Scope:** every upscaler brand and every feature: super resolution, frame generation, ray reconstruction, … (D5).
- **Library sources:** SSU suggests sources and the user can choose between them (see P2 for how this fits D2).
- **Interface:** GUI first; a CLI if nearly free. Run on demand (D4).
- **Differentiator:** simplicity (D2).

## Proposals (for Daniel's decision)
**P1. Upgrade mechanism: SSU picks it.** Linux has two ways to upgrade a Proton game:
  - *A. Swap the files* in the game folder (works with any Proton, and for native games). A game update silently reverts it.
  - *B. Proton upgrade options* (`PROTON_DLSS_UPGRADE`, `PROTON_FSR4_UPGRADE`, `PROTON_XESS_UPGRADE`, set in the game's Steam launch options). Proton downloads and loads the newer DLLs itself, and a game update doesn't undo it. Needs GE-Proton or Proton-CachyOS. Whether Valve's own Proton supports these options is **to verify**.
  - *C. NVIDIA's own updater (NGX) plus driver overrides* (`PROTON_ENABLE_NGX_UPDATER=1`, `DXVK_NVAPI_DRS_NGX_DLSS_*_OVERRIDE`). This is what Bazzite's built-in `dlss-swapper` script sets (taken from CachyOS). The NVIDIA driver fetches the newest DLSS itself and forces the latest model preset. It covers DLSS only, and only on NVIDIA cards.
  Recommendation: the user never chooses between A and B. SSU uses whichever works for each game, and the user sees only "upgraded".

**P2. Sources: a default that works, with the choice in Settings.** Being asked to pick a source before anything happens is a step the user can't judge (D2). Recommendation: default to the vendors' official releases (NVIDIA, AMD and Intel publish their SDK DLLs). The list of suggested sources lives in Settings for anyone who wants another. Candidate sources and their licensing will be researched for a later spec.

**P3. The main flow is one button.** Opening SSU scans automatically. It shows one summary ("12 games can be upgraded"), then **Upgrade all** does the rest, with backups taken automatically. Per-game details and exclusions are available but never required. **Undo** is per game or for all.

**P4. Act only where it helps, decided automatically.**
  - *GPU-aware:* DLSS only runs on NVIDIA cards, and FSR 4 needs a recent AMD card, so by default SSU only upgrades what the installed GPU can use.
  - *Anti-cheat:* games whose anti-cheat may reject changed files are skipped by default, with a short explanation.

**P5. On demand, but reverts are caught.** With file swaps (P1 A), a game update undoes the upgrade without telling anyone. Each time SSU opens it notices this, and **Upgrade all** fixes it again. A background check after Steam updates would remove even that step. That would change D4, so it is a later option, not part of this spec.

**P6. Distribution: Flatpak.** On Bazzite, apps are normally installed as Flatpaks (through Bazaar/Flathub). A Flatpak also runs on every other desktop Linux and in Steam Deck desktop mode at no extra cost. Steam Deck *gaming mode* and Steam Frame would need a controller-friendly UI, so they are not free and stay out for now.

**P7. Language and UI toolkit** (to become a decision in D#):
  - *C++ with Qt 6 (QML UI)* — recommended. It is Daniel's own language. Qt is native to KDE, Bazzite's default desktop. Windows and Mac builds are nearly free, and a CLI is a thin second front end on the same core.
  - *Rust with GTK 4/libadwaita* — the most native look on GNOME, but further from Daniel's experience and less natural on KDE.
  - *Python with Qt* — the fastest to write, but harder to package well and less robust.

## Required behaviour
To be written once P1–P7 are settled. Themes: discover games (Steam first, then Heroic and Lutris?) · detect upscaler libraries and versions · get newer versions · back up / upgrade / undo · detect reverts · safety (anti-cheat, GPU, integrity checks).

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade mechanisms (file swap / Proton options) · Backup and undo · Main window and flow · Settings · Packaging (Flatpak).

## Open questions
1. Which launchers does Daniel use besides Steam (Heroic, Lutris, …)?
2. Which Proton does he run by default? GE-Proton (10-34, 11-3, 11-7) and Proton-CachyOS are installed. If SSU switches a game to GE-Proton or CachyOS to make P1 B work, the game's compatibility could change. Should SSU do that automatically, or only use B when the game already runs on a Proton that supports it?

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C. They need no files and no download step.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options. Flatpak on GitHub, not on Flathub.
- Bazzite ships `dlss-swapper` / `dlss-swapper-dll` helper scripts in `/usr/bin` (to inspect).
