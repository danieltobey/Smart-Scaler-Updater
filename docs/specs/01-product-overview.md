# 01 Product overview

**Status:** 📝 Draft (2026-10-05). **Outline only: not designed yet, not buildable.** Sections are to be filled in together with Daniel; the questions below are prompts, not answers.

## Problem
Games ship with the version of DLSS (and FSR, XeSS, …) that existed when they were built. Newer versions of these libraries often look better or fix artifacts, but games rarely update them. Swapping the library by hand means finding each game's install folder, identifying the right DLL, downloading a trusted newer version, backing up and replacing it, and remembering to redo it after the game updates.

SSU automates that across all the games installed on the system.

## Users and platforms
- Who is SSU for?
- Which platforms: Linux (Steam/Proton, Lutris, Heroic…), Windows, or both? Is the Steam Deck / Bazzite gaming mode a target?

## Scope
- Which upscalers, and which of their components (e.g. DLSS Super Resolution, Frame Generation, Ray Reconstruction; FSR; XeSS)?
- Which game libraries/launchers are discovered automatically? Manual add?
- Swap libraries only, or also driver-level/preset overrides (e.g. DLSS presets, render-preset selection)?
- Out of scope (e.g. games with anti-cheat that rejects modified files?)

## Required behaviour (themes to turn into numbered items)
- Discover installed games and the upscaler libraries each one contains, with versions.
- Obtain newer library versions from a trusted source.
- Back up, replace, and restore; survive or detect game updates that revert the swap.
- Safety: anti-cheat/online games, signature checks, never leave a game broken.
- Interface: GUI, CLI, or both.

## Likely follow-on specs
Game discovery · Library detection and versioning · Library sources and integrity · Backup and restore · Update/apply flow · User interface · Settings.

## Open questions
1. Platforms (see above).
2. Where upscaler libraries come from, and licensing of redistributing them.
3. Implementation language and UI toolkit (decision for `docs/decisions.md`).
4. Relationship to existing tools (e.g. DLSS Swapper on Windows): what should SSU do differently?
