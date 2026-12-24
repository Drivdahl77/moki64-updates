# TUEY 64 Phase 2 test sheet: fonts and formatting

Run on your laptop after `bash build.sh` and `bash run.sh`. Write PASS or FAIL for each
line. "Status here" says what was already checked on the build machine without booting MOKI64.
Screenshots of the expected look are in `docs/evidence/tuey-p2/`.

| # | Do this | Expect | Status here |
| --- | --- | --- | --- |
| R01 | Click **TUEY 64** on the taskbar | Menus File, Edit, View, **Format**, Help; under them a toolbar: Sans, Serif, Mono, "12 pt", a small and a big A, B, I, U. Sans is lit | Drawing checked on a software screen; real boot not run |
| R02 | Type a few sentences | Text is in a proportional font (narrow i and l, wide m and W), wraps at the right edge between words | Checked on software screen |
| R03 | Type `Title`, press Enter. Select the word (Shift+Home), press **Ctrl+B**, then **Ctrl+]** three times | "Title" turns bold and grows to 24 pt; its line gets taller; the status bar note says "Sans 24 pt Bold" | Logic and drawing checked; real keyboard not run |
| R04 | Select a word, click **Serif**, then **I** and **U** | The word changes to the serif font, italic, underlined; the Serif, I and U buttons are lit | Checked on software screen; real mouse not run |
| R05 | Click the **size box**, choose **36 pt** | A list of sizes 8 to 36 pt opens under the box; picking one changes the selection and closes the list. Clicking elsewhere only closes the list | Checked on software screen |
| R06 | With nothing selected, press Ctrl+I and type, then Ctrl+I again and type | The first words are italic, the later ones are not | Logic checked |
| R07 | Press **Ctrl+A** | The size box shows `--` and no font button is lit if the document mixes sizes and fonts | Checked on software screen |
| R08 | Open the **Format** menu with Alt+O; use the arrows and Enter to choose **Mono Font** | The menu shows a mark beside formats the selection already has; the selection turns monospaced | Checked on software screen |
| R09 | Press **Ctrl+Z** a few times | Each formatting change is undone in turn and the text it applied to is selected again | Logic checked |
| R10 | Copy a bold word and paste it into plain text | The pasted word stays bold | Logic checked |
| R11 | Select some text, press **Ctrl+Space** | All formatting is removed (Sans 12 pt, no bold, italic or underline) | Logic checked |
| R12 | Save a formatted document as `fancy` (Ctrl+S) | Title shows `fancy.TUI`, status bar "Saved fancy.TUI (disk N ms, list M ms)". Tell me N and M | Logic checked on RAM disk; real disk not run |
| R13 | Shut down MOKI64, `bash run.sh` again, open TUEY, Ctrl+O, open `fancy.TUI` | Every font, size, bold, italic and underline is back exactly as saved | RAM-disk restart checked; real restart not run |
| R14 | Open a document you saved with 0.13.x (plain text) | Opens as before, in Sans 12 pt. Saving it without adding formatting keeps it plain text: `TYPE` in the Console shows it normally | Logic checked |
| R15 | Make a document with several 36 pt lines and many small lines; scroll with the wheel, the scroll bar, Page Up/Down; click inside a big line | Scrolling is smooth, the cursor stays visible, clicks land where you click, the caret is as tall as the text | Checked on software screen; real mouse not run |
| R16 | Resize TUEY narrow and wide; maximise it | Text re-wraps; toolbar buttons that do not fit are hidden rather than overlapping | Checked on software screen |
| R17 | Type quickly in a long formatted document | Typing keeps up. **Tell me if it feels slower than 0.13.4** | Not checked (needs real speed) |
| R18 | In the Console window, type `checkdisk` | Reports the disk as valid | Not run |
