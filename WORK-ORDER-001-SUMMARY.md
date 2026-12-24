# MokiStudio-9 Work Order No. 001

## Run on Windows

1. Extract the ZIP and open `MokiStudio-9/build/windows/MokiStudio-9.exe`.
2. For the acoustic kits, copy the included `DRUMKITS` folder to `Documents\Moki Studio\DRUMKITS` if it is absent. Use **Drums** and right-click the style name to choose a kit.
3. Open `MokiStudio-9_User_Manual.docx` for the loading steps and Windows headphone troubleshooting.

## Changes

- **Load Individual Tracks** (shown as **Load Tracks** in a narrow window) opens the multi-file picker. **Ctrl+Shift+I** is the shortcut. Click, Shift+click, Ctrl+click and Ctrl+A select rows. The picker highlights selected audio and shows the count.
- The loader places files at the start of the song in ascending empty-track order, sorting numbers within each filename numerically. Track names use the filename as space permits.
- A capacity check counts empty slots out of 32 before any audio is read. Cancellation or a read failure discards the batch. **Ctrl+Z** undoes a completed batch, and **Ctrl+Y** restores it.
- The existing **Import** command (**Ctrl+I**) still imports into a chosen track at the cursor.
- Built from **MOKI64-0.34.1-Studio-0.34.2-Acoustic-Drums(1).zip**. The original archive was kept intact. The new application title and executable filename are distinct. Existing Windows projects remain in the shared `Documents\Moki Studio\STUDIO` folder.

## Rebuild

- On Linux, run `bash build-windows.sh` to cross-compile with MinGW-w64. The script builds `build/windows/MokiStudio-9.exe` and stages a copy in `~/MokiStudio-9 for Windows`. Set `MOKI_STUDIO_WINDOWS_OUT` to choose a different staging directory.
- For the MOKI64 build, run `bash build.sh`. See the original README for dependencies and `bash run.sh` for launching the built VM.
- See `WORK-ORDER-001-TEST-RESULTS.md` for completed checks, computer-specific checks and limitations.
