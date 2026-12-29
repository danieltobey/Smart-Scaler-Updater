# SSU changes

Human-readable summary of what has been built. Full behaviour, settings and verification for each area: `docs/specs/`.

Status key: ✅ verified · 🟡 built, not yet (fully) verified

## Project setup
| Change | Status |
|---|---|
| Repository and spec-driven development environment created (2026-10-05) | ✅ |
| Toolchain pinned and build script (KDE SDK 6.11, Qt 6.11.2, GCC 15.2, C++23) | ✅ |

## Alpha preparation (2026-12-29)

- Updated the README with Games and Settings screenshots using sample data and a first-run walkthrough.
- Built a local `0.1.0-alpha.1` x86_64 review archive for the KDE Platform 6.11 runtime. All 20 debug suites passed. The extracted archive launched the GUI offscreen and detected a sample game with the CLI.

## Game discovery and library detection (specs 02-03, phase 1)
Automated tests pass; checked by hand on Daniel's machine through the main window (2026-10-06). Still to measure: a cold-disk scan.

| Change | Status |
|---|---|
| `ssucore` library and the `ssu-scan` command-line tool (stand-in for the Games table); automated tests pass, read-only run on Daniel's machine checked | ✅ |
| Launcher readers: Steam (including libraries on other drives), Steam shortcuts, Heroic (Epic, GOG, Amazon, sideloaded), Lutris, Bottles, Faugus | ✅ |
| One game per folder: a game in several launchers shows as *Shared* and lists each launcher | ✅ |
| Windows, possibly Windows, Linux or unknown for each game | ✅ |
| Compatibility mode and extra game folders (folder search) | ✅ |
| Watching launcher records and searched folders for changes | ✅ |
| Catalogue of known upscaler libraries (31 names) | ✅ |
| DLL version reader (reads the version resource, never runs the file) | ✅ |
| DLSS Updater backups shown as the original version | ✅ |
| Change tracking: versions re-read only when a file changed; a version going down is flagged | ✅ |

## Main window and settings (spec 04, phase 1)
Automated tests pass; a read-only scan of Daniel's machine was rendered offscreen (18 games with libraries, matching spec 03's check, no game folder changed). Checked by hand on Daniel's desktop (2026-10-06), including responsiveness during a full compatibility-mode scan.

| Change | Status |
|---|---|
| `ssu`: one window with Games, Log and Settings tabs; first launch opens on Settings, later ones on Games | ✅ |
| Nothing is read until Update All (or the arrow menu's Scan for games); the last scan is saved and shown at start | ✅ |
| Games table: one row per game, one line per library folder, seven library columns, Status; numeric version sort, name filter, hideable columns; layout remembered | ✅ |
| Version that went down: warning colour, tooltip, Status *Version went down*, Important log message | ✅ |
| Game panel beside the table: facts, Open folder, library files by folder | ✅ |
| Scan runs off the GUI thread; Update All disabled while it runs | ✅ |
| Log tab: every message with time, type, source; type, source and text filters; Important area with Open game and Dismiss; unread mark on the tab; kept 30 days on disk | ✅ |
| Settings tab: tasks run by Update All, extra game folders, compatibility mode; changes apply at once | ✅ |

## Update pending (2026-10-06, specs 02 R9 and 04)
| Change | Status |
|---|---|
| Steam's `StateFlags` read as flags: a queued update shows *Update pending*, active work *Installing or updating*, anything unrecognised stays *Installing or updating*. Table, game panel and `ssu-scan` agree. Automated tests pass; on Daniel's machine the 5 games with a queued update show *Update pending* | ✅ |
| A game Steam marks as running (`StateFlags` 68, seen on MWR Multiplayer) no longer shows as installing | ✅ |

## Task controls and compact Settings (2026-10-06)
- Settings' Tasks group reads *When Update All is pressed:* with a *Scan for games* checkbox (Daniel's wording), and no Run now button. Games has an arrow menu beside Update All to run the scan independently. The folder list is about three rows high; the empty Games message no longer mentions an unavailable preset.
- Daniel checked first-launch Settings, game results, saved layout/results after restart, and Log messages. Responsiveness was inconclusive because scanning was fast; game-folder timestamp verification remains pending.
- Source and fixture test updated by Codex without building (Flatpak can't run in its sandbox). Built and tested afterwards by Claude: builds cleanly, all 9 test suites pass. Daniel checked the controls by hand: the arrow menu works well.
- Timestamp check: no upscaler library in any Steam game folder changed since the app was first run; the files that did change are Steam's own (runtimes, Proton, game updates).

## Library sources and integrity (spec 05, phase 1, 2026-10-06)
Automated tests pass, also under sanitizers. A real pass from the command line against GitHub fetched and checked every library Daniel's games use, with no game folder changed. Daniel checked it in the window (2026-10-06).

| Change | Status |
|---|---|
| *Download newer libraries* task: in Settings' *When Update All is pressed:* (ticked by default) and the arrow menu; runs after the scan in Update All; nothing fetched before | ✅ |
| Sources: NVIDIA's, AMD's and Intel's GitHub SDK repositories, newest release found by number; only the newest version of libraries a game has in an older version is fetched, and nothing for a brand no game uses | ✅ |
| Each download checked before it is kept: size and git checksum as listed, the vendor's own code signature (with timestamp, against bundled roots), version readable, not an NVIDIA development build. A rejected file is deleted and logged as an Important error | ✅ |
| Library store in SSU's data folder: verified files by name and version, kept whole or not at all; FSR SDK 2.x files as one set; older versions pruned after each pass | ✅ |
| Status line shows download progress; the game panel's *Newest* column shows a newer stored version | ✅ |
| `ssu-scan --download <dir>`: runs a pass from the command line | ✅ |
| First real pass on Daniel's machine: 9 files, 291 MB, 7 GitHub requests, all checks passed; second pass: 3 requests, nothing downloaded | ✅ |
| Found: Enshrouded's DLSS and Darktide's DLSS frame generation are NVIDIA's development builds (put there by DLSS Updater); to be replaced on *Latest* (agreed in spec 07 U7) | — |

## Games list and Settings wording (2026-10-06, Daniel's requests)
| Change | Status |
|---|---|
| *Collapse all* / *Expand all* above the Games table hides or shows every game's folder lines; remembered (removed 2026-10-07 with the folder lines, below) | ✅ |
| *Show all games* removed: the table lists only games with an upscaler library | ✅ |
| Shorter explanations under *Extra game folders* and *Compatibility mode* | ✅ |

## Version choice and originals (spec 06, phase 1: core, 2026-10-06)
Automated tests on fixture folders, then verified with phase 2 (below) on copies of five games, 2026-10-07. Game updates and uninstalls are covered by automated tests only.

| Change | Status |
|---|---|
| Originals: before SSU changes an upscaler file, the game's own file (or DLSS Updater's `.dlsss`, never touched) is kept in SSU's data folder as a hard link (no extra space), or as a copy on another drive. Each is checked by SHA-256 before use and released when the game is uninstalled | ✅ |
| Safe writes into game folders: original kept first or no change; temporary file, check, then a one-step rename; Original restores the exact bytes, permissions and file time | ✅ |
| Choices per game and upscaler (Latest, Original, a locked version), with notes and thumbs per version. Paired files share one selector (FSR set, XeSS FG with XeLL) | ✅ |
| Vendor release lists: every DLSS, FSR and XeSS release read from the repositories with 4 API requests plus partial downloads, cached; a chosen release is downloaded through spec 05's checks | ✅ |
| Applying choices: Latest never goes below the game's own version; a missing release is asked for before anything changes; waits while the launcher updates the game; a game update's file becomes the new original and the choice is re-applied; restore all games to their originals | ✅ |


## Version choice in the window (spec 06, phase 2, 2026-10-06)
Automated tests pass (18 suites, also under sanitizers). Checked by hand by Daniel on copies of five games (2026-10-07); afterwards every file matched its original byte for byte. No real game folder has been changed.

| Change | Status |
|---|---|
| Game panel *Versions* section: one selector per upscaler (DLSS, DLSS FG, DLSS RR, FSR, XeSS, XeSS FG) listing *Latest*, vendor releases down to the game's launch version and *Original*, with downloaded, original, note and thumb marks | ✅ |
| Picking acts at once: downloads and checks the version if needed, swaps it in, and locks it; a failure puts the previous choice back with an Important error | ✅ |
| Thumbs up/down and a note per game, upscaler and version, saved as you type | ✅ |
| Picks during a scan or download wait for it; choices for a game Steam is updating are applied after a later scan finds it idle | ✅ |
| After each scan: a game update's files become the new originals and the choice is re-applied; an uninstalled game's originals and choices are removed (kept while its drive is unmounted) | ✅ |
| *Download newer libraries* also refreshes the vendor release lists, and keeps every version a game is locked to | ✅ |
| FSR FG column removed (six library columns); frame-generation version in the FSR cell's tooltip; old saved table layouts reset once | ✅ |
| Settings: *Restore all games to original upscaler versions*, with one confirmation | ✅ |

## One row per game (2026-10-07, Daniel's request; specs 03 L5, 04 W2)
| Change | Status |
|---|---|
| Games table is a flat list: no folder lines under a game, no expand arrows, *Collapse all* / *Expand all* removed | ✅ |
| A game with several library folders shows the highest version per column; when folders differ, the cell's tooltip lists each folder's version and Status reads *Versions differ between folders* | ✅ |

## Hand-check fixes (2026-10-07, specs 05 S7, 06 V2)
| Change | Status |
|---|---|
| Selectors list every release back to the game's launch version when a DLSS Updater backup is beside the file (the list held only the newest version on games DLSS Updater had moved) | ✅ |
| *Original* puts back the game's own file where DLSS Updater replaced it (from the `.dlsss`, which stays); *Restore all* does the same and counts those games (picking *Original* changed nothing on such games) | ✅ |
| *Original* is dated like the releases, by the build date in the DLL's header: *Original (310.7.128, Jun 12)* | ✅ |
| Status line: *Downloading libraries… 40% (117 of 291 MB)*, every megabyte, redrawn at most once a second; *Listing available versions…* while the release lists refresh after the downloads (it showed the last download's message for about 20 s) | 🟡 (tests pass; not yet seen by Daniel) |

## Upgrading games (spec 07, phase 1, 2026-10-07)
Automated tests pass (20 suites, also under sanitizers). Not yet checked by hand; no real game folder has been changed.

| Change | Status |
|---|---|
| *Upgrade games* task: in *When Update All is pressed:* (ticked by default) and the arrow menu; runs after the downloads and moves every upscaler on *Latest* to the newest downloaded version; locked versions and *Original* untouched | 🟡 |
| Only file swaps (D17): launch options are never written; a game whose launch options use Proton's or NVIDIA's own upgrade gets a line in the panel (on Valve's Proton: *has no effect*) | 🟡 |
| Anti-cheat: read-only folder check plus AreWeAntiCheatYet's list (shipped copy; VAC, FairFight and PunkBuster don't count); such games are left on *Original* (picking *Latest* upgrades them), with a line in the panel; a game already upgraded when its anti-cheat is first found keeps being upgraded | 🟡 |
| GPU-aware: DLSS is neither upgraded nor downloaded without an NVIDIA card (no setting) | 🟡 |
| Never while a Steam game runs (Steam's process log) or Steam installs or updates it (re-read before the task); a game with an update pending is upgraded | 🟡 |
| NVIDIA development builds marked in the panel and replaced on *Latest* by the release of the same version, which is downloaded for it | 🟡 |
| Status column: *Upgrade available*, *Skipped: anti-cheat*, *Waiting until the game closes*, *Waiting until the update has finished*; status line *Upgrading games… 4 of 18* and a summary | 🟡 |
| Fix: *Latest* no longer puts DLSS Updater's backups back on files SSU never changed (a downgrade on 19 of Daniel's files) | 🟡 |

## Launchers that put files back, folder picker paths (2026-11-08, from Daniel's GTA V run)
Automated tests pass (20 suites, also under sanitizers). Not yet checked by hand.

| Change | Status |
|---|---|
| Spec 06 V8a: when a launcher (or a file check) puts back the files SSU changed, as Rockstar Games Launcher does each time it starts, the game is left on *Original* with one Important log line, instead of SSU swapping again at every scan and the launcher re-downloading the files at every start; Status column *Skipped: launcher puts files back* | 🟡 |
| Spec 04 W10: *Add…* under *Extra game folders* stores the folder's real path, not the Flatpak document portal's `/run/flatpak/doc/…` path; folders, game keys and game folders saved with a portal path are moved to the real path at start | 🟡 |
