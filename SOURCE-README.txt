MOKI64 SOURCE CODE, VERSION 0.66.90
Put together 23 December 2026 from MOKI64-0.66.83-BluetoothTone.zip plus patches 0.66.84 to 0.66.90.

To build on Linux (needs g++, gcc, ld, xorriso, python3 and Pillow):   bash build.sh
The kernel comes out at build/current/kernel.elf

Wi-Fi and Bluetooth firmware is NOT in this zip. The build picks it up from /lib/firmware on the
Linux computer. If it is missing there, MOKI still builds, but without that firmware.

Left out to save space (all still in the original 0.66.83 zip): DRUMKITS, release disk images,
preserved-* old versions, the mouse rollback copy, and docs/evidence.

NOT included: any source newer than 0.66.90. The 0.70 and 0.71 work (multicore, the newer browser,
Moki Flight) is not here.
