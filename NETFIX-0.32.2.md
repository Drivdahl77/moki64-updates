# 0.32.2: wired network fix attempt + NICINFO
The first real test (0.32.0): cable CONNECTED but DHCP never got an answer. Newer Realtek chips shut an incoming-frame gate on reset; this opens it.
NICINFO shows the card's own counters and PHY registers. UNVERIFIED on real hardware until Joe tests.
