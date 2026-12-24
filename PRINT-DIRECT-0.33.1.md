# 0.33.1: print straight to your Brother
1. In the Console (once):  PRINTER 192.168.1.114      (it asks the printer, then saves the address in C:\SYSTEM\PRINTER.CFG)
2. In Wordsmith or Bookkeeper: File > Print (Ctrl+P). Pages are drawn as 300 dpi grey dots and sent as image/pwg-raster
   (your printer's list: octet-stream, urf, jpeg, pwg-raster, brother-hbp; no PDF). Grey only (no colour yet).
3. Without that file, printing works as before (PDF to CUPS on the host computer in QEMU).
To go back to the CUPS way: delete C:\SYSTEM\PRINTER.CFG.
Tested on the host: pages decoded back from the raster match what was drawn; looked at page images. NOT yet tried on the real printer:
the printer may refuse the job; if so it shows an IPP status code to photograph.
