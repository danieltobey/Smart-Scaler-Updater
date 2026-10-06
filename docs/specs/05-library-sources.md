# 05 Library sources and integrity

**Status:** 🟡 Built (2026-10-06): phase 1 built on `feature/library-sources-build`; automated verification 1-5 passes (also under sanitizers), and a real pass against GitHub fetched and checked every library Daniel's games use. Verification 6 (by hand, in the window) remains. Approved 2026-10-06 (round 2).
**Depends on:** spec 01 item 3 and the *Library sources* line of its Decided section; spec 03 L1, L3, R5 (catalogue, version reader, deferred catalogue check); spec 04 W1, W5, W10 (tasks, Update All, Settings); D2, D5, D7, D13.

## Summary
The *Download newer libraries* task asks each vendor's official SDK repository (NVIDIA DLSS, AMD FidelityFX, Intel XeSS) which library files it publishes, reads the version of each from the file itself, and downloads only the newest version of the libraries the user's games actually use. Before keeping a file, SSU checks it arrived intact (the repository's own checksum) and is authentic (the vendor's code signature, which travels with the file). Verified files go in SSU's library store, where the upgrade spec takes them from.

## Scope
In: where libraries come from, finding the newest version, downloading, checking integrity and authenticity, the library store, the *Download newer libraries* task in Update All and the arrow menu, showing the newest version in the game panel, logging.
Out (and why): putting files into games, choosing which games to upgrade, FSR 3.1 → FSR 4 conversion, GPU-aware (upgrade spec: what to *do* with a file); Streamline (`sl.*`) files (S8); automatic daily downloads (background service spec); downloading the catalogue and anti-cheat list (S10, needs SSU to be hosted first, Q2); native Linux DLSS (spec 03).

## Findings (2026-10-06)
- **All three vendors publish their libraries, signed, in public GitHub repositories, at release tags:**
  - NVIDIA [`NVIDIA/DLSS`](https://github.com/NVIDIA/DLSS): `lib/Windows_x86_64/rel/nvngx_dlss.dll`, `nvngx_dlssg.dll`, `nvngx_dlssd.dll`. Tags back to `v2.2.1`; latest `v310.9.1` (2026-09-08). The same folder has `dev/` builds, which show a *development build, do not redistribute* watermark in game and carry **the same version number** as the `rel/` ones. DLSS Updater shipped dev builds to its users by mistake in 310.7 (its issue #241).
  - AMD [`GPUOpen-LibrariesAndSDKs/FidelityFX-SDK`](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK): `Kits/FidelityFX/signedbin/amd_fidelityfx_loader_dx12.dll`, `_upscaler_dx12.dll`, `_framegeneration_dx12.dll` (SDK 2.x, FSR 4). Latest `v2.3.0` (2026-06-24). The FSR 3.1 single file `amd_fidelityfx_dx12.dll` (and `_vk.dll`) is in the 1.1.x tags, last `v1.1.4`.
  - Intel [`intel/xess`](https://github.com/intel/xess): `bin/libxess.dll`, `libxess_dx11.dll`, `libxess_fg.dll`, `libxell.dll`. Latest `v3.0.2` (2026-07-24).
- **A tag doesn't tell the version of each file.** `libxess.dll` is the same file (same checksum, version 2.0.2) in XeSS SDK 2.1.1, 3.0.0 and 3.0.2, while `libxess_fg.dll` and `libxell.dll` changed in each. GitHub's file listing for a tag gives each file's git checksum (SHA-1) and size without downloading it, so SSU can tell which files changed between tags.
- **Every file checked carries a vendor code signature** (Windows *Authenticode*, embedded in the DLL): DLSS 310.9.1 is signed by *NVIDIA Corporation* (DigiCert chain), the FidelityFX loader by *Advanced Micro Devices*, `libxell.dll` by *Intel Corporation*. OpenSSL 3.5 in the KDE 6.11 runtime parses these signatures, so checking them needs no extra library.
- **Sizes:** the DLSS trio is about 115 MB, XeSS about 100 MB, FidelityFX 2.x about 70 MB. Whole SDK zips are 75-275 MB each, so downloading single files is much smaller.
- **GitHub's API** allows 60 unauthenticated requests per hour. One pass needs about 2 per vendor (tag list, file listing of a new tag).
- **Community collections:** DLSS Swapper's `manifest.json` lists 113 DLSS versions (many taken from games, with MD5 checksums and its own download server); its newest equal the vendor SDKs today, and it has no FSR 4 entries. DLSS Updater uses its own GitHub repository (`Recol/DLSS-Updater-DLLs`) of files copied from the SDKs.

## Proposals (draft, for Daniel)
- **S1. Official sources are the vendors' GitHub SDK repositories** listed above, reached through GitHub's public API and raw file downloads, over HTTPS. No account or token. These *are* the vendors' official releases, they keep every past version at its tag (useful for pinning and D14), and they're what the community tools copy from anyway.
- **S2. The newest version is read from the file, not the tag.** For each tag SSU fetches the file listing once and remembers each file's checksum. A file whose checksum it has seen before has a known version. A new one is downloaded (only if S3 says it's needed) and its version read with spec 03's reader. Tags are only where to look.
- **S3. Download only what a game uses, and only the newest.** After a scan, SSU knows which catalogue names the user's games hold (spec 03). The task downloads the newest version of each of those names when it is newer than the copy in at least one game. Nothing is downloaded for a library no game has (an XeSS-free library costs no 100 MB). Older versions are fetched only when something asks for one (a pin, from the upgrade spec). Recommended by D2: no download the user waits for or pays disk space for without a use.
- **S4. Integrity and authenticity, every file, every source.** A downloaded file is kept only if all of these pass; otherwise it is deleted, the previous copy is kept, and an error is logged with the reason:
  1. **Intact:** its git checksum and size match the repository's listing (catches truncated or damaged downloads).
  2. **Authentic:** its Authenticode signature is valid over the file's contents, the signer's certificate chains to a root certificate bundled with SSU (the few roots the three vendors use), and the signer is the brand's vendor: *NVIDIA Corporation* for DLSS, *Advanced Micro Devices* for FSR, *Intel Corporation* for XeSS (the certificates' organisation names, checked on real files). An expired signing certificate is accepted when the signature carries a valid timestamp from while it was valid (normal for released DLLs; Intel's certificate on XeSS 2.0.2 expired in February 2026).
  3. **Right file:** the version resource reads. *(Built: the OriginalFilename comparison was dropped. NVIDIA's files hold a build number there, "CL 38868064", and AMD's have none. The listing's path and checksum already prove which file it is.)*
  4. **Not a development build:** only `rel/` paths are used for DLSS, and the file must not be a development build. *(Checked while building: NVIDIA's `dev/` and `rel/` files have the same description, "NVIDIA DLSS - DVS PRODUCTION", and the same version. The marker is the build folder in the file's debug record, `…\wddm_amd64_develop\…` against `…\wddm_amd64_release\…`; dev builds also contain the text "Build - NON-PRODUCTION". SSU reads the debug record.)*
  The signature check is what makes the source safe: even if a repository or download were tampered with, SSU won't keep a file the vendor didn't sign. It's done with OpenSSL from the runtime, not by running anything.
- **S5. The library store.** Verified files are kept in SSU's data folder (`~/.var/app/<app id>/data/ssu/libraries/<catalogue name>/<version>/`), with a small JSON index (version, checksum, source, tag, date). Downloads go to a temporary file and are moved in only after S4 passes, so a crash never leaves a half file in the store. Data folder, not cache, because the upgrade spec's re-apply (spec 01 item 9) needs the file again later and the desktop may clear caches.
  - **Pruning:** a version is deleted from the store when it is neither the newest nor in use by any game (installed by SSU or pinned). Keeps the store to a few hundred MB at most with no setting (D2). Backups of the games' own files are the backup spec's, not here.
- **S6. The task.** *Download newer libraries* joins *When Update All is pressed:* in Settings (ticked by default, spec 01 Settings table) and the arrow menu beside Update All (spec 04). In Update All it runs after *Scan for games* (it needs the scan's list of names) and in parallel across vendors. Network use is permission given by pressing Update All or the menu item (D13): nothing is fetched before.
- **S7. What the user sees.** The status line shows *Downloading libraries… 115 MB of 230 MB* while it runs. The game panel shows, next to each library, *Newest: 310.9.1* when a newer verified version is in the store. The Games table's *Upgrade available* status is the upgrade spec's. Log (source *Libraries*): one info line per new version found (*DLSS 310.9.1 downloaded from NVIDIA*), a warning when GitHub can't be reached or the rate limit is hit (*will retry at the next pass*), and an error, marked Important, when a file fails S4.
- **S8. What is fetched per brand.** DLSS: the three `nvngx_*` files, each on its own. XeSS: the four files, each on its own. FSR: the SDK 2.x files (loader, upscaler, frame generation) are fetched **as a set from one tag**, because they only work together; FSR 3.1 single files (`amd_fidelityfx_dx12.dll`, `_vk.dll`) from the newest 1.1.x tag. How an FSR 3.1 game gets FSR 4 (installing the loader under the old name, as DLSS Updater does, RDNA 3/4 only) is the upgrade spec's. Not fetched: Streamline (`sl.*`), because upgrading it means replacing a set tied to the game's integration and is the upgrade spec's call; FSR 3.0 `ffx_*` files (no newer version exists); `nvngx_deepdvc.dll` (shown only).
- **S9. Failures don't block anything else.** Each vendor is fetched independently; one failing (offline, rate limit, bad file) doesn't stop the others or the scan. Timeouts: 30 s without data. A download that fails is retried from the start at the next pass (no partial resume; simple, and these files are small next to a game update).
- **S10. SSU's own data files (spec 03 R5) are deferred.** The downloaded catalogue and anti-cheat list will live in SSU's GitHub repository (Q2), each with a signature SSU checks (proposed: an Ed25519 signature file beside each, with SSU's public key built in; OpenSSL does this too). That waits until the repository is published on GitHub. Until then the built-in catalogue is used.
- **S11. Source choice in Settings (revises spec 01; Q1).** Spec 01 has an *Upscaler Library Source* dropdown per manufacturer. With S4, any source must deliver the vendor's own signed file, so a different source can only add versions the official repository doesn't have (DLSS builds that shipped in games but not in the SDK) or be faster to publish them. Today the community collections' newest versions equal the SDKs. **Agreed (Q1):** leave the dropdown out of phase 1 (W1: show only controls that work, and D2: a choice nobody has a reason to make) and design sources so another one can be added later behind the same S4 checks, if a real gap appears.

## Required behaviour
1. **Official sources.** SSU must find library versions in the vendors' repositories listed in S1, over HTTPS, without an account.
2. **Version from the file.** The version of a published file must come from its version resource (spec 03 L3), never from the tag name; a file seen before (same checksum) is not downloaded again to learn it.
3. **Only what's needed.** The task must download a library only when at least one scanned game has that catalogue name in an older version, and only the newest version, except when another spec asks for a specific one.
4. **Intact.** A downloaded file must match the size and git checksum in the repository's listing.
5. **Authentic.** A downloaded file must carry a valid Authenticode signature chaining to a bundled root, signed by the brand's vendor (S4.2). A file that fails is never kept or used.
6. **Right and production file.** The file's version must be readable, its *OriginalFilename* must match its catalogue name, and it must not be a development build (S4.3-4).
7. **Atomic store.** A file enters the store only after items 4-6 pass; an interrupted download or failed check leaves the store as it was.
8. **Pruning.** Versions neither newest nor in use must be removed from the store after each pass.
9. **FSR sets.** FSR SDK 2.x files must be fetched together from one tag; the store must record them as a set.
10. **Task and permission.** *Download newer libraries* must appear in *When Update All is pressed:* (ticked by default) and in the arrow menu, must run after the scan in Update All, and must not touch the network before the user starts it (D13).
11. **Independent failures.** A failure for one vendor must not stop another vendor or the scan; it is logged (warning for network, Important error for a failed check) and retried at the next pass.
12. **Shown.** The game panel must show the newest stored version beside each library that has a newer one; the status line shows download progress.

## Settings
| Setting | Values | Default |
|---|---|---|
| Download newer libraries (Update All) | on / off | on |
| Upscaler library source | *(not shown in phase 1, S11/Q1)* | official |

## Design notes
- `ssucore` gets a `LibrarySources` component: one `Source` per vendor (repository, paths per catalogue name, signer name), a `LibraryStore` (folder + index; the scan's saved file records are `LibraryRecords`) and a `Verifier` (checksum, Authenticode, version, development build). Network through `QNetworkAccessManager` on the task's own thread; JSON from GitHub's API.
- Index of known files per vendor: tag → path → (git checksum, size, version once known), saved so a pass only lists tags newer than the last one seen.
- Authenticode check with OpenSSL: read the PE certificate table (data directory 4), take the PKCS#7 `SignedData`, compute the Authenticode image hash (the file minus the checksum field, the certificate table entry and the certificate data) and compare it with the signed digest, then `PKCS7_verify` the signer against a store holding the bundled roots, using the timestamp's time when present. Every offset bounds-checked, as in the version reader. Unit-tested with the real files and with a copy with one byte changed, a stripped signature, and a file signed by another vendor.
- Bundled roots (`data/authenticode-roots.pem`): DigiCert Trusted Root G4 (NVIDIA's signatures; DigiCert timestamps on NVIDIA's and AMD's), DigiCert Assured ID Root CA, USERTrust RSA, and Sectigo's Public Code Signing and Public Time Stamping roots R46 (AMD's and Intel's signatures, Intel's timestamps). The two Sectigo roots aren't in the system store; they were checked to carry the same keys as their cross-certificates from USERTrust. The system store is never used.
- Tests use recorded API responses and small local files (`tests/fixtures/`), never the network; one by-hand check runs against GitHub.

## Verification
1. Automated: with recorded GitHub responses, the newest version per catalogue name is found from file versions, not tags (the XeSS 2.0.2-in-3.0.2 case); a file whose checksum is known isn't downloaded again (items 1, 2).
2. Automated: given a scan with DLSS 310.6 and XeSS but no FSR, only DLSS and XeSS files newer than the game's are downloaded (item 3).
3. Automated: a truncated file, a changed byte, a stripped signature, a file signed by the wrong vendor, a renamed file and a DLSS `dev/` build are each rejected, logged, and leave the store unchanged (items 4-7).
4. Automated: pruning keeps the newest and in-use versions and removes the rest (item 8); FSR 2.x files are stored as one set from one tag (item 9).
5. Automated: no network request happens before the task runs; a failing vendor doesn't stop the others (items 10, 11). Run under sanitizers.
6. By hand (Daniel's machine): Update All downloads only what his games need, the panel shows *Newest* versions, the Log reads clearly, the store's files match GitHub's checksums and their signatures are NVIDIA/AMD/Intel's, and no game folder changed (items 3, 10, 12).

## Build notes (2026-10-06)
- **Code:** `Authenticode` (the signature check), `LibraryStore` (store and index; the scan's saved file records were renamed `LibraryRecords`), `LibrarySources` (sources, the checks, the pass), the app's `LibraryController`, and `ssu-scan --download <dir>` to run a pass from the command line.
- **Requests:** one per vendor per pass once the tags are known (a conditional request, which GitHub doesn't count when nothing changed), plus one listing per new tag. The first real pass made 7.
- **One-time reads:** a file whose version isn't known yet is downloaded once to read it (item 2) and kept only if it improves on a game's copy. In the first real pass, XeSS's DirectX 11 and XeLL files were read and dropped this way; they're never downloaded again.
- **Timestamps:** OpenSSL's own timestamp check rejects Sectigo's tokens over an optional certificate-ID attribute ("ess cert id not found"). SSU checks the token's signature, its signer's chain to a bundled root for timestamping at the time it signed, and that it covers this signature.
- **Found on Daniel's machine:** Enshrouded's `nvngx_dlss.dll` and Darktide's `nvngx_dlssg.dll` are byte for byte NVIDIA's `dev/` builds of 310.9.1 (watermark in game). Enshrouded has a DLSS Updater backup beside it, so DLSS Updater put the file there. Same version as the release build, so S3 downloads nothing for them. **Proposal for the upgrade spec (open):** flag development builds in games and replace them with the release build of the same version.

## Answers (Daniel, round 1, 2026-10-06)
1. **Q1:** agreed. No source dropdown in phase 1; official sources only, others later behind the same checks if a real gap appears (S11). Supersedes spec 01's *Upscaler Library Source* setting for now; recorded as D15.
2. **Q2:** SSU will be published on GitHub. The catalogue and anti-cheat list will be served from its repository (S10).
3. **Q3:** download only when a game needs it (S3).
4. **Q4:** agreed. Streamline is not fetched here; the upgrade spec decides whether to upgrade it (S8).

## Open questions
None. S1-S11 approved by Daniel (2026-10-06).
