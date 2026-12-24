# Work Order 07B Validation

Both variants built and booted in QEMU. The default OFF kernel is identical
to the original 0.12.8 kernel byte for byte, so the guest About box and
desktop-ready banner still display 0.12.8. The package, launcher and build
manifest identify 0.12.9-task-foundation. The ON build completed its three
jobs and reported its counters through serial output. These are emulator
results. Physical Lenovo and host SDL fullscreen testing were not run.

| ID | Result | Evidence |
| --- | --- | --- |
| B01 | PASS | Joe identified the archive to the best of his knowledge. ZIP and 598 checksums, internal version, packaged kernel and ISO, source and historical 06A evidence verified. Fresh guest tests repeated path, caret and pressed OK/Cancel behavior. |
| B02 | PASS | Default kernel equals the baseline byte for byte. Three guest boots, HELP, Console and Desktop round trips, and a Console recovery boot showed no task output. |
| B03 | PASS | Three jobs completed in each opt-in guest. Host trace was 1, 2, 3, 1, 2, 3, 2, 3, 2. |
| B04 | PASS | Host round-robin trace with 2-, 4- and 3-step jobs shows progress for each. |
| B05 | PASS | Twelve pumps skipped a waiting job. A wrong reason was rejected and the matching explicit wake resumed it. |
| B06 | PASS | Ready cancellation cleaned up once, rejected repeat cancellation and skipped dispatch. |
| B07 | PASS | Waiting cancellation cleaned up once, rejected subsequent wake and skipped dispatch. |
| B08 | PASS | Finished and invalid handles returned defined nonfatal errors. |
| B09 | PASS | A reused slot had a different generation and rejected the stale handle. |
| B10 | PASS | Eight jobs filled the table. A ninth was refused and the original eight completed and cleaned up. |
| B11 | PASS | A reported error and an invalid wait result produced Failed and cleaned up. |
| B12 | PASS | Nested pumping from both step and cleanup callbacks was rejected. |
| B13 | PASS | The host verified a one-step budget throughout a ready burst. The guest reported the same maximum. The pump runs after input/redraw handling on each iteration. The desktop was exercised with the demo build; timing input during the nine-step demo itself was not instrumented. |
| B14 | PASS | Demo uses only static counters and the task API. Before and after hashes matched for both disposable images on all nine read-only comparison boots. Separate Navigator and New Folder write tests used disposable C: images. |
| B15 | PASS | Nine alternating baseline, OFF and ON guest boots exercised HELP, mouse and keyboard, and Console/Desktop transitions. |
| B16 | PASS | Fresh QEMU Navigator and New Folder suites covered taskbar/menu and logo screenshots, window and resize behavior, nesting and persistence, New Folder path/caret/button feedback, HELP pixel comparison and console scroll. Console recovery also booted and returned to desktop and back. |
| B17 | PASS | Host verified the static 504-byte queue, capacity error and cleanup. The queue uses no allocator. The existing host Pages test passed. |
| B18 | PASS | Three QEMU samples per variant. Raw boot, idle CPU, pointer, key and guest free-page measurements are in the evidence. No physical-machine benchmark. |

## Reproduction

Host tests ran on x86-64 Debian with GCC 14.2.0 and GNU ld 2.44.
Guest tests used QEMU 10.0.13 with TCG, OVMF 4 MiB UEFI firmware, 256 MiB RAM
and two virtual CPUs, with xorriso 1.5.6 for ISO packaging. The original OVMF
image is identified by hash in the evidence. Both packaged manifests
record exact kernel compiler flags and output checksums.

```sh
g++ -std=c++20 -O1 -g -Wall -Wextra -Werror -DMOKI_TASK_DEBUG -fsanitize=address,undefined -no-pie tests/tasks.cpp -o /tmp/moki-tasks
ASAN_OPTIONS=detect_leaks=0 /tmp/moki-tasks
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/pages.cpp -o /tmp/moki-pages
/tmp/moki-pages
bash build.sh
bash build.sh --task-demo
python3 scripts/task_acceptance.py BASELINE_BUILD build/current build/task-demo
python3 scripts/navigator_acceptance.py
python3 scripts/new_folder_acceptance.py
```

Set `OVMF_CODE` to your firmware file if it is outside the usual search
paths and set `JOE64_RAM=256` to reproduce RAM settings. For opt-in regressions
the two existing GUI suites ran in a second test tree with its
`build/current` pointing to the opt-in artifacts. The recovery boot used
`build(publish=False, console=True)` and the QMP VM helper, waited for the
console-ready marker, checked HELP, and used DESKTOP and Ctrl+Alt+T for
the round trip. LeakSanitizer was disabled because the environment
traced the test process. Address and undefined-behavior checks ran.

## Measurements

| Variant | Boot median | Pointer to listing median | Enter to response median | Idle CPU range | Free 4 KiB pages |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original 0.12.8 | 8.582 s | 0.733 s | 0.041 s | 100% | 60,284 |
| 07B OFF | 8.259 s | 0.739 s | 0.041 s | 100% | 60,284 |
| 07B ON | 8.351 s | 0.743 s | 0.041 s | 99–101% | 60,281 |

Boot measures launch to serial desktop readiness. Idle measures guest
process CPU over one wall-clock second after startup. Pointer and keyboard
measure through the QMP input harness and serial checkpoints, including
harness delays. Idle reflects the existing polling loop under emulation.
Some runs overlapped with other checks. Time differences of this size
are not enough to establish a performance change. The opt-in kernel used
three additional guest pages, or 12 KiB. The benchmarked opt-in ISO was
packaged earlier from the same byte-identical kernel as the final opt-in ISO.
