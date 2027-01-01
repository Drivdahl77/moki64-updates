# What each MOKI 64 program is allowed to ask for

Written down in 0.66.52 (include/permissions.hpp). The tests check that no program's code asks for anything outside its row.
In the next step the kernel itself will refuse anything not on the list.

Every program may always draw its window, read the tick clock, set its title, and quit. Everything else is a permission.
A game can also keep one small file of its own, its score file, in the person's folder (0.112.0). The kernel chooses the name; the game cannot reach any other file with it.

| Program | Copy/paste | Files | File manager | Print | Internet | Home network | Server files (Z:) | Sound | Big memory | Settings | Background thread | Console | Clock |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Calculator | yes | | | | | | | | | | | | |
| Solitaire (and the other games) | | | | | | | | | | | | | |
| Console | | | | | | | | | | | | yes | |
| Edit | yes | yes | | | | | | | | | | | |
| Wordsmith | yes | yes | | yes | | | | | | | | | |
| Bookkeeper | yes | yes | | yes | | | | | | | | | |
| Player | | yes | | | | | | yes | | | | | |
| Moki Studio | yes | yes | | | | | yes | yes | yes | | yes | | |
| Browser | yes | yes | | | yes | | | | | | | | |
| Files | | yes | yes | | | | | | | | | | |
| My Network | yes | yes | | | | yes | | | | | | | |
| Settings | yes | yes | | | | | | | | yes | | | |
| Screensaver | | | | | | | | | | | | | yes |

## The file C:\APPS\PERMS.TXT (0.66.54)

The lists above are built into the kernel, and `APP INSTALL` also writes them to **C:\APPS\PERMS.TXT**, one line per program, for example:

    EDIT=CLIPBOARD,FILES

- The kernel reads this file the first time any program starts. A program named in the file uses the file's list; a program not named keeps the built-in list.
- If a line is not understood (an unknown program or word), that whole line is left out, so a typo can never give a program more than the built-in list. `APP PERMISSIONS` shows how many lines were left out and the first one.
- After editing the file, type `APP PERMISSIONS RELOAD` (or restart). `APP PERMISSIONS RESET` writes the built-in lists to the file again.
- `APP INSTALL` writes the file only when there is none, so your edits are kept.
- Words: CLIPBOARD FILES FILEMANAGER PRINT INTERNET HOMENETWORK SERVERFILES SOUND BIGMEMORY SETTINGS BACKGROUND CONSOLE CLOCK.
- Every program may always draw, read keys and the mouse, and quit.
- Honest limit: a program that is allowed FILES can write to this file too. That closes when the file service learns to protect C:\APPS (a later step).
