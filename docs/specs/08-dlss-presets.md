# 08 DLSS presets

**Status:** 📝 Draft (2026-10-12): problem and options only, nothing agreed. Waiting for Daniel's test of presets on Oblivion Remastered through launch options.
**Depends on:** spec 01 item 5 and its game panel's *DLSS preset* line (left undecided); spec 07 U3a; D2, D7, D17 (SSU writes no launch options).

## Problem
A newer DLSS file doesn't change the preset (model) a game asks for. Games built on older DLSS SDKs keep asking for the old CNN presets, which smear thin moving detail such as grass, even with DLSS 310.x swapped in. Daniel's case: Oblivion Remastered (shipped DLSS 3.7.20, now 310.9.1 from DLSS Updater) is sharp but smears along grass edges and in dark areas. Dark-area smear may instead be Unreal's Lumen lighting, which no preset fixes.

The preset is set through DXVK-NVAPI driver-setting overrides in launch options, e.g. `DXVK_NVAPI_DRS_NGX_DLSS_SR_OVERRIDE=on DXVK_NVAPI_DRS_NGX_DLSS_SR_OVERRIDE_RENDER_PRESET_SELECTION=render_preset_k %command%` (Daniel already uses these on Assassin's Creed Black Flag Resynced). They work on Valve's Proton.

## Options (draft, for Daniel)
- **A. SSU writes the launch option.** Fully automatic, but reverses part of D17: Steam must be closed for the edit to stick, and the user's own options must be kept.
- **B. SSU shows the line to paste, with a Copy button.** One manual step; D17 unchanged.
- **C. SSU picks a preset itself** (e.g. the newest transformer preset for games asking for old ones), with a per-game selector as the override (D7). Best for D2, but needs A or B underneath.

Lean (not agreed): C on top of A. Decide after Daniel's test shows whether presets help (try K and M against no override; `DXVK_NVAPI_SET_NGX_DEBUG_OPTIONS=DLSSIndicator=1024` shows the preset in use).

## Open questions
1. Do presets fix the grass smear on Oblivion Remastered (Daniel's test)?
2. A, B or C (with A or B)?
