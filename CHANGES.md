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
