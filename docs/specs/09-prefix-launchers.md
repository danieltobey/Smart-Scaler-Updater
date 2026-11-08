# 09 Games from launchers inside Wine prefixes

**Status:** 📝 Draft (2026-11-08). Proposals with a recommendation; nothing agreed yet. Open questions are at the end.
**Depends on:** spec 02 (G1, G3, G6, R5, items 7 and 11), spec 06 V12 (game keys), spec 07 U4.2 and U6 (anti-cheat, running and install state); D2, D8, D13.

## Summary
SSU reads Windows' own list of installed programs (the *Uninstall* entries in the registry) inside every Wine prefix that a launcher it already reads runs in. Each program whose folder holds an upscaler library becomes a game, under the name its installer gave it. Games installed by Windows launchers running under Wine (Rockstar Games Launcher, Battle.net, EA app, Ubisoft Connect, GOG Galaxy) then show up with no setup by the user. This spec also fixes where SSU looks for Faugus's games file.

## Problem
Spec 02 reads the launchers that run on Linux (Steam, Heroic, Lutris, Bottles, Faugus). Each one records the program it starts, so for a Windows launcher such as Battle.net it records the launcher, not the games that launcher installs. Those games sit elsewhere in the same prefix and SSU can't see them. Today the user's only way in is to add the folder to *Extra game folders* by hand, which goes against D2 and needs the user to know where a Wine prefix keeps its C: drive.

On Daniel's machine, 2026-11-08 (read only):

| Prefix | Started by | Games with an upscaler library |
|---|---|---|
| `~/Faugus/rockstar` | Faugus, *Rockstar Launcher* | Grand Theft Auto V Enhanced (DLSS 310.4.0, DLSS FG, FSR) |
| `~/Faugus/battlenet` | Faugus, *Battle.net* | Call of Duty Black Ops Cold War, Call of Duty Vanguard (DLSS). Black Ops 4 and World of Warcraft have none |
| `steamapps/compatdata/3235063851/pfx` | Steam shortcut *Battle.net-Setup.exe* | Diablo IV (Streamline DLSS and DLSS FG, XeSS; 89 GB) |

SSU shows none of these four games today. The table also shows a spec 02 bug: Daniel's Faugus (Flatpak) keeps `games.json` in its **data** folder (`~/.var/app/io.github.Faugus.faugus-launcher/data/faugus-launcher/`), but SSU only looks in the config folders. So SSU doesn't find Faugus's *Battle.net* and *Rockstar Launcher* entries either.

**Launchers that repair files** (found 2026-11-08). Daniel added GTA V's folder through *Extra game folders* and picked *Latest*. SSU swapped `nvngx_dlss.dll` and `nvngx_dlssg.dll` from 310.4.0 to 310.9.16 at 15:42:13-15. Rockstar Games Launcher started at 15:42:33, found the files differed from its own file list, downloaded the originals again and wrote them back at 15:42:49-50 (byte-identical to SSU's kept originals), then updated its `index.bin` at 15:42:56. GTA V started at 15:43:31 on 310.4.0. So for a launcher that checks its files on start, a swap is undone before the game runs. Under spec 06 V8 the next scan then takes the repair for a game update and swaps again, so every launch re-downloads about 37 MB and the game still never runs the newer version. Battle.net, EA app and Ubisoft Connect may do the same; not tested. **Handled since 2026-11-08 by spec 06 V8a** (on `feature/upgrade-spec`): such a game is left on *Original* after the first put-back, with an Important log line and the Status *Skipped: launcher puts files back*.

**Folder picker paths** (found the same day; a spec 04 bug, not this spec's). The *Add…* folder picker goes through the Flatpak document portal, so SSU saved the folder as `/run/flatpak/doc/FP9chJq5hGkSx8Q0LHpTqQ/Rockstar Games` and keys GTA V's choices and originals under that path. The path only works while the portal is running, and it never matches the real folder, so G3 merging and the folder game key (design notes) both fail for it. SSU must store the real path (the portal gives it through `org.freedesktop.portal.Documents.GetHostPaths`). **Fixed 2026-11-08 as spec 04 W10** (on `feature/upgrade-spec`), including moving data saved under a portal path.

Every game in the table has an *Uninstall* entry in its prefix's registry with its name and folder. Windows needs these for *Installed apps*, so launchers write them. Each entry also names the publisher and the uninstaller, which tells SSU which launcher installed the game.

## Options (draft, for Daniel)
- **A. Read the prefix's installed-programs list (recommended).** It's one text file per prefix (`system.reg`, about 4 MB, plus `user.reg`), in a stable format that Wine has used for decades. It gives real names, finds all four games above, and costs a few milliseconds per prefix. What it misses: a program installed without an *Uninstall* entry. World of Warcraft has none, but it has no upscaler library either.
- **B. Search each prefix's `Program Files` folders for upscaler libraries**, as compatibility mode does. It needs no format knowledge, but it shows folder names instead of game names, it finds leftovers from uninstalled games, and it walks 100+ GB folder trees on every scan. *Extra game folders* already offers this to anyone who wants it.
- **C. A reader for each Windows launcher's own records** (Battle.net's `product.db`, EA's install data, Rockstar's title files). This is the most precise, but it means five or more undocumented formats that change without notice. It's not worth it when A finds the same games.

## Scope
In: the Faugus games-file fix; finding games through the *Uninstall* entries of the prefixes that SSU's launchers use; showing, merging, upgrading and watching those games like any other.
Out (and why):
- The prefixes of Steam games. Steam installs a Steam game itself, so its prefix rarely holds another launcher's games, and reading about 70 prefixes on every scan costs time for nothing. See open question 2.
- Prefixes no launcher points at (a hand-made `~/.wine`, or an old prefix left behind). Spec 02 G1 reads only launchers' records; *Extra game folders* covers these.
- Starting or updating games through the launcher inside the prefix.

## Required behaviour (proposed)
1. **Faugus's games file.** SSU must read Faugus's `games.json` from its config or data folder, for the native and the Flatpak install (four places; the first that exists wins). *(Fixes spec 02 G2.)*
2. **Which prefixes.** SSU must read each Wine prefix that a found launcher entry runs in: a Faugus entry's `prefix`, a Steam shortcut's Proton prefix (`steamapps/compatdata/<shortcut id>/pfx`), a Lutris Wine game's prefix, a Bottles bottle, and a Heroic game's or sideloaded app's prefix. Each prefix is read once per scan, however many entries use it.
3. **What is read.** SSU must read the *Uninstall* entries in `system.reg` (the 64-bit and the 32-bit view) and `user.reg` (per-user installs). For each entry it takes the display name and the install folder (`InstallLocation`, or else the folder of `DisplayIcon`). Entries with no name or no folder, and entries marked `SystemComponent`, are skipped.
4. **Windows paths.** SSU must turn a Windows path into the prefix's Linux path through its drive links (`dosdevices/c:` and so on). Each part of the path is matched ignoring case, as Windows does.
5. **Only games.** An entry becomes a game only when its folder exists and holds an upscaler library, by the same test as the folder search (spec 02). Runtimes, the launchers themselves, and entries left behind when a folder was deleted never show, even with *Show all games* on.
6. **Launcher shown.** The launcher column must show the launcher inside the prefix, recognised from the entry's publisher and uninstaller: *Battle.net*, *Rockstar*, *EA app*, *Ubisoft Connect*, *GOG Galaxy*, or else *Windows program*. The game panel adds what starts the prefix, e.g. *Battle.net, in Faugus's prefix ~/Faugus/battlenet*. (Wording: open question 1.)
7. **How it runs** (G6). Such a game is *Windows* (definitely). Its Proton or Wine build is the one used by the launcher entry that starts the prefix.
8. **One row per folder** (G3, R5). A folder found here and also through *Extra game folders* or compatibility mode shows once, owned by the launcher inside the prefix. The R5 order becomes: Steam, Heroic, Bottles, Faugus, Lutris, launchers inside prefixes, Steam shortcut, Folder search.
9. **Install state and running.** SSU can't see whether the launcher inside the prefix is installing or updating a game, or whether the game is running. Such games are handled as spec 07 U6 handles other launchers: the scan's state is kept, and an upgrade goes ahead, which is safe because the swap is a rename.
10. **Anti-cheat** (spec 07 U4.2). Matched by exact name, as for other non-Steam games, plus the folder check. Grand Theft Auto V Enhanced's name doesn't match the list's *Grand Theft Auto V*, but its `BattlEye` folder still flags it.
11. **Permission** (D13). Prefixes are read only as part of a scan the user has allowed, like every other launcher record.
12. **Watching** (spec 02 item 11). When scanning watches for changes, SSU must watch each read prefix's `system.reg` and `user.reg`. After a change it re-reads only that prefix, once the file has gone 10 s without changing. Wine rewrites `system.reg` every few seconds while a program in the prefix runs.

## Settings
None. Reading prefixes needs no switch: it reads only what the user's own launchers point at, it takes milliseconds, and a prefix with no games adds nothing to the table (D2). *Extra game folders* remains the way to add anything else.

## Design notes
- **Registry file format.** Text, starting `WINE REGISTRY Version 2`. Sections look like `[Software\\Wow6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Diablo IV] 1782943143`, relative to HKLM in `system.reg` and to HKCU in `user.reg`. Values look like `"InstallLocation"="C:\\Program Files (x86)\\Diablo IV"`, with `\\`, `\"` and `\x00e9`-style escapes, `str(2):"…"` for expandable strings, and `hex:`/`dword:` for other types (not needed). A small parser of our own, like the VDF one, reads only the *Uninstall* sections and skips everything else line by line.
- **Recognising the launcher** (item 6), checked in order: an uninstaller under `Battle.net\Agent` or publisher *Blizzard Entertainment* means Battle.net; publisher *Rockstar Games* means Rockstar; *Electronic Arts* means EA app; *Ubisoft* means Ubisoft Connect; *GOG.com* means GOG Galaxy. Real entries are recorded in the problem table; the EA, Ubisoft and GOG patterns come from their documentation and community references until a real install confirms them.
- **Game key** (spec 06 V12). The folder, as for folder-search games. Then a game Daniel already added through *Extra game folders* (Grand Theft Auto V Enhanced, 2026-11-08) keeps its choices when this reader takes it over. A key built from the prefix and the registry entry would lose them.
- **Steam shortcut prefixes.** The `compatdata` folder name is the shortcut's 32-bit app ID, which SSU already reads from `shortcuts.vdf`. Shortcuts that start a host script (Daniel's *Battle.net* and *Rockstar Launcher* shortcuts run `umu-run` on the Faugus prefixes) have no `compatdata` prefix, and their prefix is reached through the Faugus entry instead.
- **Cost.** Three 4 MB files on Daniel's machine. Measure the scan time before and after (spec 02's whole scan took 8 ms).

## Verification
1. Automated: a fixture prefix holds `system.reg` and `user.reg`, trimmed from Daniel's real ones (the Grand Theft Auto V Enhanced, Cold War and Diablo IV entries, runtimes, the launcher's own entry, and an entry whose folder is gone), plus game folders with a library. The scan finds the three games with the right names, launchers and Linux paths, and skips the rest (items 2-6).
2. Automated: the parser handles the escapes, `str(2):`, both registry views and `user.reg`; paths resolve ignoring case and through a `d:` drive link (items 3, 4).
3. Automated: Faugus's `games.json` is found in each of the four places (item 1).
4. Automated: a prefix game that is also inside an extra game folder shows once, owned by the launcher inside the prefix, under its folder key (item 8, game key).
5. Automated: watching re-reads only the changed prefix, after the quiet time (item 12).
6. By hand on Daniel's machine, read only: the scan lists Grand Theft Auto V Enhanced (Rockstar), Black Ops Cold War and Vanguard (Battle.net), and Diablo IV (Battle.net, through the shortcut's prefix), plus Faugus's two launcher entries under *Show all games*. File times are unchanged afterwards. Scan time is recorded.
7. By hand: one pick of *Latest*, then *Original*, on one of these games, chosen with Daniel (open question 3).

## Open questions
1. **Launcher column wording.** The launcher inside the prefix (*Battle.net*, recommended, because that's what the user thinks of as the game's launcher), the outer launcher (*Faugus*), or both (*Battle.net (Faugus)*)?
2. **Steam games' prefixes.** Leave them out (recommended), or read them too in case a Steam game installed another launcher's game into its prefix?
3. **Which game for the by-hand write check?** All four have anti-cheat that is either blocked on Linux or only used online. Grand Theft Auto V Enhanced (BattlEye, story mode) is probably the easiest to try.
4. **Faugus fix first?** Item 1 is a spec 02 bug and is independent of the rest. Fix it now on `main` as a small fix (recommended), or keep it with this spec?
5. **Launchers that repair files.** (a), detecting the put-back and leaving the game on *Original*, was chosen by Daniel and built as spec 06 V8a (2026-11-08). Still open: how to get newer DLSS into such games at all. Best candidate (2026-11-08): `PROTON_DLSS_UPGRADE=1` on GE-Proton, Proton-CachyOS or Proton-EM (spec 07 U3). umu-protonfixes downloads the newest DLSS into the prefix's `drive_c/windows/system32/umu/`, and Wine (`WINE_UPSCALER_REPLACE`, in that build's `kernelbase.dll`) loads it in place of the game's own `nvngx_dlss*.dll`, so the game folder stays untouched and a launcher's file check passes. Daniel's Rockstar prefix has it set by hand since 2026-11-08 (`~/.local/bin/rockstar-steam.sh` and the Faugus entry), and it works: GTA V Enhanced shows DLSS 310.9.16 in NVIDIA's on-screen indicator while its own file stays 310.4.0, and the launcher's check no longer undoes anything (Daniel, 2026-11-08). It also works through Streamline (`sl.dlss.dll` loading the redirected file). SSU setting it for such games would reopen D17 (SSU writes no launch options) and needs a Proton that has it; decide with spec 08.
