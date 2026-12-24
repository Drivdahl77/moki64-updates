# DIR switches (0.17.1)

DIR now takes the MS-DOS switches, on both drives and in the full-screen console as well as
the Console window. Type `DIR /?` for a summary.

    DIR [drive:][path][pattern] [/P] [/W] [/D] [/S] [/B] [/L] [/X] [/C] [/N] [/4]
        [/A[[:]attributes]] [/O[[:]order]] [/T[[:]C|A|W]]

| Switch | What it does |
|---|---|
| `/P` | Pauses after each screen. Any key goes on; Esc stops the listing. |
| `/W` | Wide list: names across the screen, with folders in [brackets]. |
| `/D` | Like /W, but sorted down the columns. |
| `/S` | Includes every subfolder: one block per folder that has matches, then TOTAL FILES LISTED. |
| `/B` | Bare: names only. With /S, full paths, one per line. |
| `/L` | Names in lowercase. |
| `/X` | Shows the short 8.3 name beside long names (B: only). |
| `/C`, `/-C` | Thousands separators on (the default) or off. |
| `/A` | Everything, including hidden and system files. |
| `/A:attrs` | Only entries with these attributes. `D` folders, `H` hidden, `S` system, `R` read-only, `A` archive. A minus means "not": `/A:-D` lists files only, `/A:HD` hidden folders. |
| `/O:order` | Sort by `N` name, `E` extension, `S` size, `D` date, `G` folders first. A minus reverses that key: `/O:-S` puts the largest first. `/O` alone is `/O:GN`. |
| `/T:C`, `/T:W` | Show and sort by the date created, or last written (the default). `/T:A` shows the last written date, because the access date isn't kept. |
| `/N`, `/4` | Accepted. MOKI64 always lists long names and four-digit years. |
| `/Q`, `/R` | Explained and refused: MOKI64 files have no owners or alternate streams. |

You can combine switches in several ways:
- Write them separately or joined: `DIR /S /W` is the same as `DIR /S/W`.
- Put them straight after the command: `DIR/W`.
- Turn one off with a minus: `/-P`.
- Put them before or after the path.

DIR can take up to seven words after it, counting each switch and the path. Joined switches such
as `/S/W/B` count as one word. Other commands still take at most four words in all.

## Defaults

With no switches, the listing looks as it always has:
- Folders come first, then files, each sorted by name.
- Each folder ends with a count of files, folders and bytes. On C:, the free space follows.

There are three changes:
- **Thousands separators.** Sizes have them now. Use `/-C` to remove them.
- **Date column on B:.** Listings on B: now show each entry's date and time.
- **Hidden files on B:.** As in DOS, hidden and system files on B: are left out unless you use `/A`.

## C: and B:

**B: (FAT32)** keeps dates, short names and attributes, so every switch works fully there.

**C: (JoeFS)** keeps no dates, short names, or hidden, system, read-only or archive bits. On C::
- There is no date column.
- `/X` adds nothing.
- `/O:D` falls back to name order.
- Only `/A:D` and `/A:-D` make a difference.

## Paths that start with /

MOKI64 also uses `/` between folders, so DIR tells a path and a switch apart:
- A word that reads as switches is a switch. `/S` and `/O:-S` are switches.
- Anything else is a path. `/Sort` and `/DOCS` are folders.
- To list a folder whose name is also a switch, such as one called `S`, write it as `C:\S` or `\S`.
- If a word is neither a folder nor a valid switch, DIR says `INVALID SWITCH`, as DOS does.

## Tests

`tests/dir_switches.cpp` runs 130 checks through the real command dispatcher:
- **C::** a RAM-disk JoeFS.
- **B::** a FAT32 image the test builds itself, with a long file name, hidden and system files,
  dates and nested folders.

It is included in `scripts/phase10_suite.py`. All the earlier host tests still pass, as do
the TUEY, Console and Bookkeeper tests, and the kernel builds in all five configurations.

Not run in QEMU here. To try it:
- `DIR /W`, `DIR /S`, `DIR /S /B`, `DIR /O:-S` and `DIR /P` on C:.
- `DIR /A` and `DIR /X` on a B: disk.
- The same commands in the desktop's Console window.

Rollback: `sh rollback-to-0.17.0.sh`.
