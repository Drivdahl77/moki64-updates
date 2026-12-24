# Bookkeeper 0.17.0 hands-on test sheet

Build and start MOKI64 (`bash build.sh && bash run.sh`). Tick each line.

1. [ ] The desktop shows a green Bookkeeper icon under the TUEY 64 icon. Double-click it: the
   Bookkeeper window opens with "Bookkeeper - Untitled".
2. [ ] Type `Item` Tab `Cost` Enter. The cursor lands in A2.
3. [ ] Enter three rows: `Paper` Tab `12.50`, `Ink` Tab `$30`, `Stamps` Tab `1,250`.
   `$30` shows as currency and `1,250` with a comma.
4. [ ] In B5 click the Σ button. The cell shows `=SUM(B2:B4)`. Press Enter: 1292.5.
5. [ ] In B6 type `=`, click B2, type `*`, click B3, press Enter: 375.
6. [ ] Select B2:B5. The status bar shows Sum, Average and Count. Click $: currency.
7. [ ] Ctrl+B on A1:B1. Pick a fill colour from the toolbar. Choose another font.
8. [ ] Drag the border between A and B to widen A. Double-click it: it fits the text.
9. [ ] Select A2:B4 and click the bar chart button. A chart appears beside the data. Drag it,
   resize it by its corner, then change it to a line chart from the Chart menu.
10. [ ] Change B2 to 100: the total and the chart update.
11. [ ] Ctrl+Z several times: each step comes back.
12. [ ] Ctrl+S, type `Budget`, Enter. The title shows Budget.BKS.
13. [ ] File > Export as CSV, Enter. In Files, Budget.CSV appears.
14. [ ] Ctrl+N, then Ctrl+O and double-click Budget.BKS: everything is back, including the
   chart, colours and widths.
15. [ ] Type something, then click the close button. Bookkeeper asks to save. Choose Cancel,
   then close again and choose Don't Save.
16. [ ] In Files, double-click Budget.CSV: it opens in Bookkeeper with the values only.
17. [ ] Maximize, minimize and restore the window, and scroll with the wheel and scroll bars.
18. [ ] TUEY 64, Files and the Console still work as before.
