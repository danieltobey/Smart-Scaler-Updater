# 01 Product overview

**Status:** 🟢 Approved (2026-10-05, round 10). The product shape is agreed. Each area is built through its own follow-on spec.
**Depends on:** D2 (guiding principle), D3 (platforms), D5 (scope), D6 (service), D7 (overridable defaults), D8 (game discovery), D10 (toolkit), D11/D13 (run options and permission).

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
  - *A. Swap the files* in the game folder. Works with any Proton and with native games. If a game update undoes it, the service re-applies it (unless the launcher puts back its own files at every start, spec 06 V8a).
  - *B. Proton upgrade options* (`PROTON_DLSS_UPGRADE`, `PROTON_FSR4_UPGRADE`, `PROTON_XESS_UPGRADE`). Proton fetches the newer DLLs itself. Needs GE-Proton or Proton-CachyOS. Whether Valve's Proton supports them is **to verify**.
  - *C. NVIDIA's updater (NGX) plus driver overrides* (`PROTON_ENABLE_NGX_UPDATER=1`, `DXVK_NVAPI_DRS_NGX_DLSS_*_OVERRIDE`), as in Bazzite's `dlss-swapper` script. DLSS on NVIDIA only.
  - Default: B (C for DLSS) if the game already runs on GE-Proton or CachyOS, A otherwise. SSU never changes a game's Proton on its own.
  - **To verify:** Steam may overwrite `localconfig.vdf` (launch options) while it runs. If so, B and C can only be written while Steam is closed.
  - *(Amended by D17, 2026-10-07: A is the only method. B and C are dropped, and SSU only notices them in launch options, spec 07 U3a.)*
- **GUI (from Daniel, round 5; replaces the P3 sketch).** One window, three tabs: **Games** (default), **Log**, **Settings**. Desktop only for now (no Game Mode/controller UI).
  - **Games tab:** only the games table, always shown. The user can hide columns they don't care about (e.g. XeSS). Clicking a game opens that game's panel. Below the table, **Update All** runs, as parallel as possible, every task ticked for manual updates in Settings: check for SSU updates, refresh the anti-cheat list, fetch newer upscaler libraries, scan for new games, upgrade every game that needs it. Until the user scans (Update All, Run now, or an automatic preset), the table is empty: SSU reads nothing before it is allowed to (D13).
  - **Game panel:** the game's information (each library: original → current version and date, upgrade method, anti-cheat reason if skipped) and its settings: method, version (latest or pinned), upgrade on/off, **Undo this game**, open the game folder. **DLSS preset** selection if possible (**to verify**: done through DXVK-NVAPI driver-setting overrides in launch options, so it shares the `localconfig.vdf` question).
  - **Log tab:** filterable by message type (info, notification, warning, error, …) and by source (each game, "all games", and each app feature that writes messages). **Important** messages carry a separate flag and appear in a dedicated area at the top: things that need the user's attention, such as an update in progress or an error. They can hold buttons or links elsewhere in the app (e.g. click a game's error to open its panel). When there are errors or warnings, the Log tab shows a mark.
  - **Settings tab:** not restricted in length. **Update preset** dropdown at the top (from Daniel, round 9; D13): reasonable presets that set every task's boxes and frequency in one choice, default **Manual only**. Presets (approved, Q11): *Manual only* (nothing automatic, every task in Update All), *Download only* (scan, libraries, anti-cheat list and SSU update check automatic; games are upgraded only by Update All), *Fully automatic* (every task automatic: scan and upgrades on change, the rest daily), and *Custom* (selected by itself when the user changes any box). Below it, every task that updates something is listed separately, each with an **Automatic** box, its frequency, a **Manual** box (included in Update All) and a **Run now** button: download newer upscaler libraries, upgrade games, check for SSU updates (installed through the Flatpak update portal if possible, **to verify**, otherwise the user is told), download the anti-cheat list, scan for games, and any later task of the same kind. Frequencies: *When something changes* (game scan and game upgrades only, using the file watcher), *Daily*, *Weekly*. *Never* is gone: the Automatic box replaces it. **Run options** (D13, three switches): *Run at startup*; under it *Run at startup in the background* (no window; available only when both *Run at startup* and *Run in the background* are on); *Run in the background* (closing the window keeps SSU in the tray instead of quitting). **Upscaler Library Source** has one choice per manufacturer (NVIDIA, AMD, Intel), default official. **Anti-cheat** is one three-way choice: *Skip all games with anti-cheat* (default) / *Skip only games on SSU's incompatibility list* / *Don't skip*; the per-game override stays. GPU-aware and notification switches. **Undo everything**.
  - **First launch:** opens straight on the Settings tab, with no banner or wizard. The user configures and runs the updates they want from there (from Daniel, Q8: going straight to Settings is the streamlined path, because users who want to start quickly don't have to click through anything first). **SSU does nothing at all until the user allows it** (from Daniel, Q9; D13): no scan, no download, no change. Permission is picking a preset with automatic tasks, ticking an Automatic box, or pressing Update All or Run now.
  - **System tray icon:** shows a mark when something needs attention; a click opens the window. Right-click menu: Update All, Pause automatic updates, Run at startup (D11), Open log, Quit. If *Run in the background* is off, the icon is shown only while the window is open. A pause lasts until the user resumes it, also across restarts (from Daniel, Q10).
- **Backup:** SSU backs up every file before changing it, so **Undo** can always restore the game's original state. *(Amended by D16: undo is now the per-game version selector's* Original *entry, spec 06; only originals are kept.)*
- **GPU-aware (was P4):** by default SSU only upgrades what the installed GPU can use. *(Amended by D17: always on, no switch; by vendor, spec 07 U5.)*
- **Anti-cheat (was P4a):** games with anti-cheat are skipped by default, with a one-line reason in the game's details, and the user can override it per game (D7). Detection is simple and non-invasive, using two checks, and the Settings choice decides which games are skipped (see Settings tab).
  1. *An updatable list* keyed by store ID, refreshed with the daily version check. It starts from the community [AreWeAntiCheatYet](https://areweanticheatyet.com) data (format and licence **to verify**), plus SSU's own override file marking games known to accept or reject swapped DLLs.
  2. *A read-only folder check* for known anti-cheat files (`EasyAntiCheat/`, `BattlEye/`, `start_protected_game.exe`, …). Nothing is run or changed.
- **Service behaviour (was P5):** once automatic updates are allowed and Run at startup is on, SSU starts at login and stays idle. It watches Steam's `appmanifest_*.acf` files (and other launchers' equivalents) rather than polling. It acts only once an update has finished and the game isn't running. It checks for new upscaler versions about once a day (each task's frequency is set in Settings).
- **Notifications (from Daniel, details were P5a):**
  - One notification per pass covers every game changed, with one line per upscaler (not one notification per upscaler).
  - Games coming from different versions are grouped by their old version. A group of one names the game: *"DLSS updated to 310.5 (Oct 4): 3 games (310.4, Sep 29), 2 games (310.3, Jun 1), Red Dead Redemption 2 (310.1, Dec 2, 2025)"*. Dates include the year only when it isn't the current year.
  - Rich text where the desktop supports it (e.g. the version in bold). Whether notification markup works through the Flatpak notification portal on KDE is **to verify**. Plain text otherwise.
  - Errors never appear in it. A separate notification says *"X errors, click to see details"*. Clicking it opens the GUI on the log page, filtered to errors.
  - Re-applying an upgrade after a game update (the game gets back the version it already had) is silent and shows only in the log.
- **Distribution (was P6):** Flatpak. Starting at login goes through the desktop's background portal (one permission prompt when Run at startup is first turned on, which with D13 happens when the user first allows automatic updates).
- **Language and toolkit (was P7):** C++ and Qt 6 Widgets on the KDE Flatpak runtime (D10).

## Task controls refinement (approved 2026-10-06)
Settings configures tasks; it has no *Run now* buttons. The inclusion checkbox is labelled *Include [task name] in Update All*, replacing the UI label *Manual*. Automatic controls arrive with scheduling. On Games, *Update All* has an adjacent arrow menu for running an individual task regardless of inclusion. Both actions are disabled while a scan runs; excluding every task disables the main action but leaves the menu available. Results and progress stay on Games, with details in Log. This supersedes the *Run now* placement in the original Settings design above; it preserves per-task execution and the existing permission model.

## Required behaviour
Approved (round 10). Each follow-on spec refines its own items.

**Games and libraries**
1. **Game discovery.** SSU must find installed games in every Steam library folder and in the usual locations of other launchers (Heroic, Lutris, Bottles, …) (D8). New and removed games are picked up by the *Scan for games* task.
2. **Library detection.** For each game, SSU must find every DLSS, FSR and XeSS library (super resolution, frame generation, ray reconstruction, …) and read its version, without changing anything (D5).
3. **Library sources.** SSU must download newer libraries from the source chosen for each manufacturer (default: the vendor's official releases), and must check each download is intact and authentic before using it (from Daniel, round 10).

**Upgrading**
4. **Method choice.** For each game SSU must pick the upgrade method: B (C for DLSS on NVIDIA) if the game already runs on GE-Proton or Proton-CachyOS, A otherwise. SSU must never change a game's Proton version. *(Superseded by D17: method A only, spec 07.)*
5. **Launch options safety.** Methods B and C (and DLSS presets) must not lose the user's existing launch options, and must be written only when Steam won't overwrite them (to verify: Steam closed or not). *(Superseded by D17 for B and C: SSU writes no launch options. DLSS presets are still undecided.)*
6. **GPU-aware.** When the setting is on (default), SSU must only upgrade libraries a GPU in the machine can use. *(Amended by D17: always on, no setting, spec 07 U5.)*
7. **Anti-cheat.** SSU must detect anti-cheat with the updatable list and the read-only folder check, skip games as the Anti-cheat setting says, and show a one-line reason in the game's panel. Detection must never run or change anything.
8. **Never during updates or play.** SSU must not change a game while it is running or while its launcher is installing or updating it.
9. **Re-apply.** When a game update puts back an older library, SSU must re-apply the version it had before. This is silent (log only). Exception: a launcher that puts back the game's own files each time it starts leaves the game on *Original* (spec 06 V8a).
10. **Overrides.** Every automatic choice (method, version or pin, upgrade on/off, anti-cheat skip, preset) must be overridable per game, and the global ones in Settings (D7). An override is never a required step. *(D17: there is no method choice any more.)*

**Backup and undo**
11. **Backup first.** Before changing any file or launch option, SSU must back up the original. If the backup fails, the change must not happen.
12. **Undo.** *Undo this game* must restore the game's original files and launch options exactly. *Undo everything* does it for every game.

**Running**
13. **Nothing without permission** (D13). Until the user allows it, SSU must not read game folders, download anything or change anything. Permission is choosing a preset with automatic tasks, ticking an Automatic box, or pressing Update All or Run now (which allows only that run).
14. **Update preset.** A dropdown at the top of Settings sets every task's Automatic box, frequency and Manual box. The default is *Manual only*. Changing any box selects *Custom*.
15. **Run options.** Three switches: *Run at startup* (start at login), *Run at startup in the background* (start with no window; available only when both other switches are on), *Run in the background* (closing the window keeps SSU in the tray; when off, closing quits). All three are off while no task is automatic. When the user first makes a task automatic, SSU turns all three on, since automatic updates need SSU running. Each can still be turned off. Going back to *Manual only* leaves them as they are (from Daniel, Q12).
16. **Tasks.** Each task (download libraries, upgrade games, check for SSU updates, download the anti-cheat list, scan for games) has an Automatic box with a frequency and a Manual box. Automatic tasks run at their frequency. *When something changes* must use file watching (Steam's `appmanifest_*.acf` and other launchers' equivalents), not polling.
17. **Update All** must run every task ticked Manual, in parallel where possible. The arrow menu beside **Update All** runs a single task whatever its boxes say.
18. **Pause automatic updates** (tray menu) must stop every automatic task until the user resumes it, also across restarts. Update All and Run now still work (from Daniel, round 10).

**Telling the user**
19. **Notifications.** After a pass, one notification lists every game changed, with one line per upscaler, games grouped by old version as in the Decided section. Errors go in a separate notification that opens the Log tab, filtered to errors. Re-applies don't notify. Each can be switched off in Settings.
20. **Log.** Every action, skip and error must be logged with its type, its source and an Important flag. The Log tab shows a mark while there are unread warnings or errors.
21. **Tray icon** with the attention mark and the right-click menu from the Decided section.

**Window**
22. **Games tab** (default tab), **Game panel**, **Log tab** and **Settings tab** as described in the Decided section.
23. **First launch** opens on the Settings tab, with no banner or wizard.

**Distribution**
24. SSU must ship as a Flatpak (KDE runtime, D10) and run on Bazzite. Other platforms only where nearly free (D3).

## Settings
Defaults in one place (the Settings tab section above describes them).

| Setting | Values | Default |
|---|---|---|
| Update preset | Manual only / Download only / Fully automatic / Custom | **Manual only** (D13) |
| Run at startup | on / off | off; turned on when the first task is made automatic (D13) |
| Run at startup in the background | on / off (needs both other run options on) | same as above |
| Run in the background | on / off | same as above |
| Scan for games | Automatic on/off + When something changes / Daily / Weekly; Manual on/off | Automatic off (When something changes); Manual on |
| Upgrade games | Automatic on/off + When something changes / Daily / Weekly; Manual on/off | Automatic off (When something changes); Manual on |
| Download newer libraries | Automatic on/off + Daily / Weekly; Manual on/off | Automatic off (Daily); Manual on |
| Download anti-cheat list | Automatic on/off + Daily / Weekly; Manual on/off | Automatic off (Daily); Manual on |
| Check for SSU updates | Automatic on/off + Daily / Weekly; Manual on/off | Automatic off (Daily); Manual on |
| Upscaler Library Source (NVIDIA, AMD, Intel) | official / other suggested sources | official |
| Anti-cheat | Skip all with anti-cheat / Skip only incompatibility list / Don't skip | Skip all with anti-cheat |
| GPU-aware | on / off | on *(dropped by D17: always on)* |
| Notifications (updates, errors) | on / off each | on |
| Per game: method, version, upgrade, anti-cheat override, DLSS preset | | automatic *(method dropped by D17)* |

## Verification
This overview isn't verified on its own. Each follow-on spec verifies the items it covers. Spec 01 becomes ✅ when every item above is covered by a verified follow-on spec.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Upgrade methods · Backup and undo · Background service · Main window and settings · Packaging (Flatpak).

## Open questions
None for the product shape. Settled in rounds 9-10: Q9 (nothing runs without permission, D13), Q10 (pause lasts across restarts), Q11 (presets as listed), Q12 (going back to *Manual only* leaves the run options alone), inferred items 3 and 18 confirmed.

Other:
1. Verify (each in the follow-on spec it belongs to): notification markup through the Flatpak portal on KDE; Valve Proton and `PROTON_*_UPGRADE`; Steam overwriting `localconfig.vdf`; AreWeAntiCheatYet data format and licence; DLSS preset overrides through DXVK-NVAPI and which presets each DLSS version offers; Flatpak self-update portal; whether KDE's background portal lets an app turn autostart on and off itself (if not, Run at startup shows a dialog explaining how).

## Facts from Daniel's machine (2026-10-05)
- GPU: NVIDIA RTX 4080 SUPER (plus the AMD Raphael integrated GPU in the CPU). Desktop: KDE.
- Custom Proton builds installed: GE-Proton10-34, GE-Proton11-3, GE-Proton11-7, Proton-CachyOS Latest, plus SteamTinkerLaunch.
- Heroic (Flatpak) keeps a copy of the AreWeAntiCheatYet data at `~/.var/app/com.heroicgameslauncher.hgl/config/heroic/areweanticheatyet.json`: a JSON list of 1167 entries with `name`, `status`, `anticheats`, `native`, `notes`. The sample entry seen has no store ID field, so matching may need names or another source (for the anti-cheat spec; found 2026-10-05, session 5).
- Bazzite's `/usr/bin/dlss-swapper` and `dlss-swapper-dll` are launch-option wrappers (`dlss-swapper %command%`) that set the variables listed in P1 C.

## References
- Proton upgrade options: [proton-cachyos](https://github.com/CachyOS/proton-cachyos); GE-Proton 10-26 notes.
- [DLSS Updater](https://github.com/Recol/DLSS-Updater). As of 4.3.0 (2026-07) its Linux version has a "Proton Upscalers" panel for these launch options.
- Bazzite's `dlss-swapper` scripts (CachyOS origin, GPL-3.0).
