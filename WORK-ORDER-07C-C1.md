# MOKI64 07C C1 — Console window controls

Version `0.12.10-windowed-console-c1`. This is the C1 implementation increment.
The Console window supports opening, focusing, moving, resizing, maximizing,
minimizing, taskbar restoration and closing. Its client area is empty. The
full-screen shell remains available from **Exit to Console**, Ctrl+Alt+T, or the recovery
launcher. C2–C4 remain pending.

## Baseline and ownership

Joe reported that the three 07B guest acceptance commands passed on his
Linux Mint machine. The exact starting archive was
`MOKI64-0.12.9-Task-Foundation-07B(1).zip`, SHA-256
`db43791b869b160dfa17ecab5d7e88cac92db0604725183fd1b0a1409fb29b80`.
All 603 entries of its checksum manifest verified. The original archive
remained untouched. The prior C0 assessment records its kernel and ISO hashes,
source inspection and host tests. The 07B task suite was also rerun in QEMU
10.0.13 with OVMF on a separate extraction, including three baseline/demo-off/
demo-on sets and unchanged test-media hashes.

Before 07C, the full-screen shell enters the desktop loop, and Terminal exits
that loop to restore the shell. In C1, Terminal raises a third desktop window
through the existing event loop. The desktop owns PS/2 dispatch, focus, pointer
handling and painting. It draws the window on its existing canvas. The shell
retains the parser, line editor, history, current directories and recovery
framebuffer. Navigator retains its path and selection. C1 introduces no Console
command dispatch, file handles or storage work. Existing synchronous desktop
operations still run to completion on the desktop thread.

For C2, the intended integration is an incremental command-session refactor.
The Console session should own an input line, recall position, output buffer
and current directory. The desktop should advance input and paint results.
Reuse the existing parser and HELP text. Keep JoeFS and FAT32 mounts shared
with one ATA owner. C3 must define the serialized command boundary before
enabling windowed writes, with commands that wait for input handled as desktop
events. Cancellation must return control to the desktop and leave the
full-screen recovery path available.

## Changed source

- `kernel/desktop.inc` adds the Console window, z-order, taskbar entry,
  pressed title-bar controls and recovery handoff.
- `kernel/navigator.inc` and `kernel/file_manager.inc` use the topmost
  window under the pointer for wheel and context-menu hit tests.
- `scripts/build.py` supports `--legacy-terminal` for rollback.
- `scripts/run.py`, `START HERE.txt` and `VERSION` identify the C1 build.
- `scripts/console_window_c1_acceptance.py` checks the new controls in QEMU.
  Bundled evidence is owner-writable so the acceptance scripts can rerun
  after extraction.

## Reproduce and roll back

Run `bash run.sh` to launch the packaged default ISO. Run `bash build.sh`
to rebuild it. The focused guest test is
`python3 scripts/console_window_c1_acceptance.py`. To restore the 07B-style
Terminal handoff in this tree, run `bash build.sh --legacy-terminal`.
Rebuild with `bash build.sh` to restore C1. The original 07B ZIP is the
full rollback. Use `bash run-console.sh` for recovery.

## Verification

Default, task-demo, recovery and legacy-terminal ISOs built with GCC, GNU
ld and xorriso. The guest used QEMU q35 with OVMF at 1024×768.
The C1 guest test and separate recovery and rollback boots passed.
The Navigator and New Folder regression suites passed on the final build.
The task-demo guest logged three completions, zero failures and one step
per pump. The default build kept the demo disabled.
Before and after the C1 window checks, both disposable media hashes matched.

| Image | SHA-256 before and after C1 controls |
| --- | --- |
| C: | `db6ce4be48d0ac5e34fe875ee63c14d265a10b96d4311fb7077abc4d5589115c` |
| B: | `f950fcc9a6d61d7a706bd1f70dc81f18a7667e779e3565d823e4f58e7d6a1c61` |

After returning to the full-screen shell, `CHECKDISK` reported both JoeFS
snapshots valid and reconciled allocation totals. See
`docs/evidence/wo07c-c1.serial.log` and the accompanying screenshots,
`wo07c-recovery.serial.log`, and `wo07c-legacy.serial.log`.

| Test | Status at C1 | Evidence |
| --- | --- | --- |
| C01 | Partial | Default and recovery cold boots passed. Full visual comparison pending. |
| C02 | PASS | Navigator and Console shown together. |
| C03 | PASS | Reopening the entry focused the existing window. |
| C04 | NOT RUN | Console editing belongs to C2. |
| C05 | Partial | Move and overlap verified by screenshot, repeated stress pending. |
| C06 | Partial | Corner resize verified, all edges and session contents pending. |
| C07 | Partial | Minimize and taskbar restore passed, text session pending. |
| C08 | Partial | Navigator refresh worked after closing Console, session semantics pending. |
| C09 | NOT RUN | Windowed HELP belongs to C2. Full-screen HELP passed. |
| C10 | NOT RUN | Independent windowed command state belongs to C2. |
| C11 | NOT RUN | Windowed writes belong to C3. |
| C12 | NOT RUN | Cross-window storage refresh belongs to C3. |
| C13 | NOT RUN | Windowed write errors and confirmations belong to C3. |
| C14 | NOT RUN | File-operation latency belongs to C3/C4. |
| C15 | Partial | Exit to Console and recovery boot passed, repeat transition suite pending. |
| C16 | NOT RUN | 50-cycle stress suite belongs to C4. |
| C17 | PASS | Navigator and New Folder regression suites passed, including injected write failure. |
| C18 | Partial | Desktop and overlapping windows captured, full visual checklist pending. |
| C19 | Partial | Full-screen HELP and recovery verified, full history and visual suite pending. |
| C20 | Partial | Media hashes and CHECKDISK verified, shutdown/restart suite pending. |
| C21 | NOT RUN | 07C performance comparison belongs to C4. |
| C22 | PASS | Legacy Terminal handoff, HELP and unchanged rollback C: image verified. |
