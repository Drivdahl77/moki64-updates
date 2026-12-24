# Feature matrix

| Requirement | Status | Evidence / limit |
|---|---|---|
| Independent source project | PASS | Separate JoeOS64 tree |
| Short build/run/test scripts | PASS | Scripts delivered; automated build/test executed |
| Pinned loader and checksums | PASS | third_party/lock.json; build checks hashes |
| UEFI x86-64 boot | PASS | QEMU serial logs |
| Visible diagnostic framebuffer | PASS | boot.png visually reviewed |
| Safe idle and serial log | PASS | stable idle check |
| Own stack/GDT/IDT/TSS | PASS | installed; exceptions exercised |
| Divide error and page fault | PASS | vector, RIP, error, registers; stable halt |
| Missing framebuffer rejection | PASS | E010_NO_FRAMEBUFFER |
| Framebuffer boundary predicates | PASS | host assertions |
| Clean rebuild and safe VM exit | PASS | automated QMP quit; repeated builds |
| Preserve last build on failure | PASS | injected compiler failure, current symlink/hash unchanged |
| Graphical window on Joe's Mint laptop | BLOCKED | Requires running supplied archive there |
| All arbitrary invalid boot-data cases | NOT IMPLEMENTED | Selected rejection/fault cases only |
| Per-CPU runtime and SMP | NOT IMPLEMENTED | BSP only |
| Owned paging / W^X / allocator | NOT IMPLEMENTED | Phase 2 |
| Scheduler, userspace, files, desktop, apps | NOT IMPLEMENTED | Later phases |
| Physical hardware / installer | NOT IMPLEMENTED | QEMU only |
