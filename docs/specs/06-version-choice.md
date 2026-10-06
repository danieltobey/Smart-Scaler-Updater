# 06 Version choice and originals

**Status:** 📝 Draft (2026-10-06, round 2). Reworked from round 1's *Backup and undo* after Daniel's answers (below). Proposals V1-V12 follow his direction; questions Q7-Q12 are still open.
**Depends on:** spec 01 items 9-12 and the *Backup* line of its Decided section, amended by D16; spec 03 L5, L6, L7, R2 (folder lines, DLSS Updater backups, change tracking); spec 04 W3 (game panel); spec 05 S2, S4, S5 (versions from files, checks, library store); D2, D7, D13, D16. CLAUDE.md rule 6: no real game install is changed until this spec is built and verified.

## Summary
In the game panel, each upscaler the game has gets a version selector. It lists *Latest* (the default, which always follows the newest version), every vendor release back to the game's launch version, and the game's original files. Picking a version locks the game to it: SSU downloads it if needed, checks it and swaps it in. Beside each selector are a thumbs up/down and a note, both per game and per version. The only thing SSU keeps from a game is its original upscaler files, so *Original* can always be chosen even when the vendor never published that build.

## Scope
In: the version selector, *Latest*, locking, downloading a chosen version, notes and ratings, keeping the game's originals, the safe way of writing a file into a game folder (used by the upgrade spec too), taking in DLSS Updater's backups, what a game update does to the originals, removing originals when a game is uninstalled.
Out (and why): when automatic passes move *Latest* games to a new version, upgrade methods B and C, anti-cheat, GPU-aware (upgrade spec); launch-option backup (comes with methods B and C); Streamline (`sl.*`), which isn't upgraded yet (spec 05 S8).

## Answers (Daniel, round 1, 2026-10-06)
1. Rework *Undo* into choosing a version: any past version **down to and including the game's launch version**, nothing older. A selector per upscaler in the game panel; downloaded versions marked, the original marked separately; picking a version that isn't downloaded downloads it and assigns it to the game. A small note box beside each selector, per game, showing the note of the selected version.
2. Picking a specific version locks the game to it. The default is *Latest*, which keeps the game on the newest version.
3. SSU never deletes, moves or changes other tools' files.
4. The thumbs up/down sit beside the selector and note box.
5. The only backup kept is the game's original upscaler files, as a precaution. Nothing is kept after the game is uninstalled.
6. Design this version choice before deciding the build order.

Recorded as D16 (supersedes D14).

## Facts from Daniel's machine (2026-10-06, read-only)
- **Many originals are not vendor releases.** 10 library folders have DLSS **310.7.128** as their original (from DLSS Updater's backups), and Void Crew has **3.1.11**. NVIDIA's repository has neither: its tags go 310.7.0 → 310.9.1 and 3.1.10 → 3.1.13. So for those games, the kept original is the only copy of that build anywhere. It's what makes *Original* possible, not only a precaution.
- 122 `.dlsss` files take 2.05 GB; 79 of them are different files (1.24 GB).
- The Steam library and SSU's data folder are on the same file system (`/var/home`).
- Vendor tags: DLSS 26 (v2.2.1 to v310.9.1), FidelityFX 16, XeSS 12.

## Proposals (draft, for Daniel)
- **V1. One selector per upscaler column the game has.** These are the game panel's library columns (spec 03 L9): DLSS, DLSS FG, DLSS RR, FSR, FSR FG, XeSS, XeSS FG. Files that only work together are one selector (Q9). A game with several library folders (Darktide) still has one selector per column, and the choice applies to every folder (spec 03 L5).
- **V2. What the list holds, top to bottom:**
  - **Latest (310.9.1)**: the default. Shows what it currently means.
  - Every vendor release from newest down to the game's **launch version** (Q7), with no duplicates. Labelled by version and date: *310.9.1 (Sep 8)*. Versions in the library store carry a *downloaded* mark (an icon).
  - **Original (310.7.128)**: the game's own file, with its own mark. When the original is also a vendor release, the two are one entry with both marks.
  - Each entry with a note shows a note icon, with the note as its tooltip. A rated entry shows its thumb. So the user can read notes and ratings without switching versions to see them.
- **V3. Picking an entry acts at once and locks.** A specific version or *Original* locks that upscaler for that game. Automatic passes leave it alone until the user picks *Latest* again. Picking is the permission to download and change the game (D13).
  - If the version isn't downloaded, it is downloaded and checked exactly as in spec 05 (intact, vendor-signed, not a development build), then swapped in (V7). The status line shows progress. If the download or check fails, the selector goes back to the previous choice and an Important error says why.
  - If the game is running or its launcher is updating it (spec 01 item 8, spec 02 R9), the choice is saved, and the panel says *Waiting until the game closes*. It is applied when SSU next sees the game idle.
  - *Original* replaces round 1's *Undo this game* and spec 01's per-game *upgrade on/off*. Choosing it for every upscaler leaves the game exactly as it shipped.
- **V4. Notes.** A one-line text box beside each selector, per game, per upscaler, per version. It shows the note of the version currently selected (for *Latest*, the note of the version *Latest* points to). Saved as you type, with no Save button. Empty means no note.
- **V5. Thumbs up / down.** Two small toggle buttons between the selector and the note, same key as the note (game, upscaler, version). They show and set the rating of the selected version. Proposed use, so a rating saves work later (D14's intent, Q10): **a thumbs-down version is skipped by *Latest* for that game**. *Latest* then stays on the newest version not rated down, and its label says so: *Latest (310.7.0, 310.9.1 rated down)*. A thumbs up is a marker only.
- **V6. Originals are the only files SSU keeps from a game** (D16). The first time SSU is about to change an upscaler file in a game, it keeps that game's original:
  - If a DLSS Updater backup (`<name>.dlsss`) is beside the file, that is the original (spec 03 L6, R2). The `.dlsss` itself is never changed, moved or deleted (answer 3).
  - Otherwise, the live file is the original.

  Kept in SSU's data folder (`originals/`), stored once per checksum (SHA-256), with an index of game, path and version. On the same file system, the kept file is a **hard link**: a second name for the same data, so it costs no disk space (SSU replaces game files by rename, V7, so the game's old data would otherwise just be freed). On another drive it is a copy. Every original is checked against its SHA-256 before it is used. A file SSU adds where none existed is recorded as *absent*, so *Original* removes it.
- **V7. Safe write into a game folder.** Before anything changes, the original is kept and checked (V6). If that fails, nothing changes and an Important error says why. The new file is written beside the target under a temporary name, checked (SHA-256), given the old file's permissions, then renamed over the target in one step. A crash leaves either the old file or the new one, never half a file. Putting back *Original* also restores the file's old modification time. The upgrade spec uses the same routine. Nothing else writes into game folders.
- **V8. A game update replaces the original** (Q8). When a scan finds an upscaler file changed by something other than SSU (spec 03 L7), that file is what the game now ships. It becomes the new *Original*, and the previous kept original is released. SSU then re-applies the game's selection (*Latest* or the locked version, spec 01 item 9, silently). If the game's own update is newer than the locked version, nothing is special: the lock still holds.
- **V9. Keeping and removing originals** (answer 5, Q11). A game's originals are removed when its launcher says it is uninstalled, together with its selections, notes and ratings. A game that only *can't be reached* (another drive not mounted, an SD card out) keeps everything. Otherwise SSU would lose the only copy of a 310.7.128 and leave its own file in the game when the drive comes back.
- **V10. Library store keeps what's locked.** Spec 05's pruning already keeps versions in use. A version locked by any game counts as in use. A version nobody uses any more is pruned after the next pass and loses its *downloaded* mark; picking it again downloads it again.
- **V11. Leaving SSU** (Q12). Settings keeps one button for people leaving SSU: **Put back original versions in every game**, which sets every selector of every game to *Original* after one confirmation (*14 games will get their original upscaler files back*). Spec 01's *Undo everything* becomes this.
- **V12. Where it's stored.** Selections, notes and ratings go in one JSON file in SSU's data folder (`game-choices.json`), keyed by game (store and ID, or folder for folder-search games) and upscaler column. Written atomically. Not in Settings' INI: it's data about games, and V9 removes it per game.

## Required behaviour
Draft, follows V1-V12; renumbered once agreed.

1. **Selector.** The game panel must show one version selector per upscaler column the game has (V1), listing *Latest*, the vendor releases down to the launch version, and *Original*, with the *downloaded* and *original* marks and note and rating markers (V2).
2. **Latest by default.** Every upscaler starts on *Latest*, which follows the newest stored version, skipping versions rated down for that game (V5).
3. **Lock.** Picking a specific version or *Original* must lock that upscaler for that game until *Latest* is picked again (V3).
4. **Download on pick.** A version not in the store must be downloaded and pass every spec 05 check before it is used; on failure the selection reverts and an Important error is logged (V3).
5. **Never while busy.** A choice for a running or updating game must wait and be applied once the game is idle (V3).
6. **Notes and ratings** are kept per game, upscaler and version, saved at once, and shown for the selected version (V4, V5).
7. **Original kept first.** SSU must keep and check a game's original before its first change to that file; if that fails, nothing changes (V6, V7).
8. **Other tools' files.** A `.dlsss` must be used as the original and never changed, moved or deleted (V6).
9. **No half files.** Writes into a game folder must be atomic and checked; *Original* restores the old modification time (V7).
10. **Game updates.** A file changed by a game update becomes the new original, and the game's selection is re-applied (V8).
11. **Removal.** A game's originals, choices, notes and ratings are removed when its launcher reports it uninstalled, never only because its folder can't be reached (V9).
12. **Leaving SSU.** *Put back original versions in every game* sets every game to *Original* after one confirmation (V11).
13. **Log.** Every swap, download for a pick, original kept or released, and failure is logged with the game as source; failures are Important.

## Settings
| Setting | Values | Default |
|---|---|---|
| Per game, per upscaler: version | Latest / a vendor version / Original | Latest |
| Per game, per upscaler, per version: note, rating | text; up / down / none | empty, none |
| Put back original versions in every game (Settings) | button | — |

## Design notes
- **Listing versions without downloading them all** (to verify while building). The selector needs each vendor file's version for every release since the launch version. Spec 05 reads versions from files (S2), and a tag's name isn't the file's version (XeSS). Proposed:
  1. One GitHub API request per file path asks for the commits that changed it (one page covers all of DLSS's history).
  2. For each commit not seen before, SSU reads only the PE header and the version resource of the file at that commit, with two small ranged downloads from `raw.githubusercontent.com`. These don't count against the 60-an-hour API limit.
  3. Results are cached forever, since released files never change.

  So the first look costs a few API requests per vendor and a few MB, and later looks cost one request. The full file is downloaded and fully checked only when picked (V3) or needed by *Latest*.
- `ssucore` gets `Originals` (kept files and index, hard links via `std::filesystem::create_hard_link`, falling back to a copy on `EXDEV`; `QFile::link` makes symbolic links, which is wrong here), `GameWriter` (V7, the only writer into game folders) and `GameChoices` (V12). The panel's selector is a `QComboBox` with a custom item delegate for the marks.
- Tests run entirely on fixture folders (rule 6): fake game folders with real DLLs from `tests/fetch-real-dlls.sh`, a `.dlsss` case, a lone `.dlsss`, an original on "another file system" (simulated `EXDEV`), a corrupted kept original, a failed write.

## Verification
1. Automated: the list for a game with original 310.7.128 shows *Latest*, vendor releases 310.9.1 down to the first release at or above the launch version, and *Original (310.7.128)* (items 1, 2). Recorded GitHub responses only.
2. Automated: picking an undownloaded version downloads, checks and swaps it; a failed check reverts the choice; the game file is byte-identical to the vendor file (items 3, 4, 9).
3. Automated: *Original* after a swap restores a byte-identical file with its old modification time; with a `.dlsss`, the `.dlsss` is the source and is untouched (items 7, 8, 9).
4. Automated: a simulated game update replaces the original and re-applies the lock (item 10); a thumbs-down version is skipped by *Latest* (item 2).
5. Automated: uninstall removes a game's originals and choices; an unreachable folder keeps them (item 11). Under sanitizers.
6. By hand, on copies of Daniel's game folders only (rule 6): the selectors, marks, notes and ratings read clearly; swapping back and forth works.

## Open questions
1. **Q7. What is the "launch version"?** SSU can't know what a game shipped with on release day unless that file is still around. Proposed: the oldest original SSU knows of, which is DLSS Updater's backup or the file SSU first saw. Vendor releases older than that aren't listed.
2. **Q8 (V8).** When a game update ships a new library, it becomes *Original*, and the old original is dropped. That old original stays listed only if the vendor published it. Agree? Keeping the old one too would bring back the history you asked to drop.
3. **Q9 (V1).** FSR SDK 2.x (loader, upscaler, frame generation) and XeSS FG with XeLL only work as sets from one release. Proposed: FSR is one selector covering its set, and FSR FG follows it; XeSS FG picks `libxess_fg` and `libxell` from the same release. Agree, or would you rather see FSR FG as a separate selector?
4. **Q10 (V5).** Thumbs-down makes *Latest* skip that version for that game. Agree? The alternative is ratings as markers only.
5. **Q11 (V9).** Remove originals only when the launcher says the game is uninstalled, never when its drive is just missing. Agree?
6. **Q12 (V11).** Keep a single *Put back original versions in every game* button in Settings for people leaving SSU? Without it, leaving means visiting every game's selectors.
