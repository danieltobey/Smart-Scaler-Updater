#!/bin/sh
# Copies a few real upscaler DLLs from the local Steam library into
# tests/fixtures/real-dlls/ (git-ignored: vendor files, ~170 MB) for the
# version reader test. Read-only on the games; the copies are what tests use.
set -e
cd "$(dirname "$0")"
common=${1:-$HOME/.local/share/Steam/steamapps/common}
out=fixtures/real-dlls
mkdir -p "$out"
while IFS='|' read -r name game file; do
    [ -z "$name" ] && continue
    src="$common/$game/$file"
    if [ -f "$src" ]; then cp --no-preserve=mode "$src" "$out/$name"; else echo "missing: $src" >&2; fi
done <<'LIST'
dlss-310.9.1.dll|Enshrouded|nvngx_dlss.dll
dlssg-darktide.dll|Warhammer 40,000 DARKTIDE|binaries/nvngx_dlssg.dll
sl.interposer-darktide.dll|Warhammer 40,000 DARKTIDE|binaries/sl.interposer.dll
fsr4-acbf.dll|Assassin's Creed Black Flag Resynced|amd_fidelityfx_upscaler_dx12.dll
fsr31-cyberpunk.dll|Cyberpunk 2077|bin/x64/amd_fidelityfx_dx12.dll
ffx-fsr3-cyberpunk.dll|Cyberpunk 2077|bin/x64/ffx_fsr3_x64.dll
xess-acbf.dll|Assassin's Creed Black Flag Resynced|libxess.dll
LIST
ls -l "$out"
