# TUEY 64 0.16.0 test sheet: ruler and tab stops

Run on your laptop after `bash build.sh` and `bash run.sh`. Write PASS or FAIL for each
line. Expected looks are in `docs/evidence/tuey-0.16/`.

| # | Do this | Expect | Status here |
| --- | --- | --- | --- |
| T01 | Open TUEY | A ruler under the toolbar with inch numbers 1, 2, 3... lined up with the text, grey margins at both ends, and a small box with an L at the right end | Drawn on a software screen; real boot not run |
| T02 | Type `Item`, Tab, `Qty`, Tab, `Price` on a few lines | Columns line up on the default half-inch stops | Logic checked |
| T03 | Click the ruler at 1½ inches | An L appears there; the second column jumps to 1½ inches; the status bar says "Left tab at 1.50 in" | Checked on software screen; real mouse not run |
| T04 | Click the small box at the right end of the ruler twice, then click the ruler at 3 inches | The box shows a reversed L; the prices end exactly at 3 inches | Checked on software screen |
| T05 | Drag the 1½-inch tab to 2 inches | The text moves as you drag; a dotted line runs down the page; it stays at 2 inches when you let go | Checked on software screen; real mouse not run |
| T06 | Press Ctrl+Z | The tab goes back to 1½ inches | Logic checked |
| T07 | Double-click a tab on the ruler | It changes kind (left → center → right) | Logic checked; real double-click timing not run |
| T08 | Drag a tab down onto the page and let go | It disappears | Checked on software screen |
| T09 | Format > Clear All Tabs; then View > Ruler twice | All tabs go; the ruler hides and comes back | Checked on software screen |
| T10 | Save a document with tabs, restart MOKI64, open it | The tabs and the lined-up columns come back exactly | Checked on RAM disk; real disk not run |
