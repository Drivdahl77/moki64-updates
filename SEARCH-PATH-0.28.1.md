# MOKI 64 0.28.1: the search path, and Ruth opens files by type

## Opening a file by name

Say or type the name with its type, and Ruth opens the right program:

| You say | Ruth does |
|---|---|
| "open guitars.bks" / "open guitars dot bks" / "open guitars dot b k s" | Bookkeeper, with GUITARS.BKS |
| "open setlist dot tui" | Wordsmith, with SETLIST.TUI |
| "open notes dot txt" | Wordsmith, with NOTES.TXT |
| "open prices dot csv" | Bookkeeper, with PRICES.CSV |
| "open home page dot htm" | the Browser |
| "open guitars bks" | the same as "guitars dot bks" (the type is the last word) |
| "open guitars dot bks on drive B" | only drive B: |

You never need the folder. Ruth looks:

1. in each folder of the **search path**, in order (the first one that has it wins);
2. then anywhere else on C: and B: (if two files there have that name, she lists them and you
   say "open number 1" or click one);
3. if it is nowhere, she says so and tells you which folders she searched.

"Open guitars" (with no type) also looks in the search path first, and opens the GUITARS file
there if there is just one; otherwise it works as before (any file with "guitars" in its name).

## The search path

Up to 8 folders, searched in this order. To begin with it is:

    C:\DOCS
    C:\DOCS\TUEY
    C:\

It is kept in C:\SYSTEM\PATH.TXT (one folder per line), so it lasts across restarts.

### Control Panel > Search Path

The folders in order. A folder that does not exist right now is marked "(not there)" in red
(for example B: when no exchange disk is attached); it is skipped until it is back.

- Click a folder, then **Move Up**, **Move Down** or **Remove** (or press Delete).
- Click the box under "Add a folder", type a folder such as `C:\MUSIC` or `B:\`, press Enter or
  click **Add**. Typing `c:/music/` works too; it becomes `C:\music`.
- **Defaults** puts back the three folders above.

Up and Down move between Control Panel pages, as before; Search Path is between Ruth and About.

### Console

    PATH                         shows it:  PATH=C:\DOCS;C:\DOCS\TUEY;C:\
    PATH C:\DOCS;C:\MUSIC;B:\     sets it (semicolons between folders)
    PATH ;                       empties it (then Ruth searches everywhere)
    PATH /D                      puts back the usual three
    HELP PATH

Folders that are missing are listed after it as `NOT FOUND: ...`. A folder on any drive but C: or B:
is refused, and nothing changes.

### Ruth

- "What's my search path?" / "where do you look for files?"
- "Add the guitars folder to my search path": she finds a folder called GUITARS on C: (the
  shortest path if there are several), or at the top of B:.
- "Add C:\MUSIC\GEAR to my search path": typed, exactly as written.
- "Remove music from my search path" (by its name or its full path).
- "Reset my search path" (the usual three) / "clear my search path" (empty).
- "Open search path settings": the Control Panel page.

## The Open boxes

In Wordsmith and Bookkeeper, File > Open: if you type just a name (no folder) and it is not in
the folder shown, the search path is tried too. So `guitars.bks` opens from C:\MUSIC if
C:\MUSIC is on the path.

## Tests

`sh test-ruth.sh` (194 parser checks, 223 GUI checks including Bookkeeper, Wordsmith, the
Console's PATH and the Control Panel page; screenshot build/ruth-shots/40-search-path-page.ppm),
`sh test-book.sh` (the Open box), `sh test-desktop.sh` (Control Panel pages) and
`python3 scripts/phase10_suite.py` (HELP PATH). Roll back with `bash rollback-to-0.28.0.sh`.
