# 0.32.1: screen shape and console scrolling
- Screen stretched: MOKI 64 asked for 1024x768 (4:3) on a 16:9 laptop panel, so the panel stretched it. It now asks for 1366x768. If the firmware has no such mode, Limine picks its default. Boot menu entry 2 = old 4:3 mode.
- Console scrolled in slow waves: scrolling read pixels back from video memory (very slow). It now repaints from text kept in memory.
UNVERIFIED on real hardware until Joe tests.
