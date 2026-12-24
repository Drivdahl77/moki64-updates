# 0.29.3: USB starts by itself, and SHUTDOWN / REBOOT work on real hardware

## What changed, in plain words

1. **The USB mouse now works the moment MOKI 64 finishes booting.** You no longer have to type USB and
   then DESKTOP. The driver starts silently just before the Console appears. If it finds a USB mouse,
   the mouse works in the Console and on the desktop right away.
   - If anything goes wrong (no USB controller, a device that will not answer), it gives up quietly and
     MOKI 64 carries on booting. Every wait inside it has a time limit, so the worst case is a delay of
     a few seconds, never a freeze.
   - The USB command still works. If the driver is already running it says so and tells you whether a
     mouse is in use.
2. **SHUTDOWN now switches a real computer off.** Before, it only worked inside QEMU. Now it reads the
   computer's ACPI tables (the firmware's description of the machine) and asks for the "soft off" state,
   the same thing Windows and Linux do. QEMU, VirtualBox and Bochs still work too.
3. **New command: REBOOT.** Saves your history, flushes the disk, and restarts the computer. It tries,
   in order: the firmware's own reset register, the PCI reset, the keyboard-controller reset, and last
   of all a deliberate CPU reset.
4. If neither works, the Console says so and tells you it is safe to hold the power button for 5 seconds.
   MOKI 64 is never left half-stopped.

## What to try on the Lenovo

1. Write the new image to the thumb drive as before and boot it.
2. Without typing anything, move the USB mouse. It should move on the Console screen. Type DESKTOP:
   the mouse should already work there.
3. Back in the Console (Ctrl+Alt+T from the desktop), type REBOOT. The computer should restart.
4. Boot again, type SHUTDOWN. The computer should power off.

## Honest caveats

- Tested here with simulated hardware only: 4,351 USB checks, plus checks that the ACPI table reading
  finds the right values in made-up tables. I cannot run the real Lenovo from here. If REBOOT or SHUTDOWN
  does nothing, tell me exactly what the screen says and I will adjust.
- The L340 has no drive MOKI 64 can use yet, so there is no disk to flush; the commands skip that part.
- If the machine freezes at boot with this version, hold the power button 5 seconds and run
  `bash rollback-to-0.29.2.sh` on the build computer.

## For the record

- New file `kernel/power.inc` (ACPI FADT/DSDT reading, `power_off()`, `power_reboot()`).
- `kernel/usb.inc`: output goes through `usay`/`unum`, which stay silent during `usb_boot()`.
- `kernel/main.cpp`: `usb_boot()` runs after the pointer is ready, just before the shell.
- New host test `tests/power.cpp`; `tests/usb.cpp` checks the silent boot start.
