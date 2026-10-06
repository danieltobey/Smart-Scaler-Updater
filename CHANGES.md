# SSU changes

Human-readable summary of what has been built. Full behaviour, settings and verification for each area: `docs/specs/`.

Status key: ✅ verified · 🟡 built, not yet (fully) verified

## Project setup
| Change | Status |
|---|---|
| Repository and spec-driven development environment created (2026-10-05) | ✅ |
| Toolchain pinned and build script (KDE SDK 6.11, Qt 6.11.2, GCC 15.2, C++23) | ✅ |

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
| Games table: one row per game, one line per library folder, seven library columns, Status; numeric version sort, name filter, Show all games, hideable columns; layout remembered | ✅ |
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
