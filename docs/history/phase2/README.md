# MOKIE 64 — Version 0.2.0 — Phase 2

A standalone x86-64 UEFI kernel with a keyboard-driven shell. This builds on the tested Phase One source. It does not read or write Joe OS disks.

## Start

1. Extract the ZIP into its own folder.
2. Open the `JoeOS64` folder in a terminal.
3. Run `./run.sh`.

You should see **MOKIE 64**, **Version 0.2.0 — Phase 2**, and an **A>** prompt. Click inside the QEMU window if the keyboard needs focus. Try `HELP`, `VER`, `CLS`, and `MEM`, pressing Enter after each. Close the QEMU window to exit. There is no shutdown or reboot command in this milestone.

The included tested ISO launches without compiling. If tools are missing, the launcher names the required packages; `./setup.sh` installs them on Linux Mint/Ubuntu/Debian after its installation question. Short commands remain `./run.sh`, `./build.sh`, `./test.sh`, and `./rollback.sh`. On Joe's existing Phase One Linux setup, no additional packages should be necessary.

## What works

* Pinned Limine UEFI x86-64 boot, validated boot data and RGB32 framebuffer.
* `HELP`, `VER`, `CLS`, `MEM`; case-insensitive commands and surrounding spaces.
* Printable US ASCII input, both Shift keys, Enter, Backspace, visible cursor, wrapping and scrolling. The compact screen font displays letter glyphs in uppercase; parsing accepts either case.
* A bounded 4 KiB physical page allocator using usable memory below 1 GiB. Reserved regions, low legacy memory, kernel, framebuffer and all unreclaimed bootloader/firmware memory are excluded. The copied map and allocator metadata live inside the protected kernel image.
* Boot-time allocation/free/write/reservation self-tests, serial diagnostics and visible post-framebuffer exception errors.

`MEM` distinguishes total usable map memory from the bounded allocator pool. Reserved **address space** includes MMIO/device ranges and can exceed installed RAM. Allocated means pages currently handed out by this allocator; it does not include the kernel or firmware. Shell operation needs no dynamic allocations.

## Requirements and configuration

Currently supported host: x86-64 Linux. Launch: Python 3, `qemu-system-x86_64` (package `qemu-system-x86`), and OVMF (package `ovmf`). Build/test additionally: GCC/G++, binutils, xorriso. Host tests use C++20. No network downloads occur during a build; required Limine files are vendored and hash-checked.

Default configuration remains q35, TCG, 2 GiB RAM, 2 configured CPUs (only the boot CPU runs), read-only UEFI firmware/CD-ROM, no guest disk, no network. Historical `JoeOS64` directory and `joe64.iso` filenames and `JOE64_RAM` environment variable are retained for launcher compatibility. Displayed product identity is MOKIE 64. Example lower-memory launch: `JOE64_RAM=1024 ./run.sh`. Firmware override: `OVMF_CODE=/path/to/OVMF_CODE.fd ./run.sh`.

## Limits

No filesystem, disk formatting, apps, mouse, GUI, networking, scheduling, SMP startup or process isolation. Limine owns ExitBootServices and the initial virtual mappings; the kernel validates/copies its post-firmware memory map and does not call UEFI services. Full virtual-memory management and W^X enforcement are not implemented. Bootloader-reclaimable memory stays reserved.

Keyboard support targets QEMU's q35 i8042 PS/2 keyboard, with IRQs masked and polling. USB-only physical hardware and non-US layouts are untested. Caps Lock, command recall, arrow editing and automatic key repeat are not supplied. A line accepts 127 characters; once that limit is exceeded, Enter rejects the whole command. Backspace edits the accepted portion. A steady underline marks the cursor.

## Verification and backup

See `TEST-RESULTS.md` and `docs/evidence/` for repeatable QEMU results and screenshots. `./test.sh` runs two independent full-build keyboard suites and three deliberate fault/rejection boots. Tests are headless; the Linux Mint desktop window and physical hardware are not claimed tested here.

Transactional builds preserve the previous successful output; `./rollback.sh` restores it when one exists. The original Phase One ZIP is preserved in `backups/`. Keep each phase in its own extracted folder. `source-history.bundle` records source history, and `SHA256SUMS` covers the delivery files.
