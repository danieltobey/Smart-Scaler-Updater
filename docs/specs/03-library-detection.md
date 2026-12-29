# 03 Library detection and versioning

**Status:** ✅ Verified (phase 1, 2026-10-06; built 2026-10-05). Verification 9 completed through spec 04 verification 6 (18 games, not the survey's 27, see the by-hand check). Still to measure: a cold-disk scan. Refinements R1-R7 agreed with Daniel (round 3).
**Depends on:** spec 01 items 2, 9 and 22; spec 02 (games, items 12-13 hand folder recognition to this spec); D2, D5, D7, D13.

## Summary
SSU looks through each game's folder for upscaler libraries it knows by exact file name (DLSS, FSR, XeSS and the files that come with them), reads each one's version from the DLL's own version resource, and records what it found per game. The same check tells the folder search of spec 02 whether a folder is a game, and backups left by other tools (DLSS Updater's `.dlsss` files) tell SSU a game's original versions.

## Scope
In: which files are upscaler libraries; finding them in a game folder; reading their version; comparing versions; what is recorded and shown per game; recognising a game folder during folder search; other tools' backups; noticing that a game update changed a library (input to re-apply, spec 01 item 9).
Out (and why): downloading libraries and knowing the newest version (library sources spec); deciding whether to upgrade, GPU-aware and anti-cheat skipping (upgrade and anti-cheat specs); restoring files (backup spec, which also restores from other tools' backups, L6); native Linux DLSS (`libnvidia-ngx-dlss.so.*`), since none of Daniel's games ship it (Daniel, round 2: left out until a game needs it); the full Games table and game panel layout (main window spec; this spec only fixes what library data they show).

## Facts from Daniel's machine (2026-10-05, read-only survey)
- 27 of 79 folders in Steam's `common` hold an upscaler library. 513,000 files in 20,500 folders; listing them all takes 0.08 s when the disk cache is warm.
- Libraries sit at any depth: next to the game's `.exe`, or 8-11 folders down in Unreal games (`Arc Raiders/PioneerGame/Binaries/Win64/...`). Darktide has two copies of every DLSS file in two folders.
- Names seen: DLSS `nvngx_dlss.dll` (super resolution), `nvngx_dlssg.dll` (frame generation), `nvngx_dlssd.dll` (ray reconstruction), `nvngx_deepdvc.dll` (RTX Dynamic Vibrance); NVIDIA Streamline `sl.*.dll` (`sl.interposer`, `sl.common`, `sl.dlss`, `sl.dlss_g`, `sl.dlss_d`, `sl.reflex`, `sl.pcl`, `sl.nis`, `sl.deepdvc`, `sl.nrd`); FSR `amd_fidelityfx_upscaler_dx12.dll` (FSR 4, version 4.x), `amd_fidelityfx_framegeneration_dx12.dll`, `amd_fidelityfx_loader_dx12.dll`, `amd_fidelityfx_dx12.dll` (FSR 3.1, version 1.0.x), Cyberpunk's `ffx_*_x64.dll` (FSR 3.0, no version resource); XeSS `libxess.dll`, `libxess_dx11.dll`, `libxess_fg.dll`, `libxell.dll` (Intel's low-latency library); a Unity FSR plugin (`com.thenakeddev.fsr.runtime.dll`).
- Name matching must be exact: a loose `*fsr*` search also hits Windows' `mfsrcsnk.dll` (media, 10 games).
- Every DLL read had a standard Windows version resource (the `VERSIONINFO` block you'd write in an `.rc` file), except the FSR 3.0 `ffx_*` files. The fixed part (`VS_FIXEDFILEINFO`) gives e.g. DLSS `310.9.1.0`, FSR `4.1.1.2740`, XeSS `2.0.2.68`. A naive search for its signature finds a false match inside DLSS's code (gives `46863.0.46863.4696`), so the parser must walk the resource tree properly.
- **You already use DLSS Updater.** 19 games have its backups: the original renamed to `.dlsss` beside the upgraded file (`nvngx_dlss.dll` 310.9.1 next to `nvngx_dlss.dlsss` 310.6.0). 3 games have only a `.dlsss` and no live DLL (The Witcher 3, Crysis Remastered, Crysis 2 Remastered), probably after a game update moved or removed the file. In Oblivion Remastered the `.dlsss` equals the live file (DLSS 3.7.20 left as is). Ride has DLSS 310.4 and no backup (not touched).

## Proposals
- **L1. A catalogue of known file names.** SSU recognises a library only by its exact file name (case-insensitive, since these are Windows files), from a catalogue that gives each name its brand (DLSS, FSR, XeSS), feature (super resolution, frame generation, ray reconstruction, …) and role (*upgradable* or *shown only*). The catalogue is a small data file shipped inside SSU and refreshed with the anti-cheat list, so a new file name doesn't need an SSU update. Exact names keep false hits (`mfsrcsnk.dll`) out, and avoid the guessing older tools do.
  - *Upgradable:* `nvngx_dlss`, `nvngx_dlssg`, `nvngx_dlssd`, `amd_fidelityfx_upscaler_dx12`, `amd_fidelityfx_framegeneration_dx12`, `amd_fidelityfx_loader_dx12`, `amd_fidelityfx_dx12`, `amd_fidelityfx_vk`, `libxess`, `libxess_dx11`, `libxess_fg`, `libxell`.
  - *Streamline* (`sl.*.dll`): NVIDIA's layer between the game and DLSS frame generation. Detected and shown as one item (*Streamline 2.14.1*). Whether SSU upgrades it, and only as a whole set, is for the upgrade spec (DLSS Updater does upgrade it). *(Settled by spec 07 U9, 2026-10-07: never upgraded.)*
  - *Shown only:* FSR 3.0 `ffx_*_x64.dll` (fixed into the game, no swappable interface), `nvngx_deepdvc` (not an upscaler), engine plugins like the Unity FSR one. Shown in the panel so the user sees what the game has, never upgraded.
  - FSR 1 and 2 compiled into the game's `.exe` can't be found by file name and aren't listed.
- **L2. Search the whole game folder.** Libraries can be 11 folders deep, so SSU walks the entire install folder, following no links that lead out of it. Each copy is found and tracked separately (Darktide's two copies). The walk lists names only and opens just the files that match, so it stays cheap (0.08 s for all of your Steam games with a warm cache; a cold disk will be slower, to measure).
- **L3. Version from the version resource.** SSU reads `VS_FIXEDFILEINFO` with its own small reader for the Windows file format, walking the resource tree (no Wine, no extra library, nothing run). The four numbers are the version and the order used for comparing (310.9.1.0 > 310.7.128.0). A file without a version resource, or one SSU can't read, shows *unknown version*, is logged as a warning, and is never treated as older than anything (so it is never upgraded by mistake).
- **L4. Show versions as the vendor numbers them, short.** The table and panel show the file version without trailing zeros: *DLSS 310.9.1*, *FSR 4.1.1*, *XeSS 2.0.2*. The fourth number is dropped when it's a build number (FSR's `.2740`, XeSS's `.68`) and shown in the panel. Marketing names (*DLSS 4*, *FSR 4*) aren't used as versions because they don't change with each release; the panel can show them as a family label next to the version, from the catalogue.
- **L5. One row per game, whatever its folders** (from Daniel, round 2; amended 2026-10-07). A game whose libraries sit in several folders (Darktide) is still one row in the table, showing the highest version of each column. When the folders hold different versions of a column, that cell's tooltip lists the version per folder (*binaries/: 310.9.1, launcher/: 310.7.128*) and Status reads *Versions differ between folders*, unless another status comes first. The game is one game: a version choice applies to every folder (spec 06 V1). The panel lists every file by folder (path, version, feature). *(Round 2 had one line per folder under the game; Daniel, 2026-10-07: those lines aren't useful in the list, the panel already shows them.)*
- **L6. Other tools' backups give the original version.** When a known library has a DLSS Updater backup (`<name>.dlsss` beside it), SSU reads the backup's version and shows it as the game's original (*DLSS 310.6.0 → 310.9.1*), so a user coming from DLSS Updater sees the true history. A `.dlsss` with no live file next to it is logged (info) and otherwise ignored. Backups are never counted as libraries, and SSU never changes or deletes them here. *Undo this game* must also restore from them (Daniel, round 2), so games upgraded by DLSS Updater can go back to their originals without it. How is decided in the backup spec; DLSS Updater's original becomes the first entry of the version history (D14). Other tools' formats (DLSS Swapper on Windows) are added when we know them.
- **L7. Remember what was found; re-read only what changed.** SSU saves each library's path, size, modification time and version. A scan re-reads a version only when size or time changed. When a launcher record says a game was updated (spec 02 item 11) or the scan finds a library whose version went down or whose file changed, SSU marks the game *library changed by game update*, which is the input for re-apply (spec 01 item 9).
- **L8. Recognising a game during folder search** (spec 02 items 12-13). A folder holding a catalogue library (L1, upgradable or shown only) anywhere inside it is a game. Which folder is the game:
  - In the default places (compatibility mode), the game is the folder directly under the searched place (`steamapps/common/<game>`, `~/Games/<game>`), never the deep folder the DLL sits in.
  - For an extra game folder: if it has an `.exe` at its top level, it is one game; otherwise each folder directly under it that holds a library is a game. This covers both "one game's folder" and "a folder of games" without asking the user which it is.
  - The game's name is the folder's name.
- **L9. What the Games table shows** (spec 02 hand-off). The table lists only games with at least one catalogue library. *(A Show all games switch listing the rest was built and removed on 2026-10-06 at Daniel's request, spec 04 W2; `ssu-scan --all` lists them.)* Library columns, each hideable: **DLSS**, **DLSS FG**, **DLSS RR**, **FSR**, **XeSS**, **XeSS FG**, each the version found (L4, L5), with the original version in its tooltip when it differs. *(The FSR FG column was removed by spec 06 V1: FSR's frame generation moves with its upscaler, so the FSR cell shows the upscaler's version and the frame-generation version is in its tooltip.)* Streamline, XeLL, FSR SDK 2.x's frame generation and loader, and shown-only items appear only in the panel. Recommended because one column per brand would hide that frame generation is often on an older version than super resolution.

## Refinements found while building (2026-10-05, build phase 1)
Agreed with Daniel (round 3).

- **R1. No memory-mapping.** The version reader reads only the parts of the file it needs, with plain reads. If a game update cuts a DLL short during a scan, SSU shows *unknown version* instead of crashing.
- **R2. DLSS Updater backs up every library it touches,** not only DLSS. The survey found `.dlsss` files for `sl.*`, `libxess*`, `libxell` and `amd_fidelityfx_*` too. L6 applies to every catalogue name: `<name>.dlsss` beside `<name>.dll`.
- **R3. The catalogue has 31 names:** DLSS (4), Streamline (10), FSR 3.1/4 (5), FSR 3.0 `ffx_*` (6: `ffx_fsr3_x64`, `ffx_fsr3upscaler_x64`, `ffx_frameinterpolation_x64`, `ffx_opticalflow_x64`, `ffx_backend_dx12_x64`, `ffx_backend_vk_x64`), XeSS and XeLL (4), and the Unity FSR plugin (2: `com.thenakeddev.fsr.runtime` and `.hdrp`). `nvngx.dll` (NVIDIA's NGX core, seen in 2 games) is left out on purpose: it isn't an upscaler.
- **R4. Several files, one column.** When several files in one folder belong to the same column (`libxess` and `libxess_dx11`), the column shows the highest known version.
- **R5. Catalogue integrity check deferred.** Checking a downloaded catalogue (item 3) is for the library sources spec (spec 04). Phase 1 only falls back to the built-in copy when a downloaded one can't be read.
- **R6. Changed by game update, in part.** Phase 1 flags a version that went down, or a file SSU installed being replaced (the upgrade spec will mark files SSU installed). A launcher saying the game was updated (Steam's `buildid` changing) isn't built yet.
- **R7. Real-DLL test versions.** The expected versions come from each DLL's own `FileVersion` string. The FSR 4 test copy (Assassin's Creed Black Flag Resynced) is 4.0.3.604, not the 4.1.1.2740 seen in another game in the survey.

**By-hand check, 2026-10-05 (Daniel's machine, read-only):** 18 games hold a catalogue library, not the survey's 27. Every `common` folder holding an exact catalogue name is listed, and compatibility mode finds no extra ones, so the survey's 27 came from its looser name search. The versions match the survey. DLSS Updater originals show for 15 games, and Darktide shows its two folder lines. Walking all game folders took about 130 ms with a warm disk cache. File times were unchanged afterwards. Not yet checked: a cold-disk scan, and the Games table itself (main window spec).

## Required behaviour
Draft, follows L1-L9.

1. **Permission first.** Library detection runs only as part of a scan the user allowed (spec 01 item 13).
2. **Exact names.** SSU must recognise a library only by an exact, case-insensitive match against the catalogue (L1). The catalogue gives brand, feature and role.
3. **Updatable catalogue.** The catalogue must ship with SSU and be replaceable by a newer copy downloaded with the anti-cheat list, without an SSU update. A downloaded catalogue that fails its integrity check is ignored and the previous one kept.
4. **Whole folder.** SSU must find catalogue libraries at any depth in a game's install folder, must not follow links that lead outside it, and must track each copy separately (L2).
5. **Read-only.** Detection must never write to, rename, run or load a game file. Files are opened read-only.
6. **Version.** SSU must read each library's version from its `VS_FIXEDFILEINFO`, found by walking the resource tree (L3). A missing or unreadable version is recorded as *unknown*, logged as a warning, and never compared as older.
7. **Comparison.** Versions compare by their four numbers in order.
8. **Display.** Versions are shown short, as in L4. The panel lists every file with its path, feature, full version and family label.
9. **One row per game.** A game with libraries in more than one folder must show as one row with the highest version per column; where folders differ, the cell's tooltip lists each folder's version and Status reads *Versions differ between folders*. Actions on the game apply to every folder (L5).
10. **Other tools' backups.** A DLSS Updater backup (`<name>.dlsss`) beside any catalogue library gives that library's original version (L6, R2). Backups are never counted as libraries and never changed. A backup with no library beside it is logged (info).
11. **Change tracking.** SSU must save each library's path, size, modification time and version, re-read a version only when size or time changed, and mark a game whose library went to a lower version or changed while SSU's upgrade was in place as *changed by game update* (L7).
12. **Folder search recognition.** A searched folder is a game when it holds a catalogue library, with the game folder chosen as in L8.
13. **Games table filter and columns.** Only games with a catalogue library are listed; library columns as in L9, each hideable.
14. **Broken files.** A library SSU can't open (permissions, I/O error) must not stop the scan: it is shown as *unknown version* with a warning naming the file.

## Settings
| Setting | Values | Default |
|---|---|---|
| Library columns (DLSS, DLSS FG, DLSS RR, FSR, XeSS, XeSS FG) | shown / hidden each | all shown |

## Design notes
- Version reader: parse the DOS and PE headers, find the `.rsrc` section through the resource data directory, walk `RT_VERSION` (type 16) → first name → first language, check the `VS_VERSION_INFO` key and the `0xFEEF04BD` signature, read the four version numbers. Bounds-check every offset (a damaged or hostile file must not crash SSU). Unit-tested against real DLLs from the survey, a truncated file and a file without resources. Works for 32- and 64-bit DLLs.
- Catalogue format: JSON, `{ "name": "nvngx_dlssg.dll", "brand": "DLSS", "feature": "frame generation", "role": "upgradable", "family": [{"from": "310.0.0.0", "label": "DLSS 4"}] }`. Signed or checksummed like the anti-cheat list (library sources spec decides how).
- The walk uses `QDirIterator` over names only; files are opened only for catalogue matches and `.dlsss` backups. Runs in the scan's thread pool, one game per task.
- Saved data per library: game, relative path, catalogue name, size, modification time, version, original version (from SSU's backup, another tool's backup, or the first time SSU saw it).

## Build status
**Phase 1, built 2026-10-05:** catalogue, version reader, library search, backups, change tracking and the column/folder-line data, shown by `ssu-scan`. Automated tests for verification 1-8.

Not built yet: the Games table, game panel, *Show all games* switch and column hiding (main window spec).

## Verification
1. Automated: the catalogue matches exact names in any case and ignores look-alikes (`mfsrcsnk.dll`, `nvngx_dlss.dll.bak`) (items 2, 3).
2. Automated: a fixture game tree with libraries at depth 1 and 11, a duplicated copy and a link pointing outside the folder gives every copy and nothing outside (item 4).
3. Automated: the version reader on real DLSS, FSR, XeSS and Streamline DLLs gives the versions in the survey (including DLSS 310.9.1.0, not the false `46863…` match); a truncated file and one without resources give *unknown* without crashing (items 6, 14). Run under sanitizers.
4. Automated: version comparison and short display (items 7, 8).
5. Automated: a fixture game with libraries in two folders gives one game and one row: the highest version per column, each folder's version in the tooltip and *Versions differ between folders* in Status when they differ (item 9).
6. Automated: `.dlsss` beside a library gives the original version; a lone `.dlsss` is logged and ignored; neither file is modified (items 5, 10).
7. Automated: changing a fixture library's time triggers a re-read; replacing it with a lower version marks the game *changed by game update* (item 11).
8. Automated: folder search on fixtures: `common/<game>` chosen as the game folder; an extra folder with a top-level `.exe` is one game; one without is a folder of games (item 12).
9. By hand on Daniel's machine: the Games table lists the 27 games with libraries, versions match the survey above, the DLSS Updater originals appear in tooltips, Darktide shows two folder lines (item 13; checked 2026-10-05, one row since L5's 2026-10-07 amendment). File modification times in the game folders are unchanged afterwards (item 5).

## Open questions
None. Settled in round 2: L1-L9 agreed; L5 shows one line per folder instead of the oldest version (amended 2026-10-07: one row per game, see L5); DLSS Updater backups are used by Undo (backup spec); seven library columns (six since spec 06 V1); native Linux DLSS left out.

To measure when built: a cold-disk scan of a large library.
