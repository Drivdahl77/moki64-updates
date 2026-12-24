# GUI Phase One verification

Candidate: `0.11.0-gui-phase1-candidate`, November 17, 2026.
Base archive SHA-256: `004dd110e39719958d6d9569e4ead87e17369b7773f251c3af1af00d42af5841`.
Final desktop kernel SHA-256: `f8bb2b0a9412bcbea754959eafec9d39754e175f0ee558f15716b62e10134678`.
Final desktop ISO SHA-256: `8cea240ae985cb3db07421437343026a8be3314b75e391dde32a0d5ad772cb5f`.

## Environment and evidence

QEMU 10.0.13, machine q35, TCG, qemu64 CPU, two vCPUs, 2048 MiB RAM,
OVMF UEFI, standard VGA RGB32 framebuffer, i8042 keyboard and PS/2 mouse.
IDE controller `isa-ide,id=mokie-ide`; C: on unit 0 and snapshot B: on unit 1.
No network; serial logs and QMP input/screendumps, headless host display.
Default resolution 1024x768; fallback 640x480; unsupported-mode test 2560x1440.
All data-writing tests used disposable copies of the supplied templates.

The first build and boot established the 0.10.2 source baseline. A later final
window-boundary correction only tightened drag clamping. The complete GUI
cycle/idle suite uses kernel SHA-256
`d2826317235a70a4a58d5773cf8d1a31e4875ac3d39c8fd541f8e2d0a90cfcd2`
(`docs/gui-cycle-build.json`); final-image checks
cover that correction, extended Files scenarios, fallback, HELP comparisons,
and recovery. The exact final-image manifest is retained in
`docs/gui-final-boundary.json`. The 30 HELP comparisons were rerun against the
final image. No fonts, HELP functions, storage code or filesystem format changed.

## Acceptance record

| Check | Result | Evidence or qualification |
|---|---|---|
| Rebuild and boot supplied baseline | PASS | `docs/evidence/gui-baseline*` |
| Desktop, approved logo, bottom panel, UTC clock | PASS | `gui-desktop.png`; existing validated RTC service |
| Mouse movement, press/release, menu actions | PASS | Actual QMP relative PS/2 input, `gui-menu.png` |
| Menu keyboard navigation, About, Browser | PASS | `gui-about.png`, `gui-browser.png`; correct future-browser message |
| Files window drag, focus, overlap, repaint | PASS | `gui-dragged.png`, `gui-long-file-details.png` |
| Minimize, panel restore, maximize/restore, close | PASS | `gui-minimized.png`, `gui-restored.png`, `gui-maximized.png`, final boundary screenshots |
| 25 repeated minimize/restore cycles | PASS | `docs/gui-acceptance.json`; fixed window slots, no per-open allocations |
| Windowed Terminal | NOT TESTED | Not implemented; permitted full-screen console handoff used |
| Terminal handoff to real command interpreter | PASS | `gui-terminal.png`, actual shell responses in serial log |
| Ten desktop/console transitions, cwd and history | PASS | `gui-final.serial.log`; `C:\DOCS` retained |
| 30 HELP topics: text and screenshot equality | PASS | `docs/gui-help/result.json`, matching before/after PNGs |
| C: and B: browsing, directories first, sorted | PASS | `gui-files.png`, `gui-files-b.png`, `gui-files-longnames.png` |
| Long names, details, nested and empty folders | PASS | `gui-long-file-details.png`, `gui-empty-folder.png` |
| Root Up, keyboard scrolling, Refresh | PASS | `gui-files-scrolled.png`, `gui-files-refreshed.png` |
| Unavailable B: readable error and recovery | PASS | `gui-files-unavailable-b.png`, `gui-no-exchange.serial.log` |
| Byte-identical images during GUI browsing | PASS | Before/after SHA-256 in acceptance JSON; independent long-name fixture comparison |
| Create, copy, rename, move, read, protected delete | PASS | Disposable image; original shell commands in `gui-final.serial.log` |
| Persistence and three final-image desktop boots | PASS | `gui-final-reboot-0/1/2.serial.log` and screenshots |
| Console-only boot artifact and keyboard recovery | PASS | `gui-console-recovery.png`, serial log; tested artifact in `release/console/` |
| 640x480 fallback and console access | PASS | `gui-fallback.png`, `gui-fallback.serial.log` |
| Unsupported mode diagnostic and usable console | PASS | `docs/gui-unsupported-mode.json` |
| Ten-minute idle, then drag and shell response | PASS | `gui-after-idle.png`, `gui-final.serial.log`, acceptance JSON |
| Isolated trial launcher and source-lock safety | PASS | `docs/gui-launcher-tests.json`; QEMU argument-recording shim, boot tested separately |
| Missing source logo preserves bootable build | PASS | `docs/gui-asset-failure.json` |
| Graphics dynamic-allocation failure | NOT TESTED | No dynamic graphics allocation; fixed reserved BSS backing buffer |
| Running an existing native application | NOT TESTED | No loader or runnable application exists in the supplied baseline |
| Physical USB mouse and physical boot | NOT TESTED | QEMU PS/2 support only; no physical-device claim |

## Host regression checks

PASS: validation, page allocator, storage interruption/torn writes, recovery,
patterns, persistent history, Phase 10 actual shell dispatcher and HELP,
write reliability, shell writes and wildcards, reliability, packaged FAT32 names.
Full FAT32 fixture suite also passed: fragmented chains, nested long names,
MBR partition, malformed BPB/FSINFO, truncation, cyclic chains, bad/out-of-range
clusters, invalid long-name checksum and directory-loop rejection.

An initial direct invocation of `tests/fat32.cpp` omitted its required fixture
arguments and stopped at its argument assertion. The correct packaged-image
mount invocation and full `scripts/fat32_acceptance.py` suite subsequently
passed. This was a harness invocation error, not a filesystem failure.

Some first test attempts were restarted to isolate simultaneously opened test
disks and shorten repeated pointer repositioning. Their outcomes are not used
as passes. The timed run also used an old shutdown helper that incorrectly expected a
prompt after power-off. The timed test had passed and power-off flushed the
disk; the helper was corrected. Three final-image reboots and console recovery
were then completed independently. The final acceptance JSON records the
combined verified checks, with raw serial logs retained.

## Existing limits and completion status

This is a GUI candidate with the work order's explicitly permitted console
handoff. It is not a finished windowed-terminal desktop or a native web browser.
The application-launch preservation check is unavailable because the base does
not contain an application loader. Existing historical scripts have stale
version assertions; their old expected text is not evidence of a GUI regression.
`HELP VER` and `HELP ABOUT` retain their baseline Phase 10 version wording to
preserve HELP exactly; normal VER and the GUI About dialog identify 0.11.0.

See GUI-RELEASE-NOTES.md for bounds, recovery, changed files and limitations.
