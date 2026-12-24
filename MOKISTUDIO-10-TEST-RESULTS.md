# MokiStudio-10 test results

## Host checks

- The Studio regression checks passed. They cover recording and playback with simulated audio, multiple-file loading, editing and undo, project save and reopen, WAV import and export, panning, acoustic drums, pitch correction, effects, mastering, and AC’97. The host test passed 237 checks and the Studio GUI test passed 3,452 checks. Leak detection was disabled because this environment runs the tests under a tracer.
- The version 10 drum workflow check uses Big Rusty and Country two-step. It saves an eight-bar drum project, exports a stereo WAV, reopens a vocal project, imports the drums as a mono track, and confirms that the vocal is intact.
- The Word manual was rendered and reviewed. The original MokiStudio-9 archive was retained.

## Checks requiring a build or hardware

- The Windows build script is included. Windows cross-compilation was blocked by the missing MinGW-w64 compiler and unavailable sudo. Native Windows launch, audio drivers, the Scarlett 2i2’s two inputs and physical headphone panning remain unverified.
- The MOKI64 build was blocked by missing xorriso. The resulting boot image, QEMU playback, recording and exchange-drive access remain unverified.
