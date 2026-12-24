# Phase 0–1 architecture decision record

## Scope and delivery plan

Build an independent foundation: pin the loader; compile a freestanding higher-half ELF64; initialize serial and exception handling; validate the boot handoff; draw a framebuffer screen; verify normal and fault boots; package source, evidence and a tested ISO. No changes to the existing Joe OS. Do not begin Phase 2 without Joe's instruction.

## Decisions

* Limine 8.7.0, exact revision and hashes in third_party/lock.json. BSD-2-Clause loader, 0BSD protocol header. The upstream v8 protocol is the handoff authority. Vendor the required binaries so builds do not need a download.
* Protocol base revision 2 and API revision 0, deliberately pinned together. Base 2 provides a mapped HHDM RSDP pointer and direct-maps the first 4 GiB. A test with base 3 exposed an unmapped ACPI access; base 2 is the staged choice until Phase 2 owns mapping. Do not change one side independently.
* Limine establishes long mode, four-level paging and the initial mappings. Kernel virtual base 0xffffffff80000000. Separate load segments for requests, executable text, read-only data and writable data. Bootloader mappings include aliases; W^X enforcement is NOT complete until owned paging in Phase 2.
* Kernel installs a 64 KiB stack and its own GDT, IDT, TSS and 32 KiB IST stack. All handled exceptions panic without returning. This is single-BSP bring-up, so no per-CPU scheduler state or SMP startup exists. Nested faults in the panic path are not recoverable.
* Serial COM1 at 115200 baud uses bounded polling. Panic logs general registers, error code, RIP, CS, RFLAGS, RSP and CR2 and halts with interrupts disabled. Stable error codes identify boot validation failures. No dynamic allocation in kernel or panic.
* Validate memory-map ranges and ordering without allocating or reclaiming frames. Bootloader/firmware regions remain untouched. ACPI checks only the RSDP, not child tables. No ACPI device activation.
* Framebuffer supports validated 32-bit RGB layouts with distinct 8-bit channels. Width, height and pitch are bounded. Renderer clips pixels and rectangles. Original 5x7 uppercase bitmap font. No VGA text assumptions.
* No C++ standard library, global dynamic constructors, RTTI, exceptions, heap or thread-local storage. Minimal memory functions are provided locally. Kernel and future userland targets remain separate; userland is not implemented.
* QEMU q35, TCG, two exposed vCPUs / one active CPU, network disabled, read-only firmware and ISO. No storage driver or writable disk is needed in Phase 1. The packaged ISO is NOT an installer.
* Build uses transactional staged directories; only successful artifacts become current. Source compiler warnings are errors. Versioned ZIP and Git revision establish the release; ISO volume timestamps are not normalized, so ISO files are not promised bit-for-bit deterministic across rebuilds.

## Risk register

Boot protocol drift: pin and verify hashes. Host changes: private test dependencies; user setup asks before installing. Unknown graphics: constrain framebuffer and halt on unsupported format. Invalid boot pointers: exceptions halt, not recover; arbitrary hostile firmware is not a security boundary. Feature creep: leave Phase 2+ unimplemented. Runtime portability: record QEMU/firmware versions and test Joe's Mint host next. Older loader: deliberately pinned for this first milestone; review upstream and protocol migration before later hardware work.

## Next milestone, not authorized here

Owned page tables and permissions, physical frame allocator, reservations, heap and guard pages. Preserve all Phase 1 regression tests.
