# MokiStudio-9 test results

## Completed in the build environment

| Check | Result |
| --- | --- |
| Windows x64 build | MinGW-w64 GCC 14.2 compiled and linked `MokiStudio-9.exe`. The packaged file was verified as a Windows x64 GUI executable. |
| MOKI64 build | `bash build.sh` compiled and linked the kernel and generated the boot ISO. |
| Mouse and keyboard selection | Passed the host test through the app's input entry points. It checked single-click, Shift-click, Ctrl-click with selection and deselection, Ctrl+A, the selected count and the rendered highlight. |
| Batch loading | Passed for one file, nonconsecutive files, all 32 files and numeric sorting from Part 1 through Part 32. Sample values and track names were checked against the source files. |
| Capacity and recorded tracks | Passed. The loader refused 32 files when 29 slots were available. Successful imports skipped occupied tracks and preserved recorded samples. |
| Progress, cancel and failure recovery | Passed. The host test checked progress after the first staged file, then canceled and confirmed no changes to the saved song. A truncated WAV after a valid file canceled the batch and released the staged audio. |
| Batch undo and redo | Passed for imported samples, names and the number of tracks shown. |
| Imported playback and stereo pan | Passed. A soloed, hard-left imported track reached the simulated left output with silence on the right. The Studio engine also passed its existing left and right pan tests. |
| Existing Studio functions | Host and engine tests exercised simulated recording, playback, legacy WAV import and compressed-decoder integration, save and reopen, and WAV export. Existing tests passed for acoustic kits and patterns, audio effects, mastering, pitch, punch-in, spectrum, editing and AC'97 stereo handling. The supplied Big Rusty and DRS Kit sample files loaded in the host test. |
| Packaging | The ZIP was checked for integrity and for the executable, source, build scripts, manual, drum samples and reports. |

## Checks on the Windows computer

- Launch the EXE on Windows. The automated host tests run the shared Studio UI, file handling and audio code with simulated devices. The Win32 executable was cross-compiled and inspected here. Its native Windows window and driver paths still need a launch check.
- Load representative files from the drive you use. Press Space and listen to the tracks. For MP3, M4A, AAC, WMA and FLAC, test the codecs installed on that computer.
- Record a short take with your own input device and check hard-left and hard-right panning in headphones. If stereo panning does not work through headphones connected directly to a Windows computer, open Settings → Accessibility → Audio and make sure Mono Audio is turned OFF.
- For MOKI64 use, boot the new build under your QEMU setup and verify your audio and exchange drive. This build was compiled here without a guest boot or hardware test.

## Known limits

- Batch files start at frame zero and use the existing mono track format. The master output is stereo.
- The batch uses the existing ten-minute per-track limit and available audio memory. Track names can hold 23 bytes. The picker has a 1,000-entry display limit, and its existing folder path fields have length limits. Use a shorter folder path or filename if the picker cannot list or open a file.
- Progress advances per file. If a file is slow to read or decode, a click on Cancel or a press of Esc may take effect after the current file finishes. Until the batch completes, cancellation discards all of its staged audio.
