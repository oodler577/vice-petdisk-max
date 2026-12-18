# VICE + PETdisk MAX V2.0 — 0.1.0-beta.1

Experimental Windows x64 portable build of VICE with a native host port of
Bitfixer's open-source PETdisk MAX V2 firmware (reported hardware firmware
revision 2479b4c). Intended for PETSGI application development and demonstrations.

## Getting started

1. Download and extract the entire VICE-PETdisk-MAX-win64.zip to a writable folder.
2. Double-click PETSGI-FIRMWARE.bat. It boots a PET 4032 with its ordinary Commodore BASIC 4 ROMs and reads PETDISK.CFG.
3. At READY, type LOAD"$",10 and LIST. The directory identifies PETDISK MAX V2.0 / BUILD 2479B4C.
4. Type LOAD"HELLO",10 and RUN. Try NOW and PCCDEMO next.
5. BITFIXER-FIRMWARE.bat uses Bitfixer's original public reference server. PET4032.bat starts an ordinary PET without networking. PETSGI.bat and BITFIXER.bat select the independent protocol-only fallback.

The supplied PETDISK.CFG maps drive 10:

    10,89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi

Use host/path syntax, not http://, in the configuration file. The
emulator uses the host's network; physical Wi-Fi credentials are ignored.

## What is original?

The original firmware disk command state machine, directory generator,
filename handling, Settings and NetworkDataSource code are compiled
from pinned upstream commit 2479b4c96d26d568a28625613cfa2bce30139895.
The host replaces ESP32 startup, GPIO/IEEE-488 electrical handshaking,
Wi-Fi/HTTP hardware and EEPROM with VICE byte-level transactions,
libcurl and in-memory settings. It does not execute the ESP32 binary.

## Tested and limitations

- Linux VICE PET 4032 loaded and ran the live PETSGI HELLO and PCCDEMO, dynamically fetched NOW, listed the original Bitfixer server, used PETDISK.CFG, and repeated independent loads in one session.
- Windows CI compiled xpet and passed deterministic firmware tests including directory pagination, exact 1,305-byte PRG transfer, URL-escaped filenames, missing resources and truncated transfers.
- Windows graphical runtime and physical PET hardware verification are pending.
- Read-only network LOAD of directories and standalone PRGs, plain HTTP, device numbers 8–11.
- No SAVE, OPEN/PRINT# writes, remote D64 mounting, SD-card hardware, or cycle-accurate ESP32/IEEE electrical emulation yet.
- PET hardware RAM limits still apply.

The bundle includes VICE notices, PETdisk MAX GPLv3 license and runtime
licenses. Source and precise build: https://github.com/oodler577/vice-petdisk-max/tree/3e6fb438affe5edb20cc1ca694b38ff83a324713 .
Original firmware: https://github.com/bitfixer/petdisk-max .
PETSGI: https://github.com/oodler577/p5-PETSGI .
