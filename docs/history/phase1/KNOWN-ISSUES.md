# Known issues and practical limits

* This is a boot foundation, not an interactive OS. Input, shell, shutdown command and desktop are not implemented. Close the VM window to exit.
* Validated in headless QEMU 10.0.13 with OVMF 2025.02 on a Debian 13 x86-64 test host. QEMU 8.2.2 / Linux Mint 22 on Joe's Lenovo is not yet tested. A graphical QEMU frontend must be present to open a window.
* Compiler is host GCC 14.2.0, explicitly freestanding. Future cross-toolchain work remains. No package is installed automatically by build, test or run.
* Phase 1 uses loader-owned mappings. No allocator, guard pages, W^X enforcement or isolation is claimed. Protocol base 2 is intentional; ACPI above 4 GiB in excluded reserved memory is outside the tested target.
* Bad response content may cause a controlled CPU exception instead of a specific validation code. No claim of accepting arbitrary malicious firmware. Nested exception handling is not robust yet; the common IST is for fatal diagnostics only.
* Fault tests rebuild alternative kernels in separate staging folders and do not publish them. Tests require up to 2 GiB guest RAM and may take several minutes under software emulation. Boot waits, QMP replies and process exits have bounded timeouts.
* ISO timestamps are not fixed. Source releases are rebuildable, but ISO byte identity across builds is not guaranteed.
* Prebuilt release/joe64.iso is a read-only boot CD image, not an installation image. No physical disk instructions are included.
