# 04 Main window and settings

**Status:** ✅ Verified (phase 1, 2026-10-06). W1-W12 agreed by Daniel as proposed (round 1). Automated verification 1-5, 7 and 8 pass. By hand (Daniel, 2026-10-06): launch, results, restart and layout, Log, the window stays responsive during a full compatibility-mode scan, the arrow menu beside Update All, *Update pending* appearing and clearing; Settings' Tasks wording changed by him. Timestamp check: no upscaler library in any Steam game folder changed since the app was first run; the 184 files that did change are Steam's own (runtimes, Proton, game updates or play).
**Depends on:** spec 01 items 13-15, 17, 20-23 (window, tabs, permission, first launch); spec 02 (games, discovery settings); spec 03 L4, L5, L9 and items 8, 13 (what the table and panel show); D2, D7, D10, D11, D13.

## Summary
SSU's one window, with the **Games**, **Log** and **Settings** tabs from spec 01. The Games tab shows the scanned games in a table with one hideable column per library kind, and a game panel beside it. The Log tab lists every message with filters and an *Important* area at the top. The Settings tab holds the update preset, the tasks and every other setting. The window replaces `ssu-scan` as the way to see what SSU found.

## Scope
In: the window, its three tabs, the game panel, the Settings layout and storage, the log's model and storage, remembering what was last scanned, the permission gate (spec 01 item 13) in the app.
Out (and why): the tray icon, run options and scheduling of automatic tasks (background service spec: they only make sense once SSU can run without its window); what upgrade, download, anti-cheat and undo controls *do* (their own specs; this spec only reserves their place, W1); notifications (background service spec); Game Mode / controller UI (spec 01: desktop only for now).

## Proposals (agreed)
- **W1. Build in phases; show only controls that work.** Phase 1 builds the window around what exists today: scanning, the Games table, the game panel's facts, the Log tab, and the settings that already have an effect (the *Scan for games* task, extra game folders, compatibility mode, watch searched folders, library columns). Each later spec adds its own controls to the window as it is built (preset entries, other tasks, method, pin, undo, sources, anti-cheat, GPU-aware). Controls for unbuilt features are **left out, not greyed out**: a disabled button the user can't use is something to wonder about (D2), and greyed-out placeholders would mislead anyone testing the window. The layout below is the full one, so later specs slot in without rearranging it.
- **W2. Games table: one row per game** (spec 03 L5). Columns, left to right: **Game**, **Launcher** (the launcher, or *Shared* with the list in its tooltip, spec 02 R5), the six library columns (**DLSS**, **DLSS FG**, **DLSS RR**, **FSR**, **XeSS**, **XeSS FG**, spec 03 L9; FSR FG removed by spec 06 V1, its version is in the FSR cell's tooltip), **Status** (empty, or one of, first match wins: *Installing or updating* / *Update pending*, *Version went down*, *Changed by game update*, *Waiting until the game closes*, *Skipped: anti-cheat*, *Upgrade available*, *Versions differ between folders*; the three upgrade values come from spec 07 U10). A game with libraries in several folders (Darktide) is one row showing the highest version of each column; the per-folder versions are in the cell's tooltip and in the panel (spec 03 L5). *(Daniel, 2026-10-07: folder lines under the game, and the Collapse all / Expand all button that hid them, removed: not useful in the list.)* *Platform* and *Store* are in the panel, not the table, to keep it narrow; they can be added as hidden-by-default columns if Daniel wants them.
  - Library cells: the short version (L4), the original version in the tooltip when it differs (*Original: 310.6.0, from DLSS Updater's backup*). A version that went down (spec 03 L7) is shown in the warning colour of the desktop theme, with the reason in the tooltip.
  - Sorting by clicking any column header (versions sort numerically, empty last); default sort by Game. A **filter box** above the table narrows rows by game name as you type. Right-click on the header lists every column with a tick box to show or hide it (the Qt/KDE convention; the Game column can't be hidden). Column widths, order, visibility and sort are remembered.
  - *Show all games* was removed (Daniel, 2026-10-06: not useful); the table lists only games with an upscaler library, and `ssu-scan --all` still lists every game. Below it: **Update All**, and to its left a one-line status (*Last scanned 14:32, 18 games with libraries* or *Scanning…*).
- **W3. The game panel is a side pane, not a dialog.** Selecting a game opens its panel to the right of the table (a splitter, so the user can widen it); selecting another game switches it; a close button or Esc hides it. A dialog would cover the table and need closing before looking at the next game. Phase 1 contents (read-only facts): name, launcher(s), store and store ID, platform, Proton/Wine build, install state, folder (with **Open folder**), and every library file: path relative to the game folder, feature, full version, family label, original version and where it came from (spec 03 item 8). Later specs add the per-game settings (method, version/pin, upgrade on/off, anti-cheat override, DLSS preset, **Undo this game**) in a *Settings for this game* group under the facts.
- **Queued-update refinement** (Daniel, 2026-10-06): Status and the game panel show *Update pending* for queued Steam updates (`StateFlags` 6), distinct from active *Installing or updating* (spec 02 R9). Saved results show no current install-state status in the table and *not checked since last scan* in the panel. Built and verified 2026-10-06.
- **W4. Remember the last scan.** SSU saves the game list after each scan (beside the library records it already saves, spec 03 L7), and on start shows it at once with *Last scanned* in the status line. Without this, a *Manual only* user would see an empty table every time they open SSU until they press Update All, which is work for nothing (D2). Showing saved results reads no game folder, so it stays within D13. Install state is not saved (spec 02 item 8); a game shown from the saved list is *not checked since last scan* until the next scan, which is said in the panel, not the table.
- **W5. Update All in phase 1 runs *Scan for games*** (the only task built), plus re-reading library versions (part of the scan, spec 03 L7). It is disabled while a scan runs, and the scan runs off the GUI thread so the window stays responsive. Pressing it is the permission for that run (spec 01 item 13). As each later task is built it joins Update All.
- **W6. Before the first scan the Games table shows one centred line**: *No games scanned yet. Press Update All to look for games, or choose an update preset in Settings.* (with *Settings* a link to that tab). This is the empty table's placeholder, not a banner, so it doesn't conflict with spec 01's "no banner or wizard". After a scan that finds nothing with libraries: *No games with upscaler libraries found.*
- **W7. Tabs and first launch.** The window opens on Settings the first time (spec 01 item 23) and on Games every time after (spec 01: Games is the default tab). The last-used tab is not remembered: Games is where the useful information is. Window size and position, splitter position and panel open/closed are remembered.
- **W8. The Log tab: a table of messages, newest first.** Columns: **Time**, **Type** (icon and word: info, notification, warning, error), **Source** (a game's name, *All games*, or the feature: *Scan*, *Libraries*, later *Downloads*, *Upgrade*, …), **Message**. Above it: a **Type** filter (tick boxes, all ticked), a **Source** filter (dropdown: *All*, each feature, each game with messages) and a text filter. **Important** messages (spec 01 item 20) also appear in a separate area above the filters, one row each with its buttons (e.g. *Open game*), and stay there until they no longer apply (the error is fixed, the update finishes) or the user dismisses them. The tab title shows a warning or error icon while there are unread warnings or errors; opening the tab marks them read.
  - Every `ssucore` message that today goes to the Qt logging categories (`lcDiscovery`, `lcLibraries`) reaches the Log tab through one log model, so `ssu-scan` keeps printing them and the window shows the same ones. Debug messages are not shown in the tab.
- **W9. The log is kept for 30 days, on disk.** One JSON-lines file in SSU's data folder, read at start, trimmed of entries older than 30 days. Restarting SSU (or it crashing) must not lose what it did. 30 days covers "what did SSU do to this game last week" without the file growing without limit; a fixed number, not a setting (D2).
- **W10. Settings tab: one scrolling page of groups, in this order** (spec 01 order, extended with spec 02's settings):
  1. **Update preset** (dropdown; later phases).
  2. **Tasks**: a grid, one row per task: name, **Automatic** box and frequency, **Manual** box, **Run now**. Phase 1: only *Scan for games*, with Automatic unavailable until the background service spec (so phase 1 shows only Manual and Run now for it, per W1).
  3. **Run options** (background service spec).
  4. **Games**: *Extra game folders* (a list with **Add…** and **Remove**; Add opens the KDE folder picker and stores the folder's real path: when the picker hands back a Flatpak document-portal path, `/run/flatpak/doc/<id>/…` or `/run/user/<uid>/doc/<id>/…`, SSU asks the document portal for the real one (`GetHostPaths`). Folders, and the game keys and folders of games found in them, saved with a portal path by earlier builds are translated the same way when SSU starts; found 2026-11-08, when GTA V's folder was saved as a portal path that only works while the portal runs and never matches the real folder), *Compatibility mode*, *Watch searched folders* (enabled only when *Scan for games* is automatic on *When something changes*, so it arrives with the service spec), each with a one-line explanation under it. Wording (Daniel, 2026-10-06): extra folders, *Choose the folder that contains a game or games. SSU will search all subfolders.*; compatibility mode, *Searches Steam's and Heroic's game folders, and the ~/Games folder. Only use if a game is missing.*
  5. **Upscaler library sources**, **Anti-cheat**, **GPU-aware**, **Notifications**, **Undo everything** (their specs).
  Changes apply at once, no OK or Apply button (KDE's System Settings has one; SSU has nothing a user would want to try and cancel, and one less click, D2). A changed discovery setting takes effect at the next scan, and the status line says *Settings changed: Update All to rescan* until then.
- **W11. Settings storage: `QSettings` in an INI file** in SSU's config folder (`~/.var/app/<app id>/config/` under Flatpak). Human-readable, standard, and it holds the window state from W7 too. Not a setting of its own.
- **W12. Keep `ssu-scan`** as the command-line front end (D4: a CLI where nearly free; it already exists and has tests). It and the window share `ssucore`; the CLI keeps taking discovery options as arguments rather than reading the window's settings, so tests and scripts stay independent of the user's settings.

## Task controls and compact Settings refinement (approved 2026-10-06)
- Settings contains configuration only: the Tasks group reads *When Update All is pressed:* followed by one checkbox per task, named after the task (*Scan for games*); *Manual* and *Run now* are removed. Later tasks add their own checkbox under the same line (wording from Daniel, 2026-10-06, replacing *Include Scan for games in Update All*).
- Games holds Update All and an adjacent arrow menu offering *Scan for games*. The menu action runs independently of inclusion. While scanning, disable both actions. When no task is included, disable Update All with an explanation but keep the individual-task menu available. Later built tasks join the menu.
- First launch still opens Settings. The empty Games message is *No games scanned yet. Press Update All to find games.* It does not refer to an unbuilt preset.
- Keep native theme spacing and compact groups; reduce the extra-folders list to about three text rows with scrolling and reduce the extra gap before Compatibility mode.
- This supersedes the *Manual* label, *Run now* placement and first-launch placeholder in W5, W6 and W10. Built and verified 2026-10-06.

## Required behaviour
**Window**
1. **Tabs.** One window with **Games**, **Log** and **Settings** tabs. First launch opens on Settings; later launches on Games (W7).
2. **Permission.** The window must not read any game folder or launcher record until the user presses Update All or Run now, or makes a task automatic (spec 01 item 13). Showing the saved last scan (W4) is allowed.
3. **Responsive.** Scanning must not block the window: the window keeps redrawing and stays usable while a scan runs (W5).
4. **Window state.** Size, position, splitter, panel open/closed, column widths, order, visibility and sort are remembered across restarts (W2, W7).

**Games tab**
5. **Table.** Status distinguishes *Update pending* from active *Installing or updating* (spec 02 R9). Games as in W2: one row per game, whatever its library folders, columns Game, Launcher, six library columns, Status. Only games with a catalogue library (spec 03 item 13).
6. **Cells.** Library cells show the short version (spec 03 L4), the original in the tooltip when it differs, and a version that went down in the warning colour (W2).
7. **Columns.** Every column but Game can be hidden from the header's right-click menu; sorting by any column, versions numerically.
8. **Filter.** Typing in the filter box shows only games whose name contains the text (case-insensitive).
9. **Update All** runs every task included in Update All (phase 1: the scan), is disabled while it runs, and updates the status line (W5).
10. **Last scan.** The last scan's games are saved and shown at start, with the time of the scan (W4).
11. **Empty table** shows the placeholder lines from W6.

**Game panel**
12. **Panel.** Selecting a game shows its panel beside the table with the facts and file list from W3, and **Open folder** opens the game folder in the file manager.

**Log tab**
13. **Messages.** Every message `ssucore` logs (info and above) appears in the Log tab with time, type, source and text (W8).
14. **Filters.** Type, source and text filters as in W8.
15. **Important area.** Important messages appear above the filters until they no longer apply or are dismissed.
16. **Unread mark.** The tab shows a mark while there are unread warnings or errors; opening the tab clears it.
17. **Kept 30 days.** The log survives restarts and drops entries older than 30 days (W9).

**Settings tab**
18. **Layout** as in W10, with only working controls shown (W1).
19. **Discovery settings.** Extra game folders, compatibility mode and watch searched folders change what the next scan does (spec 02 items 12-14). An extra game folder is always stored as its real path, never a document-portal path, and portal paths saved earlier are translated at start (W10).
20. **Applies at once.** No OK/Apply; changes are saved immediately (W10, W11).

## Settings
| Setting | Values | Default |
|---|---|---|
| Library columns, Launcher, Status | shown / hidden each | all shown |
| Extra game folders | list of folders | empty (spec 02) |
| Compatibility mode | on / off | off (spec 02) |
| Watch searched folders | on / off | off (spec 02) |
| Scan for games: Manual | on / off | on (spec 01) |

Window state (W7, W2) is remembered, not a setting.

## Design notes
- Qt Widgets (D10): `QTabWidget`; Games tab is a `QTreeView` over a `QAbstractItemModel` of games with a `QSortFilterProxyModel` for sorting, filtering and hiding games without libraries; game panel in a `QSplitter`. Log tab is a `QTableView` over a log model with its own proxy. No custom styling: Breeze, following the system's light or dark theme.
- Scans run on a worker thread (`QtConcurrent::run` or a `QThread` owning `Discovery`), results handed back by signal, so `Discovery` is never touched from two threads at once.
- Log model: a Qt message handler installed by the app turns `qCInfo/qCWarning/qCCritical` from `ssucore` categories into log entries (time, type, source from the category, text). Game-specific messages need the game as source: `ssucore` adds it as a structured field rather than in the text (small change to the core's logging, done in phase 1). Important flag is set by the code that logs, through the same field.
- Saved last scan: a JSON file beside `LibraryRecords`'s, holding the merged `Game` list without install state.
- App ID, icon and `.desktop` file are the packaging spec's; phase 1 runs from the build folder with a placeholder name *Smart Scaler Updater*.

**As built (phase 1)**
- Code: `src/app/` (`ssugui` library and the `ssu` executable). The scan worker is a `QThread` (`ScanController`), not the global pool, because the library pass inside it uses the pool. The shared library pass and the saved last scan are `ssucore`'s `Scan.h`, used by both `ssu` and `ssu-scan`.
- Game and Important as structured log fields: `ssu::LogScope` sets them per thread (the library pass sets the game for each game it scans), and the app's message handler reads them. Errors are always Important. Sources: a game's name, or *Scan*, *Libraries*, *SSU* for the app's own messages.
- A version going down is now logged by the scanner as an Important warning with the game as source (*Version went down, probably a game update: binaries/nvngx_dlss.dll 310.9.1 -> 310.2.0*) and recorded per file, so the cell, its tooltip and the Status column can show it. Status shows *Changed by game update* when a file SSU installed was replaced (the upgrade spec's case) and nothing went down.
- The Log tab's type filter offers Info, Warning and Error; *Notification* arrives with the notifications spec (W1). Important messages stay until dismissed; clearing them automatically when they no longer apply waits for the features that can tell (upgrade, errors fixed).
- Update All is disabled, with a tooltip saying why, when no task is ticked Manual.
- The game panel lists library files grouped by folder (file name, version, library, original), so it stays readable in a narrow pane; the full path is in each file's tooltip.
- On the first launch (no saved column layout) the columns are fitted to the first games shown, the Game column to at most 360 pixels.
- Settings and window state: `~/.config/ssu/settings.ini`. Log, last scan and library records: `~/.local/share/ssu/` (`log.jsonl`, `last-scan.json`, `libraries.json`). Under Flatpak these move into `~/.var/app/<app id>/`.

## Verification
1. Automated: the games model gives one row per game, the highest version of its folders with each folder's version in the tooltip when they differ, and empty library cells for games without that library (items 5-6), from fixture scan results.
2. Automated: the proxy hides games without libraries, filters by name, and sorts versions numerically (items 5, 7, 8).
3. Automated: the log model receives `ssucore` warnings with type and source; entries older than 30 days are dropped on load (items 13, 17).
4. Automated: saved last scan round-trips without install state (item 10).
5. Automated: before Update All, starting the window reads no fixture launcher record (item 2; checked with a fixture home whose records would be found).
6. By hand on Daniel's machine: first launch opens on Settings with an empty Games table and the W6 line; Update All lists the 18 games with libraries with the versions from spec 03's by-hand check, Darktide with two folder lines (checked 2026-10-06; since 2026-10-07 one row, W2), DLSS Updater originals in tooltips; the window stays responsive during the scan; restart shows the same list at once and opens on Games; hiding columns and sorting survive a restart; the Log tab shows the scan's messages; game folder modification times are unchanged (items 1-20). This also completes spec 03 verification 9 and spec 02 verification 7.
7. Automated (queued-update refinement; passes): the table and panel show *Update pending* for a current queued-update state and *Installing or updating* for active work. Saved results show neither as a current state; the panel says *not checked since last scan*.

8. Task controls refinement (passes): automated window test verifies the individual scan action runs when excluded from Update All, both actions disable during scanning, and the menu re-enables after completion. By hand: check compact Settings, labelled inclusion checkbox, arrow-menu discoverability and keyboard access, and scan status/results on Games.
9. Automated: a document-portal path from the folder picker is stored as the real path the portal gives; extra folders, game keys and game folders saved with a portal path are translated at start; a path the portal can't resolve is kept as it is (item 19).

## Open questions
None. Settled in round 1 (2026-10-06), all as recommended: unbuilt controls left out (W1); Platform and Store in the panel only (W2); side pane (W3); last scan shown at start (W4); always reopen on Games (W7); log kept 30 days (W9); settings apply at once (W10); Status column kept in phase 1.
