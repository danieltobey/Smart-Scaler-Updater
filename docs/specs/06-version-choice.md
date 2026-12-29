# 06 Version choice and originals

**Status:** ✅ Verified 2026-10-07: phases 1 (core) and 2 (game panel) built; verification 1-5 automated and passing, 6 checked by hand on copies of five games. Approved 2026-10-06 (round 3). Reworked from round 1's *Backup and undo* after Daniel's answers; V1-V12 as amended by his round 2 answers (below).
**Depends on:** spec 01 items 9-12 and the *Backup* line of its Decided section, amended by D16; spec 03 L5, L6, L7, R2 (several library folders, DLSS Updater backups, change tracking); spec 04 W3 (game panel); spec 05 S2, S4, S5 (versions from files, checks, library store); D2, D7, D13, D16. CLAUDE.md rule 6: no real game install was changed until this spec was verified (2026-10-07); since then, SSU may change them through `GameWriter`.

## Summary
In the game panel, each upscaler the game has gets a version selector. It lists *Latest* (the default, which always follows the newest version), every vendor release back to the game's launch version, and the game's original files. Picking a version locks the game to it: SSU downloads it if needed, checks it and swaps it in. Beside each selector are a thumbs up/down and a note, both per game and per version, for the user's own reference. The only thing SSU keeps from a game is its original upscaler files, so *Original* can always be chosen even when the vendor never published that build.

## Scope
In: the version selector, *Latest*, locking, downloading a chosen version, notes and ratings, keeping the game's originals, the safe way of writing a file into a game folder (used by the upgrade spec too), taking in DLSS Updater's backups, what a game update does to the originals, removing originals when a game is uninstalled.
Out (and why): when automatic passes move *Latest* games to a new version, upgrade methods B and C, anti-cheat, GPU-aware (upgrade spec); launch-option backup (would have come with methods B and C, which D17 dropped); Streamline (`sl.*`), which isn't upgraded yet (spec 05 S8).

## Answers (Daniel, round 1, 2026-10-06)
1. Rework *Undo* into choosing a version: any past version **down to and including the game's launch version**, nothing older. A selector per upscaler in the game panel; downloaded versions marked, the original marked separately; picking a version that isn't downloaded downloads it and assigns it to the game. A small note box beside each selector, per game, showing the note of the selected version.
2. Picking a specific version locks the game to it. The default is *Latest*, which keeps the game on the newest version.
3. SSU never deletes, moves or changes other tools' files.
4. The thumbs up/down sit beside the selector and note box.
5. The only backup kept is the game's original upscaler files, as a precaution. Nothing is kept after the game is uninstalled.
6. Design this version choice before deciding the build order.

Recorded as D16 (supersedes D14).

## Answers (Daniel, round 2, 2026-10-06)
7. **Q7:** yes, the launch version is the oldest original SSU knows of. Don't assume users mix upscaler tools (Daniel does): the usual case is a game SSU sees first, whose original is simply the file it found. DLSS Updater's backups are the exception.
8. **Q8:** yes, a game update's library becomes *Original* and the old one is dropped.
9. **Q9:** files that must be paired pair automatically. No separate column or selector for a frame-generation file that must match its upscaler (V1).
10. **Q10:** ratings never change what SSU does. They're only for the user's reference when overriding versions (V5).
11. **Q11:** agreed (V9).
12. **Q12:** yes, named **Restore all games to original upscaler versions** (V11).

## Facts from Daniel's machine (2026-10-06, read-only)
- **Many originals are not vendor releases.** 10 library folders have DLSS **310.7.128** as their original (from DLSS Updater's backups). NVIDIA's repository doesn't have it: its releases go 310.7.0 → 310.9.1. So for those games, the kept original is the only copy of that build anywhere. It's what makes *Original* possible, not only a precaution. *(Corrected while building: Void Crew's 3.1.11 **is** a vendor release. NVIDIA's "3.1.10" release holds DLSS 3.1.11, so release names and file versions don't always match. Spec 05 S2 reads versions from files for this reason.)*
- 122 `.dlsss` files take 2.05 GB; 79 of them are different files (1.24 GB).
- The Steam library and SSU's data folder are on the same file system (`/var/home`).
- Vendor tags: DLSS 26 (v2.2.1 to v310.9.1), FidelityFX 16, XeSS 12.

## Proposals (draft, for Daniel)
- **V1. One selector per upscaler column the game has. Paired files share it** (Q9). A game with several library folders (Darktide) still has one selector per column, and the choice applies to every folder (spec 03 L5).
  - **DLSS, DLSS FG, DLSS RR:** three selectors. NVIDIA ships the three files separately and they work at different versions (most of your games mix them).
  - **FSR:** one selector. FSR 3.1 is a single file holding both features. FSR SDK 2.x's loader, upscaler and frame generation only work as a set from one release (spec 05 S8), so they move together. **The *FSR FG* column goes away** (amends spec 03 L9 and spec 04 W2 when built). The FSR cell shows the upscaler's version, and the frame-generation version is in its tooltip and the panel's file list.
  - **XeSS, XeSS FG:** `libxess_fg` and `libxell` are paired and move together under *XeSS FG*. Intel updates XeSS's upscaler and frame generation separately (the same `libxess` 2.0.2 sits in three releases while `libxess_fg` changed in each), and your games mix them, so they keep two selectors. **To verify while building:** if Intel's documentation says frame generation needs a matching `libxess`, XeSS FG folds into XeSS the same way FSR FG does.
  - So the table's library columns become six: DLSS, DLSS FG, DLSS RR, FSR, XeSS, XeSS FG.
- **V2. What the list holds, top to bottom:**
  - **Latest (310.9.1)**: the default. Shows what it currently means.
  - Every vendor release from newest down to the game's **launch version** (Q7), with no duplicates. Labelled by version and date: *310.9.1 (Sep 8)*. Versions in the library store carry a *downloaded* mark (an icon).
  - **Original (310.7.128, Jun 12)**: the game's own file, with its own mark, dated like the releases. Its date is the build date in the DLL's header, since many originals were never published (no release to date them by), and the file's time on disk only says when it was installed. No date when the header has no plausible one. When the original is also a vendor release, the two are one entry with both marks, dated by the release. *(Daniel, 2026-10-07: the original shows a date like the rest.)*
  - Each entry with a note shows a note icon, with the note as its tooltip. A rated entry shows its thumb. So the user can read notes and ratings before switching.
- **V3. Picking an entry acts at once and locks.** A specific version or *Original* locks that upscaler for that game. Automatic passes leave it alone until the user picks *Latest* again. Picking is the permission to download and change the game (D13).
  - If the version isn't downloaded, it is downloaded and checked exactly as in spec 05 (intact, vendor-signed, not a development build), then swapped in (V7). The status line shows progress. If the download or check fails, the selector goes back to the previous choice and an Important error says why.
  - If the game is running or its launcher is updating it (spec 01 item 8, spec 02 R9), the choice is saved, and the panel says *Waiting until the game closes*. It is applied when SSU next sees the game idle.
  - *Original* replaces round 1's *Undo this game* and spec 01's per-game *upgrade on/off*. Choosing it for every upscaler leaves the game exactly as it shipped.
- **V4. Notes.** A one-line text box beside each selector, per game, per upscaler, per version. It shows the note of the version currently selected (for *Latest*, the note of the version *Latest* points to). Saved as you type, with no Save button. Empty means no note.
- **V5. Thumbs up / down.** Two small toggle buttons between the selector and the note, same key as the note (game, upscaler, version). They show and set the rating of the selected version. **Reference only** (Q10): a rating never changes what SSU does, and *Latest* ignores it.
- **V6. Originals are the only files SSU keeps from a game** (D16). The first time SSU is about to change an upscaler file in a game, it keeps that game's original:
  - If a DLSS Updater backup (`<name>.dlsss`) is beside the file, that is the original (spec 03 L6, R2). The `.dlsss` itself is never changed, moved or deleted (answer 3).
  - Otherwise, the live file is the original.

  Kept in SSU's data folder (`originals/`), stored once per checksum (SHA-256), with an index of game, path and version. On the same file system, the kept file is a **hard link**: a second name for the same data, so it costs no disk space (SSU replaces game files by rename, V7, so the game's old data would otherwise just be freed). On another drive it is a copy. Every original is checked against its SHA-256 before it is used. A file SSU adds where none existed is recorded as *absent*, so *Original* removes it.
- **V7. Safe write into a game folder.** Before anything changes, the original is kept and checked (V6). If that fails, nothing changes and an Important error says why. The new file is written beside the target under a temporary name, checked (SHA-256), given the old file's permissions, then renamed over the target in one step. A crash leaves either the old file or the new one, never half a file. Putting back *Original* also restores the file's old modification time. The upgrade spec uses the same routine. Nothing else writes into game folders.
- **V8. A game update replaces the original** (Q8). When a scan finds an upscaler file changed by something other than SSU (spec 03 L7), that file is what the game now ships. It becomes the new *Original*, and the previous kept original is released. SSU then re-applies the game's selection (*Latest* or the locked version, spec 01 item 9, silently). If the game's own update is newer than the locked version, nothing is special: the lock still holds.
- **V8a. Files put back** (Daniel's GTA V run, 2026-11-08). Some launchers check a game's files each time they start and put back any that differ: Rockstar Games Launcher re-downloaded GTA V's original DLSS files 35 s after SSU swapped them, before the game started. Steam's *Verify integrity of game files* does the same once. When a scan finds that a file SSU had changed is now byte for byte the kept original (or is gone again where SSU had added it), SSU must not re-apply the choice: the launcher would undo it again at its next start, downloading the files every time, and the game would never run the newer version. Instead the file is kept as the original (as in V8), every upscaler of the game is set to *Original* (any other files SSU changed are put back too), the game is marked as putting its files back (kept with its choices, V12), and SSU logs as Important: *Left on Original: its launcher or a file check put the game's own upscaler files back, so an upgrade wouldn't last. Pick Latest in the game's panel to try again.* Picking a version afterwards works as usual. If the files are put back again, the same happens again.
- **V9. Keeping and removing originals** (answer 5, Q11). A game's originals are removed when its launcher says it is uninstalled, together with its selections, notes and ratings. A game that only *can't be reached* (another drive not mounted, an SD card out) keeps everything. Otherwise SSU would lose the only copy of a 310.7.128 and leave its own file in the game when the drive comes back.
- **V10. Library store keeps what's locked.** Spec 05's pruning already keeps versions in use. A version locked by any game counts as in use. A version nobody uses any more is pruned after the next pass and loses its *downloaded* mark; picking it again downloads it again.
- **V11. Leaving SSU** (Q12). Settings has one button for people leaving SSU: **Restore all games to original upscaler versions**. After one confirmation (*14 games will get their original upscaler files back*), it sets every selector of every game to *Original*. Spec 01's *Undo everything* becomes this. Like *Original* itself (V3, V6), this also puts back the game's own files where DLSS Updater replaced them, from its `.dlsss` backups, which stay where they are; those games are in the count. *(Made explicit 2026-10-07, when *Original* was fixed to do this; confirmed by Daniel the same day.)* When no game would change, it says *Every game already has its original upscaler files* and does nothing.
- **V12. Where it's stored.** Selections, notes and ratings go in one JSON file in SSU's data folder (`game-choices.json`), keyed by game (store and ID, or folder for folder-search games) and upscaler column. Written atomically. Not in Settings' INI: it's data about games, and V9 removes it per game.

## Build notes (phase 1, 2026-10-06)
Phase 1 is the core, with no window changes. It was built by three agents in parallel (CLAUDE.md rule 7). Phase 2 adds the game panel's selectors, the notes and thumbs, removing the FSR FG column, and the Settings button.

- **Code:**
  - `Originals`: kept originals, hard links or copies, the index, `.dlsss` intake, game updates, release.
  - `GameWriter`: the only writer into game folders.
  - `GameChoices`: choices, waiting flags, notes and ratings.
  - `VendorVersions`: release lists and `fetchRelease`.
  - `ChoiceApplier`: applying choices, game updates, restore all, versions in use, and `fetchMissing`.
  - Catalogue entries have a `selector`. FSR frame generation and the loader belong to *FSR*, and XeLL to *XeSS FG*.
  - `gameKey()` gives each game a stable key (`steam:<id>`, …).
  - `LibraryRecords::recordWrite` notes SSU's own writes, so the next scan doesn't take a deliberate older version for a game update ("version went down").
- **Listing versions (design notes, checked against GitHub):**
  - The design notes assumed one request per file path. In fact one commits request **per series folder** covers every file in it: 4 requests in total (DLSS, FSR 2.x, FSR 3.1, XeSS). The version of each file at each commit is then read with partial downloads.
  - First real run: 4 API requests, 232 partial downloads, 34 s. Second run: 4 conditional requests (not counted by GitHub) and nothing downloaded, 0.18 s.
- **Releases found (2026-10-06):**
  - DLSS: `nvngx_dlss` 23 (2.2.16 to 310.9.1), `nvngx_dlssg` 6, `nvngx_dlssd` 9.
  - FSR SDK 2.x: 4 releases (upscaler 4.0.2 to 4.1.1).
  - FSR 3.1: 5 releases of `amd_fidelityfx_dx12` and `_vk`.
  - XeSS: `libxess` 9, `libxess_dx11` 3, `libxess_fg` 5, `libxell` 5.
  - No release is missed. The two DLSS tags without commits of their own (v2.3.2, v3.1.0a) add no files.
- **Paired files:**
  - FSR SDK 2.x files are downloaded and swapped as one set from one commit.
  - XeLL isn't a set member. It follows XeSS FG as "the XeLL released at or before that frame-generation release" (`releaseAlongside`).
  - `libxess` and `libxess_dx11` are both XeSS leads. Each follows its own newest version under *Latest*. Under a locked version, `libxess_dx11` follows the lead's release.
- **Never while busy (V3):** phase 1 waits while the launcher is installing or updating the game. Steam's "running" flag isn't reliable (a game showed as running for hours while closed). On Linux, replacing a DLL while a game runs is safe: the running game keeps the old file until it restarts. A real running check stays with the upgrade spec, as spec 02 R9 planned.
- **Restoring Original copies the kept file back** rather than linking it. The kept file then stays independent of whatever later writes into the game folder.

## Build notes (phase 2, 2026-10-06)
Built by three agents in parallel (CLAUDE.md rule 7): the panel, the controller and window wiring, and the columns and Settings button.

- **Code:**
  - `VersionSelector` (app): one row per selector in the panel's *Versions* section, above *Upscaler libraries*. Line 1 is the name and the list; line 2 is thumbs up/down and the note box. A status line appears when there is something to say. Marks (downloaded, original, note, thumb) are drawn after each label.
  - `ChoiceController` (app): builds the selector rows, runs picks, waiting choices, game updates, uninstalls and *Restore all* on its own thread. It owns `game-choices.json`, `originals/`, `vendor-versions.json` and `game-folders.json` (each game key's folder, for V9).
  - `SelectorRows.h`: the rows the controller builds and the panel shows.
- **List rules:**
  - When the original is also a vendor release, it is one release entry with the original mark, and no separate *Original* follows. Picking it sets *Original*: the exact bytes, no download. Otherwise *Original* ends the list, even when its version is unknown.
  - *Latest* shows what it would give: the newest stored version above the game's own, else the game's own version.
  - *Latest* with nothing newer stored leaves a file alone unless SSU changed it; then it puts the original back. *(Fixed 2026-10-07 while building spec 07: it put DLSS Updater's `.dlsss` back on files SSU had never changed, a downgrade that Update All would have done to the 19 files DLSS Updater had moved on Daniel's games.)*
  - Each file changed is logged as `<relative path> <old> → <new>` with the game as source (short versions; a restore ends in `(original)`). Spec 07's one line per file is the same line. *(Changed 2026-10-07 from `<path>: <old> → <new>`.)*
  - *Original* (and a locked version equal to it) puts back DLSS Updater's backup when DLSS Updater replaced the file, keeping the backup as the original first (V6); it acts whenever the game's file differs from its original, not only when SSU changed it. *(Fixed 2026-10-07: on Daniel's copies, picking Original changed nothing.)*
  - The launch version, which floors the list and labels *Original*, is the kept original, else DLSS Updater's backup beside the file (V6), else the file itself. *(Fixed 2026-10-07: the backup was ignored until SSU had kept an original, so on Daniel's copies, which DLSS Updater had moved to 310.9.1, every list held only 310.9.1.)*
  - Before any release list is fetched, stored versions at or above the launch version are listed. A locked version missing from the list is added so it still shows.
- **Network (D13):** *Download newer libraries* also refreshes the release lists, after its downloads, with *Listing available versions…* in the status line (spec 05 S7). A pick is the permission to download what it needs, including the release list if a picked release isn't cached.
- **One task at a time:** a pick made while a scan or download runs is held (*Queued until the current task has finished*) and runs afterwards. Update All waits for held picks. The scan and the picks share one set of library records.
- **After each scan:** game updates become the new originals and choices are re-applied (V8), or the game is left on *Original* when its files were put back (V8a); waiting choices are applied to games now idle (V3). A waiting choice that fails stays waiting and is retried at the next scan, with an Important error each time.
- **Failed pick:** the previous choice comes back, the row reads *Couldn't change it: …*, and an Important error is logged with the game as source.
- **Uninstall (V9):** a game's data is removed when the game is missing from the scan, its folder is gone, and the folder that held it still exists. If that folder is gone too (drive not mounted) or SSU never knew the game's folder, everything is kept.
- **FSR FG column removed:** the table has six library columns. The FSR cell's tooltip names the frame-generation version. A table layout saved with seven columns is dropped once (otherwise the hidden FSR FG column would hide XeSS).
- **Settings:** *Leaving SSU* group with **Restore all games to original upscaler versions**. One confirmation names the number of games; with none, an information message and nothing happens.
- **Test fixture note:** the fixture `dlss-310.9.1.dll` doesn't match the size in the recorded 310.9.1 listing, so the automated pick-and-swap test uses DLSS FG.

## Required behaviour
Draft, follows V1-V12; renumbered once agreed.

1. **Selector.** The game panel must show one version selector per upscaler column the game has, with paired files moving together and no FSR FG column (V1), listing *Latest*, the vendor releases down to the launch version, and *Original*, with the *downloaded* and *original* marks and note and rating markers (V2).
2. **Latest by default.** Every upscaler starts on *Latest*, which follows the newest stored version. Ratings never affect it (V5).
3. **Lock.** Picking a specific version or *Original* must lock that upscaler for that game until *Latest* is picked again (V3).
4. **Download on pick.** A version not in the store must be downloaded and pass every spec 05 check before it is used; on failure the selection reverts and an Important error is logged (V3).
5. **Never while busy.** A choice for a running or updating game must wait and be applied once the game is idle (V3).
6. **Notes and ratings** are kept per game, upscaler and version, saved at once, and shown for the selected version (V4, V5).
7. **Original kept first.** SSU must keep and check a game's original before its first change to that file; if that fails, nothing changes (V6, V7).
8. **Other tools' files.** A `.dlsss` must be used as the original and never changed, moved or deleted (V6).
9. **No half files.** Writes into a game folder must be atomic and checked; *Original* restores the old modification time (V7).
10. **Game updates.** A file changed by a game update becomes the new original, and the game's selection is re-applied (V8).
10a. **Files put back.** When a file SSU changed is found back as the kept original (or gone where SSU added it), SSU must set every upscaler of the game to *Original* instead of re-applying the choice, mark the game, and log it as Important (V8a).
11. **Removal.** A game's originals, choices, notes and ratings are removed when its launcher reports it uninstalled, never only because its folder can't be reached (V9).
12. **Leaving SSU.** *Restore all games to original upscaler versions* sets every game to *Original* after one confirmation (V11).
13. **Log.** Every swap, download for a pick, original kept or released, and failure is logged with the game as source; failures are Important.

## Settings
| Setting | Values | Default |
|---|---|---|
| Per game, per upscaler: version | Latest / a vendor version / Original | Latest |
| Per game, per upscaler, per version: note, rating | text; up / down / none | empty, none |
| Restore all games to original upscaler versions (Settings) | button | — |

## Design notes
- **Listing versions without downloading them all** (to verify while building). The selector needs each vendor file's version for every release since the launch version. Spec 05 reads versions from files (S2), and a tag's name isn't the file's version (XeSS). Proposed:
  1. One GitHub API request per file path asks for the commits that changed it (one page covers all of DLSS's history).
  2. For each commit not seen before, SSU reads only the PE header and the version resource of the file at that commit, with two small ranged downloads from `raw.githubusercontent.com`. These don't count against the 60-an-hour API limit.
  3. Results are cached forever, since released files never change.

  So the first look costs a few API requests per vendor and a few MB, and later looks cost one request. The full file is downloaded and fully checked only when picked (V3) or needed by *Latest*.
- `ssucore` gets `Originals` (kept files and index, hard links via `std::filesystem::create_hard_link`, falling back to a copy on `EXDEV`; `QFile::link` makes symbolic links, which is wrong here), `GameWriter` (V7, the only writer into game folders) and `GameChoices` (V12). The panel's selector is a `QComboBox` with a custom item delegate for the marks.
- Tests run entirely on fixture folders (rule 6): fake game folders with real DLLs from `tests/fetch-real-dlls.sh`, a `.dlsss` case, a lone `.dlsss`, an original on "another file system" (simulated `EXDEV`), a corrupted kept original, a failed write.

## Verification
1. Automated: the list for a game with original 310.7.128 shows *Latest*, vendor releases 310.9.1 down to the first release at or above the launch version, and *Original (310.7.128)*, dated by its build when its header has a date; a DLSS Updater backup gives the launch version before SSU has kept anything (items 1, 2). Recorded GitHub responses only.
2. Automated: picking an undownloaded version downloads, checks and swaps it; a failed check reverts the choice; the game file is byte-identical to the vendor file (items 3, 4, 9).
3. Automated: *Original* after a swap restores a byte-identical file with its old modification time; with a `.dlsss`, the `.dlsss` is the source and is untouched (items 7, 8, 9).
4. Automated: a simulated game update replaces the original and re-applies the lock (item 10); a file put back to the original (and an added file removed) sets every upscaler to *Original*, marks the game and logs once as Important, while a file SSU itself restored doesn't (item 10a); a thumbs-down version doesn't change what *Latest* picks (item 2); FSR 2.x files swap as one set (item 1).
5. Automated: uninstall removes a game's originals and choices; an unreachable folder keeps them (item 11). Under sanitizers.
6. By hand, on copies of Daniel's game folders only (rule 6): the selectors, marks, notes and ratings read clearly; swapping back and forth works. **Passed 2026-10-07** on reflink copies of Crysis 3 Remastered, Darktide, Cyberpunk 2077, Void Crew and Helldivers 2 (SSU run with a separate home, so no real game was visible to it). Daniel picked *Original*, a downloaded 310.9.1, and *Restore all* (5 games). Afterwards every one of the 19 files with a DLSS Updater backup matched its `.dlsss` byte for byte with the backup's file time, the 28 others and every `.dlsss` matched the real games, and no stray files were left. The check found four problems, fixed and covered by tests before it passed: the list ignored `.dlsss` launch versions, *Original* didn't restore from `.dlsss`, the progress text, and the missing date on *Original*.

## Open questions
None. Q7-Q12 answered by Daniel (round 2). To verify while building: listing versions with ranged reads (design notes), and whether XeSS FG needs a matching `libxess` (V1).
