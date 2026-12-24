# TUEY 64 0.15.0 test sheet: work order

Run on your laptop after `bash build.sh` and `bash run.sh`. Write PASS or FAIL for each
line. Expected looks are in `docs/evidence/tuey-0.15/`.

| # | Do this | Expect | Status here |
| --- | --- | --- | --- |
| W01 | Look at the desktop | A TUEY 64 icon (blue tile, page, pencil) with its name, at the top right | Drawn on a software screen; real boot not run |
| W02 | Click the icon once, then click bare desktop | The icon gets a light blue highlight, then loses it | Logic checked |
| W03 | Double-click the icon | TUEY opens | Logic checked; real mouse timing not run |
| W04 | Look at TUEY's title bar | Rounded corners, shaded blue bar, small TUEY icon, title in bold proportional letters, drawn _ ☐ X buttons | Checked on software screen |
| W05 | Move the pointer over each title-bar button, then away | Each lights up; X turns red; they go back to normal when the pointer leaves | Checked on software screen; real hover not run |
| W06 | Minimize, restore (taskbar), maximize, un-maximize, close with the buttons | All work as before; when maximized the middle button shows two overlapping squares | Positions checked; real window manager not run |
| W07 | Click another window (or the desktop) so TUEY is behind | TUEY's title bar turns grey | Checked on software screen |
| W08 | Type a sentence; double-click a word; then triple-click | Double-click selects the word; triple-click the whole paragraph | Logic checked; real mouse timing not run |
| W09 | Ctrl+O; click a document once; then double-click a document | One click only selects; the double click opens it | Logic checked |
| W10 | In Ctrl+O, double-click `..` and then a folder | Each double click enters that folder; a single click only selects | Logic checked |
| W11 | Select text, click the font box, pick each font in turn | The list shows all 11 fonts, each in itself; the text changes; the font box shows the name in that font | Checked on software screen |
| W12 | Save a document that uses Pagella, restart MOKI64, open it | Fonts come back exactly. A 0.14.0 document still opens unchanged | Checked on RAM disk; real disk not run |
