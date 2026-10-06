# 01 Product overview

**Status:** 📝 Draft (2026-10-05, round 6). GUI agreed except Q8; language and toolkit decided (D10). Next: numbered Required behaviour. **Not buildable yet.**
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
- **GUI (from Daniel, round 5; replaces the P3 sketch).** One window, three tabs: **Games** (default), **Log**, **Settings**. Desktop only for now (no Game Mode/controller UI). Proposals still open are marked **(open, Q#)** and listed under Open questions.
  - **Games tab:** only the games table, always shown. The user can hide columns they don't care about (e.g. XeSS). Clicking a game opens that game's panel. Below the table, **Update All** runs every update task (see Settings) as parallel as possible: check for SSU updates, refresh the anti-cheat list, fetch newer upscaler libraries, scan for new games, upgrade every game that needs it. By default it runs only the tasks enabled for automatic updates in Settings.
  - **Game panel:** the game's information (each library: original → current version and date, upgrade method, anti-cheat reason if skipped) and its settings: method, version (latest or pinned), upgrade on/off, **Undo this game**, open the game folder. **DLSS preset** selection if possible (**to verify**: done through DXVK-NVAPI driver-setting overrides in launch options, so it shares the `localconfig.vdf` question).
  - **Log tab:** filterable by message type (info, notification, warning, error, …) and by source (each game, "all games", and each app feature that writes messages). **Important** messages carry a separate flag and appear in a dedicated area at the top: things that need the user's attention, such as an update in progress or an error. They can hold buttons or links elsewhere in the app (e.g. click a game's error to open its panel). When there are errors or warnings, the Log tab shows a mark.
  - **Settings tab:** not restricted in length. Every task that updates something is listed separately, each with its own frequency and a **Run now** button: download newer upscaler libraries, upgrade games, check for SSU updates (installed through the Flatpak update portal if possible, **to verify**, otherwise the user is told), download the anti-cheat list, scan for games, and any later task of the same kind. Frequencies: *When something changes* (game scan and game upgrades only, using the file watcher), *Daily*, *Weekly*, *Never*. Defaults: scan and upgrades on change; libraries, anti-cheat list and SSU updates daily. **Run at startup** (D11). **Upscaler Library Source** has one choice per manufacturer (NVIDIA, AMD, Intel), default official. **Anti-cheat** is one three-way choice: *Skip all games with anti-cheat* (default) / *Skip only games on SSU's incompatibility list* / *Don't skip*; the per-game override stays. GPU-aware and notification switches. **Undo everything**.
  - **First launch:** opens on the Settings tab, where the user configures and runs the updates they want (from Daniel). Details **open, Q8**.
  - **System tray icon:** shows a mark when something needs attention; a click opens the window. Right-click menu: Update All, Pause automatic updates, Run at startup (D11), Open log, Quit. If SSU runs only on demand, the icon is shown only while SSU is open.
- **Backup:** SSU backs up every file before changing it, so **Undo** can always restore the game's original state.
- **GPU-aware (was P4):** by default SSU only upgrades what the installed GPU can use.
- **Anti-cheat (was P4a):** games with anti-cheat are skipped by default, with a one-line reason in the game's details, and the user can override it per game (D7). Detection is simple and non-invasive, using two checks, and the Settings choice decides which games are skipped (see Settings tab).
  1. *An updatable list* keyed by store ID, refreshed with the daily version check. It starts from the community [AreWeAntiCheatYet](https://areweanticheatyet.com) data (format and licence **to verify**), plus SSU's own override file marking games known to accept or reject swapped DLLs.
  2. *A read-only folder check* for known anti-cheat files (`EasyAntiCheat/`, `BattlEye/`, `start_protected_game.exe`, …). Nothing is run or changed.
- **Service behaviour (was P5):** if Run at startup is on, starts at login and stays idle. It watches Steam's `appmanifest_*.acf` files (and other launchers' equivalents) rather than polling. It acts only once an update has finished and the game isn't running. It checks for new upscaler versions about once a day (each task's frequency is set in Settings).
- **Notifications (from Daniel, details were P5a):**
  - One notification per pass covers every game changed, with one line per upscaler (not one notification per upscaler).
  - Games coming from different versions are grouped by their old version. A group of one names the game: *"DLSS updated to 310.5 (Oct 4): 3 games (310.4, Sep 29), 2 games (310.3, Jun 1), Red Dead Redemption 2 (310.1, Dec 2, 2025)"*. Dates include the year only when it isn't the current year.
  - Rich text where the desktop supports it (e.g. the version in bold). Whether notification markup works through the Flatpak notification portal on KDE is **to verify**. Plain text otherwise.
  - Errors never appear in it. A separate notification says *"X errors, click to see details"*. Clicking it opens the GUI on the log page, filtered to errors.
  - Re-applying an upgrade after a game update (the game gets back the version it already had) is silent and shows only in the log.
- **Distribution (was P6):** Flatpak. Starting at login goes through the desktop's background portal (one permission prompt when Run at startup is first turned on).
- **Language and toolkit (was P7):** C++ and Qt 6 Widgets on the KDE Flatpak runtime (D10).

## Required behaviour
To be written next (P7 doesn't affect it). Themes: discover games · detect upscaler libraries and versions · get newer versions · upgrade methods A/B/C · back up / upgrade / undo · the service's triggers and safety (never during updates or play) · GPU and anti-cheat rules · notifications · GUI status, log and settings.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade methods · Backup and undo · Background service · Main window and settings · Packaging (Flatpak).

## Open questions
- **Q8 First launch on Settings:** landing on a full Settings page asks the user to read and understand it before anything happens (D2). Proposal: keep Daniel's Settings-first flow, with all defaults pre-set and a banner at the top: *"Found 38 games, 17 can be upgraded. The settings below are the recommended defaults. [Start]"*. Start runs Update All and switches to the Games tab. The banner appears only on first launch. Run at startup defaults to **on**, so the background permission prompt comes with Start.

Other:
1. Agree Q8, then write the numbered Required behaviour.
2. Verify: notification markup through the Flatpak portal on KDE; Valve Proton and `PROTON_*_UPGRADE`; Steam overwriting `localconfig.vdf`; AreWeAntiCheatYet data format and licence; DLSS preset overrides through DXVK-NVAPI and which presets each DLSS version offers; Flatpak self-update portal; whether KDE's background portal lets an app turn autostart on and off itself (if not, Run at startup shows a dialog explaining how).

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options.
- Bazzite's `dlss-swapper` scripts (CachyOS origin, GPL-3.0).
