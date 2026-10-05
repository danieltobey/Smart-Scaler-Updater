# 01 Product overview

**Status:** 📝 Draft (2026-10-05, round 4). Everything approved except P7, which follows the UX/UI discussion. **Not buildable yet.**
**Depends on:** D2 (guiding principle), D3 (platforms), D5 (scope), D6 (service), D7 (overridable defaults), D8 (game discovery).

## Summary
SSU keeps the DLSS, FSR and XeSS libraries in your installed games up to date automatically. It runs in the background and upgrades each game when a newer version is released or the game updates.

## Decided (from Daniel, 2026-10-05)
- **Platform:** Bazzite first and best. Other targets only where nearly free (D3).
- **Scope:** every upscaler brand and every feature: super resolution, frame generation, ray reconstruction, … (D5).
- **Runs as a service** (D6, replaces "on demand" in D4). The GUI configures the service and shows what it has done. **Upgrade all** runs a pass immediately.
- **Every automatic choice can be overridden** by the user (D7).
- **Library sources:** default to the vendors' official releases. Another suggested source can be picked in Settings.
- **Game discovery:** Steam plus the usual locations of other launchers (D8).
- **Interface:** GUI first; CLI if nearly free (D4).
- **Upgrade method (was P1):** SSU picks one per game, and the user can override it in the game's details.
  - *A. Swap the files* in the game folder. Works with any Proton and with native games. If a game update undoes it, the service re-applies it.
  - *B. Proton upgrade options* (`PROTON_DLSS_UPGRADE`, `PROTON_FSR4_UPGRADE`, `PROTON_XESS_UPGRADE`). Proton fetches the newer DLLs itself. Needs GE-Proton or Proton-CachyOS. Whether Valve's Proton supports them is **to verify**.
  - *C. NVIDIA's updater (NGX) plus driver overrides* (`PROTON_ENABLE_NGX_UPDATER=1`, `DXVK_NVAPI_DRS_NGX_DLSS_*_OVERRIDE`), as in Bazzite's `dlss-swapper` script. DLSS on NVIDIA only.
  - Default: B (C for DLSS) if the game already runs on GE-Proton or CachyOS, A otherwise. SSU never changes a game's Proton on its own.
  - **To verify:** Steam may overwrite `localconfig.vdf` (launch options) while it runs. If so, B and C can only be written while Steam is closed.
- **GUI (was P3):** a status page plus settings. It shows what the service has upgraded, what it's waiting on, and what needs attention, with **Upgrade all** and **Undo** (per game or everything). A **log** page lists everything the service has done. Per-game details and exclusions are available, never required.
- **Backup:** SSU backs up every file before changing it, so **Undo** can always restore the game's original state.
- **GPU-aware (was P4):** by default SSU only upgrades what the installed GPU can use.
- **Anti-cheat (was P4a):** games with anti-cheat are skipped by default, with a one-line reason in the game's details, and the user can override it per game (D7). Detection is simple and non-invasive, using two checks. Each can be turned on or off in Settings, because users may trust one and not the other. Both are on by default.
  1. *An updatable list* keyed by store ID, refreshed with the daily version check. It starts from the community [AreWeAntiCheatYet](https://areweanticheatyet.com) data (format and licence **to verify**), plus SSU's own override file marking games known to accept or reject swapped DLLs.
  2. *A read-only folder check* for known anti-cheat files (`EasyAntiCheat/`, `BattlEye/`, `start_protected_game.exe`, …). Nothing is run or changed.
- **Service behaviour (was P5):** starts at login and stays idle. It watches Steam's `appmanifest_*.acf` files (and other launchers' equivalents) rather than polling. It acts only once an update has finished and the game isn't running. It checks for new upscaler versions about once a day.
- **Notifications (from Daniel, details were P5a):**
  - One notification per pass covers every game changed, with one line per upscaler (not one notification per upscaler).
  - Games coming from different versions are grouped by their old version. A group of one names the game: *"DLSS updated to 310.5 (Oct 4): 3 games (310.4, Sep 29), 2 games (310.3, Jun 1), Red Dead Redemption 2 (310.1, Dec 2, 2025)"*. Dates include the year only when it isn't the current year.
  - Rich text where the desktop supports it (e.g. the version in bold). Whether notification markup works through the Flatpak notification portal on KDE is **to verify**. Plain text otherwise.
  - Errors never appear in it. A separate notification says *"X errors, click to see details"*. Clicking it opens the GUI on the log page, filtered to errors.
  - Re-applying an upgrade after a game update (the game gets back the version it already had) is silent and shows only in the log.
- **Distribution (was P6):** Flatpak. The service is started at login through the desktop's background portal (one permission prompt on first launch).
- **Language and toolkit (was P7):** Claude chooses, judged by the stability, simplicity and speed of the end product. The language doesn't matter to Daniel because the code is AI-written. Decided **after** the UX/UI discussion, because the UI needs may decide it.

## Required behaviour
To be written next (P7 doesn't affect it). Themes: discover games · detect upscaler libraries and versions · get newer versions · upgrade methods A/B/C · back up / upgrade / undo · the service's triggers and safety (never during updates or play) · GPU and anti-cheat rules · notifications · GUI status, log and settings.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade methods · Backup and undo · Background service · Main window and settings · Packaging (Flatpak).

## Open questions
1. UX/UI discussion, then P7.
2. Verify: notification markup through the Flatpak portal on KDE; Valve Proton and `PROTON_*_UPGRADE`; Steam overwriting `localconfig.vdf`; AreWeAntiCheatYet data format and licence.

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options.
- Bazzite's `dlss-swapper` scripts (CachyOS origin, GPL-3.0).
