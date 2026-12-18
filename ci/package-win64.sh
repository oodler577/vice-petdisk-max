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
# SDL2 compatibility implementation can load SDL3 dynamically.
if [[ -f "$MINGW_PREFIX/bin/SDL3.dll" ]]; then
    cp "$MINGW_PREFIX/bin/SDL3.dll" "$out/"
fi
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
printf 'commit=%s\nref=%s\nbuilt=%s\n' "$(git rev-parse HEAD)" "$(git branch --show-current)" "$(date -u +%FT%TZ)" > "$out/BUILD.txt"
printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "."\r\n' > "$out/PET4032.bat"
printf 'Extract the entire ZIP. Double-click PET4032.bat to boot a 4032.\nSource: https://github.com/oodler577/vice-petdisk-max/tree/%s\n' "$(git rev-parse HEAD)" > "$out/README.txt"
if [[ -f README-PETDISK-MAX.md ]]; then
    cp README-PETDISK-MAX.md "$out/"
    if [[ -f vice/src/fsdevice/petdisk-firmware/UPSTREAM.txt ]]; then
        mkdir -p "$out/petdisk-firmware"
        printf '10,89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi\r\n' > "$out/PETDISK.CFG"
        cp vice/src/fsdevice/petdisk-firmware/{LICENSE,UPSTREAM.txt} "$out/petdisk-firmware/"
        printf '8,SD0\r\n9,89.40.31.51/cgi-bin/pet40/petdisk-max/santa-write.cgi\r\n10,89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi\r\n11,89.40.31.51/cgi-bin/pet40/petdisk-max/pilot.cgi\r\nssid,YOUR_WIFI_NETWORK\r\npassword,YOUR_WIFI_PASSWORD\r\n' > "$out/PETDISK-WRITE.CFG"
        printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "." -logfile PETSGI-SANTA-WRITE.log -petdiskmaxcfg PETDISK-WRITE.CFG -petdiskmaxwrite9\r\n' > "$out/PETSGI-SANTA-WRITE.bat"
        printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "." -logfile PETSGI-FIRMWARE.log -petdiskmaxcfg PETDISK.CFG\r\n' > "$out/PETSGI-FIRMWARE.bat"
        printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "." -logfile BITFIXER-FIRMWARE.log -petdiskmaxfw10 http://bitfixer.com/pd/petdisk.php\r\n' > "$out/BITFIXER-FIRMWARE.bat"
    fi

    printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "." -petdiskmax10 http://89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi\r\n' > "$out/PETSGI.bat"
    printf '@echo off\r\ncd /d "%%~dp0"\r\nstart "" xpet.exe -default -model 4032 -directory "." -petdiskmax10 http://bitfixer.com/pd/petdisk.php\r\n' > "$out/BITFIXER.bat"
fi
# Include license files shipped by runtime packages.
mkdir -p "$out/runtime-licenses"
if [[ -d "$MINGW_PREFIX/share/licenses" ]]; then
    cp -a "$MINGW_PREFIX/share/licenses/." "$out/runtime-licenses/"
fi
(cd "$out"; find . -type f ! -name SHA256SUMS.txt -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS.txt)
