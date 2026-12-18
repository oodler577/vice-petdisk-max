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
