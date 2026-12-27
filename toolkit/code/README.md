# Moki Code

Write programs for MOKI on MOKI itself (0.95.0): Start menu, Moki Code. No other computer is needed.

- **Run** (F5) saves the text, compiles it, puts `C:\PROGRAMS\NAME.APP` in place and starts it. Somebody who may not write there gets the .APP beside the .C file.
- A mistake: the line turns red and the message stands below; click it to go there. TinyCC stops at the first mistake it cannot go on after, so more may follow.
- A crash: the line where the program stopped is shown the same way. A program that never ends: Run again, or its X twice.
- **New** has examples, **Help** shows everything a program can use (`toolkit/include/moki.h`).
- Keys: Ctrl+S save, Ctrl+O open, Ctrl+N new, Ctrl+Z / Ctrl+Y undo and redo, Ctrl+X C V A, Ctrl+F find (F3: next), Tab and Shift+Tab move lines in and out, Ctrl with arrows, Home and End for words and the ends of the text.
- A program is one .C file; `#include "other.h"` (or another .C) from the same folder works. Plain C (C11, most of it), not C++.
- A program with `main()` and no `app_draw` gets a window that shows what it prints. There is no typing into such a program (no scanf): use `mk_field`.

## Inside
`code.c` the editor, `cc.c` the compiler as one function (TinyCC, `third_party/tinycc`, LGPL 2.1; one line in tcc.h differs), `main.c` the window for `main()`,
`files.S` the headers and examples inside, `build.sh` makes it all. `kernel/myprog.inc`: part 18 and a window of its own; calls 112 (run this program) and 113 (which file to open) are only for it.
`./test-code.sh` tests the compiler with right and wrong programs and the editor with random work.
