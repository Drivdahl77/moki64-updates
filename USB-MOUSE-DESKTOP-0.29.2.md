# USB mouse now moves the pointer on the desktop (0.29.2)

In 0.29.1 the USB driver worked, but the desktop only noticed the mouse when a key was pressed or a PS/2
mouse sent data (the desktop looked for pointer changes only while the old keyboard/mouse chip had something
to read, and a USB mouse never gives it anything). That is why only Alt+arrows moved the pointer. Now the
desktop checks the pointer on every pass.

To use it: plug a USB mouse in, open the Console (Ctrl+Alt+T), type `USB`, then `DESKTOP`.
