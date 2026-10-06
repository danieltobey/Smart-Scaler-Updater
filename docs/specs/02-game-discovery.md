# 02 Game discovery

**Status:** 📝 Draft (2026-10-05, round 1). Proposals G1-G6 and the open questions are not yet agreed.
**Depends on:** spec 01 items 1, 8, 13 and 16; D2, D7, D8, D13.

## Summary
SSU reads each launcher's own records of what is installed (Steam, Heroic, Lutris, Bottles, Faugus, and Steam's non-Steam shortcuts) and builds one list of installed games with their folder, launcher and how each one runs. It re-reads them when the *Scan for games* task runs, and watches those records for changes when the task is set to *When something changes*.

## Scope
In: finding installed games, the facts about each game that later specs need (folder, launcher, store ID, Windows or native, which Proton, installing or updating), noticing new, removed and updated games.
Out (and why): finding upscaler libraries inside a game (spec 03, library detection); deciding whether a game is running (needs process checks, belongs with the upgrade/service specs, but this spec records the "launcher is installing/updating it" half of spec 01 item 8); Flatpak sandbox permissions (packaging spec, but see G5 because discovery depends on it).

## Proposals (draft, to agree with Daniel)
- **G1. Read launcher records, never search the disk.** Every launcher already keeps a list of what it installed and where. SSU reads those lists only, so it never wanders through the user's files, a scan takes well under a second, and a leftover folder from an uninstalled game isn't mistaken for a game (your Steam `common` folder has 9 such folders). The cost: a game no launcher knows about isn't found (see G4).
- **G2. Launchers in the first version:**
  | Launcher | Where SSU reads | On your machine |
  |---|---|---|
  | Steam (native and Flatpak) | `libraryfolders.vdf` → every library → `appmanifest_*.acf` | 1 library, 70 games |
  | Steam non-Steam shortcuts | `userdata/*/config/shortcuts.vdf` | 2 (Battle.net setup, TPVR) |
  | Heroic (native and Flatpak): Epic, GOG, Amazon, sideloaded | `legendary/installed.json`, `gog_store/installed.json`, `nile/installed.json`, `sideload_apps/library.json` | 1 sideloaded (Black Ops II / Plutonium) |
  | Lutris | `pga.db` (read-only), game `.yml` files | 7, all Steam games |
  | Bottles (Flatpak) | each bottle's `bottle.yml` programs | not installed |
  | Faugus | its games file | none |

  Later, if asked for: itch, Minigalaxy, plain Wine prefixes.
- **G3. One row per game folder.** When two launchers point at the same folder (your 7 Lutris games are Steam games), SSU shows one game. The launcher that installs and updates the game owns it (Steam over Lutris), and the others are listed as "also in". Without this, the same game would be upgraded twice and fill the table with duplicates.
- **G4. Add a folder by hand, only as a fallback** (D7). A game no launcher knows about (a portable game, a mod manager's copy) can be added in Settings with *Add game folder…*. Never needed for the normal case, so it doesn't cost D2 anything.
- **G5. Read access everywhere games live.** The Flatpak needs access to the launchers' folders and to wherever their libraries are: other drives (`/run/media`, `/mnt`) and any path a `libraryfolders.vdf` names. Recommended: ask for home plus `/run/media`, `/media` and `/mnt` in the manifest, because asking the user to grant folders one at a time works against D2. Flathub reviewers may question it, and we can justify it (DLSS Updater's Flatpak, installed on your machine, asks for home, `/mnt`, `/run/media` and `/media`). Decided for good in the packaging spec.
- **G6. What SSU records per game:** name; launcher and store ID; install folder; Windows (Proton/Wine) or native; the Proton/Wine build it uses (Steam's `CompatToolMapping`, Heroic's per-game `wineVersion`, Lutris's runner), needed by spec 01 item 4 to choose the method; and whether the launcher is installing or updating it (Steam's `StateFlags`: 62 of your games are fully installed, 8 have an update pending).

## Required behaviour
1. **Permission first** (spec 01 item 13). SSU must read no launcher record until the user allows a scan (Update All, Run now, or an automatic *Scan for games*).
2. **Launcher records only.** SSU must find games only through launcher records (G1, G2) and folders the user added (G4). It must never search the disk for games.
3. **Every Steam library.** SSU must read every library folder listed in `libraryfolders.vdf`, for native and Flatpak Steam, including libraries on other drives.
4. **Other launchers.** SSU must read the records of each launcher in G2 that is installed, native or Flatpak. A launcher that isn't installed is skipped silently.
5. **Read-only.** Discovery must never write to a launcher's files or a game's folder. Databases are opened read-only.
6. **Broken records.** A record SSU can't read (missing folder, malformed file, locked database) must not stop the scan. The game or launcher is skipped and a warning is logged with the launcher and path.
7. **One game per folder** (G3). Games whose install folders resolve to the same real path must appear once, owned by the launcher that installs it, with the others listed.
8. **Game facts** (G6). Each game must carry name, launcher, store ID, folder, Windows or native, Proton/Wine build (if any) and install state.
9. **Installing or updating.** A game its launcher is installing or updating must be marked so; later specs must not change it until the launcher is done (spec 01 item 8).
10. **New and removed games.** A scan must add new games and remove uninstalled ones from the table. Each addition and removal is logged (info). What happens to a removed game's backups is decided in the backup spec.
11. **Watching.** When *Scan for games* is automatic with *When something changes*, SSU must watch the launcher records (Steam's `steamapps` folders, Heroic's JSON files, Lutris's database, …) with the file watcher, not polling, and re-scan only the launcher whose records changed.
12. **Manual folders** (G4). The user can add and remove game folders in Settings. They are treated as native-or-Windows games with no launcher, detected by the files in them.

## Settings
| Setting | Values | Default |
|---|---|---|
| Scan for games | (spec 01) | (spec 01) |
| Added game folders | list of folders | empty |
| Per launcher on/off | on / off | on (open question 2) |

## Design notes
- Formats: Steam's `.vdf`/`.acf` are Valve's text KeyValues format and `shortcuts.vdf` is its binary form. A small parser of our own, with tests against real files, is preferred to a dependency. Lutris `pga.db` is SQLite (Qt SQL, opened read-only). Heroic and Faugus are JSON (Qt). Bottles is YAML (small parser or a header-only library, decided when built).
- Paths to probe for each launcher: native and Flatpak (`~/.var/app/<id>/…`) locations; `~/.steam/steam` is a link to the real Steam folder.
- Same folder check: compare canonical paths (`QFileInfo::canonicalFilePath`), so links and `/home` vs `/var/home` (Bazzite) match.
- Each launcher is one reader class behind a common interface, so adding a launcher later touches nothing else.
- Test fixtures: copies of real launcher records (trimmed) in `tests/fixtures/`, never Daniel's live files (CLAUDE.md rule 6 applies to writes; reads in tests also use fixtures so they are repeatable).

## Verification
1. Automated: each reader against fixture records, including a malformed file and a missing folder (items 2-6, 8).
2. Automated: two launchers pointing at one folder through a link give one game (item 7).
3. Automated: a fixture `appmanifest` with `StateFlags` other than 4 gives "updating" (item 9).
4. Automated: adding and removing a fixture manifest while watching triggers one re-scan of that launcher only (items 10, 11).
5. By hand on Daniel's machine: the scan lists the 70 Steam games, the 2 shortcuts and Black Ops II, shows the Lutris games once as Steam games, and finds nothing before permission is given (items 1, 3, 4, 7).

## Open questions
1. Agree G1-G6.
2. Per-launcher on/off switches: recommended **no** for now (D2: one fewer thing to understand; a per-game *upgrade off* already covers the rare case). Add later if asked.
3. Non-Steam shortcuts: your Battle.net entry points at an installer in Downloads, not a game. Recommended: include shortcuts anyway, since the library scan finds nothing upscaler-related in such a folder and spec 03 can hide games with no upscaler library (question 4).
4. Does the Games table show every game, or only games with an upscaler library? Recommended: only those with one, with a *Show all games* toggle, so the table stays short (D2). This is really a Games tab question, but discovery feeds it.
