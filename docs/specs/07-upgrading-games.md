# 07 Upgrading games

**Status:** 📝 Draft (2026-10-07, round 1). Nothing agreed yet: every proposal below is for Daniel to accept, change or reject.
**Depends on:** spec 01 items 4-10 and its *Upgrade method*, *GPU-aware* and *Anti-cheat* lines; spec 02 R9 (install state); spec 03 L1, R6 (catalogue, files SSU installed); spec 05 S3, S4.4, S8 (what is downloaded, development builds, Streamline and FSR 4 left to this spec); spec 06 V3, V7, V8 (choices, the safe write, game updates); D2, D7, D13, D16.

## Summary
A new **Upgrade games** task moves every upscaler left on *Latest* to the newest vendor release in the library store, through spec 06's safe write. It skips games with anti-cheat and upscalers no GPU in the machine can use, each with a one-line reason in the game panel and an override there. It waits while a game is running or being installed. It also swaps NVIDIA development builds for the release build of the same version.

## Scope
In: the *Upgrade games* task and where it sits in Update All; what *Latest* moves to; development builds; anti-cheat detection (folder check and AreWeAntiCheatYet's list) and skipping; GPU-aware skipping; the running check; what the table, panel, status line and log show; Proton's own upgrade options when a game already uses them.
Out (and why): automatic and scheduled passes, notifications, the tray (background service spec: this spec's task is what the service will run); SSU's own incompatibility list (needs SSU's repository to be published, spec 05 S10); upgrade methods B and C (U3: proposed to be dropped); FSR 3.1 to FSR 4 conversion (U8: proposed for a later spec); Streamline (U9).

## Facts (2026-10-07, read-only, from Daniel's machine)
- **18 games have upscaler libraries.** 17 run on *Steam default* (Valve's Proton; no global default tool is set), Oblivion Remastered on `proton_10`. None of them runs on GE-Proton or Proton-CachyOS, so spec 01's method rule would give every one of them method A.
- **One game already uses Proton's DLSS upgrade:** Assassin's Creed Black Flag Resynced's launch options hold `PROTON_DLSS_UPGRADE=1`, DLSS SR and RR preset overrides and `DXVK_NVAPI_DRS_NGX_DLSS_FG_OVERRIDE=on`.
- **Anti-cheat, by a folder check:** Gears of War: Reloaded (`EasyAntiCheat/`), HELLDIVERS 2 (`bin/GameGuard/`), ARC Raiders (`Installers/AntiCheatInstaller.exe`). No other game with libraries shows a marker.
- **GPUs:** NVIDIA RTX 4080 SUPER (`10de:2702`) and AMD Raphael integrated (`1002:164e`). Both are readable inside the Flatpak sandbox from `/sys/class/drm/card*/device/{vendor,device}`.
- **The sandbox can't see the host's processes** (5 processes in its own `/proc`), so SSU can't find a running game by looking for it. Steam's `logs/gameprocess_log.txt` records each start (*AppID 2806050 adding PID 51611 as a tracked process*) and stop (*Remove 2806050 from running list*), and it is readable with SSU's home access.
- **Development builds:** Enshrouded's `nvngx_dlss.dll` and Darktide's `nvngx_dlssg.dll` are NVIDIA's `dev/` builds of 310.9.1 (spec 05), which show a watermark in game. SSU already recognises them (the PDB path's `_develop` folder, spec 05 S4.4).
- **Streamline** (`sl.*`) is in Deep Rock Galactic, Rogue Core, No Man's Sky, Oblivion Remastered and others.

## Proposals (draft, for Daniel)
- **U1. The *Upgrade games* task.** A new line under Settings' *When Update All is pressed:*, **ticked by default**, and an entry in the arrow menu beside Update All. In Update All it runs after *Download newer libraries*, so it uses what was just fetched. For each game, every upscaler on *Latest* that isn't skipped (U4, U5, U6) is applied as spec 06 already does when the user picks *Latest*. Locked versions and *Original* are left alone. Pressing Update All, or the menu entry, is the permission (D13). No extra confirmation: upgrading is what SSU is for, and *Original* or *Restore all* undoes it (D2).
- **U2. What *Latest* moves to.** Unchanged from spec 06: the newest version in the library store, and never below the game's own version. The task downloads nothing itself; *Download newer libraries* fetches what *Latest* needs (spec 05 S3). If that task is unticked, *Latest* uses what is already stored.
- **U3. Upgrade methods B and C: proposed to be dropped as methods SSU sets** (re-raises spec 01 items 4 and 5, D2). SSU would only *notice* them (U3a). Research (2026-10-07) found:
  - B (`PROTON_DLSS_UPGRADE`, `_XESS_`, `_FFX3_`, `_FFX4_`, `_FSR4_`, `_MLFG_`) lives in umu-protonfixes, which only GE-Proton (since 10-26), Proton-CachyOS and Proton-EM bundle. **Valve's Proton (10, 11, Experimental) has none of it.** None of your 18 games runs on a build that has it.
  - B downloads from a community manifest (`loathingkernel.github.io/proton-upscalers`, files from DLSS Swapper's server), checked by MD5 only. It doesn't pass spec 05's vendor-signature check (D15). It puts the files in the game's Proton prefix and overrides at load time, so the game folder is untouched. A version can be asked for, but only by substring match, and a miss silently falls back to the newest.
  - C (`PROTON_ENABLE_NGX_UPDATER=1`) is NVIDIA's driver fetching the newest DLSS from NVIDIA's servers. It works on any Proton, but it is DLSS only, can't pick a version, and some games block it.
  - Both are set through launch options. Steam keeps them in `localconfig.vdf`, which it rewrites from memory, so other tools only edit them with Steam closed, and DLSS Updater 4.3 only gives the user a string to paste. There is no API.
  - Against them: writing launch options means telling the user to close Steam. *Original*, locking and the *downloaded* marks would no longer describe what runs. And B would bring in files SSU hasn't checked. Method A already works on every Proton and on native games, and it is built and verified (spec 06). For them: B and C leave the game folder untouched, which might matter for anti-cheat, but no source shows it does (the loaded module is still different).
  - **Recommendation:** method A only. Spec 01 item 4 (method choice), item 5 (launch options safety) and the per-game *method* override go away. This would be recorded as a new decision (D17) once agreed.
  - **U3a. Noticing launch options that upgrade.** SSU reads each Steam game's launch options (read-only). If they hold `PROTON_*_UPGRADE` or `PROTON_ENABLE_NGX_UPDATER`, the panel says so under the affected selectors. On a Proton that supports the option: *Proton replaces DLSS when the game starts (PROTON_DLSS_UPGRADE); this choice has no effect while that option is set.* On Valve's Proton, for the `PROTON_*_UPGRADE` options: *PROTON_DLSS_UPGRADE has no effect on Valve's Proton.* Your Assassin's Creed Black Flag Resynced is in that case. Its DXVK-NVAPI preset and FG overrides do work there. SSU still applies the choice (harmless). It never edits launch options.
- **U4. Anti-cheat.** A game is *anti-cheat* if either check says so:
  1. *Folder check* (read-only, during the scan): `EasyAntiCheat/`, `EasyAntiCheat_EOS*`, `BattlEye/`, `BEService*`, `GameGuard/`, `start_protected_game.exe`, `*AntiCheat*.exe` within a few folder levels. It finds Gears of War: Reloaded, HELLDIVERS 2 and ARC Raiders.
  2. *AreWeAntiCheatYet's list* (MIT licence, `games.json`: 1167 games, 682 with a Steam app ID, each with its anti-cheats). A copy ships with SSU. *Download newer libraries* refreshes it from AreWeAntiCheatYet's GitHub repository (one request). That replaces spec 01's separate *Download anti-cheat list* task, which would be one more checkbox for something nobody wants to control on its own (D2). It is matched by Steam app ID, and by name for other stores only when the name matches exactly. The list only decides what to skip, so a wrong entry costs at most one skipped or upgraded game. It isn't signature-checked: its own repository is the source.

  *Upgrade games* skips anti-cheat games. The panel shows *Not upgraded automatically: Easy Anti-Cheat. Upgrading may stop the game working online or get the account banned.* with an **Upgrade anyway** tick box (per game, D7). Picking a version in the panel always acts, since that is the user's own choice. The panel shows the same warning line above the selectors.
  - Spec 01's three-way Settings choice (*Skip all* / *Skip only SSU's incompatibility list* / *Don't skip*) is **proposed to wait** until SSU publishes its own incompatibility list (spec 05 S10). Until then the middle option has no list behind it. Only the per-game override exists for now.
- **U5. GPU-aware, by vendor, with no setting** (re-raises spec 01 item 6's switch, D2). SSU reads the vendor of each graphics card from `/sys/class/drm` (readable in the sandbox). DLSS, DLSS FG and DLSS RR are upgraded and downloaded only when an NVIDIA card is present. FSR and XeSS run on every vendor's cards, so they are always upgraded. The panel says *Not upgraded: no NVIDIA graphics card* when that is the reason. A finer check (RTX 20 and newer, FG on RTX 40 and newer) isn't worth a device table: an unusable newer file is harmless, and the game just doesn't offer the feature. The switch is dropped because nobody has a reason to download DLSS for a card they don't have. Spec 05 S3's downloads follow the same rule.
- **U6. Never while running; an update pending doesn't stop it.**
  - *Running:* for Steam games, SSU reads Steam's `logs/gameprocess_log.txt` (start: *adding PID … as a tracked process*; stop: *Remove … from running list*). The sandbox can't see the game's processes. A running game's upscalers wait as in spec 06 V3 (*Waiting until the game closes*) and are applied at the next pass that finds it closed. Other launchers have no such record: their games are upgraded anyway. That is safe on Linux: the swap is a rename (spec 06 V7), so a running game keeps the old file until it restarts.
  - *Update pending* (spec 02 R9): upgraded as usual. If Steam's update later replaces the file, spec 06 V8 re-applies the choice. Waiting would only delay the upgrade until the user next starts the game. *Installing or updating* still waits (spec 01 item 8).
- **U7. Development builds.** An NVIDIA development build (PDB path in a `_develop` folder, spec 05 S4.4) on *Latest* is replaced by the release build of the same version when nothing newer is stored: Enshrouded's DLSS and Darktide's DLSS FG lose their watermark. The panel's file list marks such a file *Development build (shows a watermark)*. On *Original* it stays, since that is what the game shipped. Spec 05 S3 also downloads the release build for this.
- **U8. FSR 4 conversion: out of this spec.** Turning an FSR 3.1 game into FSR 4, by putting AMD's loader under the old name (spec 05 S8), needs an RDNA 3 or RDNA 4 card (AMD made FSR 4.1 official on RX 7000 in June 2026, RDNA 2 is promised for 2027). Your machine has none, so it can't be verified here. Proposed as its own later spec, verified on someone else's AMD card. FSR SDK 2.x games already get FSR 4 through the normal upgrade of `amd_fidelityfx_upscaler_dx12.dll`.
- **U9. Streamline is not upgraded.** `sl.*` files form a set tied to how the game integrates them. DLSS's own files beside them (`nvngx_dlss*.dll`) are upgraded as usual, and that is where the improvement lies. Streamline stays *shown only* (spec 03 L1).
- **U10. What the user sees.**
  - *Status line:* *Upgrading games… 4 of 18*, then *Upgraded 9 games (21 files)* or *All games are up to date*.
  - *Log:* one info line per file with the game as source (*nvngx_dlss.dll 310.2.0 → 310.9.1*). Skips are logged as info once per game and reason, not at every pass. Failures are Important errors (spec 06 item 13).
  - *Games table, Status column:* *Upgrade available* (a *Latest* upscaler would change and the task hasn't run), *Skipped: anti-cheat*, *Waiting until the game closes*.
  - *Game panel:* the reason line under a skipped selector (U4, U5), the launch-option line (U3a), the development build mark (U7).
  - Notifications belong to the background service spec.
- **U11. Phasing.** Phase 1: U1, U2, U5, U6, U7, U9, U10, U3a and U4's folder check and per-game override. Phase 2: AreWeAntiCheatYet's list (U4.2). Each phase is small, so one agent each is enough.

## Required behaviour
Written once the proposals are agreed.

## Settings
| Setting | Values | Default |
|---|---|---|
| When Update All is pressed: Upgrade games | on / off | on |

## Verification
Written once the proposals are agreed. By-hand checks run on copies only (`~/ssu-handcheck/run.sh`), never on Oblivion Remastered.

## Open questions
1. **U3:** drop methods B and C, and keep only the read-only notice (U3a)?
2. **U4:** fold the anti-cheat list into *Download newer libraries* and use AreWeAntiCheatYet's list directly; postpone the three-way Settings choice and keep only the per-game *Upgrade anyway*?
3. **U5:** GPU-aware by vendor only, with no switch?
4. **U6:** upgrade games with an update pending instead of waiting?
5. **U7:** replace development builds on *Latest*?
6. **U8, U9:** FSR 4 conversion to a later spec; Streamline never upgraded?
7. **Your own use:** once this is built, Update All on your real games would upgrade Oblivion Remastered too. Setting its selectors to *Original* first locks it as it is. Picking *Original* on files nothing has changed writes nothing.
