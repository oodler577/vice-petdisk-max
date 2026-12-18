# VICE PETdisk MAX experiment

This branch adds two opt-in network disk backends to the VICE PET emulator.
It does not modify Commodore ROMs or PETSGI's CGI interface.

## Windows — start here

Download the portable x64 ZIP from a successful
[PET Windows x64 CI run](https://github.com/oodler577/vice-petdisk-max/actions).
Extract the entire archive to a writable folder.

| Launcher | What runs |
| --- | --- |
| PET4032.bat | Ordinary PET 4032, no network disk |
| PETSGI-FIRMWARE.bat | Original PETdisk MAX v2 firmware logic, PETSGI network disk from PETDISK.CFG |
| BITFIXER-FIRMWARE.bat | Same firmware, original Bitfixer reference server |
| PETSGI.bat | Standalone protocol compatibility bridge (conference fallback) |
| BITFIXER.bat | Standalone bridge, original Bitfixer reference server |

The firmware launchers are present only in builds containing the firmware
backend. Double-click PETSGI-FIRMWARE.bat. At the BASIC prompt use:

    LOAD"$",10
    LIST
    LOAD"HELLO",10
    RUN
    LOAD"NOW",10
    RUN
    LOAD"PCCDEMO",10
    RUN

Use extensionless names, just like the original firmware. The directory
displays PETDISK MAX V2.0 and BUILD 2479B4C.

The bundled PETDISK.CFG is the normal host/path syntax:

    10,89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi

The host configuration loader accepts firmware CSV syntax including quoted
values and CRLF line endings. It ignores SSID/password and SD0/SD1 entries
rather than logging credentials or emulating the physical SD card.
It maps network drives 8–11 using the computer's own network.
Do not include http:// in the configuration values.

Direct command line, for example:

    xpet.exe -default -model 4032 -directory "." -petdiskmaxcfg PETDISK.CFG
    xpet.exe -default -model 4032 -directory "." -petdiskmaxfw10 http://bitfixer.com/pd/petdisk.php

The older independent HTTP bridge remains selectable via -petdiskmax10.
Each backend also supports unit options ending in 8, 9, and 11.

## What is original firmware?

The user's reported physical PETdisk MAX is V2.0 (original ESP32), firmware
commit 2479b4c96d26d568a28625613cfa2bce30139895, original project:
https://github.com/bitfixer/petdisk-max .

The pinned GPLv3 firmware sources were imported in a separate, pristine
commit. The host port compiles the original PETdisk::loop() command state
machine, filename processing, directory generation, NetworkDataSource
and Settings. VICE's virtual disk adapter feeds synthetic LISTEN, LOAD,
UNLISTEN, TALK and READ transactions with ATN/EOI markers to that code.
The original firmware returns its own directory and file bytes to VICE.
Configuration uses the firmware's CSV line parser with bounded buffers.

See vice/src/fsdevice/petdisk-firmware/UPSTREAM.txt, LICENSE and git history.

Host replacements: the ESP32 GPIO/IEEE electrical handshake is a byte-level
adapter, Wi-Fi and HTTP hardware are replaced with host libcurl, EEPROM
reads use in-memory values, and ESP32 startup, firmware flashing, FAT32
and SD-card hardware are not run. This is a **native firmware-source port**,
not a virtual ESP32 running an unmodified firmware binary.

The host port bounds filename, endpoint, response, page and total transfer
sizes, validates exact exclusive-end file ranges, and corrects the pinned
firmware's last-block +1 and failed-range handling. A const-correctness
fix allows host C++ compilation. A dormant D64 filename copy is bounded
to its 16-byte field. Original license notices are retained; the combined
firmware-backed build is distributed under GPLv3-compatible terms.

## Scope and constraints

The firmware backend is opt-in and plain HTTP only. The standard launcher is read-only LOAD ($ and
standalone PRGs). It currently supports network devices 8–11, names up
to 16 characters subject to the pinned firmware's escaped-name buffer,
host/path values up to 63 characters in PETDISK.CFG, at most 250
directory entries, and a host limit of 64 KiB per file. The PET 4032 has
only 31,743 bytes free at BASIC startup. No support is claimed for OPEN,
SAVE, remote D64 mounting, subdirectory operations, SD images, or
physical IEEE timing. Host firmware state is initialized per LOAD.

The older independent compatibility bridge also uses a 64 KiB host cap
and supports HTTP(S) using host libcurl; HTTPS remains untested and is not
evidence that the physical firmware supports encrypted transport.

## Reproducible tests

Linux build (from vice/; install normal VICE SDL2 dependencies, libcurl,
xa65, bison, flex, automake, texinfo):

    ./autogen.sh
    ./configure --enable-sdl2ui --disable-arch --disable-pdf-docs --with-libcurl --without-pulse --without-alsa
    make -C src -j4 xpet-program

From repository root, after compilation:

    c++ -std=c++11 -Ivice/src/fsdevice ci/petdisk-fw-probe.cpp vice/src/fsdevice/libfsdevice.a -lcurl -o /tmp/petdisk-fw-probe
    python3 ci/test-petdisk-firmware.py /tmp/petdisk-fw-probe

The local fixture asserts directory paging and the original header/build ID,
exact byte-for-byte 1,305-byte PRG delivery over three requested ranges,
escaped spaces, missing files, truncated range responses and bounded names.
Windows CI also runs this test against the Windows-built firmware object.

Live tests on DC VM Linux xpet used the actual PET 4032 ROMs:
- PETSGI directory LIST with original V2.0 header and build identifier
- HELLO (showed HELLO FROM PETSGI! and GENERATED BY PERL)
- PCCDEMO, three ranges, executed the menu
- Bitfixer's HELLO, using the public reference server
- PETDISK.CFG network mapping and NOW timestamp

Windows target build and user runtime verification are distinct. Physical
PET hardware is not verified; do not describe these results as a hardware
test. The independent protocol-only bridge is retained for emergencies.

## Experimental sequential writes (beta.2)

The default remains read-only. With a firmware network device configured,
-petdiskmaxwrite9 explicitly enables sequential writes on unit 9 (similarly
for units 8, 10, and 11). Only secondary addresses 2–14 and simple names
with ,S,W or ,W are accepted. OPEN/PRINT#/CLOSE is buffered to a bounded
64 KiB host transaction and fed through the original firmware with 512-byte
base64 PUT blocks. A failed HTTP response stops subsequent PUTs. General SAVE,
command-channel writes and SD writes remain unsupported. Use
PETSGI-SANTA-WRITE.bat and PETDISK-WRITE.CFG for the writable PET Santa demo;
the older launchers and endpoints remain unchanged.

The Linux BASIC ROM test and HTTP fixture verified the native request path.
Physical PETdisk MAX and interactive Windows acceptance are separate.
