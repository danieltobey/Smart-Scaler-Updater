# 06 Backup and undo

**Status:** 📝 Draft (2026-10-06, round 1). Proposals B1-B14 and questions Q1-Q6 are for Daniel; nothing here is agreed yet.
**Depends on:** spec 01 items 9-12 and the *Backup* line of its Decided section; spec 03 L6, L7, R2 (DLSS Updater backups, change tracking); spec 05 S5 (library store); D2, D7, D13, D14. CLAUDE.md rule 6: no real game install is changed until this spec is built and verified.

## Summary
Before SSU changes a file in a game folder, it copies the file to its own backup store in SSU's data folder, checks the copy against the original, and only then makes the change. Every version a library file has had in a game is kept in that file's version history (D14), so **Undo this game** puts the game's own files back, and the game panel can go back to any earlier version. DLSS Updater's `.dlsss` backups are taken into the history as the first entry.

## Scope
In: what is backed up and when; the backup store and its checks; each file's version history; the safe way of writing a file into a game folder (used by the upgrade spec too); *Undo this game*, *Undo everything*, going back to an earlier version; taking in DLSS Updater's backups; what happens to the history when a game update or Steam's *Verify integrity* changes a file; removing backups of uninstalled games; logging and what the user sees.
Out (and why): deciding what to upgrade and when (upgrade spec); backing up launch options (needed only by upgrade methods B and C, which come later; B13); thumbs-up/down ratings (Q4, proposed for a later phase).

## Proposals (draft, for Daniel)
- **B1. What is backed up.** Every file SSU is about to replace, rename or delete in a game folder, before it does so. A file SSU *adds* where none existed (for example the FSR 4 loader beside an FSR 3.1 game) is recorded as "absent before", so Undo deletes it. Nothing else in the game folder is ever touched.
- **B2. Backups live in SSU's data folder, not beside the game file.** `~/.var/app/<app id>/data/ssu/backups/`. Each file is stored once, named by its SHA-256 checksum (`files/<sha256>`), whatever game it came from. Reasons:
  - Games share originals. Your 122 DLSS Updater backups take 2.05 GB, but only 79 are different files (1.24 GB) (measured 2026-10-06).
  - A game update or *Verify integrity* can remove or overwrite extra files in the game folder; DLSS Updater's lone `.dlsss` files on your machine show this happens. SSU's copy survives.
  - The game folder stays exactly as the game shipped it, plus the upgraded library.
- **B2a. Backups are hard links where possible, so they cost no disk space.** On your machine the Steam library and SSU's data folder are on the same file system (`/var/home`). SSU never edits a game file in place: it puts the new file in with a rename (B5). So the backup can be a second name (hard link) for the game's original file instead of a copy. After the swap, the store's link is the only one left, and the disk holds exactly what it held before. The same goes for a `.dlsss` taken in (B10) and for versions also in the library store. A game on another drive (another Steam library, an SD card) gets a real copy, since links can't cross file systems. Either way the SHA-256 check in B4 and B11 applies. So taking in your 1.24 GB of DLSS Updater originals costs nothing. If the `.dlsss` files were ever removed (Q3), the 0.81 GB taken by duplicates would be freed.
- **B3. One version history per library file** (D14). For each file (game, path relative to the game folder) SSU keeps a list, oldest first, of every version it has seen there: version, SHA-256, size, modification time, when it was seen and until when, and where it came from: *game* (shipped by the game or a game update), *SSU* (installed by SSU), *DLSS Updater original*, *other tool*, or *absent*. Kept in one JSON file (`backups/history.json`), written atomically (temporary file, then rename).
- **B4. Backup first, checked, or no change** (spec 01 item 11). Order for every change: (1) link or copy the game's file into the store (B2a; skipped if its checksum is already stored); (2) re-read the copy and compare its SHA-256; (3) save the history with the new entry; (4) only then write the game file (B5). If any step before 4 fails (disk full, read error), the change doesn't happen and an Important error says why.
- **B5. Safe write into a game folder.** The new file is written beside the target under a temporary name, checked (SHA-256), given the old file's permissions, then renamed over the target in one step. A crash or power cut leaves either the old file or the new one, never half a file. The upgrade spec uses the same routine.
- **B6. Undo this game puts back what the game itself shipped last** (Q1). For each library file: the newest *game* entry in its history (not SSU's, not another tool's). After a game update that brought its own DLSS, that's the update's DLSS, not one from two years ago, so Undo never puts an old library into a newer game. Files SSU added are deleted. The file gets back its old modification time, so the folder looks untouched. Each restored file is checked against its SHA-256 before the swap; a damaged backup is not used (B11).
- **B7. Undo this game also turns upgrades off for that game** (Q2). Otherwise the next automatic pass would upgrade it again and Undo would seem not to work. The game panel says *Upgrades off for this game (you undid it)*, with the switch beside it to turn them back on. Spec 01 already has a per-game *upgrade on/off* override; Undo just sets it.
- **B8. Undo everything** (Settings, spec 01). Does B6 and B7 for every game SSU changed, after one confirmation: *Put back the original libraries in 14 games and stop upgrading them?* One summary log line plus one per game.
- **B9. Going back to any version** (D14). In the game panel, each library has a *Versions* menu listing its history (*310.9.1, installed by SSU, Oct 6* / *310.6.0, original (DLSS Updater), Jun 2*). Choosing one installs it with B4-B5 and **pins** that file to it, so automatic passes leave it alone until the user picks *Latest* again. Only versions SSU holds (backup store or library store) are listed, so the choice never needs a download.
- **B10. DLSS Updater backups become history** (spec 03 L6, R2). The first time SSU sees `<name>.dlsss` beside `<name>.dll`, it copies the `.dlsss` into the store as the file's first entry (*DLSS Updater original*), then the live file as the next. The `.dlsss` itself is never changed, moved or deleted: it is another tool's file, and leaving it means DLSS Updater still works if the user goes back to it (Q3). Undo restores the original from SSU's own copy. A lone `.dlsss` with no live file (your Witcher 3 and both Crysis games) is not restored, because the game no longer has that file where it was; it is logged (info) as now.
- **B11. The store checks itself.** Every backup is re-checked (SHA-256) before it is used. A damaged one is never written into a game; the Undo for that file fails with an Important error that suggests Steam's *Verify integrity* (which restores the game's own files). If the damaged version is a vendor release in the library store or downloadable (spec 05), SSU uses that instead, since it's the same signed file byte for byte.
- **B12. Game updates and Verify integrity are history, not conflicts.** When a scan finds a library changed by something other than SSU (spec 03 L7), the new file is recorded as a *game* entry. It is backed up the same way **before** SSU re-applies an upgrade over it (spec 01 item 9), so Undo can still put back what the update shipped. This is where the history gets most of its entries.
- **B13. Launch options are backed up in a later phase.** Methods B and C (spec 01) change Steam launch options. When the upgrade spec builds them, this spec gains: the game's exact launch-option text saved before the first change, restored by Undo. Recorded here so it isn't forgotten; nothing built now.
- **B14. Keeping and removing backups** (Q5). Histories are kept for as long as the game is installed (D14: every version). When a game is gone from scans, its history and the backups only it used are kept 30 days (a reinstall gets its history back), then removed. No setting (D2). Settings shows one line, *Backups: 48 MB*, so the space is never a surprise.

## Required behaviour
Draft, follows B1-B14; renumbered once agreed.

1. **Backup first.** SSU must not replace, rename or delete a file in a game folder until a checked copy is in the backup store and the history records it. If that fails, nothing changes and an Important error is logged (B4).
2. **Added files.** A file SSU adds must be recorded as absent before (B1).
3. **No half files.** Writes into a game folder must be atomic (B5).
4. **History.** Every version seen in each library file must be kept with its source, checksum and dates (B3, B12).
5. **Undo this game** must restore each library file to its newest *game* entry, delete files SSU added, restore modification times, and turn upgrades off for the game (B6, B7).
6. **Undo everything** must do item 5 for every changed game after one confirmation (B8).
7. **Any version.** The panel must offer every version SSU holds for a file; choosing one installs it with items 1 and 3 and pins it (B9).
8. **DLSS Updater.** A `.dlsss` must enter the history as the original; it must never be changed or deleted (B10).
9. **Checked restores.** A backup must match its SHA-256 before use; a damaged one is never written into a game (B11).
10. **Retention.** Histories are kept while the game is installed and 30 days after it disappears (B14).
11. **Log.** Every backup, restore, undo and failure is logged with the game as source; failures are Important.

## Settings
| Setting | Values | Default |
|---|---|---|
| Undo everything (Settings) | button | — |
| Per game: Undo this game, Versions menu, upgrades on/off | | upgrades on; off after Undo |

No other settings (D2).

## Design notes
- `ssucore` gets `BackupStore` (content-addressed files, `history.json`, hard links into the library store where possible) and `GameWriter` (B4-B5: back up, write, rename, restore). The upgrade spec calls `GameWriter`; nothing else writes to game folders.
- Hard links with `std::filesystem::create_hard_link` (`QFile::link` makes symbolic links, which would break when the game file is replaced); on `EXDEV` (another file system) fall back to a copy.
- SHA-256 via `QCryptographicHash`. The library store's git SHA-1 stays for comparing with GitHub listings.
- Test entirely on fixture folders (rule 6): fake game folders with real DLLs from `tests/fetch-real-dlls.sh`, `.dlsss` cases, a lone `.dlsss`, a read-only folder, a full disk (a tiny loop-mounted or tmpfs folder if the SDK sandbox allows, otherwise a simulated write failure), a corrupted backup.

## Verification
1. Automated: a replace backs up first; a failed backup (simulated) leaves the game file untouched (items 1, 3).
2. Automated: Undo after replace, after add, after a game update between upgrades, after two SSU upgrades: each file ends byte-identical to the right *game* entry, with its old modification time (items 2, 4, 5).
3. Automated: `.dlsss` taken in as original and left as is; lone `.dlsss` not restored (item 8).
4. Automated: a corrupted backup is refused; a vendor release is used in its place (item 9).
5. Automated: retention removes an uninstalled game's history after 30 days and keeps shared files still used (item 10). All under sanitizers.
6. By hand, on copies of Daniel's game folders only (rule 6): upgrade then Undo restores byte-identical files; the panel's Versions menu lists the expected entries.

## Open questions
1. **Q1 (B6).** Undo puts back the version the game shipped *last* (after a game update, the update's library), not the very first one SSU ever saw. Agree? The first one stays available in the Versions menu.
2. **Q2 (B7).** Undo also turns off upgrades for that game, so it isn't upgraded again at the next pass. Agree, or should Undo be a one-off and leave upgrades on?
3. **Q3 (B10).** Leave DLSS Updater's `.dlsss` files in place forever, or remove one after SSU has safely taken it in? Removing them makes the folders tidier and frees nothing on its own (B2a: SSU's link keeps the data), but DLSS Updater would no longer know the original. Recommendation: leave them.
4. **Q4 (D14 ratings).** Thumbs up/down per version in a later phase, once there's an upgrade pass to use them? Recommendation: later; nothing in B1-B14 depends on it.
5. **Q5 (B14).** Keep an uninstalled game's backups 30 days, then remove them automatically?
6. **Q6.** Order of work: build this spec's core (B1-B5, B10-B12) with tests now, and the window parts (B6-B9 buttons) together with the upgrade spec, since there's nothing to undo until SSU upgrades something. Or build all of it now?
