# Calculator (MOKI 64 0.24.0)

Open it from the start menu: **MOKI 64 → Calculator**. The tabs at the top switch between
**Basic** and **Scientific**; the window widens for Scientific.

## Basic

Digits, `+ - x /`, `=`, `%`, `+/-`, `1/x`, `x^2`, `sqrt`, `C` (clear all), `CE` (clear the
number being typed), `Back`, and memory: `MC MR M+ M- MS` (an **M** in the display means
something is stored).

- Usual precedence: `2 + 3 x 4 =` is 14.
- `=` again repeats the last operation: `2 x 3 = = =` gives 6, 18, 54.
- `%`: `200 + 10 %` is 20 (10 percent of 200), so `200 + 10 % =` is 220. Alone, `25 %` is 0.25.
- An operator pressed right after another one replaces it.
- The line above the number shows what has been entered, for example `12 + 7 x 2 =`.

## Scientific

Everything in Basic, plus: `sin cos tan asin acos atan`, `ln log`, `n!`, `e^x 10^x`, `x^y`,
`y root` (`27 y root 3 =` is 3), brackets `( )`, `pi`, `e`, and `EE` for powers of ten
(`1.5 EE 3` is 1500). The button at the top right switches **Degrees** / **Radians**.
In degrees, sin 180, cos 90 and friends come out exactly 0, and tan 90 is an error.

## Keyboard

| Key | Does |
|---|---|
| `0`-`9` `.` | type a number |
| `+ - * / ^` `( )` `%` | operators, brackets, percent |
| Enter or `=` | equals |
| Backspace / Del / Esc | Back / CE / C |
| `n` | change sign |
| `e` | EE |
| `s c t` | sin cos tan |
| `l g` | ln log |
| `!` `q` `r` `@` `p` | n!, x^2, 1/x, square root, pi |
| Ctrl+C / Ctrl+V | copy the result / paste a number (`$1,234.50` pastes as 1234.5) |

## How it works

The MOKI 64 kernel is built without floating point, so the calculator does its arithmetic
with the x87 math unit through inline assembly (`include/calc.hpp`): 80-bit numbers, about 19
significant digits inside, 12 shown, from about 1e-4932 to 1e+4932. It switches the x87 unit
on the first time the Calculator opens; nothing else in MOKI 64 uses it. The window is
`kernel/calc.inc`.

## Tests and rolling back

- `sh test-desktop.sh` runs `tests/calc.cpp` (the arithmetic against the C library's math, number
  text both ways, and hundreds of key sequences) and `tests/calc_gui.cpp` (the window, clicked
  and typed at; screenshots in build/calc-shots/).
- `bash rollback-to-0.23.0.sh` restores 0.23.0 and rebuilds.
