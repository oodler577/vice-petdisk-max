# Experimental sequential PETdisk MAX writes

Extract the entire Windows x64 ZIP and run PETSGI-SANTA-WRITE.bat.
At BASIC READY use LOAD"SANTA",9 and RUN. A adds a child, E edits, C checks.
The separate PETDISK-WRITE.CFG uses the writable Santa endpoint while the
normal firmware launcher remains read-only. Wi-Fi credentials are ignored.

Opt-in -petdiskmaxwrite9 enables native sequential OPEN/PRINT#/CLOSE on
firmware unit 9. No general SAVE support, command-channel writes, SD writes
or physical PET hardware verification is claimed. The host port uses the
original pinned firmware's buffering, request naming and base64 HTTP PUT
protocol, with a host correction for treating UNLISTEN only as an ATN command.
The host checks HTTP response status and does not submit a second block after
failure. Linux ROM and local CGI/SQLite add-and-receipt were tested; Windows
CI runs the firmware fixture, not an interactive Windows acceptance test.
