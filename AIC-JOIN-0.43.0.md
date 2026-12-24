# MOKI 64 0.43.0 - join a WPA2 Wi-Fi network (UNVERIFIED on real hardware)

Order on the laptop:
1. USB Wi-Fi card plugged in, boot MOKI 64.
2. `USB SWITCH` (once per power-on), then `AIC` (wakes the card and lists networks).
3. `AIC JOIN`. Type the number of your network, then the password (shown as stars). Nothing is saved.
Expected screen: CONNECTED TO THE ACCESS POINT, MESSAGE 1 RECEIVED / 2 SENT, MESSAGE 3 RECEIVED AND CHECKED / 4 SENT,
PAIRWISE KEY INSTALLED, GROUP KEY INSTALLED, JOINED "...".
If it stops early, the last line printed says where. A wrong password shows as: THE HANDSHAKE DID NOT FINISH.
Only WPA2-PSK with CCMP networks (the normal home setup). No IP address yet; that is the next version.
Rollback: use the 0.42.0 folder.
