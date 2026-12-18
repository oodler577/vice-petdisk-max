# Checkpoint — 2026-12-18

DC VM repository: /root/projects/vice-petdisk-max, branch petdisk-max.
Original source reference: /root/projects/petdisk-max-2479b4c (detached).
PETSGI endpoint: http://89.40.31.51/cgi-bin/pet40/petdisk-max/conference.cgi.
Physical PET 4032 was unstable; do not conflate emulator with hardware tests.

- 866b80c: pristine Windows baseline CI after line-ending fix.
- b350f03: independent read-only HTTP bridge, PETSGI/Bitfixer launchers.
- 1140e2c: pristine GPLv3 subset of actual PETdisk MAX V2 firmware.
- Subsequent host-port commit: original firmware loop and network source,
  bounded host GPIO/HTTP/EEPROM adapters, config CSV line parser, CI fixture.
  Original hardware-specific boot is not executed.

DC local evidence: /tmp/petdisk-proof/fw*.{png,log}; screenshot images are
copied into docs/evidence below. Deterministic probe passed on Linux; Linux
ROM execution verified. Do not claim Windows execution until the CI probe
and human Windows emulator run have passed. Actual firmware binary and
physical SD/WiFi/GPIO remain outside this native-source port.

If Windows CI fails, inspect GitHub job logs; use exact artifact from
successful job, not a guessed link. Preserve the fallback and baseline
versions; use explicit git add paths (local VICE build writes many files).

## Windows CI checkpoint
- Baseline: successful artifact https://github.com/oodler577/vice-petdisk-max/actions/runs/50258691647/artifacts/17210862519 (source 866b80c).
- Protocol-only fallback: run https://github.com/oodler577/vice-petdisk-max/actions/runs/50259771557 (b350f03).
- Firmware-backed: run https://github.com/oodler577/vice-petdisk-max/actions/runs/50261977538 (3e6fb43, corrected targeted build). It uses the same Linux-verified source as 0e8a1b3 and stricter tests from 239f73f. Earlier run 50261334279 may lack the clean-build linenoise-ng prerequisite. Clean Linux xpet link, fixture, and live HELLO all passed with the prerequisite.
- Wiki updated: https://github.com/oodler577/p5-PETSGI/wiki/Conference-Disk
