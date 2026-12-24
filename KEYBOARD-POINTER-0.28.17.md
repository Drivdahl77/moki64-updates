# A pointer without a mouse (0.28.17)

Some computers have a touchpad MOKI 64 cannot hear yet (an I2C touchpad such as the Elan one in the
Lenovo IdeaPad L340, or a USB-only mouse). This lets the keyboard act as the mouse. It is always on.

- **Alt + arrow keys**: move the pointer. Add **Shift** to move fast, or **Ctrl** to move slowly.
- **Alt + Enter**: click. Press it twice quickly to double-click.
- **Alt + Delete**: right-click.
- **Alt + Insert**: hold the left button down (to drag a window or select); press again to let go.

Ruth knows this too: "Ruth, what keys does MOKI 64 use?"

Not changed: a real PS/2 mouse works as before. This does not add touchpad or USB mouse support;
that needs new drivers (USB first, then the touchpad's I2C bus) and is the next big job for real hardware.
