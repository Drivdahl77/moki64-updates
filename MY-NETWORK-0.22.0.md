# My Network (MOKI 64 0.22.0)

My Network finds the devices on your home network — printers, routers, computers, phones,
TVs and so on — and shows what each one is and what it offers.

## Using it

- **Desktop:** Start menu → **My Network**, then click **Scan**. The Network box is filled in
  for you (for example `192.168.1.0/24`); you can type another one.
  - Devices appear as they are found. A scan of a normal home network takes about half a
    minute.
  - Each row shows the device's name, what kind of device it is, its own description (a
    printer's model, for example), what it offers (web page, printing, file sharing, …) and
    its address.
  - **Double-click** a device with a web page — a printer or the router — to open that page
    in the Browser. Printers show ink or toner levels and settings there.
  - Right-click: Open Web Page, Copy Address, Scan Again (or Stop Scanning), Copy List.
  - Keys: arrows, Home/End, Enter opens, F5 scans again, Esc stops.
- **Console:** `NETSCAN` scans your home network; `NETSCAN 192.168.1.0/24` scans a network you
  name. Esc stops.

## How it works

1. Pings every address on the network (twice, to catch sleepy devices).
2. Checks 22 common ports on every device that answered: web pages (80, 443, 8080), printing
   (IPP 631, raw 9100, LPD 515), SSH, Windows and Mac file sharing, AirPlay, iPhone sync,
   Chromecast, Synology, cameras (RTSP), DNS, Remote Desktop, MQTT, VNC and more.
3. Asks for each device's name (reverse DNS, which most home routers answer).
4. Reads the title of each device's web page and the name of its web server.
5. Knocks on a few common ports of addresses that did not answer pings, because many devices
   (Windows PCs, some phones) ignore pings.
6. Decides what each device is from all of this.

## Wi-Fi and QEMU

MOKI 64 runs inside QEMU, and on a computer that is on Wi-Fi it cannot join the home network
directly. Instead, `run.sh` tells MOKI which home network the computer is on, and MOKI checks
each address *through* the computer. That means:

- Devices are found by address, not by announcements. Broadcast discovery (Bonjour/mDNS,
  UPnP, NetBIOS) cannot pass through QEMU, so names come only from your router.
- Pings to your network need the same setting as pinging the internet (see
  NETWORK-0.20.0.md): `sudo sysctl -w net.ipv4.ping_group_range="0 2147483647"`. That setting
  is lost when the computer restarts. Without it, devices are still found by knocking on
  ports, but more slowly and only those with common ports open.
- Your own computer shows up as the router's address in QEMU's own network (10.0.2.2), and
  under its real address too.
- Only IPv4 is scanned. On a network bigger than /24 (for example 10.0.0.0/16), the 254
  addresses around the one you give are scanned.
- `MOKIE64_NET=none bash run.sh` still starts without a network card.

Scan only networks you own or are allowed to check.

## Rolling back

`bash rollback-to-0.21.0.sh` restores 0.21.0 (the Browser, without My Network) and rebuilds.

## Tests

`sh test-net.sh` (as root for the tests against Linux). See
docs/evidence/my-network-0.22.0/ for screenshots, the NETSCAN transcript and results.
