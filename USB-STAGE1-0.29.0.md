# USB, stage 1: look before touching (0.29.0)

This version does NOT yet let a USB mouse or keyboard work. It adds a Console command that looks at the
computer's USB controller and prints what it finds, so the real driver can be written for your hardware.

How to run it (on the Lenovo, booted from the thumb drive):
1. Press Ctrl+Alt+T to open the Console (or open it from the start menu).
2. Type `USB` and press Enter.
3. Photograph the screen and send it to Claude.

What it does: finds each USB controller on the PCI bus, takes it over from the firmware (the BIOS), resets
it, powers its ports, waits a third of a second, and lists any plugged-in devices with their speed. It does
not talk to the devices. If the machine freezes, hold the power button 5 seconds; nothing on the disk is touched.

Try it twice: once with nothing plugged in, and once with a USB mouse plugged in.

Roll back: `bash rollback-to-0.28.17.sh`.
