Drive C on a real drive (new in 0.31.0): make a partition named MOKI64 with GParted; see DRIVE-C-0.31.0.md. Roll back with `bash rollback-to-0.30.2.sh`.

PARTITIONS (new in 0.30.2): type PARTITIONS to see what is on the drive. See PARTITIONS-0.30.2.md. Roll back with `bash rollback-to-0.30.1.sh`.

DISKINFO (new in 0.30.1): type DISKINFO to see your drive's model and size. See DISKINFO-0.30.1.md. Roll back with `bash rollback-to-0.30.0.sh`.

DISKS (new in 0.30.0): type DISKS in the Console to look at the storage controllers. See DISKS-LOOK-0.30.0.md. Roll back with `bash rollback-to-0.29.3.sh`.

USB auto-start, SHUTDOWN and REBOOT (new in 0.29.3): see USB-AUTO-POWER-0.29.3.md. Roll back with `bash rollback-to-0.29.2.sh`.

# MOKI 64

Extract the ZIP into a new folder and open a terminal there:

```sh
bash build.sh
bash run.sh
```

If dependencies are missing: `bash setup.sh`.
Console recovery: `bash run-console.sh`.
Press `Ctrl+Alt+F` to enter or leave full screen.

Search path (new in 0.28.1): "Ruth, open guitars.bks" opens Bookkeeper with that file, found
through the search path (Control Panel > Search Path, or `PATH` in the Console) or anywhere on
C: and B:. See SEARCH-PATH-0.28.1.md. Roll back with `bash rollback-to-0.28.0.sh`.

Bookkeeper and Wordsmith (new in 0.28.0): resize several selected columns at once, type a
column width (right-click a column letter, or Ctrl+W), tabs inside a cell (Ctrl+Tab), Copy Format
and Paste Format (the brush, Ctrl+Shift+C / Ctrl+Shift+V), and the three most recent files at the
top of both File menus. See BOOKKEEPER-0.28.0.md. Roll back with `bash rollback-to-0.27.0.sh`.

Ruth (new in 0.27.0): MOKI 64's assistant, named for Ruth, who designed the MOKI 64 logo. Press
Ctrl+Space (or click Ruth on the taskbar) and type, or say "Ruth" when the voice helper is set
up: "take a letter to John", "show the documents I wrote on November 3rd", "open number 2",
"what's 15 percent of 80", "remind me in 10 minutes to call Bob", "back up my documents to
drive B", "help". In the Console: `RUTH WHAT TIME IS IT`. See RUTH-0.27.0.md.

Drive B: can be written (new in 0.27.0): copy, save, rename, move and delete on the FAT32
exchange disk from the Console, Files, Wordsmith and Bookkeeper (type `B:\` in Open or Save).
run.sh keeps your own exchange.img. Drive C: now keeps file dates. See B-DRIVE-0.27.0.md.
Host tests: `sh test-ruth.sh`. Roll back with `bash rollback-to-0.26.0.sh`.

Secure pages (new in 0.25.0): the Browser and FETCH open https:// addresses. run.sh starts a
small helper on your computer that makes the secure connection and checks each site's
certificate. See SECURE-PAGES-0.25.0.md.

Calculator (new in 0.24.0): start menu > Calculator. Basic and Scientific (sin, cos, tan and
their inverses, ln, log, powers, roots, n!, brackets, memory), with the mouse or the keyboard.
See CALCULATOR-0.24.0.md.

Printing (new in 0.23.0, Bookkeeper in 0.24.0): in Wordsmith or Bookkeeper choose File > Print
or press Ctrl+P. MOKI 64 hands the document to the print service (CUPS) on the computer, which
prints it on your printer. Set the printer up there once first; see PRINT-0.23.0.md.

My Network (new in 0.22.0): open My Network from the start menu and click Scan to see the
printers, routers, computers and other devices on your home network. Double-click the printer
to open its web page. In the Console, type `NETSCAN`. Works on Wi-Fi. See MY-NETWORK-0.22.0.md.

Web browser (new in 0.21.0): open Browser from the start menu or the globe on the taskbar,
type an http:// address and press Enter. It shows headings, paragraphs, lists, tables and links,
with Back, Forward, Reload and Home. Secure https:// pages work since 0.25.0. See BROWSER-0.21.0.md.

Networking (new in 0.20.0): MOKI 64 now has an Intel e1000 network card driver and the lwIP
network stack. In the Console, try `IPCONFIG`, `PING 10.0.2.2`, `NSLOOKUP example.com` and
`FETCH http://example.com/`. `PCI` lists the hardware. QEMU now starts with a network card;
`MOKIE64_NET=none bash run.sh` starts without one. See NETWORK-0.20.0.md.
Host tests: `sh test-net.sh` (run it as root to include the tests against Linux).

Wordsmith word processor (called TUEY 64 before 0.19.1): click the Wordsmith button at the
right end of the taskbar.
It has 11 fonts, sizes, bold, italic and underline; double-click its desktop icon
(top right) to start it. It has a ruler with left, center and right tab stops.
See TUEY-0.16-RULER.md, TUEY-0.15-WORK-ORDER.md, TUEY-PHASE2-SUMMARY.md
and TUEY-PHASE1-SUMMARY.md.

Bookkeeper spreadsheet: double-click its green desktop icon, click the Bookkeeper
button on the taskbar, or double-click a .BKS or .CSV file in Files. It has formulas,
cell formatting, bar and line charts, and saves .BKS sheets and CSV.
See BOOKKEEPER-PHASE1.md. Host tests: `sh test-book.sh`.
Bookkeeper has 90 functions (SUMIF, VLOOKUP, PMT and more); press F3 in Bookkeeper to pick
one, or see BOOKKEEPER-FUNCTIONS.md.
Workbooks have pages (tabs along the bottom; formulas like `=January!B12`); see
BOOKKEEPER-PAGES.md.
Text in Bookkeeper can use any of 11 fonts (the first box on the toolbar) at 8 to 36 pt (the
box next to it, or the big and small A buttons, or Ctrl+] and Ctrl+[). Rows grow to fit. See
BOOKKEEPER-FONTS-0.19.2.md.

The start menu (MOKI 64 button, or Ctrl+Esc) lists every program. The Control Panel sets the
time zone, clock style, desktop colour and mouse; click the taskbar clock to open it. See
CONTROL-PANEL-0.18.md. Host tests: `sh test-desktop.sh`.

Copy and paste work between Wordsmith and Bookkeeper, and right-clicking opens a menu in
Wordsmith, Bookkeeper, the Console and on the desktop. See CLIPBOARD-0.19.md.

The logo now reads MOKI 64 and the word processor is called Wordsmith; see
RENAME-0.19.1.md.

DIR takes the MS-DOS switches (/P /W /S /B /A /O and more); type `DIR /?` or see
DIR-SWITCHES-0.17.1.md.
Add `| MORE` to any command to see its output a screen at a time (`DIR /S | MORE`);
`MORE FILE` pages a file. Space: next screen, Enter: next line, Q: stop.

Click Files for the read-only file browser. Click Terminal for the existing
full-screen shell; type `DESKTOP` to return. `Ctrl+Esc` opens the menu, and
`Ctrl+Alt+T` reaches the console without a mouse.

First launch makes a verified GUI trial copy of the established data disk.
Your established disk is preserved; candidate changes remain in the trial copy.
Use `SHUTDOWN` in Terminal when finished.

See [README-GUI.txt](README-GUI.txt) for controls,
[GUI-RELEASE-NOTES.md](GUI-RELEASE-NOTES.md) for implementation and limitations,
and [TEST_RESULTS.md](TEST_RESULTS.md) for evidence. Terminal uses a full-screen
handoff in this phase; web browsing is future work.

Dependencies: x86-64 Linux, Python 3 with Pillow, g++, gcc, binutils, xorriso,
qemu-system-x86, qemu-system-gui (SDL display), and OVMF. Existing FAT32 tests also use dosfstools and mtools.
No Linux desktop or online account is needed inside MOKIE64.

GUI acceptance on disposable images: `python3 scripts/gui_acceptance.py`.
That suite includes a real ten-minute idle test. Older `test.sh` scripts and
historical reports include checks tied to earlier version strings; the GUI
acceptance report is authoritative for this candidate.
