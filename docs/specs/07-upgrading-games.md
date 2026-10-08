# 07 Upgrading games

**Status:** 🟡 Phase 1 built (2026-10-07): automated verification 1-7 pass (20 suites, debug and sanitizers); by-hand check (8) not yet done. Approved 2026-10-07 (round 2, with Daniel's answer on already-upgraded games). Phase 2 (the *Download anti-cheat list* task) not built. Open: whether VAC, FairFight and PunkBuster count as anti-cheat (open question 1).
**Depends on:** spec 01 items 4-10 and its *Upgrade method*, *GPU-aware* and *Anti-cheat* lines; spec 02 R9 (install state); spec 03 L1, R6 (catalogue, files SSU installed); spec 05 S3, S4.4, S8 (what is downloaded, development builds, Streamline and FSR 4 left to this spec); spec 06 V3, V7, V8 (choices, the safe write, game updates); D2, D7, D13, D16, D17.

## Summary
A new **Upgrade games** task moves every upscaler left on *Latest* to the newest vendor release in the library store, through spec 06's safe write. It skips games with anti-cheat (found by a folder check and AreWeAntiCheatYet's list, which the *Download anti-cheat list* task refreshes), with a one-line reason and an *Upgrade anyway* box in the game panel, and DLSS when the machine has no NVIDIA card. It waits while a game is running or being installed. It also swaps NVIDIA development builds for the release build of the same version.

## Scope
In: the *Upgrade games* and *Download anti-cheat list* tasks and where they sit in Update All; what *Latest* moves to; development builds; anti-cheat detection (folder check and AreWeAntiCheatYet's list) and skipping; GPU-aware skipping; the running check; what the table, panel, status line and log show; Proton's own upgrade options when a game already uses them.
Out (and why): automatic and scheduled passes, notifications, the tray (background service spec: this spec's tasks are what the service will run); SSU's own incompatibility list and the three-way anti-cheat setting (need SSU's repository to be published, spec 05 S10); upgrade methods B and C (dropped, D17); FSR 3.1 to FSR 4 conversion (a later spec, U8); Streamline (never upgraded, U9).

## Facts (2026-10-07, read-only, from Daniel's machine)
- **18 games have upscaler libraries.** 17 run on *Steam default* (Valve's Proton; no global default tool is set), Oblivion Remastered on `proton_10`. None of them runs on GE-Proton or Proton-CachyOS, so spec 01's method rule would give every one of them method A.
- **One game already uses Proton's DLSS upgrade:** Assassin's Creed Black Flag Resynced's launch options hold `PROTON_DLSS_UPGRADE=1`, DLSS SR and RR preset overrides and `DXVK_NVAPI_DRS_NGX_DLSS_FG_OVERRIDE=on`.
- **Anti-cheat, by a folder check:** Gears of War: Reloaded (`EasyAntiCheat/`), HELLDIVERS 2 (`bin/GameGuard/`), ARC Raiders (`Installers/AntiCheatInstaller.exe`). No other game with libraries shows a marker.
- **GPUs:** NVIDIA RTX 4080 SUPER (`10de:2702`) and AMD Raphael integrated (`1002:164e`). Both are readable inside the Flatpak sandbox from `/sys/class/drm/card*/device/{vendor,device}`.
- **The sandbox can't see the host's processes** (5 processes in its own `/proc`), so SSU can't find a running game by looking for it. Steam's `logs/gameprocess_log.txt` records each start (*AppID 2806050 adding PID 51611 as a tracked process*) and stop (*Remove 2806050 from running list*), and it is readable with SSU's home access.
- **Development builds:** Enshrouded's `nvngx_dlss.dll` and Darktide's `nvngx_dlssg.dll` are NVIDIA's `dev/` builds of 310.9.1 (spec 05), which show a watermark in game. SSU already recognises them (the PDB path's `_develop` folder, spec 05 S4.4).
- **Streamline** (`sl.*`) is in Deep Rock Galactic, Rogue Core, No Man's Sky, Oblivion Remastered and others.

## Answers (Daniel, round 1, 2026-10-07)
1. **U3:** agreed. Methods B and C are dropped; SSU only notices launch options that upgrade (U3a). Recorded as D17.
2. **U4:** the anti-cheat list is **its own task** (*Download anti-cheat list*, as in spec 01), not part of *Download newer libraries*. The rest of U4 as proposed.
3. **U5:** yes. (The switch was spec 01's *GPU-aware on/off* setting. It was never built and is now dropped.)
4. **U6:** yes, a game with an update pending is upgraded.
5. **U7:** yes, development builds on *Latest* are replaced.
6. **U8, U9:** yes and yes. FSR 4 conversion goes to a later spec, and Streamline is never upgraded.
7. Oblivion Remastered: OK. Daniel sets its selectors to *Original* before using Update All on his real games.

## Answers (Daniel, round 2, 2026-10-07)
8. Round 2 approved, except one detail. A game already upgraded when anti-cheat is first found keeps whatever the user set it to: if they haven't reset it, the upgrade evidently doesn't trouble its anti-cheat (U4).

## Proposals (agreed in round 1, as amended by the answers)
- **U1. The *Upgrade games* task.** A new line under Settings' *When Update All is pressed:*, **ticked by default**, and an entry in the arrow menu beside Update All. In Update All it runs after *Download newer libraries*, so it uses what was just fetched. For each game, every upscaler on *Latest* that isn't skipped (U4, U5, U6) is applied as spec 06 already does when the user picks *Latest*. Locked versions and *Original* are left alone. Pressing Update All, or the menu entry, is the permission (D13). No extra confirmation: upgrading is what SSU is for, and *Original* or *Restore all* undoes it (D2).
- **U2. What *Latest* moves to.** Unchanged from spec 06: the newest version in the library store, and never below the game's own version. The task downloads nothing itself; *Download newer libraries* fetches what *Latest* needs (spec 05 S3). If that task is unticked, *Latest* uses what is already stored.
- **U3. Upgrade methods B and C are dropped** (D17, amends spec 01 items 4, 5 and 10). SSU only *notices* them (U3a). Research (2026-10-07) found:
  - B (`PROTON_DLSS_UPGRADE`, `_XESS_`, `_FFX3_`, `_FFX4_`, `_FSR4_`, `_MLFG_`) lives in umu-protonfixes, which only GE-Proton (since 10-26), Proton-CachyOS and Proton-EM bundle. **Valve's Proton (10, 11, Experimental) has none of it.** None of your 18 games runs on a build that has it.
  - B downloads from a community manifest (`loathingkernel.github.io/proton-upscalers`, files from DLSS Swapper's server), checked by MD5 only. It doesn't pass spec 05's vendor-signature check (D15). It puts the files in the game's Proton prefix and overrides at load time, so the game folder is untouched. A version can be asked for, but only by substring match, and a miss silently falls back to the newest.
  - C (`PROTON_ENABLE_NGX_UPDATER=1`) is NVIDIA's driver fetching the newest DLSS from NVIDIA's servers. It works on any Proton, but it is DLSS only, can't pick a version, and some games block it.
  - Both are set through launch options. Steam keeps them in `localconfig.vdf`, which it rewrites from memory, so other tools only edit them with Steam closed, and DLSS Updater 4.3 only gives the user a string to paste. There is no API.
  - Against them: writing launch options means telling the user to close Steam. *Original*, locking and the *downloaded* marks would no longer describe what runs. And B would bring in files SSU hasn't checked. Method A already works on every Proton and on native games, and it is built and verified (spec 06). For them: B and C leave the game folder untouched, which might matter for anti-cheat, but no source shows it does (the loaded module is still different).
  - **Agreed:** method A only. Spec 01 item 4 (method choice), item 5 (launch options safety) and the per-game *method* override go away.
  - **U3a. Noticing launch options that upgrade.** SSU reads each Steam game's launch options (read-only). If they hold `PROTON_*_UPGRADE` or `PROTON_ENABLE_NGX_UPDATER`, the panel says so under the affected selectors. On a Proton that supports the option: *Proton replaces DLSS when the game starts (PROTON_DLSS_UPGRADE); this choice has no effect while that option is set.* On Valve's Proton, for the `PROTON_*_UPGRADE` options: *PROTON_DLSS_UPGRADE has no effect on Valve's Proton.* Daniel's Assassin's Creed Black Flag Resynced is in that case. Its DXVK-NVAPI preset and FG overrides do work there. SSU still applies the choice (harmless). It never edits launch options.
- **U4. Anti-cheat.** A game is *anti-cheat* if either check says so:
  1. *Folder check* (read-only, during the scan): `EasyAntiCheat/`, `EasyAntiCheat_EOS*`, `BattlEye/`, `BEService*`, `GameGuard/`, `start_protected_game.exe`, `*AntiCheat*.exe` within a few folder levels. It finds Gears of War: Reloaded, HELLDIVERS 2 and ARC Raiders.
  2. *AreWeAntiCheatYet's list* (MIT licence, `games.json`: 1167 games, 682 with a Steam app ID, each with its anti-cheats). A copy ships with SSU, so the check works before anything is downloaded. The **Download anti-cheat list** task (Daniel, answer 2) refreshes it from AreWeAntiCheatYet's GitHub repository in one request: a line under *When Update All is pressed:*, ticked by default, and an entry in the arrow menu. In Update All it runs alongside *Download newer libraries* and before *Upgrade games*. The downloaded copy is kept in SSU's data folder and used instead of the shipped one. A download that fails, or isn't a JSON list of games, is ignored and the previous copy kept. The list is matched by Steam app ID, and by name for other stores only when the name matches exactly (ignoring case). Entries whose `anticheats` is empty don't count. It only decides what to skip, so a wrong entry costs at most one skipped or upgraded game. It isn't signature-checked: its own repository is the source.

  *Upgrade games* skips anti-cheat games. The panel shows *Not upgraded automatically: Easy Anti-Cheat. Upgrading may stop the game working online or get the account banned.* above the selectors, with an **Upgrade anyway** tick box (per game, D7, saved with the game's choices, spec 06 V12). Picking a version in the panel always acts, since that is the user's own choice.
  - **A game already upgraded when anti-cheat is first found** (Daniel, round 2) keeps whatever the user set it to. If they haven't reset it, the upgrade evidently doesn't trouble its anti-cheat. "Already upgraded" means that, the first time *Upgrade games* finds the anti-cheat, an upscaler file differs from its original: SSU's kept original, or a DLSS Updater backup (the user upgraded it with that tool). SSU then ticks *Upgrade anyway* for that game itself and logs it as info once (*Kept upgrading: it was already upgraded when Easy Anti-Cheat was found*). The user can untick it like any other.
  - Spec 01's three-way Settings choice (*Skip all* / *Skip only SSU's incompatibility list* / *Don't skip*) **waits** until SSU publishes its own incompatibility list (spec 05 S10). Until then the middle option has no list behind it. Only the per-game override exists for now.
- **U5. GPU-aware, by vendor, with no setting** (D17, drops spec 01's *GPU-aware on/off*). SSU reads the vendor of each graphics card from `/sys/class/drm` (readable in the sandbox). DLSS, DLSS FG and DLSS RR are upgraded and downloaded only when an NVIDIA card is present. FSR and XeSS run on every vendor's cards, so they are always upgraded. The panel says *Not upgraded: no NVIDIA graphics card* when that is the reason. A finer check (RTX 20 and newer, FG on RTX 40 and newer) isn't worth a device table: an unusable newer file is harmless, and the game just doesn't offer the feature. The switch is dropped because nobody has a reason to download DLSS for a card they don't have. Spec 05 S3's downloads follow the same rule (amends S3 when built). With no readable card at all, nothing is skipped.
- **U6. Never while running; an update pending doesn't stop it.**
  - *Running:* for Steam games, SSU reads Steam's `logs/gameprocess_log.txt` (start: *adding PID … as a tracked process*; stop: *Remove … from running list*). The sandbox can't see the game's processes. A running game's upscalers wait as in spec 06 V3 (*Waiting until the game closes*) and are applied at the next pass that finds it closed. Other launchers have no such record: their games are upgraded anyway. That is safe on Linux: the swap is a rename (spec 06 V7), so a running game keeps the old file until it restarts.
  - *Update pending* (spec 02 R9): upgraded as usual. If Steam's update later replaces the file, spec 06 V8 re-applies the choice. Waiting would only delay the upgrade until the user next starts the game. *Installing or updating* still waits (spec 01 item 8).
- **U7. Development builds.** An NVIDIA development build (PDB path in a `_develop` folder, spec 05 S4.4) on *Latest* is replaced by the release build of the same version when nothing newer is stored: Enshrouded's DLSS and Darktide's DLSS FG lose their watermark. The panel's file list marks such a file *Development build (shows a watermark)*. On *Original* it stays, since that is what the game shipped. Spec 05 S3 also downloads the release build for this.
- **U8. FSR 4 conversion: a later spec.** Turning an FSR 3.1 game into FSR 4, by putting AMD's loader under the old name (spec 05 S8), needs an RDNA 3 or RDNA 4 card (AMD made FSR 4.1 official on RX 7000 in June 2026, RDNA 2 is promised for 2027). Daniel's machine has none, so it can't be verified here. It gets its own later spec, verified on someone else's AMD card. FSR SDK 2.x games already get FSR 4 through the normal upgrade of `amd_fidelityfx_upscaler_dx12.dll`.
- **U9. Streamline is not upgraded.** `sl.*` files form a set tied to how the game integrates them. DLSS's own files beside them (`nvngx_dlss*.dll`) are upgraded as usual, and that is where the improvement lies. Streamline stays *shown only* (spec 03 L1), now for good: spec 03 L1's open note is settled.
- **U10. What the user sees.**
  - *Status line:* *Upgrading games… 4 of 18*; afterwards the summary is added to the *Last scanned* line and stays until another task starts: *Upgraded 9 games (21 files)* (*1 game (1 file)*), followed when it applies by *; 2 couldn't be upgraded (see the log)* and *; 1 waits until it closes* / *; 2 wait until they close*. With nothing upgraded but failures or waits it starts *No games upgraded*. *All games are up to date* only when nothing failed or waits; anti-cheat skips count as up to date.
  - *Log:* one info line per file with the game as source (*bin/nvngx_dlss.dll 310.2.0 → 310.9.1*, the same line spec 06's picks write). Skips are logged as info once per game and reason (anti-cheat, no NVIDIA, waiting), not at every pass, and logged again only after the skip has ended once: *Not upgraded automatically: Easy Anti-Cheat. Upgrading may stop the game working online or get the account banned*, *DLSS and DLSS FG not upgraded: no NVIDIA graphics card*, *Waiting until the game closes; it will be upgraded at a later pass*. Failures are Important errors (spec 06 item 13).
  - *Games table, Status column* (spec 04 W2, with its precedence): *Upgrade available* (a *Latest* upscaler would change), *Skipped: anti-cheat* (one would change, but the game is skipped; an up-to-date anti-cheat game shows nothing), *Waiting until the game closes* or *Waiting until the update has finished* (from the last run, until the next one). Worked out from SSU's own data only (scan, choices, originals and store indexes), never by reading game folders, so it also shows at start from the saved scan.
  - *Status line for the list:* *Downloading anti-cheat list…*; a failure is a warning in the log, not Important (the previous list still works).
  - *Game panel:* the anti-cheat line and *Upgrade anyway* above the selectors (U4); grey lines under a selector: *Not upgraded: no NVIDIA graphics card* (DLSS selectors on *Latest*, U5) and the launch-option lines (Steam games, after a scan in this session, U3a); in the file list a development build's version reads *310.9.1.0 (development build)* in the warning colour, with the tooltip *Development build (shows a watermark)* (U7).
  - Notifications belong to the background service spec.
- **U11. Phasing.** Phase 1: U1, U2, U3a, U5, U6, U7, U9, U10, and U4's folder check, shipped list and per-game override. Phase 2: the *Download anti-cheat list* task (U4.2). Phase 1 splits into parallel parts (rule 7): the task and skips in `ssucore`, the detectors (anti-cheat, GPU, running, launch options), and the window.

## Build notes (phase 1, 2026-10-07)
Built by three agents in parallel (CLAUDE.md rule 7) on shared headers written first: the detectors, the upgrader core, and the window.

- **Code:**
  - `AntiCheat` (folder check, list), `Gpus`, `SteamRunning`, `LaunchOptions` (the detectors).
  - `GameUpgrader` (the task and its skips).
  - `UpgradeController` (app): runs the task on its own thread, re-reads Steam's install state first, works out the Status column.
  - `readSteamInstallState` (`SteamReader`).
  - `data/anticheat.json`: AreWeAntiCheatYet's list, trimmed, retrieved 2026-10-07: 1167 games, 682 with a Steam ID. Its MIT licence is in `data/anticheat.LICENSE`.
- **Folder check (U4.1):** the game folder and three levels below it, at most 4000 folders per game, symbolic links not followed. `start_protected_game.exe` and `*EasyAntiCheat*.exe` mean Easy Anti-Cheat. Another `*AntiCheat*.exe` gives *anti-cheat*, dropped when a named one is also found. On Daniel's 17 reachable games with libraries it takes 0-1 ms each (Darktide 148 ms).
- **List (U4.2):** Steam games match by app ID only. Every other game (Steam shortcuts included) matches by exact name, ignoring case. The list also holds VAC-only, FairFight and PunkBuster games (open question 1). On Daniel's games it adds Darktide (Easy Anti-Cheat), which has no folder marker.
- **First found:** decided when *Upgrade games* first sees the anti-cheat, not at a scan; `knownAntiCheats` is saved per game in `game-choices.json` with `upgradeAnyway` and `loggedSkips`.
- **Running (U6):** Steam's process log counts only from the last *Client version* line (Steam's start). Non-Steam shortcuts show up in it too, under their app ID, so the check covers Steam games, shortcuts and a game's shared app IDs. *Upgrade games* run alone uses the saved scan, so it first re-reads each Steam game's install state from its `appmanifest` (two folders above the game folder). A game Steam is installing or updating waits (*Waiting until the update has finished*). Other launchers keep the scan's state.
- **Launch options (U3a):** only `NAME=value` words before `%command%` count (without `%command%`, Steam passes the options to the game as arguments). A value of 0 or empty is off. They are read during a scan and kept in memory only (D13).
- **Development builds (U7):** detected for DLSS files only, from the same read as the version. A development build is treated as just below its own version (310.9.1 → 310.9.0.65535), so *Download newer libraries* fetches the release of the same version and *Latest* replaces it. Library records saved before spec 07 lack the mark, so the next scan reads those files once.
- **Updates pending:** *Upgrade games* goes ahead (U6). Spec 06's own picks still wait for a game with an update pending.
- **Found while building:** *Latest* restored DLSS Updater's backups on files SSU never changed, a downgrade (fixed, spec 06 build notes).

## Required behaviour
1. **Upgrade games task.** *Upgrade games* must be under *When Update All is pressed:* (ticked by default) and in the arrow menu. In Update All it runs after both downloads. It applies every upscaler on *Latest* that isn't skipped, through spec 06's safe write. Locked versions and *Original* are never changed by it (U1, U2).
2. **Never below the game's own version.** *Latest* never puts in a version older than the game's file, and downloads nothing itself (U2).
3. **Development builds.** A development build on *Latest* must be replaced by the release build of the same version, or a newer one. *Download newer libraries* fetches that release build. The panel marks development builds (U7).
4. **Method A only.** SSU must never write launch options or change a game's Proton (D17).
5. **Launch options noticed.** For Steam games, launch options holding `PROTON_*_UPGRADE` or `PROTON_ENABLE_NGX_UPDATER` must be shown in the panel under the affected selectors. The text depends on whether the game's Proton supports the option. Reading only (U3a).
6. **Anti-cheat detection.** A game is anti-cheat when the read-only folder check or AreWeAntiCheatYet's list (shipped copy, or the newer downloaded one) says so. Detection must never run or change anything (U4).
7. **Anti-cheat skip.** *Upgrade games* must skip anti-cheat games unless *Upgrade anyway* is ticked for that game. The panel shows the reason and the box. Picks in the panel always act. A game already upgraded when anti-cheat is first found gets *Upgrade anyway* ticked by SSU, logged once (U4).
8. **Download anti-cheat list task.** It must be under *When Update All is pressed:* (ticked by default) and in the arrow menu, and run before *Upgrade games*. A failed or malformed download keeps the previous list (U4.2).
9. **GPU-aware.** DLSS, DLSS FG and DLSS RR must be neither upgraded nor downloaded when no NVIDIA card is present (with no readable card, nothing is skipped). The panel shows the reason (U5).
10. **Never while running or installing.** A Steam game shown running by Steam's process log, or being installed or updated, must wait (*Waiting until the game closes*, or *Waiting until the update has finished*) and be applied at a later pass. A game with an update pending is upgraded (U6).
11. **Streamline** files are never upgraded (U9).
12. **What the user sees.** Status line progress and result, one log line per file changed, skips logged once per game and reason, failures as Important errors, the Status column values from U10.

## Settings
| Setting | Values | Default |
|---|---|---|
| When Update All is pressed: Upgrade games | on / off | on |
| When Update All is pressed: Download anti-cheat list | on / off | on |
| Per game: Upgrade anyway (anti-cheat games only) | on / off | off |

Removed by D17: spec 01's *GPU-aware* switch and the per-game *method*. The three-way *Anti-cheat* setting waits for SSU's own list (U4).

## Design notes
- `ssucore` gets a `GameUpgrader` that runs the task over the scanned games using `ChoiceApplier` (spec 06), and asks each detector whether to skip. It returns per-game results for the status line and log.
- Detectors, each small and tested on fixtures:
  - `AntiCheat`: the folder check, done during the scan and saved in the last scan, plus the list. The shipped list is `data/anticheat.json`, trimmed to the fields used: Steam ID, name, anti-cheats.
  - `Gpus`: vendors from `/sys/class/drm/card*/device/vendor`.
  - `SteamRunning`: the running set from the end of `gameprocess_log.txt` (only the part written since Steam last started). It is read when the task runs.
  - `LaunchOptions`: `userdata/*/config/localconfig.vdf` through the existing `KeyValues` reader. Whether the Proton supports the options: GE-Proton, Proton-CachyOS and Proton-EM by name; anything else counts as Valve's.
- Development builds: the scan already reads the PDB path (spec 05 S4.4). It records a flag per file. *Latest*'s "newer than the game" test treats a development build as older than the release of the same version.
- The anti-cheat file's URL: `https://raw.githubusercontent.com/AreWeAntiCheatYet/AreWeAntiCheatYet/HEAD/games.json` (not the GitHub API, so it costs none of the 60 requests per hour).

## Verification
1. Automated: on fixture games, *Upgrade games* moves *Latest* upscalers to the newest stored version, leaves locked and *Original* ones alone, and never goes below the game's version (items 1, 2).
2. Automated: a development build fixture on *Latest* is replaced by the release build of the same version; on *Original* it stays (item 3).
3. Automated: anti-cheat by folder (each marker) and by list (Steam ID, exact name); skipped unless *Upgrade anyway*; a pick still acts; a game already upgraded (by SSU or DLSS Updater) when anti-cheat is first found gets *Upgrade anyway* and keeps being upgraded, while one still on its originals is skipped (items 6, 7).
4. Automated: the anti-cheat list task replaces the list, and a failed or malformed download keeps the old one (recorded responses) (item 8).
5. Automated: with fake `/sys` folders, no NVIDIA card skips DLSS upgrades and downloads, and no card at all skips nothing (item 9).
6. Automated: `gameprocess_log.txt` fixtures (running, stopped, Steam restarted) make a game wait or go ahead; an update pending goes ahead (item 10). Launch-option fixtures give the right panel text for GE-Proton and Valve's Proton (item 5).
7. Automated: Streamline files untouched; no launch options written anywhere (items 4, 11). Everything under sanitizers.
8. By hand, on reflink copies with `~/ssu-handcheck/run.sh` (never Oblivion Remastered): Update All upgrades the copies, the status line, log and Status column read clearly, HELLDIVERS 2 is skipped for GameGuard and Darktide for Easy Anti-Cheat (AreWeAntiCheatYet's list; the copies hold the original files, so it isn't "already upgraded"), Darktide's DLSS FG loses its development mark after ticking *Upgrade anyway*, and *Restore all* puts every file back byte for byte (`verify.py`). Then, with Daniel's go-ahead, a first real Update All on his games with Oblivion Remastered set to *Original* first (item 12).

## Open questions
1. **Which anti-cheats count** (found while building): AreWeAntiCheatYet's list includes VAC-only games (about 150, e.g. Counter-Strike, Team Fortress Classic), FairFight (server-side statistics) and PunkBuster (discontinued). Counting them skips many Steam games for no known reason. Proposed: leave out entries whose only anti-cheats are VAC, FairFight or PunkBuster. Waiting for Daniel.
