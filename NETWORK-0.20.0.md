# MOKI 64 0.20.0: networking

MOKI 64 can now use a network. It has a driver for the Intel e1000 network card and uses
**lwIP 2.2.1**, a small, free network library, for the rest. lwIP handles Ethernet, ARP, IP,
ICMP, UDP, DHCP, DNS and TCP.

## Trying it

`bash run.sh` now starts QEMU with an e1000 card on QEMU's built-in network. Nothing needs
setting up on your computer. In that network:

| Address | What it is |
|---|---|
| 10.0.2.15 | MOKI 64. It gets this address automatically (DHCP). |
| 10.0.2.2 | The virtual router, and your own computer. |
| 10.0.2.3 | The name server. QEMU passes questions on to your computer's. |

In the Console (full-screen, or the Console window on the desktop):

```
IPCONFIG                        the card, cable, address, gateway and name servers
IPCONFIG /RENEW                 ask for an address again
PING 10.0.2.2                   4 echo requests to the virtual router
PING -N 10 example.com          10 of them; PING -T keeps going until Esc
NSLOOKUP example.com            look a name up
FETCH http://example.com/       get a web page and show it
FETCH http://example.com/ C:\PAGE.HTM    ... or save it
FETCH http://example.com/ | MORE         ... a screen at a time
PCI                             list the hardware on the PCI bus
```

Esc (or Ctrl+C) stops PING, NSLOOKUP and FETCH. Control Panel > About This PC shows the
address too.

To start without a network card: `MOKIE64_NET=none bash run.sh`.

### Things to know

- **Pinging the internet** (for example `PING 8.8.8.8`) works through QEMU's network only if
  your Linux allows ordinary programs to send pings. Most current distributions do. Pinging
  10.0.2.2 always works.
- **Secure (https://) web pages are not supported yet.** That needs encryption (TLS), which
  is the next big step. Many sites now send plain http:// visitors to https://. FETCH says
  so when it happens.
- **FETCH shows the page's raw HTML.** The Browser on the desktop does not use the network
  yet.

## How it works

- **The card.** At start-up MOKI 64 scans the PCI bus for a supported Intel card (82540 to
  82547; QEMU's default is the 82540EM). It gives the card's registers their own uncached
  memory mapping and turns on DMA. It then sets up 32 receive and 32 transmit buffers.
  - The driver is `include/e1000.hpp`.
  - There are no interrupts. The card is checked ("polled") whenever MOKI 64 looks at the
    keyboard, and on every turn of the desktop loop.
- **lwIP.** lwIP runs in its threadless mode. `include/net.hpp` passes received frames to lwIP,
  sends lwIP's frames to the card and runs lwIP's timers. The timers use a millisecond
  clock, measured once at start-up against the PC's timer chip.
  - The settings are in `third_party/lwip-port/include/lwipopts.h`.
  - IPv4 only.
  - Memory is set aside when MOKI 64 is built: a 512 KiB heap and 128 packet buffers.
  - The TCP window is 32 full packets, with window scaling.
- **The commands** are in `kernel/net_commands.inc`. FETCH speaks HTTP/1.0 and:
  - follows up to 5 redirects;
  - decodes chunked replies;
  - keeps up to 4 MB.
- **lwIP itself** is in `third_party/lwip`, unchanged from the 2.2.1 release, with its
  licence. `third_party/lwip/MOKI64-NOTES.txt` lists exactly what is included.

## Tests

`sh test-net.sh` runs three sets of tests:

1. **The driver against a simulated e1000 card.** These cover:
   - start-up, with the hardware address read from the card's registers or from its EEPROM;
   - a card that does not answer;
   - sending and receiving many times round the rings;
   - full rings in both directions, frames with errors, and frames that are too long;
   - the cable state.

   The same set checks the URL and HTTP reply readers, including 20,000 random replies.
2. **The whole stack against Linux.** The simulated card is connected to a TAP interface,
   a virtual network cable into the Linux network stack. On the Linux side,
   `scripts/net_tap_test.py` hands out addresses (DHCP), answers name lookups and serves
   web pages. MOKI 64's side:
   - gets 10.0.2.15, the gateway and the name server by DHCP;
   - pings Linux, and gets no answer from an address with no machine on it;
   - finds names, gets "not found" for an unknown one, and survives an abandoned lookup;
   - downloads a page, a 404, a redirect, a chunked reply and a 3 MB file, byte for byte;
   - downloads the 3 MB file exactly again with 5% of all packets thrown away on purpose;
   - is refused by a closed port, stops a download half way and starts the next one;
   - stops at a small buffer without overrunning it;
   - answers 5 pings sent by Linux;
   - renews its address, and recovers after the cable is unplugged and plugged back in.
3. **The real console commands.** These run against Linux the same way: IPCONFIG, PING (with
   -N, -T and Esc), NSLOOKUP, FETCH (shown, saved to C:, replace yes/no, redirect, chunked,
   404, https, closed port, Esc, `| MORE` with Q), PCI and HELP. The transcript is in
   `docs/evidence/network-0.20.0/console-transcript.txt`.

Parts 2 and 3 need root and `/dev/net/tun`. Without them they are skipped and say so.

**Not tested here: MOKI 64 itself in QEMU.** QEMU isn't available in the workspace where this
was made. These parts only run in the real kernel and are not covered by the tests above:

- the PCI scan;
- the register mapping;
- the clock measurement.

`python3 scripts/net_acceptance.py` (after `bash build.sh`) boots MOKI 64 in QEMU and checks
PCI, PING 10.0.2.2, IPCONFIG and FETCH. It downloads a page and a 1 MB file served by your
computer. It also tries NSLOOKUP and a real web site, and just reports those, since they
need you to be online. If something goes wrong, `build/serial.log` has the network lines;
they start with `PCI:` and `NET:`.

## Real computers

The driver works with Intel 8254x cards: desktop and server cards, and the network chip of
many PCs from about 2000 to 2008.

Newer Intel chips (e1000e, igb, igc), Realtek, Broadcom and all Wi-Fi need their own drivers.
`PCI` shows which card a machine has; that is the first thing to ask a beta tester for.
