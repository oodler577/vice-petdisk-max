# VICE PETdisk MAX experiment

This branch extends the VICE PET emulator, without modifying its Commodore ROMs.
The initial **protocol-only bridge** is a read-only VICE virtual IEEE-488 device
that independently implements the PETdisk MAX HTTP protocol. It does **not**
execute the PETdisk MAX firmware.

## Windows

Download the portable x64 ZIP from this branch's successful GitHub Actions
builds. Extract the entire ZIP, then double-click PET4032.bat for a normal PET,
PETSGI.bat for the demonstration, or BITFIXER.bat for the original reference server.

The demonstration uses device 10. At the BASIC prompt (on a 4032):

    LOAD"$",10
    LIST
    LOAD"HELLO",10
    RUN
    LOAD"NOW",10
    RUN
    LOAD"PCCDEMO",10
    RUN

The default PETSGI server is
http://89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi .
Use a different endpoint by starting xpet.exe with:

    xpet.exe -default -model 4032 -petdiskmax10 http://bitfixer.com/pd/petdisk.php

The bridge accepts devices 8–11; the other drives keep their normal behavior.
It requests directory pages, a decimal file length, and exclusive-end 512-byte
HTTP ranges. Host limit 64 KiB per file (the 4032's BASIC RAM is much smaller).
No SAVE, writable command channel, D64 mounting, or physical-device timing is
implemented in this bridge. HTTPS URLs may be accepted by the host libcurl but
have not been tested. Windows runtime verification is pending.

## Evidence

Linux xpet was built on the DC VM and the running PET successfully fetched and
executed HELLO from the deployed Perl CGI. The directory, NOW, PCCDEMO, and
original Bitfixer HELLO requests returned HTTP 200 in separate emulator runs.
The PCCDEMO response crossed two 512-byte block boundaries.

## Firmware-backed work

The user's physical PETdisk MAX is V2.0 (original ESP32), reported firmware
commit 2479b4c96d26d568a28625613cfa2bce30139895.
The next separate backend will reuse the original firmware source from
https://github.com/bitfixer/petdisk-max at that revision, with host-only
hardware adapters. That is not the same thing as running the original ESP32
binary or reproducing electrical timing. No hardware verification is claimed.
