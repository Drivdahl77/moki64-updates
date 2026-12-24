# Bookkeeper functions (0.17.3)

Bookkeeper has 90 functions: the 19 from 0.17.0 and 71 new ones.

**Finding them:** press **F3**, click the **fx** button beside the formula bar, or choose
Edit > Insert Function (also Help > Functions).
- The list shows every function by group, with what it does.
- Enter, or a double-click, puts `NAME(` into the cell.
- Then type the arguments, or click cells to put their references in.

**While you type a formula,** the status bar shows the syntax of the function the cursor is in,
for example `SUMIF(range, criteria, [sum_range])`. Arguments in [brackets] can be left out.

## Math

| Function | What it does |
|---|---|
| `ABS(number)` | The number without its sign |
| `CEILING(number, [multiple])` | Rounds up to a multiple |
| `EVEN(number)` | Rounds up to an even whole number |
| `FACT(number)` | Factorial: 1 x 2 x ... x n |
| `FLOOR(number, [multiple])` | Rounds down to a multiple |
| `INT(number)` | Rounds down to a whole number |
| `MOD(number, divisor)` | The remainder after dividing |
| `ODD(number)` | Rounds up to an odd whole number |
| `PI()` | 3.14159265359 |
| `POWER(number, power)` | A number raised to a power |
| `PRODUCT(number1, ...)` | Multiplies the numbers |
| `QUOTIENT(number, divisor)` | The whole part of a division |
| `ROUND(number, places)` | Rounds, halves away from zero |
| `ROUNDDOWN(number, places)` | Rounds toward zero |
| `ROUNDUP(number, places)` | Rounds away from zero |
| `SIGN(number)` | 1, 0 or -1 |
| `SQRT(number)` | The square root |
| `SUM(number1, ...)` | Adds numbers and ranges |
| `SUMPRODUCT(range1, range2, ...)` | Multiplies ranges item by item, then adds |
| `SUMSQ(number1, ...)` | Adds the squares |
| `TRUNC(number, [places])` | Cuts off decimals |

## Statistics

| Function | What it does |
|---|---|
| `AVERAGE(number1, ...)` | The mean of the numbers |
| `COUNT(value1, ...)` | How many numbers there are |
| `COUNTA(value1, ...)` | How many cells are not empty |
| `COUNTBLANK(range)` | How many cells are empty |
| `LARGE(range, k)` | The k-th largest number |
| `MAX(number1, ...)` | The largest number |
| `MEDIAN(number1, ...)` | The middle number |
| `MIN(number1, ...)` | The smallest number |
| `MODE(number1, ...)` | The most common number |
| `RANK(number, range, [ascending])` | Position of a number in a list |
| `SMALL(range, k)` | The k-th smallest number |
| `STDEV(number1, ...)` | Standard deviation of a sample |
| `STDEVP(number1, ...)` | Standard deviation of everything |
| `VAR(number1, ...)` | Variance of a sample |
| `VARP(number1, ...)` | Variance of everything |

## Conditional

| Function | What it does |
|---|---|
| `AVERAGEIF(range, criteria, [avg_range])` | Averages the cells that meet a test |
| `AVERAGEIFS(avg_range, range1, criteria1, ...)` | Averages where every test is met |
| `COUNTIF(range, criteria)` | Counts the cells that meet a test |
| `COUNTIFS(range1, criteria1, ...)` | Counts where every test is met |
| `MAXIFS(max_range, range1, criteria1, ...)` | Largest where every test is met |
| `MINIFS(min_range, range1, criteria1, ...)` | Smallest where every test is met |
| `SUMIF(range, criteria, [sum_range])` | Adds the cells that meet a test |
| `SUMIFS(sum_range, range1, criteria1, ...)` | Adds where every test is met |

## Logic

| Function | What it does |
|---|---|
| `AND(test1, ...)` | TRUE if every test is TRUE |
| `CHOOSE(index, value1, value2, ...)` | Picks a value by number |
| `IF(test, if_true, [if_false])` | Picks a value by a test |
| `IFERROR(value, if_error)` | A value, or another if it is an error |
| `IFNA(value, if_na)` | A value, or another if it is #N/A |
| `NOT(test)` | Turns TRUE to FALSE and back |
| `OR(test1, ...)` | TRUE if any test is TRUE |

## Lookup

| Function | What it does |
|---|---|
| `HLOOKUP(value, table, row, [sorted])` | Finds a column, returns a row of it |
| `INDEX(range, row, [column])` | The value at a row and column |
| `MATCH(value, range, [type])` | The position of a value in a list |
| `VLOOKUP(value, table, column, [sorted])` | Finds a row, returns a column of it |
| `XLOOKUP(value, look_in, return, [if_none], [mode])` | Finds a value, returns its partner |

## Text

| Function | What it does |
|---|---|
| `CHAR(code)` | The character with that code |
| `CODE(text)` | The code of the first character |
| `CONCAT(text1, ...)` | Joins text, ranges too |
| `CONCATENATE(text1, ...)` | Joins text |
| `DOLLAR(number, [places])` | A number as $ text |
| `EXACT(text1, text2)` | TRUE if exactly the same |
| `FIND(find, in_text, [start])` | Where text appears (exact case) |
| `FIXED(number, [places], [no_commas])` | A number as text with decimals |
| `LEFT(text, [count])` | The first characters |
| `LEN(text)` | The number of characters |
| `LOWER(text)` | Small letters |
| `MID(text, start, count)` | Characters from the middle |
| `PROPER(text)` | Capitalises Each Word |
| `REPLACE(text, start, count, new)` | Replaces characters by position |
| `REPT(text, times)` | Repeats text |
| `RIGHT(text, [count])` | The last characters |
| `SEARCH(find, in_text, [start])` | Where text appears (any case, * ?) |
| `SUBSTITUTE(text, old, new, [which])` | Replaces text by text |
| `TEXT(number, format)` | A number as text: "$#,##0.00", "0%" |
| `TRIM(text)` | Removes extra spaces |
| `UPPER(text)` | Capital letters |
| `VALUE(text)` | Turns text like $1,200 into a number |

## Money

| Function | What it does |
|---|---|
| `FV(rate, periods, pmt, [pv], [type])` | What savings will grow to |
| `IPMT(rate, period, periods, pv, [fv], [type])` | The interest part of a payment |
| `NPV(rate, value1, ...)` | Net present value of cash flows |
| `PMT(rate, periods, pv, [fv], [type])` | The payment on a loan |
| `PPMT(rate, period, periods, pv, [fv], [type])` | The principal part of a payment |
| `PV(rate, periods, pmt, [fv], [type])` | What future payments are worth now |

## Information

| Function | What it does |
|---|---|
| `ISBLANK(value)` | TRUE for an empty cell |
| `ISERROR(value)` | TRUE for any error |
| `ISLOGICAL(value)` | TRUE for TRUE or FALSE |
| `ISNA(value)` | TRUE for #N/A |
| `ISNUMBER(value)` | TRUE for a number |
| `ISTEXT(value)` | TRUE for text |

## Criteria (SUMIF, COUNTIF, AVERAGEIF and the IFS functions)

A criteria argument can be any of these:
- **A number or a cell:** `5`, `F1`.
- **A comparison:** `">20"`, `"<=12.5"`, `"<>0"`, `">$50"`.
- **Text:** `"Office"` (any case).
- **Text with wildcards:** `*` for any run of characters, `?` for one character, and `~` before
  either to mean it literally. For example `"O*"` or `"P?st"`.
- **A blank test:** `""` matches empty cells, `"<>"` matches cells that are not empty.

## Notes

- **Money:** the number of periods must be whole, for example 360 monthly payments.
  - Results are exact to 12 decimal places at each step.
  - Rates such as 5%/12 are rounded to 12 places first, so a 30-year payment can differ from
    another spreadsheet in about the 8th decimal place. Amounts in cents are always the same.
  - The payment and value functions follow the usual sign convention: money paid out is negative.
- **Errors:**
  - `VLOOKUP`, `HLOOKUP`, `MATCH` and `XLOOKUP` give `#N/A` when nothing is found. Wrap them in
    `IFNA()` or `IFERROR()` to show something else.
  - `INDEX` and the lookups give `#REF!` for a column or row outside the table.
- **Sorted lookups:** VLOOKUP and HLOOKUP with `[sorted]` left out or TRUE, and MATCH with type 1
  or -1, expect sorted data, as in other spreadsheets.
- **Not available yet:**
  - Whole-column references such as `C:C`; use `C1:C2048`.
  - Dates and times.
  - EXP, LN, LOG and RATE, which need non-exact arithmetic.

## Tests

`tests/book.cpp` now checks every new function, including errors and edge cases. The money results
are compared with the worked examples in common spreadsheet documentation, for example
`PMT(8%/12, 10, 10000)` = -1,037.03 and `NPV(10%, -10000, 3000, 4200, 6800)` = 1,188.44.

`tests/book_gui.cpp` drives the Insert Function list and the formula hint with the keyboard and
mouse. Screenshots are in `docs/evidence/bookkeeper-0.17.3/`.

- Core: 253,771 checks. GUI: 257 checks. Both also pass under AddressSanitizer and UBSan.
- The TUEY, Console and console-command tests all pass.
- The kernel builds in all five configurations, with no extra library calls.
- Not run in QEMU here.

Rollback: `sh rollback-to-0.17.2.sh`.
