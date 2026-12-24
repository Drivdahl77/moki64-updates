# 0.28.4 - Text files in Wordsmith, and talking to Wordsmith through Ruth

## 1. Opening text files from Moki Navigator
Double-click a file ending in .TXT, .TEXT or .TUI (or click it and press Enter). Wordsmith opens
with that file loaded. If you had unsaved work in Wordsmith it asks first, as it always does.
Right-click > Open does the same.

## 2. What you can tell Ruth while Wordsmith is open
Type in Ruth's window (or press Ctrl+Space and speak). Say the whole command as one sentence.

| Say | What happens |
|---|---|
| undo / undo that / undo three times | undoes the last change(s) |
| redo / put that back | brings the change back |
| find Smith in the document | opens the Find bar and selects the next "Smith" |
| find next / find previous | the next or previous match |
| replace cat with dog | replaces the next "cat" |
| replace all cat with dog | replaces every "cat" (one undo step) |
| erase the line | removes the line the cursor is on |
| delete the last word / last three words | removes words before the cursor |
| delete the next word | removes the word after the cursor |
| delete the last sentence / this paragraph | removes it |
| select all, copy, cut, paste | as the keys |
| make it bold / italic / underline, bigger, smaller | formats the selection |
| go to the top / go to the end | moves the cursor |

Notes
- "Delete", "erase" and "remove" all work. "Find my letter to Bob" (no "in the document") still
  searches your files, so the two do not clash.
- While Ruth is taking dictation (after "take a letter") these commands are carried out instead of
  typed, and everything else you say is still typed. "Scratch that" and "undo" still take out
  the last thing she typed.
- Every erase and replace can be undone, by voice ("undo") or with Ctrl+Z.

## Not tested on real hardware here
These were tested with the automatic test programs and by compiling the kernel. The sandbox cannot
boot MOKI 64, so please try the double-click and a few voice/typed commands and tell me what you see.
