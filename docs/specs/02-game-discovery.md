# 02 Game discovery

**Status:** ✅ Verified (phase 1, 2026-10-06; built 2026-10-05). Refinements R1-R8 agreed with Daniel (R3 and R5 changed by him, round 4). R9 approved and built 2026-10-06; Daniel saw *Update pending* appear after a scan and clear after a restart.
**Depends on:** spec 01 items 1, 8, 13 and 16; D2, D7, D8, D13.

## Summary
SSU reads each launcher's own records of what is installed (Steam, Heroic, Lutris, Bottles, Faugus, and Steam's non-Steam shortcuts) and builds one list of installed games with their folder, launcher and how each one runs. An optional compatibility mode, and any folders the user adds, also find games no launcher knows about by searching folders for upscaler libraries. SSU re-reads everything when the *Scan for games* task runs, and watches the launcher records for changes when the task is set to *When something changes*.

## Scope
In: finding installed games, the facts about each game that later specs need (folder, launcher, store ID, Windows or native, which Proton, installing or updating), noticing new, removed and updated games.
Out (and why): finding upscaler libraries inside a game (spec 03, library detection); deciding whether a game is running (needs process checks, belongs with the upgrade/service specs, but this spec records the "launcher is installing/updating it" half of spec 01 item 8); Flatpak sandbox permissions (packaging spec, but see G5 because discovery depends on it).

## Proposals
Agreed with Daniel in round 2, except where G1 says otherwise.

- **G1. Read launcher records by default; searching folders is optional** (from Daniel, round 2: "have an option for both"). Every launcher already keeps a list of what it installed and where. By default SSU reads only those lists, so it never wanders through the user's files, a scan takes well under a second, and a leftover folder from an uninstalled game isn't mistaken for a game (your Steam `common` folder has 9 such folders).
  - **Compatibility mode** (name from Daniel, round 3), a switch in Settings, off by default. When on, SSU also searches the places launchers usually put games (every Steam library's `steamapps/common`, Heroic's install folder, `~/Games`) for any folder holding an upscaler library, and treats each one as a game. This is how older tools such as DLSS Updater find games. A game found this way that a launcher also lists is merged into the launcher's game (G3). Games found only by searching show *Folder search* as their launcher, and may include leftovers from uninstalled games. The search runs in the background when *Scan for games* runs.
  - **Watch searched folders**, a switch, off by default (from Daniel, round 3). When on and *Scan for games* is set to *When something changes*, the searched folders are watched too, so new games appear without waiting for the next scan. Off by default because watching whole folder trees uses many file watches and disk reads.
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
- **G3. One row per game folder.** When two launchers point at the same folder (your 7 Lutris games are Steam games), SSU shows one game. The launcher that installs and updates the game owns it (Steam over Lutris), and the others are listed as "also in". The Games table's launcher column shows *Shared* for such a game, and the game lists every launcher it's in, e.g. *Steam, Lutris* (from Daniel, round 4; replaces round 2's *Steam (also Lutris)*). Without this, the same game would be upgraded twice and fill the table with duplicates.
- **G4. Extra game folders** (D7; merged with the search folders, from Daniel, round 3). One list in Settings, *Extra game folders*. Each entry can be one game's folder or a folder of games, and is searched the same way as compatibility mode. Adding a folder is the user's permission, so it is searched even when compatibility mode is off. Never needed for the normal case, so it doesn't cost D2 anything.
- **G5. Read access everywhere games live.** The Flatpak needs access to the launchers' folders and to wherever their libraries are: other drives (`/run/media`, `/mnt`) and any path a `libraryfolders.vdf` names. Recommended: ask for home plus `/run/media`, `/media` and `/mnt` in the manifest, because asking the user to grant folders one at a time works against D2. Flathub reviewers may question it, and we can justify it (DLSS Updater's Flatpak, installed on your machine, asks for home, `/mnt`, `/run/media` and `/media`). Decided for good in the packaging spec.
- **G6. What SSU records per game:** name; launcher and store ID; install folder; Windows, possibly Windows, Linux or unknown (R3); the Proton/Wine build it uses (Steam's `CompatToolMapping`, Heroic's per-game `wineVersion`, Lutris's runner), needed by spec 01 item 4 to choose the method; and whether it is installed, has an update pending, or is being installed/updated (R9; Steam's `StateFlags`: 62 of your games are fully installed, 8 have an update pending). The install state is read fresh each time and kept in memory only, never saved to disk (from Daniel, round 2).

## Refinements found while building (2026-10-05, build phase 1)
These came up when the code met real launcher files. Agreed with Daniel (round 4); R3 and R5 as he changed them.

- **R1. Lutris's Steam games have no folder.** In `pga.db` they have runner `steam`, an empty `directory`, and the Steam app ID in `service_id`. They are matched to the Steam game by app ID, not by folder (item 7). A Lutris Steam game that Steam doesn't have installed is skipped and logged (info).
- **R2. Steam's own tools aren't games.** Proton builds, Steam Linux Runtime and Steamworks Common Redistributables have manifests like games. They are skipped. Verification 7's "70 Steam games" becomes "the Steam games minus Steam's tools" (exact count measured during the by-hand check).
- **R3. Windows or Linux, and how sure** (Daniel, round 4: tell "definitely" from "possibly" Windows, and a Linux game from an inconclusive one). Four values:
  - *Windows* (definitely): the launcher says so (Heroic, Lutris's Wine runner, Bottles, Faugus with a Proton runner), or a Steam game or shortcut has a Proton tool chosen for it or a Proton prefix (`steamapps/compatdata/<appid>`), meaning it has run under Proton.
  - *Possibly Windows*: only a hint. A `.exe` at the top of the game folder (a game not started yet, such as Void Crew), a shortcut to a `.exe`, or a folder found by searching (it holds Windows libraries).
  - *Linux*: the launcher says so, a Linux program (ELF binary or `#!` script) is at the top of the folder, or the tool is luxtorpeda, boxtron or roberta (they replace the engine).
  - *Unknown*: nothing conclusive.
  A Windows or possibly Windows Steam game with no tool of its own shows the default tool (entry `"0"`).
- **R4. Shortcuts pointing at a too-broad folder are skipped.** A Steam shortcut whose folder is the home folder, a folder above it, `/` or a system folder (`/usr`, `/app`, …) is skipped and logged (info). Searching it for libraries would walk the whole disk (for example a shortcut to `/usr/bin/flatpak` with the home folder as its start folder).
- **R5. Shared games** (Daniel, round 4). A game listed by several launchers shows *Shared* in the launcher column, and lists each launcher. Inside SSU, one launcher still installs and updates it, which decides e.g. the *installing or updating* state. Order: Steam, Heroic, Bottles, Faugus, Lutris, Steam shortcut, Folder search (launchers that only start games come last).
- **R6. Folder search merging.** A game found by searching is merged into a launcher's game when either folder contains the other, not only when they're equal.
- **R8. Add-on apps sharing a folder.** Some Steam apps install into another app's folder (Call of Duty: United Offensive into *Call of Duty*, Black Ops II Zombies, Modern Warfare Remastered Multiplayer). They are one game, named after the first app (G3). The other apps' IDs are kept with it, so a Lutris game that points at one of them still finds its Steam game (R1).
- **R7. Heroic GOG and Amazon names.** Their installed lists have no titles. Names come from Heroic's `store_cache` library files, else the folder name.

- **R9. Queued updates** (Daniel, 2026-10-06). Steam games with an update queued (`StateFlags` 6) are recorded separately as *Update pending*. Active installation or updating keeps *Installing or updating*. Interpret `StateFlags` as flags, rather than treating every value other than 4 as active work; active work takes precedence when an update is also pending. Preserve conservative handling of unrecognised or incomplete states. The table, panel and CLI use the same distinction. Install state remains fresh per scan and is never saved. Whether SSU may upgrade a game with an update pending belongs to the upgrade spec; spec 01 item 8 still applies to active installation/updating. Built 2026-10-06: only *fully installed* (4), *update required* (2) and *app running* (64) count as idle bits; any other bit (downloading, staging, validating, paused, files missing, …), a missing *fully installed* bit or an unreadable value means *Installing or updating*. *App running* is included because your MWR Multiplayer manifest holds 68 (4 + 64), which showed wrongly as installing before; whether a game is running is the upgrade spec's process check, not this flag (Daniel agreed, 2026-10-06). Steam's flag can't be trusted for it: MWR wasn't running, and its manifest was last written 2026-08-25. The raw flags are not shown anywhere. Read-only check on Daniel's machine: the 5 games with `StateFlags` 6 show *Update pending*, none shows *Installing or updating*.

**By-hand check, 2026-10-05 (Daniel's machine, read-only):** 70 Steam manifests → 54 games (13 Steam tools skipped, 3 add-on apps merged, R2, R8), 2 shortcuts, 1 Heroic game: 57 games in 8 ms. 4 Lutris games show as *Steam (also Lutris)*. Lutris's Witcher 3 and Mixtape are skipped because Steam has no manifest for them. 18 games hold a catalogue library. File times of all 32,356 `.dll`/`.dlsss` files in the game folders were unchanged afterwards.

## Required behaviour
1. **Permission first** (spec 01 item 13). SSU must read no launcher record until the user allows a scan (Update All, Run now, or an automatic *Scan for games*).
2. **Launcher records first.** SSU must find games through launcher records (G1, G2) and the extra game folders (G4). It must search the default places only when *Compatibility mode* is on, and never search anywhere else.
3. **Every Steam library.** SSU must read every library folder listed in `libraryfolders.vdf`, for native and Flatpak Steam, including libraries on other drives. Steam's own tools are skipped (R2), and Windows or native is decided as in R3. *(R2, R3.)*
4. **Other launchers.** SSU must read the records of each launcher in G2 that is installed, native or Flatpak. A launcher that isn't installed is skipped silently.
5. **Read-only.** Discovery must never write to a launcher's files or a game's folder. Databases are opened read-only.
6. **Broken records.** A record SSU can't read (missing folder, malformed file, locked database) must not stop the scan. The game or launcher is skipped and a warning is logged with the launcher and path.
7. **One game per folder** (G3). Games whose install folders resolve to the same real path must appear once, shown as *Shared* with every launcher listed, and handled through the launcher that installs it (R5). Games with no folder of their own that run through Steam (Lutris, R1) are matched by Steam app ID. *(R1, R5, R8.)*
8. **Game facts** (G6). Each game must carry name, launcher, store ID, folder, Windows/possibly Windows/Linux/unknown (R3), Proton/Wine build (if any) and install state. The install state is kept in memory only and never saved.
9. **Install state.** Queued Steam updates (`StateFlags` 6) must be marked *Update pending*, distinct from active *Installing or updating* (R9). A game its launcher is installing or updating must be marked so; later specs must not change it until the launcher is done (spec 01 item 8).
10. **New and removed games.** A scan must add new games and remove uninstalled ones from the table. Each addition and removal is logged (info). What happens to a removed game's backups is decided in the backup spec.
11. **Watching.** When *Scan for games* is automatic with *When something changes*, SSU must watch the launcher records (Steam's `steamapps` folders, Heroic's JSON files, Lutris's database, …) with the file watcher, not polling, and re-scan only the launcher whose records changed.
12. **Extra game folders** (G4). The user can add and remove folders in Settings. Each scan must search them for folders holding an upscaler library, whether compatibility mode is on or off.
13. **Compatibility mode** (G1). When on, each scan must also search the default places for folders holding an upscaler library. Everything found by searching (this item and item 12) must be merged with launcher games (item 7, and R6: when either folder contains the other), and the rest labelled *Folder search*. When off, the default places must not be searched.
14. **Watch searched folders** (G1). When on and *Scan for games* is *When something changes*, SSU must watch the searched folders and re-search only the folder that changed. When off, searched folders are only read during scans.

## Settings
| Setting | Values | Default |
|---|---|---|
| Scan for games | (spec 01) | (spec 01) |
| Extra game folders | list of folders (a game, or a folder of games) | empty |
| Compatibility mode | on / off | off |
| Watch searched folders | on / off | off |

## Design notes
- Formats: Steam's `.vdf`/`.acf` are Valve's text KeyValues format and `shortcuts.vdf` is its binary form. A small parser of our own, with tests against real files, is preferred to a dependency. Lutris `pga.db` is SQLite (Qt SQL, opened read-only). Heroic and Faugus are JSON (Qt). Bottles is YAML (small parser or a header-only library, decided when built).
- Paths to probe for each launcher: native and Flatpak (`~/.var/app/<id>/…`) locations; `~/.steam/steam` is a link to the real Steam folder.
- Same folder check: compare canonical paths (`QFileInfo::canonicalFilePath`), so links and `/home` vs `/var/home` (Bazzite) match.
- Each launcher is one reader class behind a common interface, so adding a launcher later touches nothing else.
- Test fixtures: copies of real launcher records (trimmed) in `tests/fixtures/`, never Daniel's live files (CLAUDE.md rule 6 applies to writes; reads in tests also use fixtures so they are repeatable).

## Build status
**Phase 1, built 2026-10-05:** the `ssucore` library (launcher readers, merging, folder search, file watching), the `ssu-scan` command-line tool, and automated tests for verification 1-6.

Not built yet:
- R9: queued-update distinction; current code reports queued and active updates as *Installing or updating*.
- Settings for extra game folders, compatibility mode and *Watch searched folders* (main window spec). `ssu-scan` takes them as options for now.
- Tying the watching to the *Scan for games* schedule (background service spec).
- The permission gate (item 1) belongs to the app layer. The core reads nothing until it is asked to scan.

## Verification
1. Automated: each reader against fixture records, including a malformed file and a missing folder (items 2-6, 8).
2. Automated: two launchers pointing at one folder through a link give one game (item 7).
3. Automated: fixture manifests distinguish installed (`StateFlags` 4), update pending (`StateFlags` 6), and active installation/updating, including active flags combined with pending flags. Unrecognised or incomplete states retain conservative handling (item 9, R9). Passes: the fixture's `StateFlags` 6 game is *Update pending*, and the flag reader is tested directly on 13 values (active, paused, validating, files missing, running, unreadable, …).
4. Automated: adding and removing a fixture manifest while watching triggers one re-scan of that launcher only (items 10, 11).
5. Automated: with compatibility mode on, a fixture folder with an upscaler library and no launcher record is found and labelled *Folder search*, and one inside a launcher game's folder is merged. With it off, the default places aren't searched but an extra game folder still is (items 2, 12, 13).
6. Automated: with watching on, adding a library file under a searched folder triggers a re-search of that folder only; with it off, nothing is watched (item 14).
7. By hand on Daniel's machine: the scan lists the Steam games minus Steam's tools (R2; 70 manifests in all), the 2 shortcuts and Black Ops II, shows the Lutris games once as Steam games, and finds nothing before permission is given (items 1, 3, 4, 7).

## Open questions
None. Settled in round 2: G2-G6; no per-launcher switches; Steam shortcuts included even when they aren't games; the Games table shows only games with an upscaler library, with a *Show all games* switch. Settled in round 3: one *Extra game folders* list (G4 merged with search folders); *Watch searched folders* as an option, off; the folder search is called *Compatibility mode*.
