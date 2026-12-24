# Printing from Wordsmith and Bookkeeper (MOKI 64 0.23.0, 0.24.0)

Wordsmith and Bookkeeper can print. Choose **File → Print...** or press **Ctrl+P**. The status
bar says "Printing..." and then "Sent to HomePrinter: 2 pages". The desktop keeps working while
it sends.

## Before the first print (on the computer, once)

MOKI 64 sends the document to the print service on the computer it runs on (CUPS), and that
prints it on your printer. The printer must be set up there first, and be the default:

```sh
sudo apt install cups
sudo systemctl enable --now cups
sudo lpadmin -p HomePrinter -E -v ipp://192.168.1.114/ipp/print -m everywhere
lpoptions -d HomePrinter
echo "test" | lp          # paper comes out: it is ready
```

Then start MOKI 64 as usual with `bash run.sh`.

## What gets printed from Bookkeeper (0.24.0)

- The page of the workbook you are looking at: everything from A1 to the last cell used.
- US Letter with half inch margins, light grid lines, the same column widths and row heights
  as on screen. Numbers, dates and text look as they do on screen (including `####` when a
  number does not fit its column); fonts, bold, italic, underline, text colours and fill
  colours are kept. Long text runs on over empty cells to its right, as on screen.
- A sheet wider or taller than the paper is printed on several pages: down first, then across.
- Charts, column letters and row numbers are not printed.

## What gets printed from Wordsmith

- US Letter paper with 1 inch margins. Lines break exactly where they break on screen in a
  6.5 inch wide window, and pages break when 9 inches of text are full.
- Fonts: the serif families (DejaVu Serif, Liberation Serif, Caladea, Crimson Text, Pagella)
  print as Times, DejaVu Mono as Courier, and the others as Helvetica. Sizes, bold, italic
  and underline are kept. Printed text is a little narrower than on screen.
- Tab stops line up: left, center and right.

## How it works

1. The document or sheet becomes a PDF in memory when you choose Print (`include/print.hpp`).
2. MOKI 64 asks CUPS which printer is the default (CUPS-Get-Default). If there is none, it
   uses HomePrinter.
3. It sends the PDF with IPP Print-Job. In QEMU's network the computer is 10.0.2.2; a
   connection there reaches the computer's own port 631, where CUPS listens.
   (`kernel/print.inc`)

## When it does not print

| Message | What to do |
|---|---|
| Could not reach the print service on your computer (CUPS) | `sudo systemctl start cups` on the computer |
| Your computer has no printer called ... | `lpoptions -d HomePrinter` on the computer |
| MOKI 64 has no network card | Start with `bash run.sh`, not `MOKIE64_NET=none` |
| The network is busy loading a web page | Wait for the Browser to finish, then print |

Jobs that CUPS accepted but did not print show up with `lpstat -t` on the computer.

## Tests and rolling back

- `sh test-tuey.sh` builds a styled two-page document PDF (build/print-test.pdf) and a
  four-page sheet PDF (build/print-sheet.pdf), checks them with qpdf and checks the IPP messages.
- `sh test-net.sh` (as root) sends a 2 MiB job over the real network stack to a pretend CUPS
  and checks every byte arrived.
- `bash rollback-to-0.22.0.sh` restores 0.22.0 and rebuilds.
