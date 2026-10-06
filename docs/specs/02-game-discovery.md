# 02 Game discovery

**Status:** 📝 Draft (2026-10-05, round 2). G2-G6 and round 1's questions are agreed. The disk search details (G1, open questions 1-3) are still open.
**Depends on:** spec 01 items 1, 8, 13 and 16; D2, D7, D8, D13.

## Summary
SSU reads each launcher's own records of what is installed (Steam, Heroic, Lutris, Bottles, Faugus, and Steam's non-Steam shortcuts) and builds one list of installed games with their folder, launcher and how each one runs. An optional legacy disk search also finds games no launcher knows about. It re-reads them when the *Scan for games* task runs, and watches those records for changes when the task is set to *When something changes*.

## Scope
In: finding installed games, the facts about each game that later specs need (folder, launcher, store ID, Windows or native, which Proton, installing or updating), noticing new, removed and updated games.
Out (and why): finding upscaler libraries inside a game (spec 03, library detection); deciding whether a game is running (needs process checks, belongs with the upgrade/service specs, but this spec records the "launcher is installing/updating it" half of spec 01 item 8); Flatpak sandbox permissions (packaging spec, but see G5 because discovery depends on it).

## Proposals
Agreed with Daniel in round 2, except where G1 says otherwise.

- **G1. Read launcher records by default; a legacy disk search is optional** (from Daniel, round 2: "have an option for both"). Every launcher already keeps a list of what it installed and where. By default SSU reads only those lists, so it never wanders through the user's files, a scan takes well under a second, and a leftover folder from an uninstalled game isn't mistaken for a game (your Steam `common` folder has 9 such folders).
  - **Disk search (legacy)**, a switch in Settings, off by default. *Draft, details to agree:* when on, SSU also looks through a list of search folders for any folder holding an upscaler library, and treats each one as a game. The list starts with the folders where launchers put games (every Steam library's `steamapps/common`, Heroic's install folder, `~/Games`), and the user can add to it. A game found this way that a launcher also lists is merged into the launcher's game (G3). Games found only by the search show *Disk search* as their launcher, and may include leftovers from uninstalled games. The search runs when *Scan for games* runs, in the background; its folders aren't watched (open question 2).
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
- **G3. One row per game folder.** When two launchers point at the same folder (your 7 Lutris games are Steam games), SSU shows one game. The launcher that installs and updates the game owns it (Steam over Lutris), and the others are listed as "also in". The Games table shows this in the launcher column, e.g. *Steam (also Lutris)* (from Daniel, round 2). Without this, the same game would be upgraded twice and fill the table with duplicates.
- **G4. Add a folder by hand, only as a fallback** (D7). A game no launcher knows about (a portable game, a mod manager's copy) can be added in Settings with *Add game folder…*. Never needed for the normal case, so it doesn't cost D2 anything.
- **G5. Read access everywhere games live.** The Flatpak needs access to the launchers' folders and to wherever their libraries are: other drives (`/run/media`, `/mnt`) and any path a `libraryfolders.vdf` names. Recommended: ask for home plus `/run/media`, `/media` and `/mnt` in the manifest, because asking the user to grant folders one at a time works against D2. Flathub reviewers may question it, and we can justify it (DLSS Updater's Flatpak, installed on your machine, asks for home, `/mnt`, `/run/media` and `/media`). Decided for good in the packaging spec.
- **G6. What SSU records per game:** name; launcher and store ID; install folder; Windows (Proton/Wine) or native; the Proton/Wine build it uses (Steam's `CompatToolMapping`, Heroic's per-game `wineVersion`, Lutris's runner), needed by spec 01 item 4 to choose the method; and whether the launcher is installing or updating it (Steam's `StateFlags`: 62 of your games are fully installed, 8 have an update pending). The installing/updating state is read fresh each time and kept in memory only, never saved to disk (from Daniel, round 2).

## Required behaviour
1. **Permission first** (spec 01 item 13). SSU must read no launcher record until the user allows a scan (Update All, Run now, or an automatic *Scan for games*).
2. **Launcher records first.** SSU must find games through launcher records (G1, G2) and folders the user added (G4). It must search the disk for games only when *Disk search (legacy)* is on, and then only in its search folders.
3. **Every Steam library.** SSU must read every library folder listed in `libraryfolders.vdf`, for native and Flatpak Steam, including libraries on other drives.
4. **Other launchers.** SSU must read the records of each launcher in G2 that is installed, native or Flatpak. A launcher that isn't installed is skipped silently.
5. **Read-only.** Discovery must never write to a launcher's files or a game's folder. Databases are opened read-only.
6. **Broken records.** A record SSU can't read (missing folder, malformed file, locked database) must not stop the scan. The game or launcher is skipped and a warning is logged with the launcher and path.
7. **One game per folder** (G3). Games whose install folders resolve to the same real path must appear once, owned by the launcher that installs it. The others are shown in the Games table's launcher column.
8. **Game facts** (G6). Each game must carry name, launcher, store ID, folder, Windows or native, Proton/Wine build (if any) and install state. The install state is kept in memory only and never saved.
9. **Installing or updating.** A game its launcher is installing or updating must be marked so; later specs must not change it until the launcher is done (spec 01 item 8).
10. **New and removed games.** A scan must add new games and remove uninstalled ones from the table. Each addition and removal is logged (info). What happens to a removed game's backups is decided in the backup spec.
11. **Watching.** When *Scan for games* is automatic with *When something changes*, SSU must watch the launcher records (Steam's `steamapps` folders, Heroic's JSON files, Lutris's database, …) with the file watcher, not polling, and re-scan only the launcher whose records changed.
12. **Manual folders** (G4). The user can add and remove game folders in Settings. They are treated as native-or-Windows games with no launcher, detected by the files in them.
13. **Disk search (legacy)** (G1). When on, each scan must also look through the search folders for folders holding an upscaler library, merge what it finds with launcher games (item 7) and label the rest *Disk search*. When off, it must not search at all.

## Settings
| Setting | Values | Default |
|---|---|---|
| Scan for games | (spec 01) | (spec 01) |
| Added game folders | list of folders | empty |
| Disk search (legacy) | on / off | off |
| Disk search folders | list of folders | Steam libraries' `common`, Heroic's install folder, `~/Games` (open question 1) |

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
5. Automated: with disk search on, a fixture folder with an upscaler library and no launcher record is found and labelled *Disk search*; one inside a launcher game's folder is merged; with it off, neither is searched (items 2, 13).
6. By hand on Daniel's machine: the scan lists the 70 Steam games, the 2 shortcuts and Black Ops II, shows the Lutris games once as Steam games, and finds nothing before permission is given (items 1, 3, 4, 7).

## Open questions
Settled in round 2: G2-G6 agreed; no per-launcher switches; Steam shortcuts included even when they aren't games; the Games table shows only games with an upscaler library, with a *Show all games* switch.

1. **One folder list or two?** Recommended: merge G4's *Added game folders* into the disk search folders as one list, *Extra game folders*, where each entry can be a game folder or a folder of games. Adding a folder there searches it even when *Disk search (legacy)* is off, because adding it is the permission. The switch then only adds the default places (the launcher folders and `~/Games`). One list instead of two (D2).
2. **Watch the search folders?** Recommended **no**: searching whole folder trees uses many file watches and a lot of disk reads. New games found by disk search appear at the next scan (daily, or Update All).
3. **What does "legacy" mean to you?** I read it as "the way older tools do it" (DLSS Updater searches folders). If you meant something else, such as hiding the option under an *Advanced* heading, tell me.
