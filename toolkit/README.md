# The MOKI 64 toolkit

Makes programs with a window for MOKI 64 (0.93.0 or newer), in C or C++.

## Make one
The easy way is on MOKI itself: Start menu, Moki Code (code/README.md). On Linux:

1. Write `NAME.c`. `examples/hello.c` is the smallest; `examples/setlist.c` has fields, a list, questions and a file.
2. `toolkit/build-app.sh NAME file.c [more files]` makes `build/apps/NAME.APP`. Names: up to 8 letters and digits, so that they fit on a thumb drive.
3. On MOKI: open the .APP from a thumb drive, a disc, the Dell or C:. To keep it, copy it to `C:\PROGRAMS` (Start menu, My Programs).

## How it works
`app_start` runs once and names the window. `app_draw` says what is in it:

    if(mk_button(20,60,140,"Press me"))n++;

draws the button and also answers whether it was pressed. The toolkit calls `app_draw` for each key and click (to let things answer) and to paint.
So change things only inside such an `if`. `app_tick` (after `mk_every`) is for clocks and games, `app_close` for asking before closing.
All calls are explained in `include/moki.h`.

## What there is
- C functions: string.h, stdlib.h (48 MB of memory), stdio.h (printf, no scanf; fopen, fgets, fprintf, fread, fwrite, fseek), math.h, ctype.h. Broken numbers (float, double) work.
- Files without a folder in the name go to the person's DOCUMENTS folder.

## What a program may do
Its own window, files (as the person who is logged in), the clipboard and the clock. No network, sound, settings or console: MOKI refuses those.
A crash closes only the program. If it hangs, its X closes it the second time.

## Limits
- One toolkit program (and Moki Code) is open at a time; opening another asks the first to close.
- The .APP file: 8 MB at most.
- No sound, no printing, no Open/Save box yet (`mk_files` gives a folder's list, to show with `mk_list`).

## Inside
`moki.cpp` (window, controls), `libc.cpp` (C functions), `moki.ld` (address 0x88000001000: part 17), `kernel/myprog.inc` (MOKI's side: events and calls).
`test-toolkit.sh` compares the C functions with Linux' own.
