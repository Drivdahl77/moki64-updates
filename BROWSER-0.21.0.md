# MOKI 64 0.21.0: the Browser

The Browser opens web pages over the network (`http://`), and HTML or text files from drive
C:. Open it from the start menu (**Browser**) or the globe on the taskbar.

## Using it

- **Going somewhere:** click the address box (or press **Ctrl+L**), type an address and press
  **Enter**.
  - `http://` can be left out.
  - `C:\PAGE.HTM` opens a page saved with FETCH.
  - `about:home` is the home page.
- **Links:** they are blue and underlined. Point at one to see where it goes (in the status
  bar); click to follow it.
- **Buttons:** Back, Forward, Reload (it becomes Stop while a page loads) and Home.
- **Keys:**

  | Key | What it does |
  |---|---|
  | Backspace or Alt+Left | Back |
  | Alt+Right | Forward |
  | F5 | Reload |
  | Esc | Stop loading |
  | Up and Down arrows | Scroll |
  | Page Up, Page Down and Space | Scroll a screen at a time |
  | Home and End | Top and bottom of the page |

- **Mouse:** the wheel scrolls. You can drag the scroll bar, or click above or below its
  handle.
- **Right-click on the page:**
  - Open Link and Copy Link Address (when you right-click a link);
  - Back, Forward, Reload or Stop, and Home;
  - Copy Page Address;
  - Copy Page Text: the page as plain text, ready to paste into Wordsmith.

## What pages look like

These are shown:

- headings (6 sizes) and paragraphs;
- bold, italic, underlined and struck-out text;
- code and preformatted text, in a monospaced font;
- links;
- bulleted and numbered lists, nested;
- block quotes and definition lists;
- simple tables, one row per line with the cells spaced apart;
- horizontal lines.

Pictures show as their description in grey, for example `[A photo of a cat]`.

Some things are dropped or simplified:

- **Characters:** the fonts have the 95 standard keyboard characters. Accented letters become
  plain letters (café becomes cafe), curly quotes become straight ones, and other symbols
  become their nearest plain text. Characters with no such form (Chinese, for example) show
  as `?`.
- **Not supported yet:** pictures, colors and page styles (CSS), scripts (JavaScript), forms,
  frames and secure `https://` pages.
- **Very long pages** (more than about 160,000 words) are cut, and the status bar says so.

## Secure sites (https://)

Most big sites now only work over `https://`. MOKI 64 cannot open these yet: that needs TLS
encryption, the next big step. When the Browser meets one, it shows a page that says so.

Until then, these sites work well:

| Site | What it is |
|---|---|
| http://frogfind.com/ | A search engine for old computers. It turns many modern (https) pages into simple ones. |
| http://68k.news/ | The day's news, as simple pages. |
| http://wiby.me/ | A search engine for simple, classic web sites. |
| http://info.cern.ch/ | The first web site, from 1991. |
| http://neverssl.com/ | A site made to work without https. |

Other people run these sites, so they may change.

## How it works

- **`include/html.hpp`** is the page engine.
  - It reads HTML into a list of words, spaces and breaks. Tags with the same meaning are
    grouped together, and broken HTML (tags never closed, stray `<`) is read the forgiving
    way browsers do.
  - It lays the words out into lines for a width, using the real font widths.
  - It also turns a link's address into a full address, for example `../a.html` on
    `http://x/b/c.html` becomes `http://x/a.html`.
- **`kernel/web.inc`** is the window: drawing, the mouse and keyboard, the history, and loading.
  A load moves one step each time round the desktop loop: waiting for an address, looking up
  the name, then receiving the page. The desktop never freezes, and Stop works at any point.
- **`kernel/web_menu.inc`** is the right-click menu.
- The network side is the same lwIP and HTTP code as FETCH (`include/net.hpp`). Both now finish
  as soon as the whole page has arrived, for servers that keep the connection open.
- **Limits:** a page can be up to 4 MB. The Back and Forward lists hold 40 pages each, and
  each page remembers where it was scrolled to.

## Tests

`sh test-net.sh` builds and runs these, along with the 0.20.0 network tests:

- **`tests/html.cpp` (179,000 checks), the page engine.**
  - Every kind of tag, entities, UTF-8 and Latin-1 text.
  - Skipped scripts and styles; broken HTML.
  - 3,000 random pages: no crashes, and every word printable.
  - The size limits on huge pages.
  - Line breaking, including words longer than a line.
  - Finding links under the pointer, and resolving relative addresses.
- **`tests/web_gui.cpp`, the Browser window.** It uses the real fonts and drawing code, and
  checks these without the network:
  - the home page and hovering over links;
  - the page shown when there is no network;
  - Back and Forward;
  - the address box: typing, editing keys, https, ftp and unknown drives;
  - pages and text files from C:, including links between pages on C:;
  - scrolling with keys, the wheel and the scroll bar (clicked and dragged);
  - returning to the same scroll position after Back;
  - re-flowing when the window is resized;
  - the right-click menu and the text it copies.
- **The same test over the network** against a real Linux web server:
  - a page with a title, entities, curly quotes, a picture description and a script that
    must not show;
  - relative and `../` links;
  - a redirect, and a redirect to https;
  - plain text, a binary file, a 404, an unknown server and a refused connection;
  - a slow page stopped with Esc, then reloaded and stopped with the button;
  - the Home button.

**Not run here:** the Browser inside MOKI 64 in QEMU, because QEMU is not available in the
workspace where this was made. `scripts/gui_acceptance.py` opens and closes the Browser in
QEMU. To try it by hand, run `bash run.sh`, open the Browser and click the first web site on
the home page.
