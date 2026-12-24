# Mouse Pointer Work Order 03

Source baseline: MOKIE64-0.12.3-File-Manager(2).zip. Internal version: 0.12.3-file-manager.
Baseline ZIP SHA-256: 19d05917a7acd4d7d9c440c5cc34e2fd1c689c2bb41ba9c3ffe71ac9a13ef17a.

The new white arrow has a dark outline, a compact angled base without a separate stem, and a top-left hotspot. The shared desktop and console bitmap increased from 12 × 18 to 14 × 20 pixels. Mouse event handling and File Manager rendering and operations are unchanged.

The production kernel compiled and linked using the project build flags. The desktop cursor restoration test passed at all 3,072 positions including the clipped right and bottom edges, with ASan and UBSan active. Leak detection was disabled because this environment cannot run LeakSanitizer. The File Manager drawing code and its icon renderer were preserved. Its gold folder, green program, blue document and gray generic file icons remain in the source.

ISO creation and interactive boot and click checks remain unverified because xorriso and QEMU are unavailable here. Cursor size was chosen relative to the previous MOKIE64 bitmap. Comparison on screen with Linux Mint is pending. This ZIP contains the buildable project and disk templates. The old desktop build is omitted so the launcher rebuilds before starting.

Run `bash run.sh` from the extracted folder. If dependencies are missing, run `bash setup.sh` first.
