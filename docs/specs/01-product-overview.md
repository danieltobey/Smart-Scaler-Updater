# 01 Product overview

**Status:** 📝 Draft (2026-10-05, round 3). P1, P3, P5 (core) and P6 approved. Open: P4 anti-cheat detection, P5 notification details, P7 (after the UX/UI discussion). **Not buildable yet.**
**Depends on:** D2 (guiding principle), D3 (platforms), D5 (scope), D6 (service), D7 (overridable defaults), D8 (game discovery).

## Summary
SSU keeps the DLSS, FSR and XeSS libraries in your installed games up to date automatically. It runs in the background, upgrades each game when a newer version is released or the game updates, and keeps a backup so every change can be undone.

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
- **GUI (was P3):** a status page plus settings. It shows what the service has upgraded, what it's waiting on, and what needs attention, with **Upgrade all** and **Undo** (per game or everything). Per-game details and exclusions are available, never required.
- **GPU-aware (was P4):** by default SSU only upgrades what the installed GPU can use.
- **Service behaviour (was P5):** starts at login and stays idle. It watches Steam's `appmanifest_*.acf` files (and other launchers' equivalents) rather than polling. It acts only once an update has finished and the game isn't running. It checks for new upscaler versions about once a day.
- **Notifications (from Daniel):** one notification per pass covers all the games changed, e.g. *"DLSS updated 310.4 (Sep 29) → 310.5 (Oct 4), 11 games updated"*. Errors never appear in it. A separate notification says *"X errors, click to see"*. Clicking it opens the GUI on an error report.
- **Distribution (was P6):** Flatpak. The service is started at login through the desktop's background portal (one permission prompt on first launch).
- **Language and toolkit (was P7):** Claude chooses, judged by the stability, simplicity and speed of the end product. The language doesn't matter to Daniel because the code is AI-written. Decided **after** the UX/UI discussion, because the UI needs may decide it.

## Open (round 3)
**P4a. Anti-cheat detection, simple and non-invasive.** Proposal, in this order:
  1. *An updatable list.* SSU downloads a list of games with anti-cheat, keyed by store ID, and refreshes it with the daily version check. A starting point is the community [AreWeAntiCheatYet](https://areweanticheatyet.com) data, which lists games with their anti-cheat by name and store ID (format and licence **to verify**). SSU's own small override file sits on top. It marks games known to accept swapped DLLs, or known to reject them.
  2. *A read-only folder check* as a fallback for games not on the list: look for known anti-cheat files (`EasyAntiCheat/`, `BattlEye/`, `start_protected_game.exe`, …). Nothing is run or changed.
  - A game found by either check is skipped by default, with a one-line reason in its details. The user can override that (D7).

**P5a. Notification details.**
  - *Games coming from different versions:* show the "from" version only when it is the same for all games, e.g. *"DLSS updated to 310.5 (Oct 4), 11 games updated"*. Otherwise leave it out.
  - *Several upscalers in one pass:* one notification with one line per upscaler, not one per upscaler.
  - *Re-applying after a game update* (the game goes back to the version it already had): silent, and only shown in the GUI's history. It changes nothing the user would notice, so a notification would be noise (D2).

**P7.** Waits for the UX/UI discussion.

## Required behaviour
To be written once P1 and P3–P7 are settled. Themes: discover games · detect upscaler libraries and versions · get newer versions · upgrade methods A/B/C · back up / upgrade / undo · the service's triggers and safety (never during updates or play) · GPU and anti-cheat rules · notifications · GUI status and settings.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade methods · Backup and undo · Background service · Main window and settings · Packaging (Flatpak).

## Open questions
1. P4a and P5a: accept, change or reject.
2. UX/UI discussion, then P7.
3. Verify: Valve Proton and `PROTON_*_UPGRADE`; Steam overwriting `localconfig.vdf`; AreWeAntiCheatYet data format and licence.

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options.
- Bazzite's `dlss-swapper` scripts (CachyOS origin, GPL-3.0).
