# 0.32.3: second wired-network fix attempt
Real-hardware NICINFO from 0.32.2 (chip 0x509 = RTL8168EP): link up at gigabit, receive gate open, but the first transmit descriptor still owned by the card, 0 frames in, RX FIFO overflow flagged -> the card was not using its rings.
Changes: program ring addresses etc. BEFORE enabling the receiver/transmitter; set PCIDAC (64-bit addresses); MaxTxPacketSize 0x27 on newer chips. NICINFO now shows the ring address registers beside ours.
UNVERIFIED on real hardware until Joe tests.
