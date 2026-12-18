#!/usr/bin/env bash
set -euo pipefail
out="$PWD/dist/VICE-PETdisk-MAX-win64"
mkdir -p "$out"
cp vice/src/xpet.exe "$out/"
strip "$out/xpet.exe"
# Include the existing VICE resource tree and license notices.
cp -a vice/data/{PET,DRIVES,PRINTER,hotkeys,joymaps} "$out/"
find "$out" -name 'Makefile*' -delete
cp vice/{COPYING,NEWS,README} "$out/"
# Recursively resolve imported DLLs against the MSYS2 UCRT64 runtime.
for pass in {1..12}; do
    changed=0
    while IFS= read -r dll; do
        if [[ -f "$MINGW_PREFIX/bin/$dll" && ! -f "$out/$dll" ]]; then
            cp "$MINGW_PREFIX/bin/$dll" "$out/"
            changed=1
        fi
    done < <(objdump -p "$out"/*.exe "$out"/*.dll 2>/dev/null | awk '/DLL Name:/ {print $3}' | sort -u)
    [[ "$changed" == 1 ]] || break
done
# SDL2 compatibility implementation can load SDL3 dynamically.
if [[ -f "$MINGW_PREFIX/bin/SDL3.dll" ]]; then
    cp "$MINGW_PREFIX/bin/SDL3.dll" "$out/"
fi
printf 'commit=%s\nref=%s\nbuilt=%s\n' "$(git rev-parse HEAD)" "$(git branch --show-current)" "$(date -u +%FT%TZ)" > "$out/BUILD.txt"
printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -model 4032\r\n' > "$out/PET4032.bat"
printf 'Extract the entire ZIP. Double-click PET4032.bat to boot a 4032.\nSource: https://github.com/oodler577/vice-petdisk-max/tree/%s\n' "$(git rev-parse HEAD)" > "$out/README.txt"
# Include license files shipped by runtime packages.
mkdir -p "$out/runtime-licenses"
if [[ -d "$MINGW_PREFIX/share/licenses" ]]; then
    cp -a "$MINGW_PREFIX/share/licenses/." "$out/runtime-licenses/"
fi
(cd "$out"; find . -type f ! -name SHA256SUMS.txt -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS.txt)
