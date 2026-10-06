# SSU changes

Human-readable summary of what has been built. Full behaviour, settings and verification for each area: `docs/specs/`.

Status key: ✅ verified · 🟡 built, not yet (fully) verified

## Project setup
| Change | Status |
|---|---|
| Repository and spec-driven development environment created (2026-10-05) | ✅ |
| Toolchain pinned and build script (KDE SDK 6.11, Qt 6.11.2, GCC 15.2, C++23) | ✅ |

## Game discovery and library detection (specs 02-03, phase 1)
Automated tests written; the by-hand check on Daniel's machine is still to do.

| Change | Status |
|---|---|
| `ssucore` library and the `ssu-scan` command-line tool (stand-in for the Games table); automated tests pass, read-only run on Daniel's machine checked; the Games table itself waits for the main window spec | 🟡 |
| Launcher readers: Steam (including libraries on other drives), Steam shortcuts, Heroic (Epic, GOG, Amazon, sideloaded), Lutris, Bottles, Faugus | 🟡 |
| One game per folder: a game in several launchers shows as *Shared* and lists each launcher | 🟡 |
| Windows, possibly Windows, Linux or unknown for each game | 🟡 |
| Compatibility mode and extra game folders (folder search) | 🟡 |
| Watching launcher records and searched folders for changes | 🟡 |
| Catalogue of known upscaler libraries (31 names) | 🟡 |
| DLL version reader (reads the version resource, never runs the file) | 🟡 |
| DLSS Updater backups shown as the original version | 🟡 |
| Change tracking: versions re-read only when a file changed; a version going down is flagged | 🟡 |

## Main window and settings (spec 04, phase 1)
Automated tests pass; a read-only scan of Daniel's machine was rendered offscreen (18 games with libraries, matching spec 03's check, no game folder changed). The by-hand check on Daniel's desktop is still to do.

| Change | Status |
|---|---|
| `ssu`: one window with Games, Log and Settings tabs; first launch opens on Settings, later ones on Games | 🟡 |
| Nothing is read until Update All or Run now; the last scan is saved and shown at start | 🟡 |
| Games table: one row per game, one line per library folder, seven library columns, Status; numeric version sort, name filter, Show all games, hideable columns; layout remembered | 🟡 |
| Version that went down: warning colour, tooltip, Status *Version went down*, Important log message | 🟡 |
| Game panel beside the table: facts, Open folder, library files by folder | 🟡 |
| Scan runs off the GUI thread; Update All disabled while it runs | 🟡 |
| Log tab: every message with time, type, source; type, source and text filters; Important area with Open game and Dismiss; unread mark on the tab; kept 30 days on disk | 🟡 |
| Settings tab: Scan for games (Manual, Run now), extra game folders, compatibility mode; changes apply at once | 🟡 |

## Approved refinements awaiting implementation

- 2026-10-06: Daniel approved *Update pending* for queued Steam updates (`StateFlags` 6), distinct from active *Installing or updating*. Specs 02 R9 and 04 updated; code and additional verification are pending.
