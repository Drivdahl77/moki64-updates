# 0.32.4: PCI bridge bus mastering
NICINFO from 0.32.3: ring registers accepted, link up gigabit, but first TX descriptor still owned by the card, 0 frames in, RX FIFO overflow. The card could not DMA: the bridge above it (bus 2) likely had bus mastering off (firmware only enables it for devices it used).
Change: before using the card, walk up the PCI bridges above it and set I/O+memory+bus-master. NICINFO shows BRIDGE CMD / DEVICE CMD.
UNVERIFIED on real hardware until Joe tests.
