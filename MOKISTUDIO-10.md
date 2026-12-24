# MokiStudio-10 source baseline

MokiStudio-10 starts from the complete MokiStudio-9 source. This release updates the Studio display name and documents how to create, save, export and import acoustic drum accompaniment using the existing controls. It retains the acoustic kits, multiple-file loading, recording and playback, and the existing project format.

Open **MokiStudio-10_User_Manual.docx** and go to **Put a country drum part on an audio track** for the worked eight-bar example. The editable drum settings stay in the drum project. Mix down produces a stereo WAV. Import converts it to a mono Studio track.

## Build on Linux Mint

Extract the ZIP into a separate folder and open a terminal inside `MokiStudio-10`.

- **Windows x64** — Run `bash build-windows.sh`. The script uses MinGW-w64 and builds `build/windows/MokiStudio-10.exe`. It also copies the executable and acoustic drum kits into `~/MokiStudio-10 for Windows`. This archive contains source and build scripts.
- **MOKI64 in QEMU** — Run `bash setup.sh` if the build dependencies are missing. Run `bash build.sh`, then `bash run.sh`. Choose Moki Studio in the guest Start menu.
- **Host regression tests** — Run `bash test-studio.sh`.

The version 9 work-order reports in this archive describe the history of the base release. See **MOKISTUDIO-10-TEST-RESULTS.md** for version 10 checks.
