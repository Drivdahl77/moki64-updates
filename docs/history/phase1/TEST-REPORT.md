# Phase 0–1 test report — 16 November 2026

Status: first boot foundation implemented and locally validated in QEMU. Joe's Linux Mint machine and graphical window frontend remain untested.

Environment: Debian 13 x86-64; GCC/G++ 14.2.0; GNU binutils 2.44; xorriso 1.5.6; QEMU 10.0.13; OVMF package 2025.02-8+deb13u1; pinned Limine 8.7.0. Test-only host packages were downloaded and extracted privately, without installation or host configuration changes. No existing Joe OS files or images were accessed.

| Check | Result | Evidence |
|---|---|---|
| Strict freestanding build | PASS | Compiler/linker versions and output hashes in release/manifest.json |
| Host validation boundaries | PASS | tests/validation.cpp; test-summary.txt |
| UEFI boot / serial / framebuffer | PASS | normal.serial.log; boot.png |
| Independent clean rebuild | PASS | clean-rebuild.serial.log |
| Divide error | PASS | vector 0, saved register state, stable halt |
| Page fault | PASS | vector 14, saved register state, stable halt |
| Missing framebuffer handoff | PASS | E010_NO_FRAMEBUFFER; stable halt |
| Safe exit | PASS | QMP quit, exit code zero on all five boots |
| Compiler failure preserves artifact | PASS | build-failure.txt; symlink and hash comparison |
| Screenshot review | PASS | 1024×768 image reviewed for visible title and diagnostic lines |
| Linux Mint 22 / QEMU 8.2.2 | BLOCKED | Needs Joe's host trial |
| Physical PC boot | NOT IMPLEMENTED | No installer or physical disk operations |

Fault kernels are built into separate staging directories and never become the normal launch target. Boot and host tests are automated in ./test.sh. The compiler-failure preservation test was run separately with a temporary g++ shim returning 97; the current artifact's symlink and SHA-256 were identical before and after failure.

The test suite does not prove handling of every malformed firmware response, all CPU exception vectors, malicious firmware, nested faults, or hardware portability. It verifies the listed cases only. The screenshot shows diagnostic status; no desktop or applications are implemented.
