# MOKIE 64 0.2.0 — Phase 2 test results

Verified on November 16, 2026 using QEMU 10.0.13, q35/TCG, OVMF UEFI, 2 GiB RAM, and the packaged VM configuration. No guest disk or network was attached.

**PASS:** two independent clean builds and UEFI boots, each completing the full keyboard suite and returning to A>.

* HELP, VER, CLS and MEM; mixed case and surrounding spaces.
* Unknown input, Enter, Backspace, Backspace across a wrapped line, both Shift keys, punctuation, and harmless arrow/Escape/Tab input.
* 140-character input safely rejected; repeated HELP output wraps and scrolls; CLS clears the console; MEM counts stay unchanged.
* Runtime allocation of two distinct 4 KiB frames, write/read at both ends of a frame, free/count restoration, invalid/reserved/double-free rejection, and a full eligible-page reservation audit.
* Host allocator tests cover alignment, partial-page boundaries, reserved overlaps, pool exhaustion, overflow, address cap, invalid frees and double frees. Host framebuffer/range validation also passes.
* Deliberate divide error and page fault preserve register/CR2 serial logs, show error screens and stay halted. Missing framebuffer produces a safe serial rejection.
* All five suite VM runs close cleanly through QMP. The final release image also passes a separate UEFI boot, HELP/VER/CLS/MEM and clean-close smoke test.

Observed default memory report: 2,088,860 KiB usable in the full map; 261,640 free/managed pages in the bounded first-1-GiB pool (1,046,560 KiB). Allocator-held pages return to zero after self-tests. Reserved address space includes device/MMIO ranges and is not installed RAM.

Evidence: docs/evidence/*.serial.log, *.qemu.log, screenshots, and test-summary.txt. Run ./test.sh to repeat the suite. The original Phase One ZIP remains in backups/.

Not verified: physical hardware, the Linux Mint desktop window on Joe's Lenovo, USB-only keyboard hardware, non-US layouts. Not implemented: filesystem, applications, process isolation, owned virtual-memory manager, networking, guest reboot/shutdown, command history or Caps Lock behavior.
