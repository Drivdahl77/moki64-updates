# USB mouse, stage 2 (0.29.1)

The USB command now does the whole job for a USB mouse. On your Lenovo (booted from the thumb drive):

1. Plug a USB mouse in. (Any ordinary one. Wireless ones with a dongle count too.)
2. Press Ctrl+Alt+T to open the Console, type `USB`, press Enter.
3. It takes the USB controller from the firmware, starts it, sets up each device it finds, and lists them:
   the device's maker and product numbers, its type, and "USING THIS MOUSE" for the first USB mouse.
4. Type `DESKTOP` and press Enter. Move the mouse.

If something fails, the screen says which step (for example "ADDRESS DEVICE FAILED"). Take a photo and send it.
If the machine freezes, hold the power button for 5 seconds; nothing on disk is touched.

What it does NOT do yet: USB keyboards (the laptop's own keyboard works), hubs, USB storage, the touchscreen,
and starting by itself at boot (you type USB each time for now; once it works, it will start automatically).

Tests: `bash test-usb.sh` runs the driver against a simulated controller (command and event rings, contexts,
control transfers, a mouse that sends 500 reports). It checks the driver's logic. It cannot prove the real
AMD chip behaves the same way as the model, so your laptop is the real test.

Also fixed: the Console banner said "MOKI 64 0.26.0"; it now shows the real version.
