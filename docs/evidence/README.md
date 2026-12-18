# Firmware-backed Linux PET evidence
Original 2479b4c state machine, actual VICE 4032 ROMs. Screenshots captured from the emulator on the DC VM on 2026-12-18.

Additional validation on Linux: repeated LOAD "$" and two LOAD "NOW"
transactions in one emulated PET produced two fresh length/range requests.
The same pinned firmware also listed the original Bitfixer reference server.
The deterministic host probe passed ASan and UBSan with abort-on-error,
including negative cases. See /tmp/petdisk-proof on the DC VM for logs.
