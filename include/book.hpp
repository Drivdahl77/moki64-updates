// Bookkeeper: the spreadsheet core. Pure logic, compiled into the kernel and into
// the host tests (tests/book.cpp). No allocation, no recursion that depends on the
// sheet (recalculation uses its own stack), no floating point.
//
// A sheet has 64 columns (A..BL) and 2048 rows. A cell holds what was typed (its
// "input", up to 255 characters), a format, and a computed value. Inputs starting
// with "=" are formulas; "'" forces text; anything else is a number, TRUE/FALSE or text.
#pragma once
#include "book_num.hpp"

namespace book {

constexpr uint32_t max_cols=64,max_rows=2048,max_cells=16384,max_input=255;
constexpr uint32_t max_charts=16;
constexpr uint32_t max_pages=16,max_page_name=31;   // pages share the 16,384 cells
constexpr uint16_t default_width=88,min_width=12,max_width=600;

inline char up(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool is_alpha(char c){c=up(c);return c>='A'&&c<='Z';}
inline uint32_t slen(const char* s){uint32_t n=0;while(s[n])++n;return n;}
inline void copy(char* d,const char* s,uint32_t n){for(uint32_t i=0;i<n;++i)d[i]=s[i];}

// ---- cell names ----------------------------------------------------------------
// Column 0 is A, 25 is Z, 26 is AA. Returns the length written (no terminator added).
inline uint32_t col_letters(uint32_t c,char* out){
 char t[4];uint32_t n=0;++c;
 while(c&&n<4){--c;t[n++]=char('A'+c%26);c/=26;}
 for(uint32_t i=0;i<n;++i)out[i]=t[n-1-i];
 return n;
}
inline uint32_t write_uint(uint32_t v,char* out){char t[12];uint32_t n=0;do{t[n++]=char('0'+v%10);v/=10;}while(v);for(uint32_t i=0;i<n;++i)out[i]=t[n-1-i];return n;}
// "B12" for row 11, column 1. NUL-terminated.
inline uint32_t cell_name(uint32_t r,uint32_t c,char* out){uint32_t n=col_letters(c,out);n+=write_uint(r+1,out+n);out[n]=0;return n;}
struct Ref{int32_t row,col;bool abs_row,abs_col;};
// [$]letters[$]digits. Returns the length, or 0 if s does not start with a cell
// reference. `ok` is false when the reference lies outside the sheet.
inline uint32_t parse_ref(const char* s,uint32_t n,Ref& r,bool& ok){
 uint32_t i=0;r={0,0,false,false};ok=true;
 if(i<n&&s[i]=='$'){r.abs_col=true;++i;}
 const uint32_t l0=i;uint32_t col=0;
 while(i<n&&is_alpha(s[i])&&i-l0<4){col=col*26+uint32_t(up(s[i])-'A'+1);++i;}
 if(i==l0||(i<n&&is_alpha(s[i])))return 0;
 if(i<n&&s[i]=='$'){r.abs_row=true;++i;}
 const uint32_t d0=i;uint32_t row=0;
 while(i<n&&is_digit(s[i])&&i-d0<8){row=row*10+uint32_t(s[i]-'0');++i;}
 if(i==d0||(i<n&&(is_digit(s[i])||is_alpha(s[i])||s[i]=='_'||s[i]=='(')))return 0;
 r.col=int32_t(col)-1;r.row=int32_t(row)-1;
 ok=row>=1&&row<=max_rows&&col>=1&&col<=max_cols;
 return i;
}
inline uint32_t write_ref(const Ref& r,char* out){
 uint32_t n=0;
 if(r.abs_col)out[n++]='$';
 n+=col_letters(uint32_t(r.col),out+n);
 if(r.abs_row)out[n++]='$';
 n+=write_uint(uint32_t(r.row+1),out+n);
 return n;
}

// ---- values --------------------------------------------------------------------
enum class VK:uint8_t{Empty,Num,Text,Bool,Err,Range};
enum Err:uint8_t{ERR_NONE,ERR_DIV0,ERR_VALUE,ERR_REF,ERR_NAME,ERR_NUM,ERR_NA,ERR_CYCLE,ERR_SYNTAX,ERR_COUNT};
constexpr const char* err_names[ERR_COUNT]={"","#DIV/0!","#VALUE!","#REF!","#NAME?","#NUM!","#N/A","#CYCLE!","#ERROR!"};
struct Val{
 VK k;uint8_t e;bool b;uint16_t tlen;const char* t;  // text points into the sheet (input slots or value text)
 i128 n;uint16_t r1,c1,r2,c2;uint8_t p;             // ranges (on page p) only exist while evaluating
};
inline Val v_empty(){Val v{};v.k=VK::Empty;return v;}
inline Val v_num(i128 n){Val v{};v.k=VK::Num;v.n=n;return v;}
inline Val v_bool(bool b){Val v{};v.k=VK::Bool;v.b=b;return v;}
inline Val v_err(uint8_t e){Val v{};v.k=VK::Err;v.e=e;return v;}
inline Val v_text(const char* t,uint32_t n){Val v{};v.k=VK::Text;v.t=t;v.tlen=uint16_t(n);return v;}

// ---- formats -------------------------------------------------------------------
enum NumFmt:uint8_t{NF_GENERAL,NF_NUMBER,NF_CURRENCY,NF_PERCENT,NF_COMMA,NF_COUNT};
enum Align:uint8_t{AL_AUTO,AL_LEFT,AL_CENTER,AL_RIGHT};
enum : uint8_t{FL_BOLD=1,FL_ITALIC=2,FL_UNDERLINE=4};
constexpr uint8_t palette_size=16;
constexpr uint8_t default_family=5;                 // Carlito (see tuey::family_names)
// Font sizes, as in Wordsmith: 8 10 11 12 14 18 24 36 pt. A cell's `size` is 0 for the
// default (11 pt) or 1 + an index into that list, so a zeroed Fmt still means 11 pt.
constexpr uint8_t font_size_count=8,default_size_index=2;
constexpr uint8_t font_points[font_size_count]={8,10,11,12,14,18,24,36};
struct Fmt{
 uint8_t num,dec,align,family,flags,fg,bg;        // fg/bg: palette index; fg 0 = black, bg 0 = none
 uint8_t size=0;                                   // 0 = default (11 pt), else 1 + size index
 bool operator==(const Fmt& o)const{return num==o.num&&dec==o.dec&&align==o.align&&family==o.family&&flags==o.flags&&fg==o.fg&&bg==o.bg&&size==o.size;}
 bool operator!=(const Fmt& o)const{return !(*this==o);}
};
constexpr Fmt default_fmt{NF_GENERAL,2,AL_AUTO,default_family,0,0,0,0};
inline bool fmt_valid(const Fmt& f){return f.num<NF_COUNT&&f.dec<=10&&f.align<=AL_RIGHT&&f.family<11&&f.flags<8&&f.fg<palette_size&&f.bg<palette_size&&f.size<=font_size_count;}
inline uint8_t size_index(const Fmt& f){return f.size?uint8_t(f.size-1):default_size_index;}
inline void set_size_index(Fmt& f,uint8_t i){if(i>=font_size_count)i=font_size_count-1;f.size=i==default_size_index?0:uint8_t(i+1);}
inline uint8_t points(const Fmt& f){return font_points[size_index(f)];}
// The size index nearest a point size (for typing a size in).
inline uint8_t size_for_points(uint32_t pt){uint8_t best=0;for(uint8_t i=1;i<font_size_count;++i){const uint32_t a=pt>font_points[i]?pt-font_points[i]:font_points[i]-pt,b=pt>font_points[best]?pt-font_points[best]:font_points[best]-pt;if(a<b)best=i;}return best;}

// Writes how a number looks in format f. Returns the length (out holds >= 96 bytes).
inline uint32_t format_number(i128 n,const Fmt& f,char* out){
 char tmp[80];uint32_t o=0;
 if(f.num==NF_GENERAL)return format_general(n,out);
 if(f.num==NF_PERCENT){
  i128 p;if(!mul(n,from_int(100),p))return format_general(n,out);
  o=format_fixed(p,f.dec,false,out);out[o++]='%';out[o]=0;return o;
 }
 const uint32_t len=format_fixed(n,f.dec,f.num!=NF_NUMBER,tmp);
 if(f.num==NF_CURRENCY){
  if(tmp[0]=='-'){out[o++]='-';out[o++]='$';copy(out+o,tmp+1,len-1);o+=len-1;}
  else{out[o++]='$';copy(out+o,tmp,len);o+=len;}
  out[o]=0;return o;
 }
 copy(out,tmp,len+1);return len;
}

// ---- formulas: bytecode ----------------------------------------------------------
// Formulas compile to a small stack program. Operands: OP_NUM (16-byte value),
// OP_INT (a whole number in 4 bytes),
// OP_STR (length + bytes), OP_BOOL, OP_REF (row, col), OP_RANGE (r1 c1 r2 c2),
// OP_ERR (code). Operators pop their operands; OP_FUNC (id, argc) calls a function.
enum Op:uint8_t{OP_END,OP_NUM,OP_INT,OP_STR,OP_BOOL,OP_REF,OP_RANGE,OP_ERR,
 OP_ADD,OP_SUB,OP_MUL,OP_DIV,OP_POW,OP_NEG,OP_PCT,OP_CAT,OP_EQ,OP_NE,OP_LT,OP_GT,OP_LE,OP_GE,OP_FUNC};
enum Fn:uint8_t{F_SUM,F_AVERAGE,F_MIN,F_MAX,F_COUNT,F_COUNTA,F_ROUND,F_ABS,F_INT,F_MOD,F_SQRT,F_POWER,F_IF,F_AND,F_OR,F_NOT,F_LEN,F_UPPER,F_LOWER,F_PRODUCT,F_SUMSQ,F_SUMPRODUCT,F_ROUNDUP,F_ROUNDDOWN,F_TRUNC,F_CEILING,F_FLOOR,F_EVEN,F_ODD,F_SIGN,F_QUOTIENT,F_FACT,F_PI,F_MEDIAN,F_MODE,F_LARGE,F_SMALL,F_RANK,F_STDEV,F_STDEVP,F_VAR,F_VARP,F_COUNTBLANK,F_SUMIF,F_COUNTIF,F_AVERAGEIF,F_SUMIFS,F_COUNTIFS,F_AVERAGEIFS,F_MAXIFS,F_MINIFS,F_IFERROR,F_IFNA,F_CHOOSE,F_ISBLANK,F_ISNUMBER,F_ISTEXT,F_ISLOGICAL,F_ISERROR,F_ISNA,F_VLOOKUP,F_HLOOKUP,F_XLOOKUP,F_MATCH,F_INDEX,F_LEFT,F_RIGHT,F_MID,F_TRIM,F_PROPER,F_CONCAT,F_CONCATENATE,F_FIND,F_SEARCH,F_SUBSTITUTE,F_REPLACE,F_REPT,F_EXACT,F_VALUE,F_TEXT,F_FIXED,F_DOLLAR,F_CHAR,F_CODE,F_PMT,F_IPMT,F_PPMT,F_FV,F_PV,F_NPV,F_COUNT_FN};
struct FnInfo{const char* name;uint8_t min_args,max_args;};
constexpr FnInfo functions[F_COUNT_FN]={
 {"SUM",1,64},
 {"AVERAGE",1,64},
 {"MIN",1,64},
 {"MAX",1,64},
 {"COUNT",1,64},
 {"COUNTA",1,64},
 {"ROUND",1,2},
 {"ABS",1,1},
 {"INT",1,1},
 {"MOD",2,2},
 {"SQRT",1,1},
 {"POWER",2,2},
 {"IF",2,3},
 {"AND",1,64},
 {"OR",1,64},
 {"NOT",1,1},
 {"LEN",1,1},
 {"UPPER",1,1},
 {"LOWER",1,1},
 {"PRODUCT",1,64},
 {"SUMSQ",1,64},
 {"SUMPRODUCT",1,64},
 {"ROUNDUP",1,2},
 {"ROUNDDOWN",1,2},
 {"TRUNC",1,2},
 {"CEILING",1,2},
 {"FLOOR",1,2},
 {"EVEN",1,1},
 {"ODD",1,1},
 {"SIGN",1,1},
 {"QUOTIENT",2,2},
 {"FACT",1,1},
 {"PI",0,0},
 {"MEDIAN",1,64},
 {"MODE",1,64},
 {"LARGE",2,2},
 {"SMALL",2,2},
 {"RANK",2,3},
 {"STDEV",1,64},
 {"STDEVP",1,64},
 {"VAR",1,64},
 {"VARP",1,64},
 {"COUNTBLANK",1,1},
 {"SUMIF",2,3},
 {"COUNTIF",2,2},
 {"AVERAGEIF",2,3},
 {"SUMIFS",3,63},
 {"COUNTIFS",2,64},
 {"AVERAGEIFS",3,63},
 {"MAXIFS",3,63},
 {"MINIFS",3,63},
 {"IFERROR",2,2},
 {"IFNA",2,2},
 {"CHOOSE",2,64},
 {"ISBLANK",1,1},
 {"ISNUMBER",1,1},
 {"ISTEXT",1,1},
 {"ISLOGICAL",1,1},
 {"ISERROR",1,1},
 {"ISNA",1,1},
 {"VLOOKUP",3,4},
 {"HLOOKUP",3,4},
 {"XLOOKUP",3,5},
 {"MATCH",2,3},
 {"INDEX",2,3},
 {"LEFT",1,2},
 {"RIGHT",1,2},
 {"MID",3,3},
 {"TRIM",1,1},
 {"PROPER",1,1},
 {"CONCAT",1,64},
 {"CONCATENATE",1,64},
 {"FIND",2,3},
 {"SEARCH",2,3},
 {"SUBSTITUTE",3,4},
 {"REPLACE",4,4},
 {"REPT",2,2},
 {"EXACT",2,2},
 {"VALUE",1,1},
 {"TEXT",2,2},
 {"FIXED",1,3},
 {"DOLLAR",1,2},
 {"CHAR",1,1},
 {"CODE",1,1},
 {"PMT",3,5},
 {"IPMT",4,6},
 {"PPMT",4,6},
 {"FV",3,5},
 {"PV",3,5},
 {"NPV",2,64}};
// For the Insert Function list and the formula hints.
enum FnGroup:uint8_t{FG_MATH,FG_STATISTICS,FG_CONDITIONAL,FG_LOGIC,FG_LOOKUP,FG_TEXT,FG_MONEY,FG_INFORMATION,FG_COUNT};
constexpr const char* fn_group_names[FG_COUNT]={"Math","Statistics","Conditional","Logic","Lookup","Text","Money","Information"};
struct FnHelp{const char* syntax;const char* about;uint8_t group;};
constexpr FnHelp fn_help[F_COUNT_FN]={
 {"SUM(number1, ...)","Adds numbers and ranges",FG_MATH},
 {"AVERAGE(number1, ...)","The mean of the numbers",FG_STATISTICS},
 {"MIN(number1, ...)","The smallest number",FG_STATISTICS},
 {"MAX(number1, ...)","The largest number",FG_STATISTICS},
 {"COUNT(value1, ...)","How many numbers there are",FG_STATISTICS},
 {"COUNTA(value1, ...)","How many cells are not empty",FG_STATISTICS},
 {"ROUND(number, places)","Rounds, halves away from zero",FG_MATH},
 {"ABS(number)","The number without its sign",FG_MATH},
 {"INT(number)","Rounds down to a whole number",FG_MATH},
 {"MOD(number, divisor)","The remainder after dividing",FG_MATH},
 {"SQRT(number)","The square root",FG_MATH},
 {"POWER(number, power)","A number raised to a power",FG_MATH},
 {"IF(test, if_true, [if_false])","Picks a value by a test",FG_LOGIC},
 {"AND(test1, ...)","TRUE if every test is TRUE",FG_LOGIC},
 {"OR(test1, ...)","TRUE if any test is TRUE",FG_LOGIC},
 {"NOT(test)","Turns TRUE to FALSE and back",FG_LOGIC},
 {"LEN(text)","The number of characters",FG_TEXT},
 {"UPPER(text)","Capital letters",FG_TEXT},
 {"LOWER(text)","Small letters",FG_TEXT},
 {"PRODUCT(number1, ...)","Multiplies the numbers",FG_MATH},
 {"SUMSQ(number1, ...)","Adds the squares",FG_MATH},
 {"SUMPRODUCT(range1, range2, ...)","Multiplies ranges item by item, then adds",FG_MATH},
 {"ROUNDUP(number, places)","Rounds away from zero",FG_MATH},
 {"ROUNDDOWN(number, places)","Rounds toward zero",FG_MATH},
 {"TRUNC(number, [places])","Cuts off decimals",FG_MATH},
 {"CEILING(number, [multiple])","Rounds up to a multiple",FG_MATH},
 {"FLOOR(number, [multiple])","Rounds down to a multiple",FG_MATH},
 {"EVEN(number)","Rounds up to an even whole number",FG_MATH},
 {"ODD(number)","Rounds up to an odd whole number",FG_MATH},
 {"SIGN(number)","1, 0 or -1",FG_MATH},
 {"QUOTIENT(number, divisor)","The whole part of a division",FG_MATH},
 {"FACT(number)","Factorial: 1 x 2 x ... x n",FG_MATH},
 {"PI()","3.14159265359",FG_MATH},
 {"MEDIAN(number1, ...)","The middle number",FG_STATISTICS},
 {"MODE(number1, ...)","The most common number",FG_STATISTICS},
 {"LARGE(range, k)","The k-th largest number",FG_STATISTICS},
 {"SMALL(range, k)","The k-th smallest number",FG_STATISTICS},
 {"RANK(number, range, [ascending])","Position of a number in a list",FG_STATISTICS},
 {"STDEV(number1, ...)","Standard deviation of a sample",FG_STATISTICS},
 {"STDEVP(number1, ...)","Standard deviation of everything",FG_STATISTICS},
 {"VAR(number1, ...)","Variance of a sample",FG_STATISTICS},
 {"VARP(number1, ...)","Variance of everything",FG_STATISTICS},
 {"COUNTBLANK(range)","How many cells are empty",FG_STATISTICS},
 {"SUMIF(range, criteria, [sum_range])","Adds the cells that meet a test",FG_CONDITIONAL},
 {"COUNTIF(range, criteria)","Counts the cells that meet a test",FG_CONDITIONAL},
 {"AVERAGEIF(range, criteria, [avg_range])","Averages the cells that meet a test",FG_CONDITIONAL},
 {"SUMIFS(sum_range, range1, criteria1, ...)","Adds where every test is met",FG_CONDITIONAL},
 {"COUNTIFS(range1, criteria1, ...)","Counts where every test is met",FG_CONDITIONAL},
 {"AVERAGEIFS(avg_range, range1, criteria1, ...)","Averages where every test is met",FG_CONDITIONAL},
 {"MAXIFS(max_range, range1, criteria1, ...)","Largest where every test is met",FG_CONDITIONAL},
 {"MINIFS(min_range, range1, criteria1, ...)","Smallest where every test is met",FG_CONDITIONAL},
 {"IFERROR(value, if_error)","A value, or another if it is an error",FG_LOGIC},
 {"IFNA(value, if_na)","A value, or another if it is #N/A",FG_LOGIC},
 {"CHOOSE(index, value1, value2, ...)","Picks a value by number",FG_LOGIC},
 {"ISBLANK(value)","TRUE for an empty cell",FG_INFORMATION},
 {"ISNUMBER(value)","TRUE for a number",FG_INFORMATION},
 {"ISTEXT(value)","TRUE for text",FG_INFORMATION},
 {"ISLOGICAL(value)","TRUE for TRUE or FALSE",FG_INFORMATION},
 {"ISERROR(value)","TRUE for any error",FG_INFORMATION},
 {"ISNA(value)","TRUE for #N/A",FG_INFORMATION},
 {"VLOOKUP(value, table, column, [sorted])","Finds a row, returns a column of it",FG_LOOKUP},
 {"HLOOKUP(value, table, row, [sorted])","Finds a column, returns a row of it",FG_LOOKUP},
 {"XLOOKUP(value, look_in, return, [if_none], [mode])","Finds a value, returns its partner",FG_LOOKUP},
 {"MATCH(value, range, [type])","The position of a value in a list",FG_LOOKUP},
 {"INDEX(range, row, [column])","The value at a row and column",FG_LOOKUP},
 {"LEFT(text, [count])","The first characters",FG_TEXT},
 {"RIGHT(text, [count])","The last characters",FG_TEXT},
 {"MID(text, start, count)","Characters from the middle",FG_TEXT},
 {"TRIM(text)","Removes extra spaces",FG_TEXT},
 {"PROPER(text)","Capitalises Each Word",FG_TEXT},
 {"CONCAT(text1, ...)","Joins text, ranges too",FG_TEXT},
 {"CONCATENATE(text1, ...)","Joins text",FG_TEXT},
 {"FIND(find, in_text, [start])","Where text appears (exact case)",FG_TEXT},
 {"SEARCH(find, in_text, [start])","Where text appears (any case, * ?)",FG_TEXT},
 {"SUBSTITUTE(text, old, new, [which])","Replaces text by text",FG_TEXT},
 {"REPLACE(text, start, count, new)","Replaces characters by position",FG_TEXT},
 {"REPT(text, times)","Repeats text",FG_TEXT},
 {"EXACT(text1, text2)","TRUE if exactly the same",FG_TEXT},
 {"VALUE(text)","Turns text like $1,200 into a number",FG_TEXT},
 {"TEXT(number, format)","A number as text: \"$#,##0.00\", \"0%\"",FG_TEXT},
 {"FIXED(number, [places], [no_commas])","A number as text with decimals",FG_TEXT},
 {"DOLLAR(number, [places])","A number as $ text",FG_TEXT},
 {"CHAR(code)","The character with that code",FG_TEXT},
 {"CODE(text)","The code of the first character",FG_TEXT},
 {"PMT(rate, periods, pv, [fv], [type])","The payment on a loan",FG_MONEY},
 {"IPMT(rate, period, periods, pv, [fv], [type])","The interest part of a payment",FG_MONEY},
 {"PPMT(rate, period, periods, pv, [fv], [type])","The principal part of a payment",FG_MONEY},
 {"FV(rate, periods, pmt, [pv], [type])","What savings will grow to",FG_MONEY},
 {"PV(rate, periods, pmt, [fv], [type])","What future payments are worth now",FG_MONEY},
 {"NPV(rate, value1, ...)","Net present value of cash flows",FG_MONEY}};
constexpr uint8_t fn_unknown=0xff;
constexpr uint32_t max_code=2048,max_depth=24,max_stack=160;   // depth keeps compiling within ~12 KB of stack

// ---- pages ---------------------------------------------------------------------------
// A workbook has 1..max_pages pages. Formulas name other pages as Page2!A1 or, for names
// with spaces or other signs, 'Rent 2026'!A1:B5. Names are matched in any case.
struct PageNames{
 char name[max_pages][max_page_name+1];uint8_t len[max_pages];uint8_t count;
 int find(const char* s,uint32_t n)const{
  for(uint8_t p=0;p<count;++p){if(len[p]!=n)continue;uint32_t k=0;while(k<n&&up(name[p][k])==up(s[k]))++k;if(k==n)return p;}
  return -1;
 }
};
inline bool page_char(char c){return is_alpha(c)||is_digit(c)||c=='_'||c==' '||c=='-'||c=='.';}
// A name is 1..31 letters, digits, spaces, _ - . with no space at either end.
inline bool page_name_ok(const char* s,uint32_t n){
 if(!n||n>max_page_name||s[0]==' '||s[n-1]==' ')return false;
 for(uint32_t i=0;i<n;++i)if(!page_char(s[i]))return false;
 return true;
}
// Name! or 'Name!' as written in a formula. Returns the length written.
inline uint32_t write_page_prefix(const char* s,uint32_t n,char* out){
 bool plain=!is_digit(s[0]);for(uint32_t i=0;i<n;++i)if(!(is_alpha(s[i])||is_digit(s[i])||s[i]=='_'))plain=false;
 uint32_t o=0;if(!plain)out[o++]='\'';copy(out+o,s,n);o+=n;if(!plain)out[o++]='\'';out[o++]='!';return o;
}

// The lexer is shared by the compiler and by the reference shifter (copy/paste),
// so both agree on what is a reference.
enum class Tok:uint8_t{End,Num,Str,Ref,Name,Op,LParen,RParen,Comma,Colon,Error,Bad,Page};
struct Token{Tok k;uint32_t at,len;i128 num;Ref ref;bool ref_ok;char op[2];uint8_t err;uint32_t pname,plen;};
inline bool name_char(char c){return is_alpha(c)||is_digit(c)||c=='_'||c=='.';}
inline Token lex(const char* s,uint32_t n,uint32_t i){
 Token t{};
 while(i<n&&s[i]==' ')++i;
 t.at=i;
 if(i>=n){t.k=Tok::End;return t;}
 const char c=s[i];
 if(is_digit(c)||(c=='.'&&i+1<n&&is_digit(s[i+1]))){
  i128 v;const uint32_t used=parse_plain(s+i,n-i,v);
  // A number is never followed directly by a letter (that would be a name like 1A).
  if(!used){t.k=Tok::Bad;t.len=1;return t;}
  t.k=Tok::Num;t.num=v;t.len=used;
  if(used&&s[i]=='+')t.len=used;
  return t;
 }
 if(c=='"'){
  uint32_t j=i+1;
  while(j<n){if(s[j]=='"'){if(j+1<n&&s[j+1]=='"'){j+=2;continue;}break;}++j;}
  if(j>=n){t.k=Tok::Bad;t.len=n-i;return t;}
  t.k=Tok::Str;t.len=j+1-i;return t;
 }
 if(c=='#'){
  for(uint8_t e=1;e<ERR_COUNT;++e){
   const char* nm=err_names[e];const uint32_t l=slen(nm);
   if(i+l<=n){bool same=true;for(uint32_t k=0;k<l&&same;++k)same=up(s[i+k])==nm[k];if(same){t.k=Tok::Error;t.len=l;t.err=e;return t;}}
  }
  t.k=Tok::Bad;t.len=1;return t;
 }
 // a page: Name! or 'Any Name'!
 if(c=='\''){
  uint32_t j=i+1;while(j<n&&s[j]!='\'')++j;
  if(j+1<n&&s[j+1]=='!'&&j>i+1){t.k=Tok::Page;t.pname=i+1;t.plen=j-i-1;t.len=j+2-i;return t;}
  t.k=Tok::Bad;t.len=1;return t;
 }
 if(is_alpha(c)||c=='_'){
  uint32_t j=i;while(j<n&&(is_alpha(s[j])||is_digit(s[j])||s[j]=='_'))++j;
  if(j<n&&s[j]=='!'){t.k=Tok::Page;t.pname=i;t.plen=j-i;t.len=j+1-i;return t;}
 }
 if(is_alpha(c)||c=='$'){
  Ref r;bool ok;const uint32_t used=parse_ref(s+i,n-i,r,ok);
  if(used){t.k=Tok::Ref;t.len=used;t.ref=r;t.ref_ok=ok;return t;}
  if(c=='$'){t.k=Tok::Bad;t.len=1;return t;}
  uint32_t j=i;while(j<n&&name_char(s[j]))++j;
  t.k=Tok::Name;t.len=j-i;return t;
 }
 t.len=1;
 switch(c){
  case '(':t.k=Tok::LParen;return t;
  case ')':t.k=Tok::RParen;return t;
  case ',':t.k=Tok::Comma;return t;
  case ':':t.k=Tok::Colon;return t;
  case '<':t.k=Tok::Op;t.op[0]='<';if(i+1<n&&(s[i+1]=='='||s[i+1]=='>')){t.op[1]=s[i+1];t.len=2;}return t;
  case '>':t.k=Tok::Op;t.op[0]='>';if(i+1<n&&s[i+1]=='='){t.op[1]='=';t.len=2;}return t;
  case '+':case '-':case '*':case '/':case '^':case '&':case '=':case '%':t.k=Tok::Op;t.op[0]=c;return t;
  default:t.k=Tok::Bad;return t;
 }
}

// Recursive-descent compiler. Recursion depth is limited to max_depth (formulas are
// at most 255 characters), so it never needs much stack.
struct Compiler{
 const char* s;uint32_t n,pos;uint8_t* code;uint32_t len;bool fail;uint8_t err;uint32_t depth,stack,max_seen;
 const PageNames* pages;uint8_t home;               // unqualified references are on the home page
 Token tok;
 void next(){tok=lex(s,n,pos);pos=tok.at+tok.len;}
 void emit(uint8_t b){if(len<max_code)code[len++]=b;else{fail=true;err=ERR_SYNTAX;}}
 void emit16(uint32_t v){emit(uint8_t(v));emit(uint8_t(v>>8));}
 void push(){if(++stack>max_seen)max_seen=stack;if(stack>max_stack){fail=true;err=ERR_SYNTAX;}}
 void pop(uint32_t k){stack-=k<=stack?k:stack;}
 bool is_op(const char* o)const{return tok.k==Tok::Op&&tok.op[0]==o[0]&&tok.op[1]==(o[1]?o[1]:0);}
 void syntax(){fail=true;if(!err)err=ERR_SYNTAX;}
 void comparison(){
  concat();
  while(!fail&&tok.k==Tok::Op&&(tok.op[0]=='='||tok.op[0]=='<'||tok.op[0]=='>')){
   uint8_t op=is_op("=")?OP_EQ:is_op("<>")?OP_NE:is_op("<=")?OP_LE:is_op(">=")?OP_GE:is_op("<")?OP_LT:OP_GT;
   next();concat();emit(op);pop(1);
  }
 }
 void concat(){additive();while(!fail&&is_op("&")){next();additive();emit(OP_CAT);pop(1);}}
 void additive(){term();while(!fail&&(is_op("+")||is_op("-"))){const uint8_t op=is_op("+")?OP_ADD:OP_SUB;next();term();emit(op);pop(1);}}
 void term(){power();while(!fail&&(is_op("*")||is_op("/"))){const uint8_t op=is_op("*")?OP_MUL:OP_DIV;next();power();emit(op);pop(1);}}
 void power(){unary();while(!fail&&is_op("^")){next();unary();emit(OP_POW);pop(1);}}
 void unary(){
  if(++depth>max_depth){syntax();return;}
  if(is_op("-")){next();unary();emit(OP_NEG);}
  else if(is_op("+")){next();unary();}
  else{primary();while(!fail&&is_op("%")){next();emit(OP_PCT);}}
  --depth;
 }
 void emit_ref(uint8_t pg,const Ref& r){emit(OP_REF);emit(pg);emit16(uint32_t(r.row));emit16(uint32_t(r.col));}
 void primary(){
  if(fail)return;
  if(tok.k==Tok::Num){
   if(is_whole(tok.num)&&to_int(tok.num)>=0&&to_int(tok.num)<=0x7fffffff){
    const uint32_t w=uint32_t(to_int(tok.num));emit(OP_INT);emit(uint8_t(w));emit(uint8_t(w>>8));emit(uint8_t(w>>16));emit(uint8_t(w>>24));
   }else{emit(OP_NUM);u128 v=u128(tok.num);for(int k=0;k<16;++k){emit(uint8_t(v));v>>=8;}}
   push();next();return;
  }
  if(tok.k==Tok::Str){
   // "" inside a string is one quote; the length byte is filled in afterwards
   emit(OP_STR);const uint32_t at=len;emit(0);uint32_t bl=0;
   for(uint32_t k=tok.at+1;k+1<tok.at+tok.len;++k){if(s[k]=='"'&&s[k+1]=='"')++k;if(bl<255){emit(uint8_t(s[k]));++bl;}}
   if(at<max_code)code[at]=uint8_t(bl);
   push();next();return;
  }
  if(tok.k==Tok::Error){emit(OP_ERR);emit(tok.err);push();next();return;}
  int page=home;
  if(tok.k==Tok::Page){
   page=pages?pages->find(s+tok.pname,tok.plen):-1;     // -1: no such page (#REF!)
   next();
   if(tok.k!=Tok::Ref){syntax();return;}
  }
  if(tok.k==Tok::Ref){
   const Token a=tok;next();
   if(tok.k==Tok::Colon){
    next();
    if(tok.k!=Tok::Ref){syntax();return;}
    const Token b=tok;next();
    if(!a.ref_ok||!b.ref_ok||page<0){emit(OP_ERR);emit(ERR_REF);push();return;}
    const uint32_t r1=uint32_t(a.ref.row<b.ref.row?a.ref.row:b.ref.row),r2=uint32_t(a.ref.row<b.ref.row?b.ref.row:a.ref.row);
    const uint32_t c1=uint32_t(a.ref.col<b.ref.col?a.ref.col:b.ref.col),c2=uint32_t(a.ref.col<b.ref.col?b.ref.col:a.ref.col);
    emit(OP_RANGE);emit(uint8_t(page));emit16(r1);emit16(c1);emit16(r2);emit16(c2);push();return;
   }
   if(!a.ref_ok||page<0){emit(OP_ERR);emit(ERR_REF);push();return;}
   emit_ref(uint8_t(page),a.ref);push();return;
  }
  if(tok.k==Tok::Name){
   char nm[16];uint32_t l=tok.len<15?tok.len:15;for(uint32_t k=0;k<l;++k)nm[k]=up(s[tok.at+k]);nm[l]=0;
   const bool long_name=tok.len>15;
   next();
   if(tok.k!=Tok::LParen){
    if(!long_name&&l==4&&nm[0]=='T'&&nm[1]=='R'&&nm[2]=='U'&&nm[3]=='E'){emit(OP_BOOL);emit(1);push();return;}
    if(!long_name&&l==5&&nm[0]=='F'&&nm[1]=='A'&&nm[2]=='L'&&nm[3]=='S'&&nm[4]=='E'){emit(OP_BOOL);emit(0);push();return;}
    emit(OP_ERR);emit(ERR_NAME);push();if(!err)err=ERR_NAME;return;
   }
   int fn=-1;
   for(int f=0;f<F_COUNT_FN&&!long_name;++f){const char* fname=functions[f].name;uint32_t k=0;while(fname[k]&&fname[k]==nm[k])++k;if(!fname[k]&&!nm[k])fn=f;}
   next();
   uint32_t argc=0;
   if(tok.k!=Tok::RParen){
    for(;;){
     comparison();
     if(fail)return;
     ++argc;
     if(tok.k==Tok::Comma){next();continue;}
     break;
    }
   }
   if(tok.k!=Tok::RParen){syntax();return;}
   next();
   // An unknown function still takes its arguments off the stack, then gives #NAME?.
   if(fn<0){emit(OP_FUNC);emit(fn_unknown);emit(uint8_t(argc));pop(argc);push();if(!err)err=ERR_NAME;return;}
   if(argc<functions[fn].min_args||argc>functions[fn].max_args){syntax();return;}
   emit(OP_FUNC);emit(uint8_t(fn));emit(uint8_t(argc));pop(argc);push();return;
  }
  if(tok.k==Tok::LParen){
   next();
   comparison();
   if(tok.k!=Tok::RParen){syntax();return;}
   next();return;
  }
  syntax();
 }
};
// Compiles the text after "=". Returns the code length, or 0 on a syntax error
// (err says which). Unknown names compile (they evaluate to #NAME?).
inline uint32_t compile(const char* s,uint32_t n,uint8_t* code,uint8_t& err,const PageNames* pages=nullptr,uint8_t home=0){
 Compiler c{};c.s=s;c.n=n;c.code=code;c.pages=pages;c.home=home;c.next();
 if(c.tok.k==Tok::End){err=ERR_SYNTAX;return 0;}
 c.comparison();
 if(!c.fail&&c.tok.k!=Tok::End)c.syntax();
 c.emit(OP_END);
 if(c.fail){err=c.err?uint8_t(c.err):uint8_t(ERR_SYNTAX);return 0;}
 err=ERR_NONE;return c.len;
}
// Copies a formula with every relative reference moved by (dr, dc), for copy/paste
// and fill. References that would leave the sheet become #REF!. Returns the new
// length, or 0 if it would not fit in max_input.
inline uint32_t shift_formula(const char* s,uint32_t n,int dr,int dc,char* out){
 uint32_t o=0,i=0;
 auto put=[&](const char* p,uint32_t l){if(o+l>max_input){o=max_input+1;return;}copy(out+o,p,l);o+=l;};
 while(i<n&&o<=max_input){
  if(s[i]=='"'){                                    // strings are copied untouched
   uint32_t j=i+1;while(j<n){if(s[j]=='"'){if(j+1<n&&s[j+1]=='"'){j+=2;continue;}break;}++j;}
   if(j<n)++j;
   put(s+i,j-i);i=j;continue;
  }
  const Token t=lex(s,n,i);
  if(t.k==Tok::End){put(s+i,n-i);break;}
  if(t.at>i)put(s+i,t.at-i);
  if(t.k==Tok::Ref){
   Ref r=t.ref;
   if(!r.abs_row)r.row+=dr;
   if(!r.abs_col)r.col+=dc;
   if(r.row<0||r.col<0||r.row>=int32_t(max_rows)||r.col>=int32_t(max_cols)||!t.ref_ok)put("#REF!",5);
   else{char b[16];put(b,write_ref(r,b));}
  }else put(s+t.at,t.len?t.len:1);
  i=t.at+(t.len?t.len:1);
 }
 if(o>max_input)return 0;
 return o;
}

// ---- inserting and deleting rows and columns (0.28.5) -------------------------------------------
// How a reference moves when n rows (or columns) are inserted (delta>0) or deleted (delta<0) at `at`.
inline bool band_index(int32_t& v,int32_t at,int32_t delta){
 if(delta>0){if(v>=at)v+=delta;return v<int32_t(max_rows);}
 const int32_t k=-delta;
 if(v>=at+k)v-=k;else if(v>=at)return false;
 return true;
}
// Both ends of a range: inserting inside it stretches it; deleting trims it, and a range
// that is deleted completely is lost.
inline bool band_span(int32_t& a,int32_t& b,int32_t at,int32_t delta){
 if(delta>0){if(a>=at)a+=delta;if(b>=at)b+=delta;return true;}
 const int32_t k=-delta;
 const int32_t na=a>=at+k?a-k:(a>=at?at:a);
 const int32_t nb=b>=at+k?b-k:(b>=at?at-1:b);
 if(na>nb)return false;
 a=na;b=nb;return true;
}
// Rewrites every reference, in a formula on page `home`, to a cell of page `target`. `rows` says
// whether rows or columns moved. Returns the new length (0 if it would not fit); `changed` says
// whether anything differs. Text in quotes is left alone.
inline uint32_t rewrite_band(const char* s,uint32_t n,uint8_t home,const PageNames& pages,uint8_t target,bool rows,int32_t at,int32_t delta,char* out,bool& changed){
 uint32_t o=0,i=0;changed=false;int pend=-1;   // pend: -1 none, -2 an unknown page, else the page named just before
 auto put=[&](const char* p,uint32_t l){if(o+l>max_input){o=max_input+1;return;}copy(out+o,p,l);o+=l;};
 auto lim=[&](int32_t v){return v>=0&&v<int32_t(rows?max_rows:max_cols);};
 while(i<n&&o<=max_input){
  if(s[i]=='"'){
   uint32_t j=i+1;while(j<n){if(s[j]=='"'){if(j+1<n&&s[j+1]=='"'){j+=2;continue;}break;}++j;}
   if(j<n)++j;
   put(s+i,j-i);i=j;continue;
  }
  const Token t=lex(s,n,i);
  if(t.k==Tok::End){put(s+i,n-i);break;}
  if(t.at>i)put(s+i,t.at-i);
  if(t.k==Tok::Page){const int f=pages.find(s+t.pname,t.plen);pend=f<0?-2:f;put(s+t.at,t.len);i=t.at+t.len;continue;}
  if(t.k==Tok::Ref){
   const int pg=pend==-1?int(home):pend;pend=-1;
   Token b{};bool range=false;
   {const Token c=lex(s,n,t.at+t.len);if(c.k==Tok::Colon){b=lex(s,n,c.at+1);range=b.k==Tok::Ref;}}
   const uint32_t end=range?b.at+b.len:t.at+t.len;
   if(pg!=int(target)||!t.ref_ok||(range&&!b.ref_ok)){put(s+t.at,end-t.at);i=end;continue;}
   Ref r1=t.ref,r2=range?b.ref:t.ref;
   int32_t& x1=rows?r1.row:r1.col;int32_t& x2=rows?r2.row:r2.col;
   bool ok;
   if(range)ok=band_span(x1,x2,at,delta)&&lim(x1)&&lim(x2);
   else ok=band_index(x1,at,delta)&&lim(x1);
   if(!ok){put("#REF!",5);changed=true;}
   else{
    const bool moved=r1.row!=t.ref.row||r1.col!=t.ref.col||(range&&(r2.row!=b.ref.row||r2.col!=b.ref.col));
    if(!moved)put(s+t.at,end-t.at);          // untouched: keep exactly what was typed
    else{
     char buf[40];uint32_t l=write_ref(r1,buf);
     if(range){buf[l++]=':';l+=write_ref(r2,buf+l);}
     changed=true;put(buf,l);
    }
   }
   i=end;continue;
  }
  pend=-1;
  put(s+t.at,t.len?t.len:1);i=t.at+(t.len?t.len:1);
 }
 if(o>max_input)return 0;
 return o;
}

// Rewrites references to page `old` (name s_old): to the name s_new, or, when s_new is
// null (the page is being deleted), the whole reference becomes #REF!. Returns the new
// length (0 if it would not fit; then the formula is left as it was).
inline uint32_t rename_page_in(const char* s,uint32_t n,const char* s_old,uint32_t l_old,const char* s_new,uint32_t l_new,char* out,bool& changed){
 uint32_t o=0,i=0;changed=false;
 auto put=[&](const char* p,uint32_t l){if(o+l>max_input){o=max_input+1;return;}copy(out+o,p,l);o+=l;};
 while(i<n&&o<=max_input){
  if(s[i]=='"'){
   uint32_t j=i+1;while(j<n){if(s[j]=='"'){if(j+1<n&&s[j+1]=='"'){j+=2;continue;}break;}++j;}
   if(j<n)++j;
   put(s+i,j-i);i=j;continue;
  }
  const Token t=lex(s,n,i);
  if(t.k==Tok::End){put(s+i,n-i);break;}
  if(t.at>i)put(s+i,t.at-i);
  i=t.at+(t.len?t.len:1);
  if(t.k==Tok::Page&&t.plen==l_old){
   uint32_t k=0;while(k<l_old&&up(s[t.pname+k])==up(s_old[k]))++k;
   if(k==l_old){
    changed=true;
    if(s_new){char b[max_page_name+4];put(b,write_page_prefix(s_new,l_new,b));continue;}
    // deleted: drop the reference that follows (and its :second half)
    Token a=lex(s,n,i);
    if(a.k==Tok::Ref){i=a.at+a.len;const Token c=lex(s,n,i);if(c.k==Tok::Colon){const Token b=lex(s,n,c.at+1);if(b.k==Tok::Ref)i=b.at+b.len;}}
    put("#REF!",5);continue;
   }
  }
  put(s+t.at,t.len?t.len:1);
 }
 if(o>max_input)return 0;
 return o;
}
// ---- charts ----------------------------------------------------------------------
enum : uint8_t{CHART_BAR=0,CHART_LINE=1};
struct Chart{bool used;uint8_t type;uint16_t r1,c1,r2,c2,row,col,w,h;uint8_t page;};
constexpr uint16_t chart_min_w=200,chart_min_h=140,chart_default_w=420,chart_default_h=260;

// ---- the sheet -------------------------------------------------------------------
struct Cell{
 uint16_t row,col;uint16_t in_len;bool formula;bool used;uint8_t page;
 Fmt fmt;Val val;
 uint8_t state;bool cyc;uint32_t code_off,code_len;   // recalculation bookkeeping
 char in[max_input+1];
};
// Undo: groups of records, newest last. A record restores one cell, one column
// width, or the whole chart list. Inputs are kept in undo_bytes.
enum : uint8_t{UR_CELL,UR_WIDTH,UR_CHARTS};
struct UndoRec{uint8_t kind;bool existed;uint16_t row,col,len;Fmt fmt;uint32_t off;uint32_t group;uint8_t page;};
constexpr uint32_t undo_recs=16384,undo_arena=1u<<20,undo_groups=512;
constexpr uint32_t code_arena=4u<<20,text_arena=4u<<20;
struct Clip{uint16_t rows,cols,src_r,src_c;bool cut;uint32_t count;};
constexpr uint32_t clip_arena=2u<<20,clip_cells=16384;
struct ClipCell{uint16_t dr,dc,len;bool existed;Fmt fmt;uint32_t off;};

struct Sheet{
 Cell cells[max_cells];uint32_t free_list[max_cells],free_count,used_count;
 uint16_t grid[max_pages][max_rows][max_cols];      // cell index + 1, 0 = empty
 uint16_t width[max_cols];                          // the current page's column widths
 uint16_t page_widths[max_pages][max_cols];         // the other pages' (the current one's is in width)
 PageNames pages;uint8_t cur;                       // editing and display work on page cur
 Chart charts[max_charts];
 bool modified;uint32_t version;
 // recalculation
 uint8_t code[code_arena];uint32_t code_used;
 char vtext[text_arena];uint32_t vtext_used;
 uint32_t order[max_cells],order_len;
 struct Frame{uint32_t cell,pc;uint8_t mode;uint16_t r,c,r1,c1,r2,c2;uint32_t j;uint8_t p;};
 Frame frames[max_cells];uint32_t formula_list[max_cells],formula_count;
 // undo
 UndoRec urec[undo_recs];uint32_t urec_count;char ubytes[undo_arena];uint32_t ubytes_used;
 uint32_t group_seq,groups_open;bool undo_frozen;Chart ucharts[undo_groups][max_charts];uint32_t uchart_slot;
 // redo (0.28.5): what undo took back, newest last; any new edit clears it
 UndoRec rrec[undo_recs];uint32_t rrec_count;char rbytes[undo_arena];uint32_t rbytes_used,rgroup_seq,rchart_n;
 bool redoing,redo_overflow;
 static constexpr uint32_t redo_chart_slots=64;Chart rcharts[redo_chart_slots][max_charts];
 // sorting (0.28.5): the cells being re-ordered, held while they move
 struct SortCell{uint16_t row,col,len;Fmt fmt;uint32_t off;};
 SortCell sort_cells[max_cells];char sort_bytes[1u<<20];
 // clipboard
 Clip clip;ClipCell clip_cells_[clip_cells];char clip_bytes[clip_arena];uint32_t clip_used;

 // ---- lifecycle -------------------------------------------------------------
 void clear(){
  for(uint32_t p=0;p<max_pages;++p)for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c)grid[p][r][c]=0;
  pages.count=1;cur=0;set_page_name(0,"Page1",5);
  for(uint32_t p=0;p<max_pages;++p)for(uint32_t c=0;c<max_cols;++c)page_widths[p][c]=default_width;
  for(uint32_t i=0;i<max_cells;++i){cells[i].used=false;free_list[i]=max_cells-1-i;}
  free_count=max_cells;used_count=0;
  for(uint32_t c=0;c<max_cols;++c)width[c]=default_width;
  for(auto& ch:charts)ch.used=false;
  modified=false;++version;urec_count=0;ubytes_used=0;group_seq=0;groups_open=0;undo_frozen=false;uchart_slot=0;rrec_count=0;rbytes_used=0;rgroup_seq=0;rchart_n=0;redoing=false;redo_overflow=false;
  clip.count=0;clip.rows=clip.cols=0;clip_used=0;
  recalc();
 }
 Cell* at(uint32_t r,uint32_t c){return at_page(cur,r,c);}
 const Cell* at(uint32_t r,uint32_t c)const{return at_page(cur,r,c);}
 Cell* at_page(uint32_t p,uint32_t r,uint32_t c){if(p>=max_pages||r>=max_rows||c>=max_cols)return nullptr;const uint16_t g=grid[p][r][c];return g?&cells[g-1]:nullptr;}
 const Cell* at_page(uint32_t p,uint32_t r,uint32_t c)const{if(p>=max_pages||r>=max_rows||c>=max_cols)return nullptr;const uint16_t g=grid[p][r][c];return g?&cells[g-1]:nullptr;}
 // The largest font size index used in row r of the current page (rows grow to fit it).
 uint8_t row_size(uint32_t r)const{
  uint8_t m=default_size_index;if(r>=max_rows)return m;bool any=false;
  for(uint32_t c=0;c<max_cols;++c){const uint16_t g=grid[cur][r][c];if(!g)continue;const uint8_t s=size_index(cells[g-1].fmt);if(!any||s>m){m=s;any=true;}}
  return any?m:default_size_index;
 }
 Fmt fmt_at(uint32_t r,uint32_t c)const{const Cell* x=at(r,c);return x?x->fmt:default_fmt;}
 // Last used row and column (-1 when the sheet is empty).
 void extent(int& last_r,int& last_c)const{
  last_r=-1;last_c=-1;
  for(uint32_t i=0;i<max_cells;++i)if(cells[i].used&&cells[i].page==cur&&(cells[i].in_len||cells[i].fmt!=default_fmt)){
   if(int(cells[i].row)>last_r)last_r=cells[i].row;
   if(int(cells[i].col)>last_c)last_c=cells[i].col;}
 }

 // ---- low level: cells without undo ----------------------------------------
 Cell* make(uint32_t r,uint32_t c){
  if(Cell* x=at(r,c))return x;
  if(r>=max_rows||c>=max_cols)return nullptr;
  if(!free_count)return nullptr;
  const uint32_t i=free_list[--free_count];
  Cell& x=cells[i];x.used=true;x.row=uint16_t(r);x.col=uint16_t(c);x.in_len=0;x.in[0]=0;x.formula=false;x.fmt=default_fmt;x.val=v_empty();x.cyc=false;x.page=cur;
  grid[cur][r][c]=uint16_t(i+1);++used_count;return &x;
 }
 void drop_if_blank(Cell* x){
  if(!x||x->in_len||x->fmt!=default_fmt)return;
  grid[x->page][x->row][x->col]=0;x->used=false;free_list[free_count++]=uint32_t(x-cells);--used_count;
 }
 // The value of a literal input (number, TRUE/FALSE, text).
 static Val literal(const Cell& x){
  if(!x.in_len)return v_empty();
  if(x.in[0]=='\'')return v_text(x.in+1,x.in_len-1u);
  i128 v;
  if(parse_plain(x.in,x.in_len,v)==x.in_len)return v_num(v);
  if(x.in_len==4&&up(x.in[0])=='T'&&up(x.in[1])=='R'&&up(x.in[2])=='U'&&up(x.in[3])=='E')return v_bool(true);
  if(x.in_len==5&&up(x.in[0])=='F'&&up(x.in[1])=='A'&&up(x.in[2])=='L'&&up(x.in[3])=='S'&&up(x.in[4])=='E')return v_bool(false);
  return v_text(x.in,x.in_len);
 }
 // Store exactly this input. False when the sheet has no room for another cell.
 bool raw_set(uint32_t r,uint32_t c,const char* s,uint32_t n,const Fmt& f){
  if(n>max_input)n=max_input;
  Cell* x=at(r,c);
  if(!x){if(!n&&f==default_fmt)return true;x=make(r,c);if(!x)return false;}
  copy(x->in,s,n);x->in[n]=0;x->in_len=uint16_t(n);x->fmt=f;
  x->formula=n>1&&s[0]=='=';
  if(!x->formula)x->val=literal(*x);
  drop_if_blank(x);
  modified=true;++version;return true;
 }

 // ---- undo --------------------------------------------------------------------
 void clear_redo(){rrec_count=0;rbytes_used=0;rchart_n=0;}
 bool can_redo()const{return rrec_count>0;}
 void begin(){if(!groups_open++){++group_seq;if(!redoing)clear_redo();}}
 void end(){if(groups_open)--groups_open;}
 // Drop the oldest groups until n more records and b more bytes fit.
 void trim(uint32_t n,uint32_t b){
  while(urec_count&&(urec_count+n>undo_recs||ubytes_used+b>undo_arena)){
   const uint32_t g=urec[0].group;uint32_t k=0;while(k<urec_count&&urec[k].group==g)++k;
   const uint32_t base=k<urec_count?urec[k].off:ubytes_used;
   for(uint32_t i=base;i<ubytes_used;++i)ubytes[i-base]=ubytes[i];
   for(uint32_t i=k;i<urec_count;++i){urec[i-k]=urec[i];urec[i-k].off-=base;}
   urec_count-=k;ubytes_used-=base;
  }
 }
 void remember_cell(uint32_t r,uint32_t c){
  if(undo_frozen)return;
  const Cell* x=at(r,c);const uint32_t len=x?x->in_len:0;
  trim(1,len);
  if(urec_count>=undo_recs||ubytes_used+len>undo_arena)return;
  UndoRec& u=urec[urec_count++];u={UR_CELL,x!=nullptr,uint16_t(r),uint16_t(c),uint16_t(len),x?x->fmt:default_fmt,ubytes_used,group_seq,cur};
  if(x)copy(ubytes+ubytes_used,x->in,len);
  ubytes_used+=len;
 }
 void remember_width(uint32_t c){
  if(undo_frozen)return;
  trim(1,0);
  UndoRec& u=urec[urec_count++];u={UR_WIDTH,true,0,uint16_t(c),width[c],default_fmt,ubytes_used,group_seq,cur};
 }
 uint32_t chart_records()const{uint32_t n=0;for(uint32_t i=0;i<urec_count;++i)if(urec[i].kind==UR_CHARTS)++n;return n;}
 // Drop the oldest undo group.
 void trim_oldest(){if(!urec_count)return;const uint32_t g=urec[0].group;uint32_t k=0;while(k<urec_count&&urec[k].group==g)++k;
  const uint32_t base=k<urec_count?urec[k].off:ubytes_used;
  for(uint32_t i=base;i<ubytes_used;++i)ubytes[i-base]=ubytes[i];
  for(uint32_t i=k;i<urec_count;++i){urec[i-k]=urec[i];urec[i-k].off-=base;}
  urec_count-=k;ubytes_used-=base;}
 void remember_charts(){
  if(undo_frozen)return;
  trim(1,0);
  // Chart snapshots live in a ring of undo_groups slots: never overwrite one still in use.
  while(chart_records()>=undo_groups-1)trim_oldest();
  const uint32_t slot=uchart_slot++%undo_groups;
  for(uint32_t i=0;i<max_charts;++i)ucharts[slot][i]=charts[i];
  UndoRec& u=urec[urec_count++];u={UR_CHARTS,true,0,0,uint16_t(slot),default_fmt,ubytes_used,group_seq,cur};
 }

 // Remember, for redo, the state of whatever the undo record u is about to change back.
 void capture_redo(const UndoRec& u,uint32_t rg){
  if(u.kind==UR_CELL){
   const Cell* x=at(u.row,u.col);const uint32_t len=x?x->in_len:0;
   if(rrec_count>=undo_recs||rbytes_used+len>undo_arena){clear_redo();redo_overflow=true;return;}
   rrec[rrec_count++]={UR_CELL,x!=nullptr,u.row,u.col,uint16_t(len),x?x->fmt:default_fmt,rbytes_used,rg,cur};
   if(x)copy(rbytes+rbytes_used,x->in,len);
   rbytes_used+=len;
  }else if(u.kind==UR_WIDTH){
   if(rrec_count>=undo_recs){clear_redo();redo_overflow=true;return;}
   rrec[rrec_count++]={UR_WIDTH,true,0,u.col,width[u.col],default_fmt,rbytes_used,rg,cur};
  }else{
   if(rrec_count>=undo_recs||rchart_n>=redo_chart_slots){clear_redo();redo_overflow=true;return;}
   for(uint32_t i=0;i<max_charts;++i)rcharts[rchart_n][i]=charts[i];
   rrec[rrec_count++]={UR_CHARTS,true,0,0,uint16_t(rchart_n),default_fmt,rbytes_used,rg,cur};
   ++rchart_n;
  }
 }
 bool can_undo()const{return urec_count>0;}
 // Undo the newest group. Fills (r1,c1,r2,c2) with the cells it touched, for the caller to select.
 bool undo(uint32_t& r1,uint32_t& c1,uint32_t& r2,uint32_t& c2){
  if(!urec_count)return false;
  const uint32_t g=urec[urec_count-1].group;
  r1=c1=0xffff;r2=c2=0;bool any_cell=false;
  const uint32_t rg=++rgroup_seq;redo_overflow=false;
  undo_frozen=true;
  while(urec_count&&urec[urec_count-1].group==g){
   const UndoRec u=urec[--urec_count];
   if(u.page<pages.count&&u.page!=cur)set_page(u.page);     // undo shows the page it changes
   if(!redo_overflow)capture_redo(u,rg);
   if(u.kind==UR_CELL){
    if(u.existed)raw_set(u.row,u.col,ubytes+u.off,u.len,u.fmt);
    else{raw_set(u.row,u.col,"",0,default_fmt);}
    any_cell=true;if(u.row<r1)r1=u.row;if(u.col<c1)c1=u.col;if(u.row>r2)r2=u.row;if(u.col>c2)c2=u.col;
   }else if(u.kind==UR_WIDTH)width[u.col]=u.len;
   else{for(uint32_t i=0;i<max_charts;++i)charts[i]=ucharts[u.len][i];}
   ubytes_used=u.off;
  }
  undo_frozen=false;
  if(!any_cell){r1=r2=c1=c2=0xffff;}
  modified=true;++version;recalc();return true;
 }

 // Put back what the last undo took away, as one undo step. Fills the cells it touched, like undo().
 bool redo(uint32_t& r1,uint32_t& c1,uint32_t& r2,uint32_t& c2){
  if(!rrec_count)return false;
  const uint32_t g=rrec[rrec_count-1].group;
  r1=c1=0xffff;r2=c2=0;bool any_cell=false;
  redoing=true;begin();
  while(rrec_count&&rrec[rrec_count-1].group==g){
   const UndoRec u=rrec[--rrec_count];
   if(u.page<pages.count&&u.page!=cur)set_page(u.page);
   if(u.kind==UR_CELL){
    remember_cell(u.row,u.col);
    if(u.existed)raw_set(u.row,u.col,rbytes+u.off,u.len,u.fmt);else raw_set(u.row,u.col,"",0,default_fmt);
    any_cell=true;if(u.row<r1)r1=u.row;if(u.col<c1)c1=u.col;if(u.row>r2)r2=u.row;if(u.col>c2)c2=u.col;
   }else if(u.kind==UR_WIDTH){remember_width(u.col);width[u.col]=u.len;}
   else{remember_charts();for(uint32_t i=0;i<max_charts;++i)charts[i]=rcharts[u.len][i];if(rchart_n)--rchart_n;}
   rbytes_used=u.off;
  }
  end();redoing=false;
  if(!any_cell){r1=r2=c1=c2=0xffff;}
  modified=true;++version;recalc();return true;
 }

 // ---- editing (with undo) -------------------------------------------------------
 // Typing into a cell. Returns false if the sheet is full.
 bool set_input(uint32_t r,uint32_t c,const char* s,uint32_t n){
  if(r>=max_rows||c>=max_cols)return false;
  begin();const bool ok=put_typed(r,c,s,n);end();
  recalc();return ok;
 }
 // Store input as if typed (no recalculation, no undo group of its own).
 bool put_typed(uint32_t r,uint32_t c,const char* s,uint32_t n){
  if(n>max_input)n=max_input;
  Fmt f=fmt_at(r,c);
  // Typed "$1,200", "15%" or "1,500" set the format too, if the cell has none yet.
  char clean[max_input+1];uint32_t cl=n;
  if(n&&s[0]!='='&&s[0]!='\''&&f.num==NF_GENERAL){
   uint8_t kind=NF_GENERAL;
   if(recognise(s,n,clean,cl,kind)){f.num=kind;f.dec=decimals_in(s,n);s=clean;n=cl;}
  }
  remember_cell(r,c);return raw_set(r,c,s,n,f);
 }
 // Paste plain text with its top left at (r,c): lines become rows and tabs columns, each
 // field read as if typed. One undo step. rows/cols: the size pasted. False if anything
 // did not fit (off the sheet, a field over 255 characters, or the sheet full).
 bool paste_text(uint32_t r,uint32_t c,const char* s,uint32_t n,uint32_t& rows,uint32_t& cols){
  rows=cols=0;bool ok=true;
  while(n&&(s[n-1]=='\n'||s[n-1]=='\r'))--n;               // a final line break adds no row
  if(!n)return true;
  begin();
  uint32_t row=0,i=0;
  while(i<=n){
   uint32_t e=i;while(e<n&&s[e]!='\n')++e;
   uint32_t le=e;if(le>i&&s[le-1]=='\r')--le;
   uint32_t col=0,f=i;
   for(;;){
    uint32_t g=f;while(g<le&&s[g]!='\t')++g;
    char field[max_input+1];uint32_t fl=0;
    for(uint32_t k=f;k<g;++k){const char ch=s[k];if(uint8_t(ch)<32)continue;if(fl==max_input){ok=false;break;}field[fl++]=ch;}
    if(r+row<max_rows&&c+col<max_cols){if(!put_typed(r+row,c+col,field,fl))ok=false;}else ok=false;
    ++col;if(col>cols)cols=col;
    if(g>=le)break;
    f=g+1;
   }
   ++row;i=e+1;
   if(e>=n)break;
  }
  rows=row;
  end();recalc();return ok;
 }
 // The selection as plain text: displayed values, tabs between columns, a line per row.
 // Empty cells at the end of a row are left off. Returns the length (0 if over cap).
 uint32_t copy_text(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,char* out,uint32_t cap)const{
  int lr,lc;extent(lr,lc);
  if(lr<0)return 0;
  if(int(r2)>lr)r2=uint32_t(lr);
  if(int(c2)>lc)c2=uint32_t(lc);
  uint32_t o=0;
  for(uint32_t r=r1;r<=r2;++r){
   uint32_t last=c1;bool any=false;
   for(uint32_t c=c1;c<=c2;++c)if(at(r,c)&&at(r,c)->in_len){last=c;any=true;}
   for(uint32_t c=c1;any&&c<=last;++c){
    if(c>c1){if(o+1>cap)return 0;out[o++]='\t';}

    char b[400];const uint32_t l=display(r,c,b);
    if(o+l>cap)return 0;
    for(uint32_t k=0;k<l;++k)out[o++]=b[k]=='\t'||b[k]=='\n'?' ':b[k];
   }
   if(o+1>cap)return 0;
   out[o++]='\n';
  }
  return o;
 }
 static uint8_t decimals_in(const char* s,uint32_t n){uint8_t d=0;bool after=false;for(uint32_t i=0;i<n;++i){if(s[i]=='.')after=true;else if(after&&is_digit(s[i])&&d<10)++d;}return d;}
 // "$1,234.50" -> 1234.50 currency; "12.5%" -> 0.125 percent; "1,234" -> 1234 comma.
 static bool recognise(const char* s,uint32_t n,char* out,uint32_t& on,uint8_t& kind){
  uint32_t i=0,o=0;bool neg=false,dollar=false,comma=false,pct=false;
  if(i<n&&s[i]=='-'){neg=true;++i;}
  if(i<n&&s[i]=='$'){dollar=true;++i;}
  if(!neg&&i<n&&s[i]=='-'&&dollar){neg=true;++i;}
  if(neg)out[o++]='-';
  uint32_t digits=0,group=0;bool seen_point=false,grouped_ok=true;
  for(;i<n;++i){
   const char ch=s[i];
   if(is_digit(ch)){out[o++]=ch;++digits;if(!seen_point)++group;}
   else if(ch==','&&!seen_point){if(!digits||(comma&&group!=3))grouped_ok=false;comma=true;group=0;}
   else if(ch=='.'&&!seen_point){if(comma&&group!=3)grouped_ok=false;seen_point=true;out[o++]='.';}
   else if(ch=='%'&&i+1==n){pct=true;}
   else return false;
  }
  if(comma&&!seen_point&&group!=3)grouped_ok=false;
  if(!digits||!grouped_ok||(!dollar&&!comma&&!pct))return false;
  if(pct&&dollar)return false;
  out[o]=0;on=o;
  i128 v;if(parse_plain(out,o,v)!=o)return false;
  if(pct){
   i128 p;if(!div(v,from_int(100),p))return false;
   char b[80];const uint32_t l=format_general(p,b);copy(out,b,l+1);on=l;
  }
  kind=pct?NF_PERCENT:dollar?NF_CURRENCY:NF_COMMA;return true;
 }
 // Change part of the format of every cell in a range, as one undo step.
 // apply(f) edits a copy of each cell's format.
 template<class F> void format_range(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,F apply){
  begin();
  for(uint32_t r=r1;r<=r2&&r<max_rows;++r)for(uint32_t c=c1;c<=c2&&c<max_cols;++c){
   const Fmt old=fmt_at(r,c);Fmt f=old;apply(f);
   if(f==old)continue;
   remember_cell(r,c);
   const Cell* x=at(r,c);
   if(!raw_set(r,c,x?x->in:"",x?x->in_len:0,f))break;
  }
  end();recalc();
 }
 // Copy Format / Paste Format (0.28.0): formats from a pattern of rows x cols (row by row), repeated
 // across the range, as one undo step. The cells' contents are not touched.
 void paste_formats(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,const Fmt* pat,uint32_t rows,uint32_t cols){
  if(!pat||!rows||!cols)return;
  begin();
  for(uint32_t r=r1;r<=r2&&r<max_rows;++r)for(uint32_t c=c1;c<=c2&&c<max_cols;++c){
   const Fmt f=pat[((r-r1)%rows)*cols+(c-c1)%cols];
   if(f==fmt_at(r,c))continue;
   remember_cell(r,c);
   const Cell* x=at(r,c);
   if(!raw_set(r,c,x?x->in:"",x?x->in_len:0,f))break;
  }
  end();recalc();
 }
 // Delete contents (keeping formats) of a range, as one undo step.
 void clear_range(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,bool formats_too=false){
  begin();
  for(uint32_t i=0;i<max_cells;++i){
   Cell& x=cells[i];if(!x.used||x.page!=cur||x.row<r1||x.row>r2||x.col<c1||x.col>c2)continue;
   if(!x.in_len&&!formats_too)continue;
   remember_cell(x.row,x.col);raw_set(x.row,x.col,"",0,formats_too?default_fmt:x.fmt);
  }
  end();recalc();
 }
 void set_width(uint32_t c,uint16_t w){
  if(c>=max_cols)return;
  if(w<min_width)w=min_width;
  if(w>max_width)w=max_width;
  if(width[c]==w)return;
  begin();remember_width(c);width[c]=w;end();modified=true;++version;
 }
 // Several columns to one width, as one undo step (0.28.0).
 void set_widths(uint32_t c1,uint32_t c2,uint16_t w){begin();for(uint32_t c=c1;c<=c2&&c<max_cols;++c)set_width(c,w);end();}
 // ---- pages ----------------------------------------------------------------------
 // Changing the pages themselves (add, rename, delete, move) cannot be undone, and it
 // clears the undo history, since undo steps refer to pages by position.
 void set_page_name(uint32_t p,const char* s,uint32_t n){copy(pages.name[p],s,n);pages.name[p][n]=0;pages.len[p]=uint8_t(n);}
 void set_page(uint32_t p){
  if(p>=pages.count||p==cur)return;
  for(uint32_t c=0;c<max_cols;++c){page_widths[cur][c]=width[c];width[c]=page_widths[p][c];}
  cur=uint8_t(p);
 }
 const uint16_t* widths_of(uint32_t p)const{return p==cur?width:page_widths[p];}
 void forget_undo(){urec_count=0;ubytes_used=0;groups_open=0;clear_redo();}
 uint32_t free_page_name(char* out)const{                 // Page2, Page3, ... whichever is free
  for(uint32_t k=1;k<1000;++k){copy(out,"Page",4);const uint32_t n=4+write_uint(k,out+4);out[n]=0;if(pages.find(out,n)<0)return n;}
  return 0;
 }
 // Why a name cannot be used (nullptr if it can). except: the page being renamed.
 const char* page_name_problem(const char* s,uint32_t n,int except)const{
  if(!page_name_ok(s,n))return "Use 1 to 31 letters, digits, spaces, _ - or . (no space at the ends)";
  const int f=pages.find(s,n);if(f>=0&&f!=except)return "Another page already has that name";
  return nullptr;
 }
 void move_plane(uint32_t from,uint32_t to){
  for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c)grid[to][r][c]=grid[from][r][c];
  for(uint32_t c=0;c<max_cols;++c)page_widths[to][c]=page_widths[from][c];
  set_page_name(to,pages.name[from],pages.len[from]);
 }
 // Inserts a page at position `at` (0..count). No name: the next free PageN. Returns its index, or -1.
 int add_page(uint32_t at,const char* s=nullptr,uint32_t n=0){
  char made[16];
  if(!s){n=free_page_name(made);s=made;}
  if(pages.count>=max_pages||at>pages.count||page_name_problem(s,n,-1))return -1;
  char name[max_page_name+1];copy(name,s,n);
  for(uint32_t c=0;c<max_cols;++c)page_widths[cur][c]=width[c];
  for(uint32_t q=pages.count;q>at;--q)move_plane(q-1,q);
  for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c)grid[at][r][c]=0;
  for(uint32_t c=0;c<max_cols;++c)page_widths[at][c]=default_width;
  set_page_name(at,name,n);
  for(auto& x:cells)if(x.used&&x.page>=at)++x.page;
  for(auto& ch:charts)if(ch.used&&ch.page>=at)++ch.page;
  ++pages.count;if(cur>=at)++cur;
  for(uint32_t c=0;c<max_cols;++c)width[c]=page_widths[cur][c];
  forget_undo();modified=true;++version;recalc();return int(at);
 }
 // Rewrites every formula that names page p, to the new name (or to #REF! when deleting).
 void rewrite_page_refs(uint32_t p,const char* s_new,uint32_t l_new){
  char old[max_page_name+1];const uint32_t lo=pages.len[p];copy(old,pages.name[p],lo);
  for(auto& x:cells){
   if(!x.used||!x.formula)continue;
   char out[max_input+1];bool changed=false;
   const uint32_t l=rename_page_in(x.in+1,x.in_len-1u,old,lo,s_new,l_new,out,changed);
   if(!changed||!l)continue;
   x.in[0]='=';copy(x.in+1,out,l);x.in_len=uint16_t(l+1);x.in[x.in_len]=0;
  }
 }
 // Renames page p. Returns why not, or nullptr when done.
 const char* rename_page(uint32_t p,const char* s,uint32_t n){
  if(p>=pages.count)return "No such page";
  if(const char* why=page_name_problem(s,n,int(p)))return why;
  rewrite_page_refs(p,s,n);set_page_name(p,s,n);
  forget_undo();modified=true;++version;recalc();return nullptr;
 }
 // Deletes page p with everything on it. References to it from other pages become #REF!.
 bool delete_page(uint32_t p){
  if(p>=pages.count||pages.count<2)return false;
  rewrite_page_refs(p,nullptr,0);
  for(uint32_t c=0;c<max_cols;++c)page_widths[cur][c]=width[c];
  for(uint32_t i=0;i<max_cells;++i){Cell& x=cells[i];if(!x.used||x.page!=p)continue;x.used=false;free_list[free_count++]=i;--used_count;}
  for(auto& ch:charts)if(ch.used&&ch.page==p)ch.used=false;
  for(uint32_t q=p;q+1<pages.count;++q)move_plane(q+1,q);
  --pages.count;
  for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c)grid[pages.count][r][c]=0;
  for(auto& x:cells)if(x.used&&x.page>p)--x.page;
  for(auto& ch:charts)if(ch.used&&ch.page>p)--ch.page;
  if(cur>p||cur==pages.count)--cur;
  for(uint32_t c=0;c<max_cols;++c)width[c]=page_widths[cur][c];
  forget_undo();modified=true;++version;recalc();return true;
 }
 // Swaps page p with the one beside it (dir -1 or +1).
 bool move_page(uint32_t p,int dir){
  const int q=int(p)+dir;if(p>=pages.count||q<0||q>=int(pages.count))return false;
  for(uint32_t c=0;c<max_cols;++c)page_widths[cur][c]=width[c];
  for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c){const uint16_t t=grid[p][r][c];grid[p][r][c]=grid[q][r][c];grid[q][r][c]=t;}
  for(uint32_t c=0;c<max_cols;++c){const uint16_t t=page_widths[p][c];page_widths[p][c]=page_widths[q][c];page_widths[q][c]=t;}
  char t[max_page_name+1];const uint32_t tl=pages.len[p];copy(t,pages.name[p],tl);
  set_page_name(p,pages.name[q],pages.len[q]);set_page_name(uint32_t(q),t,tl);
  for(auto& x:cells)if(x.used){if(x.page==p)x.page=uint8_t(q);else if(x.page==uint32_t(q))x.page=uint8_t(p);}
  for(auto& ch:charts)if(ch.used){if(ch.page==p)ch.page=uint8_t(q);else if(ch.page==uint32_t(q))ch.page=uint8_t(p);}
  if(cur==p)cur=uint8_t(q);else if(cur==uint32_t(q))cur=uint8_t(p);
  for(uint32_t c=0;c<max_cols;++c)width[c]=page_widths[cur][c];
  forget_undo();modified=true;++version;recalc();return true;
 }
 // ---- charts (with undo) ---------------------------------------------------------
 int add_chart(uint8_t type,uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,uint32_t row,uint32_t col){
  for(uint32_t i=0;i<max_charts;++i)if(!charts[i].used){
   begin();remember_charts();
   charts[i]={true,type,uint16_t(r1),uint16_t(c1),uint16_t(r2),uint16_t(c2),uint16_t(row),uint16_t(col),chart_default_w,chart_default_h,cur};
   end();modified=true;++version;return int(i);
  }
  return -1;
 }
 void change_chart(uint32_t i,const Chart& ch){
  if(i>=max_charts||!charts[i].used)return;
  Chart c=ch;c.used=true;c.page=charts[i].page;if(c.w<chart_min_w)c.w=chart_min_w;if(c.h<chart_min_h)c.h=chart_min_h;
  if(c.row>=max_rows)c.row=max_rows-1;
  if(c.col>=max_cols)c.col=max_cols-1;
  if(c.type>CHART_LINE)c.type=CHART_BAR;
  const Chart& o=charts[i];
  if(o.type==c.type&&o.row==c.row&&o.col==c.col&&o.w==c.w&&o.h==c.h&&o.r1==c.r1&&o.c1==c.c1&&o.r2==c.r2&&o.c2==c.c2)return;
  begin();remember_charts();charts[i]=c;end();modified=true;++version;
 }
 void delete_chart(uint32_t i){if(i>=max_charts||!charts[i].used)return;begin();remember_charts();charts[i].used=false;end();modified=true;++version;}

 // ---- clipboard ----------------------------------------------------------------
 // Copy a range. False if it is too large for the clipboard.
 bool copy_range(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,bool cut){
  clip.count=0;clip_used=0;
  for(uint32_t i=0;i<max_cells;++i){
   const Cell& x=cells[i];if(!x.used||x.page!=cur||x.row<r1||x.row>r2||x.col<c1||x.col>c2)continue;
   if(clip.count>=clip_cells||clip_used+x.in_len>clip_arena){clip.count=0;clip.rows=clip.cols=0;return false;}
   clip_cells_[clip.count++]={uint16_t(x.row-r1),uint16_t(x.col-c1),x.in_len,true,x.fmt,clip_used};
   copy(clip_bytes+clip_used,x.in,x.in_len);clip_used+=x.in_len;
  }
  clip.rows=uint16_t(r2-r1+1);clip.cols=uint16_t(c2-c1+1);clip.src_r=uint16_t(r1);clip.src_c=uint16_t(c1);clip.cut=cut;
  if(cut)clear_range(r1,c1,r2,c2,true);
  return true;
 }
 bool has_clip()const{return clip.rows>0;}
 // Paste with its top left at (r,c). Formulas move their relative references by
 // the distance pasted (not after a cut). One cell copied onto a larger selection
 // fills all of it. Returns false if anything did not fit.
 bool paste(uint32_t r,uint32_t c,uint32_t r2=0,uint32_t c2=0){
  if(!has_clip())return false;
  uint32_t reps_r=1,reps_c=1;
  if(clip.rows==1&&clip.cols==1&&r2>=r&&c2>=c){reps_r=r2-r+1;reps_c=c2-c+1;}
  bool ok=true;
  begin();
  for(uint32_t rr=0;rr<reps_r;++rr)for(uint32_t cc=0;cc<reps_c;++cc){
   const uint32_t br=r+rr,bc=c+cc;
   // clear the destination block first (cells absent from the clipboard become empty)
   for(uint32_t dr=0;dr<clip.rows;++dr)for(uint32_t dc=0;dc<clip.cols;++dc){
    const uint32_t tr=br+dr,tc=bc+dc;if(tr>=max_rows||tc>=max_cols)continue;
    if(at(tr,tc)){remember_cell(tr,tc);raw_set(tr,tc,"",0,default_fmt);}
   }
   for(uint32_t k=0;k<clip.count;++k){
    const ClipCell& cc_=clip_cells_[k];
    const uint32_t tr=br+cc_.dr,tc=bc+cc_.dc;if(tr>=max_rows||tc>=max_cols){ok=false;continue;}
    const char* src=clip_bytes+cc_.off;uint32_t len=cc_.len;char moved[max_input+1];
    if(len&&src[0]=='='&&!clip.cut){
     const uint32_t l=shift_formula(src+1,len-1,int(tr)-int(clip.src_r+cc_.dr),int(tc)-int(clip.src_c+cc_.dc),moved+1);
     if(l||len==1){moved[0]='=';src=moved;len=l+1;}else ok=false;
    }
    remember_cell(tr,tc);if(!raw_set(tr,tc,src,len,cc_.fmt))ok=false;
   }
  }
  end();
  // A cut pastes once as a move; later pastes copy the moved cells from where they now are.
  if(clip.cut){clip.cut=false;clip.src_r=uint16_t(r);clip.src_c=uint16_t(c);}
  recalc();return ok;
 }
 // Fill the first row of the range down over the rest (Ctrl+D), or the first
 // column right (Ctrl+R), moving relative references, as one undo step.
 bool fill(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,bool down){
  bool ok=true;begin();
  for(uint32_t r=r1;r<=r2;++r)for(uint32_t c=c1;c<=c2;++c){
   const uint32_t sr=down?r1:r,sc=down?c:c1;if(sr==r&&sc==c)continue;
   const Cell* s=at(sr,sc);
   char buf[max_input+1];const char* src="";uint32_t len=0;Fmt f=default_fmt;
   if(s){src=s->in;len=s->in_len;f=s->fmt;
    if(s->formula){const uint32_t l=shift_formula(src+1,len-1,int(r)-int(sr),int(c)-int(sc),buf+1);if(l){buf[0]='=';src=buf;len=l+1;}else ok=false;}
    char keep[max_input+1];copy(keep,src,len);
    remember_cell(r,c);if(!raw_set(r,c,keep,len,f))ok=false;
   }else if(at(r,c)){remember_cell(r,c);raw_set(r,c,"",0,default_fmt);}
  }
  end();recalc();return ok;
 }


 // ---- inserting, deleting and sorting (0.28.5) --------------------------------------
 // Result codes for the operations below.
 enum : int{BAND_OK=0,BAND_NOOP=1,BAND_OFF_SHEET=2,BAND_TOO_BIG=3,BAND_BAD=4};
 // Insert n rows (or columns) before row (column) `at`, or delete n starting there, on the
 // current page, as one undo step. Formulas on every page that point at moved cells follow
 // them; references into deleted cells become #REF!; chart ranges follow too.
 int change_band(bool rows,uint32_t at,uint32_t n,bool insert){
  const uint32_t lim=rows?max_rows:max_cols;
  if(!n||at>=lim)return BAND_BAD;
  if(!insert&&at+n>lim)n=lim-at;
  if(insert&&n>=lim)return BAND_BAD;
  const int32_t delta=insert?int32_t(n):-int32_t(n);
  // inserting must not push anything off the far edge
  if(insert)for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];
   if(x.used&&x.page==cur&&(x.in_len||x.fmt!=default_fmt)&&(rows?x.row:x.col)>=lim-n)return BAND_OFF_SHEET;}
  // can the undo history hold it? (every moved cell twice, every formula once)
  {uint32_t recs=4+(rows?0:max_cols),bytes=0;
   for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];if(!x.used)continue;
    if(x.page==cur&&(rows?x.row:x.col)>=at){recs+=2;bytes+=2u*x.in_len;}
    if(x.formula){++recs;bytes+=x.in_len;}}
   if(recs>undo_recs||bytes>undo_arena)return BAND_TOO_BIG;}
  begin();
  char tmp[max_input+1];
  auto relocate=[&](uint32_t sr,uint32_t sc,uint32_t dr,uint32_t dc){
   const Cell* x=at_page(cur,sr,sc);if(!x)return;
   const uint32_t len=x->in_len;const Fmt f=x->fmt;copy(tmp,x->in,len);
   remember_cell(sr,sc);remember_cell(dr,dc);
   raw_set(dr,dc,tmp,len,f);raw_set(sr,sc,"",0,default_fmt);
  };
  // 1. the cells
  if(!insert){
   for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c){
    if((rows?r:c)<at||(rows?r:c)>=at+n)continue;
    if(at_page(cur,r,c)){remember_cell(r,c);raw_set(r,c,"",0,default_fmt);}
   }
  }
  if(rows){
   if(insert){for(int32_t r=int32_t(max_rows)-1-int32_t(n);r>=int32_t(at);--r)for(uint32_t c=0;c<max_cols;++c)relocate(uint32_t(r),c,uint32_t(r)+n,c);}
   else{for(uint32_t r=at+n;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c)relocate(r,c,r-n,c);}
  }else{
   if(insert){for(uint32_t r=0;r<max_rows;++r)for(int32_t c=int32_t(max_cols)-1-int32_t(n);c>=int32_t(at);--c)relocate(r,uint32_t(c),r,uint32_t(c)+n);}
   else{for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=at+n;c<max_cols;++c)relocate(r,c,r,c-n);}
  }
  // 2. the formulas, on every page
  const uint8_t here=cur;
  for(uint32_t i=0;i<max_cells;++i){
   Cell& x=cells[i];if(!x.used||!x.formula)continue;
   char out[max_input+1];bool changed=false;
   const uint32_t l=rewrite_band(x.in+1,x.in_len-1u,x.page,pages,here,rows,int32_t(at),delta,out+1,changed);
   if(!changed||(!l&&x.in_len>1))continue;
   out[0]='=';
   const uint8_t keep=cur;cur=x.page;const uint32_t r=x.row,c=x.col;const Fmt f=x.fmt;
   remember_cell(r,c);raw_set(r,c,out,l+1,f);
   cur=keep;
  }
  // 3. column widths
  if(!rows){
   uint16_t nw[max_cols];
   for(uint32_t c=0;c<max_cols;++c){
    if(insert)nw[c]=c<at?width[c]:(c<at+n?uint16_t(default_width):width[c-n]);
    else nw[c]=c<at?width[c]:(c+n<max_cols?width[c+n]:uint16_t(default_width));
   }
   for(uint32_t c=0;c<max_cols;++c)if(nw[c]!=width[c]){remember_width(c);width[c]=nw[c];}
  }
  // 4. charts
  {
   remember_charts();
   for(auto& ch:charts){
    if(!ch.used||ch.page!=here)continue;
    int32_t a=rows?ch.r1:ch.c1,b=rows?ch.r2:ch.c2,pos=rows?ch.row:ch.col;
    if(!band_span(a,b,int32_t(at),delta)){ch.used=false;continue;}
    if(delta>0){if(pos>=int32_t(at))pos+=delta;}
    else{const int32_t k=-delta;if(pos>=int32_t(at+n))pos-=k;else if(pos>=int32_t(at))pos=int32_t(at);}
    if(a<0||b<0||pos<0||b>=int32_t(lim)||pos>=int32_t(lim)){ch.used=false;continue;}
    if(rows){ch.r1=uint16_t(a);ch.r2=uint16_t(b);ch.row=uint16_t(pos);}else{ch.c1=uint16_t(a);ch.c2=uint16_t(b);ch.col=uint16_t(pos);}
   }
  }
  end();modified=true;++version;recalc();return BAND_OK;
 }
 // The block of filled-in cells around (r,c): rows and columns joined without a blank row or
 // column between them, like Excel's "current region". False when (r,c)'s row and column are empty.
 bool current_region(uint32_t r,uint32_t c,uint32_t& r1,uint32_t& c1,uint32_t& r2,uint32_t& c2)const{
  static bool rocc[max_rows],cocc[max_cols];
  for(uint32_t i=0;i<max_rows;++i)rocc[i]=false;
  for(uint32_t i=0;i<max_cols;++i)cocc[i]=false;
  for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];if(x.used&&x.page==cur&&x.in_len)rocc[x.row]=true;}
  if(r>=max_rows||c>=max_cols||!rocc[r])return false;
  r1=r2=r;while(r1>0&&rocc[r1-1])--r1;while(r2+1<max_rows&&rocc[r2+1])++r2;
  for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];if(x.used&&x.page==cur&&x.in_len&&x.row>=r1&&x.row<=r2)cocc[x.col]=true;}
  if(!cocc[c]){c1=c2=c;return true;}
  c1=c2=c;while(c1>0&&cocc[c1-1])--c1;while(c2+1<max_cols&&cocc[c2+1])++c2;
  return true;
 }

 // Does the block start with a row of headings? (text across the top, numbers below)
 bool sort_has_header(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2)const{
  if(r2<=r1)return false;
  bool top_text=false,top_num=false,below_num=false;
  for(uint32_t i=0;i<max_cells;++i){
   const Cell& x=cells[i];if(!x.used||x.page!=cur||!x.in_len||x.col<c1||x.col>c2||x.row<r1||x.row>r2)continue;
   if(x.row==r1){if(x.val.k==VK::Num)top_num=true;else if(x.val.k==VK::Text)top_text=true;}
   else if(x.val.k==VK::Num)below_num=true;
  }
  return top_text&&!top_num&&below_num;
 }

 // Sort the rows of a block by one of its columns, as one undo step. Numbers come before
 // text, text is in alphabetical order without regard to case, empty cells go last
 // whichever way round. Rows with equal keys keep their order. Formulas move with their row
 // (references to cells in the same row follow it, as when copying).
 int sort_rows(uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,uint32_t key_col,bool ascending){
  if(r2<r1||c2<c1||r2>=max_rows||c2>=max_cols)return BAND_BAD;
  if(key_col<c1||key_col>c2)key_col=c1;
  const uint32_t R=r2-r1+1;
  if(R<2)return BAND_NOOP;
  static uint16_t order[max_rows];                       // order[k] = which old row goes to new row k
  for(uint32_t k=0;k<R;++k)order[k]=uint16_t(k);
  auto key=[&](uint32_t row){const Cell* x=at(r1+row,key_col);return x&&x->in_len?x->val:v_empty();};
  // stable insertion sort; true when a goes after b
  auto after=[&](uint32_t a,uint32_t b){
   const Val x=key(a),y=key(b);
   if(x.k==VK::Empty)return y.k!=VK::Empty;
   if(y.k==VK::Empty)return false;
   const int c=compare(x,y);return ascending?c>0:c<0;
  };
  bool moved=false;
  for(uint32_t i=1;i<R;++i){
   const uint16_t v=order[i];uint32_t j=i;
   while(j>0&&after(order[j-1],v)){order[j]=order[j-1];--j;moved=true;}
   order[j]=v;
  }
  if(!moved)return BAND_NOOP;
  // lift the block's cells out
  uint32_t M=0,used=0;
  for(uint32_t i=0;i<max_cells;++i){
   const Cell& x=cells[i];if(!x.used||x.page!=cur||x.row<r1||x.row>r2||x.col<c1||x.col>c2||(!x.in_len&&x.fmt==default_fmt))continue;
   if(used+x.in_len>sizeof sort_bytes)return BAND_TOO_BIG;
   sort_cells[M++]={x.row,x.col,x.in_len,x.fmt,used};copy(sort_bytes+used,x.in,x.in_len);used+=x.in_len;
  }
  if(2*M+4>undo_recs||used>undo_arena)return BAND_TOO_BIG;
  static uint16_t where[max_rows];                       // where[old row] = new row
  for(uint32_t k=0;k<R;++k)where[order[k]]=uint16_t(k);
  begin();
  for(uint32_t k=0;k<M;++k){remember_cell(sort_cells[k].row,sort_cells[k].col);raw_set(sort_cells[k].row,sort_cells[k].col,"",0,default_fmt);}
  bool ok=true;
  for(uint32_t k=0;k<M;++k){
   const SortCell& sc=sort_cells[k];
   const uint32_t nr=r1+where[sc.row-r1];
   const char* src=sort_bytes+sc.off;uint32_t len=sc.len;char moved_text[max_input+1];
   if(len>1&&src[0]=='='&&nr!=sc.row){
    const uint32_t l=shift_formula(src+1,len-1u,int(nr)-int(sc.row),0,moved_text+1);
    if(l){moved_text[0]='=';src=moved_text;len=l+1;}
   }
   remember_cell(nr,sc.col);if(!raw_set(nr,sc.col,src,len,sc.fmt))ok=false;
  }
  end();modified=true;++version;recalc();
  return ok?BAND_OK:BAND_TOO_BIG;
 }


 // ---- find and replace (0.28.5) ---------------------------------------------------------------
 // Plain text, letters matching without regard to case unless match_case is set (ASCII).
 static int32_t find_text(const char* h,uint32_t hn,const char* p,uint32_t pn,uint32_t from,bool mc){
  if(!pn||pn>hn)return -1;
  for(uint32_t i=from;i+pn<=hn;++i){
   uint32_t k=0;while(k<pn&&(mc?h[i+k]==p[k]:up(h[i+k])==up(p[k])))++k;
   if(k==pn)return int32_t(i);
  }
  return -1;
 }
 // A cell matches if what was typed into it (a formula included) or what it shows has the text in it.
 bool cell_matches(const Cell& x,const char* pat,uint32_t pn,bool mc)const{
  if(!x.used||!x.in_len)return false;
  if(find_text(x.in,x.in_len,pat,pn,0,mc)>=0)return true;
  char b[640];const uint32_t n=display(x.row,x.col,b);
  return find_text(b,n<sizeof b?n:uint32_t(sizeof b),pat,pn,0,mc)>=0;
 }
 // The next (or previous) matching cell on this page after (r0,c0), reading across the rows.
 // Wraps round to the other end; `wrapped` says it did (the cell may be (r0,c0) itself).
 bool find_cell(const char* pat,uint32_t pn,bool mc,int32_t r0,int32_t c0,bool forward,uint32_t& r,uint32_t& c,bool& wrapped)const{
  wrapped=false;if(!pn)return false;
  const int64_t here=int64_t(r0)*max_cols+c0;
  int64_t best=-1,edge=-1;
  for(uint32_t i=0;i<max_cells;++i){
   const Cell& x=cells[i];if(!x.used||x.page!=cur||!x.in_len)continue;
   const int64_t k=int64_t(x.row)*max_cols+x.col;
   const bool ahead=forward?k>here:k<here;
   if(ahead){if(best>=0&&(forward?k>=best:k<=best))continue;}
   else{if(edge>=0&&(forward?k>=edge:k<=edge))continue;}
   if(!cell_matches(x,pat,pn,mc))continue;
   if(ahead)best=k;else edge=k;
  }
  int64_t k=best;
  if(k<0){k=edge;wrapped=true;}
  if(k<0){wrapped=false;return false;}
  r=uint32_t(k/max_cols);c=uint32_t(k%max_cols);return true;
 }
 // How many cells on this page match.
 uint32_t count_matching_cells(const char* pat,uint32_t pn,bool mc)const{
  uint32_t n=0;if(!pn)return 0;
  for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];if(x.used&&x.page==cur&&cell_matches(x,pat,pn,mc))++n;}
  return n;
 }
 // Every occurrence of pat in `in` replaced by rep. Returns how many were replaced, or -1 if the
 // result would be longer than a cell can hold.
 static int32_t replaced_text(const char* in,uint32_t n,const char* pat,uint32_t pn,const char* rep,uint32_t rn,bool mc,char* out,uint32_t& on){
  on=0;int32_t count=0;uint32_t i=0;
  while(i<n){
   if(pn&&i+pn<=n){
    uint32_t k=0;while(k<pn&&(mc?in[i+k]==pat[k]:up(in[i+k])==up(pat[k])))++k;
    if(k==pn){if(on+rn>max_input)return -1;copy(out+on,rep,rn);on+=rn;i+=pn;++count;continue;}
   }
   if(on+1>max_input)return -1;
   out[on++]=in[i++];
  }
  out[on]=0;return count;
 }
 // Replace the text in one cell's contents (every occurrence in it). One undo step.
 // 0 nothing to replace there, 1 done, 2 the result is too long for a cell.
 int replace_in_cell(uint32_t r,uint32_t c,const char* pat,uint32_t pn,const char* rep,uint32_t rn,bool mc){
  const Cell* x=at(r,c);if(!x||!pn)return 0;
  char out[max_input+1];uint32_t on;
  const int32_t k=replaced_text(x->in,x->in_len,pat,pn,rep,rn,mc,out,on);
  if(k==0)return 0;
  if(k<0)return 2;
  const Fmt f=x->fmt;
  begin();remember_cell(r,c);raw_set(r,c,out,on,f);end();recalc();return 1;
 }
 // Replace in every cell of a block (the whole page: pass 0,0,max_rows-1,max_cols-1) as one undo step.
 // Returns how many cells changed; `skipped` counts cells where the result would be too long.
 // replace_too_big if the undo history could not hold the change (nothing is done).
 static constexpr uint32_t replace_too_big=0xffffffffu;
 uint32_t replace_all(const char* pat,uint32_t pn,const char* rep,uint32_t rn,bool mc,uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2,uint32_t& skipped){
  skipped=0;if(!pn)return 0;
  {uint32_t recs=4,bytes=0;
   for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];
    if(!x.used||x.page!=cur||!x.in_len||x.row<r1||x.row>r2||x.col<c1||x.col>c2)continue;
    if(find_text(x.in,x.in_len,pat,pn,0,mc)>=0){++recs;bytes+=x.in_len;}}
   if(recs>undo_recs||bytes>undo_arena)return replace_too_big;}
  uint32_t changed=0;
  begin();
  for(uint32_t i=0;i<max_cells;++i){
   const Cell& x=cells[i];
   if(!x.used||x.page!=cur||!x.in_len||x.row<r1||x.row>r2||x.col<c1||x.col>c2)continue;
   char out[max_input+1];uint32_t on;
   const int32_t k=replaced_text(x.in,x.in_len,pat,pn,rep,rn,mc,out,on);
   if(k==0)continue;
   if(k<0){++skipped;continue;}
   const uint32_t row=x.row,col=x.col;const Fmt f=x.fmt;
   remember_cell(row,col);raw_set(row,col,out,on,f);++changed;
  }
  end();if(changed){modified=true;++version;}recalc();return changed;
 }

 // ---- recalculation -----------------------------------------------------------------
 // Compile every formula, put them in dependency order (each after the cells it
 // reads), mark cycles, then evaluate in that order. Iterative: no recursion.
 void recalc(){
  code_used=0;vtext_used=0;formula_count=0;order_len=0;
  for(uint32_t i=0;i<max_cells;++i){
   Cell& x=cells[i];if(!x.used||!x.formula)continue;
   x.state=0;x.cyc=false;x.code_len=0;x.code_off=code_used;
   uint8_t err=ERR_NONE;
   if(code_used+max_code<=code_arena)x.code_len=compile(x.in+1,x.in_len-1u,code+code_used,err,&pages,x.page);
   else err=ERR_SYNTAX;
   if(!x.code_len)x.val=v_err(err==ERR_NAME?ERR_NAME:ERR_SYNTAX);
   code_used+=x.code_len;
   formula_list[formula_count++]=i;
  }
  for(uint32_t k=0;k<formula_count;++k){const uint32_t i=formula_list[k];if(cells[i].state==0&&cells[i].code_len)visit(i);}
  for(uint32_t k=0;k<order_len;++k){
   Cell& x=cells[order[k]];
   x.val=x.cyc?v_err(ERR_CYCLE):evaluate(x);
  }
 }
 // The next formula cell that frame f's cell reads, or -1 when there are no more.
 int next_dep(Frame& f){
  for(;;){
   if(f.mode==1){                                    // walking a small range cell by cell
    while(f.r<=f.r2){
     const uint16_t g=grid[f.p][f.r][f.c];
     if(++f.c>f.c2){f.c=f.c1;++f.r;}
     if(g&&cells[g-1].formula&&cells[g-1].code_len)return int(g-1);
    }
    f.mode=0;
   }else if(f.mode==2){                              // a large range: walk the formula list instead
    while(f.j<formula_count){
     const uint32_t i=formula_list[f.j++];const Cell& x=cells[i];
     if(x.page==f.p&&x.row>=f.r1&&x.row<=f.r2&&x.col>=f.c1&&x.col<=f.c2&&x.code_len)return int(i);
    }
    f.mode=0;
   }
   const uint8_t* p=code+cells[f.cell].code_off;
   const uint8_t op=p[f.pc];
   if(op==OP_END)return -1;
   if(op==OP_REF){
    const uint32_t pg=p[f.pc+1],r=uint32_t(p[f.pc+2]|p[f.pc+3]<<8),c=uint32_t(p[f.pc+4]|p[f.pc+5]<<8);f.pc+=6;
    const uint16_t g=pg<max_pages&&r<max_rows&&c<max_cols?grid[pg][r][c]:0;
    if(g&&cells[g-1].formula&&cells[g-1].code_len)return int(g-1);
    continue;
   }
   if(op==OP_RANGE){
    f.p=p[f.pc+1];if(f.p>=max_pages)f.p=0;
    f.r1=uint16_t(p[f.pc+2]|p[f.pc+3]<<8);f.c1=uint16_t(p[f.pc+4]|p[f.pc+5]<<8);
    f.r2=uint16_t(p[f.pc+6]|p[f.pc+7]<<8);f.c2=uint16_t(p[f.pc+8]|p[f.pc+9]<<8);f.pc+=10;
    const uint32_t area=uint32_t(f.r2-f.r1+1)*uint32_t(f.c2-f.c1+1);
    if(area<=formula_count){f.mode=1;f.r=f.r1;f.c=f.c1;}else{f.mode=2;f.j=0;}
    continue;
   }
   f.pc+=op_size(p+f.pc);
  }
 }
 static uint32_t op_size(const uint8_t* p){
  switch(p[0]){
   case OP_NUM:return 17;case OP_INT:return 5;case OP_STR:return 2u+p[1];case OP_BOOL:case OP_ERR:return 2;
   case OP_REF:return 6;case OP_RANGE:return 10;case OP_FUNC:return 3;default:return 1;
  }
 }
 void visit(uint32_t start){
  uint32_t top=0;
  frames[top++]=Frame{start,0,0,0,0,0,0,0,0,0,0};cells[start].state=1;
  while(top){
   Frame& f=frames[top-1];
   const int d=next_dep(f);
   if(d<0){cells[f.cell].state=2;order[order_len++]=f.cell;--top;continue;}
   Cell& dep=cells[d];
   if(dep.state==0){dep.state=1;frames[top++]=Frame{uint32_t(d),0,0,0,0,0,0,0,0,0,0};}
   else if(dep.state==1){                             // a cycle: every cell from d up to here
    for(uint32_t k=top;k>0;--k){cells[frames[k-1].cell].cyc=true;if(frames[k-1].cell==uint32_t(d))break;}
   }
  }
 }

 // ---- evaluation ------------------------------------------------------------------
 Val cell_value(uint32_t r,uint32_t c)const{const Cell* x=at(r,c);return x?x->val:v_empty();}
 Val page_value(uint32_t p,uint32_t r,uint32_t c)const{const Cell* x=at_page(p,r,c);return x?x->val:v_empty();}
 // Text for a formula result lives in vtext until the next recalculation.
 Val keep_text(const char* t,uint32_t n){
  if(n>max_input)return v_err(ERR_VALUE);
  if(vtext_used+n>text_arena)return v_err(ERR_NUM);
  char* d=vtext+vtext_used;copy(d,t,n);vtext_used+=n;return v_text(d,n);
 }
 // A single value from a range of one cell; larger ranges are #VALUE! here.
 Val scalar(const Val& v)const{
  if(v.k!=VK::Range)return v;
  if(v.r1==v.r2&&v.c1==v.c2)return page_value(v.p,v.r1,v.c1);
  return v_err(ERR_VALUE);
 }
 static bool text_number(const Val& v,i128& out){
  uint32_t a=0,b=v.tlen;while(a<b&&v.t[a]==' ')++a;while(b>a&&v.t[b-1]==' ')--b;
  return b>a&&parse_plain(v.t+a,b-a,out)==b-a;
 }
 // Number for arithmetic: empty is 0, TRUE is 1, text must look like a number.
 static bool to_num(const Val& v,i128& out,uint8_t& err){
  switch(v.k){
   case VK::Num:out=v.n;return true;
   case VK::Empty:out=0;return true;
   case VK::Bool:out=v.b?one:0;return true;
   case VK::Text:if(text_number(v,out))return true;err=ERR_VALUE;return false;
   case VK::Err:err=v.e;return false;
   default:err=ERR_VALUE;return false;
  }
 }
 // Text for &, LEN, UPPER, LOWER.
 uint32_t to_text(const Val& v,char* out)const{
  if(v.k==VK::Text){copy(out,v.t,v.tlen);return v.tlen;}
  if(v.k==VK::Num)return format_general(v.n,out);
  if(v.k==VK::Bool){const char* s=v.b?"TRUE":"FALSE";const uint32_t l=slen(s);copy(out,s,l);return l;}
  return 0;
 }
 static int compare_text(const Val& a,const Val& b){
  const uint32_t n=a.tlen<b.tlen?a.tlen:b.tlen;
  for(uint32_t i=0;i<n;++i){const char x=up(a.t[i]),y=up(b.t[i]);if(x!=y)return x<y?-1:1;}
  return a.tlen==b.tlen?0:a.tlen<b.tlen?-1:1;
 }
 // Spreadsheet ordering: numbers < text < TRUE/FALSE; an empty cell matches 0, "" or FALSE.
 static int compare(Val a,Val b){
  auto rank=[](VK k){return k==VK::Num?0:k==VK::Text?1:2;};
  if(a.k==VK::Empty)a=b.k==VK::Text?v_text("",0):b.k==VK::Bool?v_bool(false):v_num(0);
  if(b.k==VK::Empty)b=a.k==VK::Text?v_text("",0):a.k==VK::Bool?v_bool(false):v_num(0);
  if(rank(a.k)!=rank(b.k))return rank(a.k)<rank(b.k)?-1:1;
  if(a.k==VK::Num)return a.n==b.n?0:a.n<b.n?-1:1;
  if(a.k==VK::Text)return compare_text(a,b);
  return a.b==b.b?0:(!a.b?-1:1);
 }
 // Visit every value in an argument (a range, or one value). fn(v, from_range) returns false to stop.
 template<class F> void each(const Val& v,F fn)const{
  if(v.k!=VK::Range){fn(v,false);return;}
  const uint32_t area=uint32_t(v.r2-v.r1+1)*uint32_t(v.c2-v.c1+1);
  if(area<=used_count*2+16){
   for(uint32_t r=v.r1;r<=v.r2;++r)for(uint32_t c=v.c1;c<=v.c2;++c){const Cell* x=at_page(v.p,r,c);if(!fn(x?x->val:v_empty(),true))return;}
  }else{
   // large ranges: only occupied cells (in row-major order is not needed for these functions)
   for(uint32_t i=0;i<max_cells;++i){const Cell& x=cells[i];
    if(x.used&&x.page==v.p&&x.row>=v.r1&&x.row<=v.r2&&x.col>=v.c1&&x.col<=v.c2&&!fn(x.val,true))return;}
  }
 }
 Val call(uint8_t fn,Val* a,uint32_t argc){
  if(fn>=F_PRODUCT)return call_more(fn,a,argc);
  uint8_t err=ERR_NONE;
  switch(fn){
   case F_SUM:case F_AVERAGE:case F_MIN:case F_MAX:case F_COUNT:case F_COUNTA:{
    i128 total=0,best=0;uint32_t count=0,counta=0;bool any=false,overflow=false;
    for(uint32_t k=0;k<argc&&!err;++k){
     each(a[k],[&](const Val& v,bool in_range){
      if(v.k==VK::Err){if(fn!=F_COUNT&&fn!=F_COUNTA){err=v.e;return false;}return true;}
      if(v.k!=VK::Empty)++counta;
      i128 n;
      if(v.k==VK::Num)n=v.n;
      else if(in_range||v.k==VK::Empty)return true;    // text and logical values in ranges are skipped
      else if(v.k==VK::Bool)n=v.b?one:0;
      else{if(fn==F_COUNT||fn==F_COUNTA)return true;if(!text_number(v,n)){err=ERR_VALUE;return false;}}
      ++count;
      if(!add(total,n,total))overflow=true;
      if(!any||(fn==F_MIN&&n<best)||(fn==F_MAX&&n>best))best=n;
      any=true;return true;
     });
    }
    if(err)return v_err(err);
    if(fn==F_COUNT)return v_num(from_int(count));
    if(fn==F_COUNTA)return v_num(from_int(counta));
    if(fn==F_MIN||fn==F_MAX)return v_num(any?best:0);
    if(overflow)return v_err(ERR_NUM);
    if(fn==F_SUM)return v_num(total);
    if(!count)return v_err(ERR_DIV0);
    i128 avg;if(!div(total,from_int(count),avg))return v_err(ERR_NUM);
    return v_num(avg);
   }
   case F_AND:case F_OR:{
    bool result=fn==F_AND,any=false;
    for(uint32_t k=0;k<argc&&!err;++k)each(a[k],[&](const Val& v,bool in_range){
     if(v.k==VK::Err){err=v.e;return false;}
     bool b;
     if(v.k==VK::Bool)b=v.b;else if(v.k==VK::Num)b=v.n!=0;
     else if(in_range||v.k==VK::Empty)return true;
     else{err=ERR_VALUE;return false;}
     any=true;if(fn==F_AND)result=result&&b;else result=result||b;return true;
    });
    if(err)return v_err(err);
    if(!any)return v_err(ERR_VALUE);
    return v_bool(result);
   }
   case F_IF:{
    const Val c=scalar(a[0]);
    if(c.k==VK::Err)return c;
    bool b;
    if(c.k==VK::Bool)b=c.b;else if(c.k==VK::Num)b=c.n!=0;else if(c.k==VK::Empty)b=false;
    else{i128 n;if(!text_number(c,n))return v_err(ERR_VALUE);b=n!=0;}
    if(b)return scalar(a[1]);
    return argc>2?scalar(a[2]):v_bool(false);
   }
   case F_NOT:{
    const Val c=scalar(a[0]);if(c.k==VK::Err)return c;
    if(c.k==VK::Bool)return v_bool(!c.b);
    i128 n;if(!to_num(c,n,err))return v_err(err);return v_bool(n==0);
   }
   case F_LEN:case F_UPPER:case F_LOWER:{
    const Val c=scalar(a[0]);if(c.k==VK::Err)return c;
    char t[max_input+64];const uint32_t l=to_text(c,t);
    if(fn==F_LEN)return v_num(from_int(l));
    for(uint32_t i=0;i<l;++i){if(fn==F_UPPER&&t[i]>='a'&&t[i]<='z')t[i]=char(t[i]-32);if(fn==F_LOWER&&t[i]>='A'&&t[i]<='Z')t[i]=char(t[i]+32);}
    return keep_text(t,l);
   }
   default:break;
  }
  // numeric functions of one or two numbers
  i128 x=0,y=0;
  { const Val c=scalar(a[0]);if(!to_num(c,x,err))return v_err(err);}
  if(argc>1){const Val c=scalar(a[1]);if(!to_num(c,y,err))return v_err(err);}
  i128 r=0;
  switch(fn){
   case F_ROUND:{const int64_t places=argc>1?to_int(y):0;if(places>12||places<-25){if(places>12){r=x;break;}return v_num(0);}
    if(!round_to(x,int(places),r))return v_err(ERR_NUM);
    break;}
   case F_ABS:r=x<0?-x:x;break;
   case F_INT:if(!floor_int(x,r))return v_err(ERR_NUM);break;
   case F_MOD:if(!y)return v_err(ERR_DIV0);if(!mod(x,y,r))return v_err(ERR_NUM);break;
   case F_SQRT:if(x<0||!sqrt(x,r))return v_err(ERR_NUM);break;
   case F_POWER:return power_val(x,y);
   default:return v_err(ERR_NAME);
  }
  return v_num(r);
 }
 // ---- the 0.17.3 functions -----------------------------------------------------------
 i128 nums[max_cells],nums2[max_cells];
 // numbers gathered for MEDIAN, LARGE, STDEV, MODE...
 static uint32_t rows_of(const Val& v){return v.k==VK::Range?uint32_t(v.r2-v.r1+1):1u;}
 static uint32_t cols_of(const Val& v){return v.k==VK::Range?uint32_t(v.c2-v.c1+1):1u;}
 // The value at row i, column j of an argument (a single value is a 1 x 1 range).
 Val item(const Val& v,uint32_t i,uint32_t j)const{
  if(v.k!=VK::Range)return i||j?v_empty():v;
  const uint32_t r=v.r1+i,c=v.c1+j;
  return r<max_rows&&c<max_cols?page_value(v.p,r,c):v_empty();
 }
 // Numbers in the arguments, counted as SUM counts them.
 bool gather(Val* a,uint32_t argc,uint32_t& n,uint8_t& err){
  n=0;
  for(uint32_t k=0;k<argc&&!err;++k)each(a[k],[&](const Val& v,bool in_range){
   if(v.k==VK::Err){err=v.e;return false;}
   i128 x;
   if(v.k==VK::Num)x=v.n;
   else if(in_range||v.k==VK::Empty)return true;
   else if(v.k==VK::Bool)x=v.b?one:0;
   else if(!text_number(v,x)){err=ERR_VALUE;return false;}
   if(n==max_cells){err=ERR_NUM;return false;}
   nums[n++]=x;
   return true;
  });
  return !err;
 }
 void sort_nums(uint32_t n){                 // heap sort, ascending
  auto sift=[&](uint32_t i,uint32_t end){for(;;){uint32_t big=i;const uint32_t l=2*i+1,r=l+1;
   if(l<end&&nums[l]>nums[big])big=l;
   if(r<end&&nums[r]>nums[big])big=r;
   if(big==i)return;
   const i128 t=nums[i];
   nums[i]=nums[big];
   nums[big]=t;
   i=big;
   }};
  for(uint32_t i=n/2;i-->0;)sift(i,n);
  for(uint32_t end=n;end>1;--end){const i128 t=nums[0];nums[0]=nums[end-1];nums[end-1]=t;sift(0,end-1);}
 }
 static bool truth(const Val& c,bool& b,uint8_t& err){
  if(c.k==VK::Err){err=c.e;return false;}
  if(c.k==VK::Bool)b=c.b;
  else if(c.k==VK::Num)b=c.n!=0;
  else if(c.k==VK::Empty)b=false;
  else{i128 n;if(!text_number(c,n)){err=ERR_VALUE;return false;}b=n!=0;}
  return true;
 }
 bool num_arg(Val* a,uint32_t argc,uint32_t k,i128 fallback,i128& out,uint8_t& err)const{
  if(k>=argc){out=fallback;return true;}
  return to_num(scalar(a[k]),out,err);
 }
 // Wildcards as in criteria and lookups: * any run, ? one character, ~ makes the next literal.
 static bool wild(const char* p,uint32_t pn,const char* s,uint32_t sn){
  uint32_t pi=0,si=0,star_p=0xffffffffu,star_s=0;
  while(si<sn){
   if(pi<pn&&p[pi]=='*'){star_p=pi++;star_s=si;continue;}
   if(pi<pn){
    char pc=p[pi];
    bool literal=false;
    uint32_t step=1;
    if(pc=='~'&&pi+1<pn&&(p[pi+1]=='*'||p[pi+1]=='?'||p[pi+1]=='~')){pc=p[pi+1];literal=true;step=2;}
    if((!literal&&pc=='?')||up(pc)==up(s[si])){pi+=step;++si;continue;}
   }
   if(star_p!=0xffffffffu){pi=star_p+1;si=++star_s;continue;}
   return false;
  }
  while(pi<pn&&p[pi]=='*')++pi;
  return pi==pn;
 }
 // ---- criteria: 5, ">5", "<>0", "apple", "a*", "" ----
 enum CritOp:uint8_t{CR_EQ,CR_NE,CR_LT,CR_GT,CR_LE,CR_GE};
 enum CritKind:uint8_t{CK_NUM,CK_TEXT,CK_BOOL,CK_BLANK};
 struct Crit{uint8_t op,kind;i128 n;bool b;const char* t;uint32_t tlen;};
 static Crit criterion(const Val& v){
  Crit c{};
  c.op=CR_EQ;
  if(v.k==VK::Num){c.kind=CK_NUM;c.n=v.n;return c;}
  if(v.k==VK::Bool){c.kind=CK_BOOL;c.b=v.b;return c;}
  if(v.k!=VK::Text){c.kind=CK_NUM;c.n=0;return c;}
  const char* s=v.t;
  uint32_t n=v.tlen;
  if(n>=2&&s[0]=='<'&&s[1]=='='){c.op=CR_LE;s+=2;n-=2;}
  else if(n>=2&&s[0]=='>'&&s[1]=='='){c.op=CR_GE;s+=2;n-=2;}
  else if(n>=2&&s[0]=='<'&&s[1]=='>'){c.op=CR_NE;s+=2;n-=2;}
  else if(n>=1&&s[0]=='<'){c.op=CR_LT;++s;--n;}
  else if(n>=1&&s[0]=='>'){c.op=CR_GT;++s;--n;}
  else if(n>=1&&s[0]=='='){++s;--n;}
  if(!n){c.kind=CK_BLANK;return c;}
  i128 x;
  char clean[64];
  uint32_t cl;
  uint8_t kind;
  if(parse_plain(s,n,x)==n){c.kind=CK_NUM;c.n=x;return c;}
  if(n<sizeof clean&&recognise(s,n,clean,cl,kind)&&parse_plain(clean,cl,x)==cl){
   c.kind=CK_NUM;
   c.n=x;
   return c;
  }
  if(n==4&&up(s[0])=='T'&&up(s[1])=='R'&&up(s[2])=='U'&&up(s[3])=='E'){c.kind=CK_BOOL;c.b=true;return c;}
  if(n==5&&up(s[0])=='F'&&up(s[1])=='A'&&up(s[2])=='L'&&up(s[3])=='S'&&up(s[4])=='E'){c.kind=CK_BOOL;c.b=false;return c;}
  c.kind=CK_TEXT;
  c.t=s;
  c.tlen=n;
  return c;
 }
 static bool order_ok(uint8_t op,int r){
  switch(op){case CR_EQ:return r==0;case CR_NE:return r!=0;case CR_LT:return r<0;case CR_GT:return r>0;case CR_LE:return r<=0;default:return r>=0;}
 }
 static bool meets(const Crit& c,const Val& v){
  switch(c.kind){
   case CK_NUM:if(v.k!=VK::Num)return c.op==CR_NE;
   return order_ok(c.op,v.n==c.n?0:v.n<c.n?-1:1);
   case CK_BOOL:if(v.k!=VK::Bool)return c.op==CR_NE;
   return order_ok(c.op,v.b==c.b?0:!v.b?-1:1);
   case CK_BLANK:{const bool blank=v.k==VK::Empty||(v.k==VK::Text&&!v.tlen);return c.op==CR_EQ?blank:c.op==CR_NE?!blank:false;}
   default:
    if(c.op==CR_EQ||c.op==CR_NE){const bool m=v.k==VK::Text&&wild(c.t,c.tlen,v.t,v.tlen);return c.op==CR_EQ?m:!m;}
    if(v.k!=VK::Text)return false;
    return order_ok(c.op,compare_text(v,v_text(c.t,c.tlen)));
  }
 }
 // SUMIF COUNTIF AVERAGEIF SUMIFS COUNTIFS AVERAGEIFS MAXIFS MINIFS
 Val criteria_call(uint8_t fn,Val* a,uint32_t argc){
  const bool single=fn==F_SUMIF||fn==F_COUNTIF||fn==F_AVERAGEIF;
  const Val* target=nullptr;
  uint32_t first=0;
  if(single){first=0;if(fn!=F_COUNTIF)target=argc>2?&a[2]:&a[0];}
  else if(fn==F_COUNTIFS){first=0;if(argc%2)return v_err(ERR_VALUE);}
  else{first=1;target=&a[0];if((argc-1)%2)return v_err(ERR_VALUE);}
  const uint32_t pairs=single?1:(argc-first)/2;
  const uint32_t R=rows_of(a[first]),C=cols_of(a[first]);
  if(uint64_t(R)*C>uint64_t(max_rows)*max_cols)return v_err(ERR_NUM);
  Crit crit[32];
  for(uint32_t p=0;p<pairs;++p){
   const Val& rg=a[first+2*p];
   if(rows_of(rg)!=R||cols_of(rg)!=C)return v_err(ERR_VALUE);
   const Val cv=scalar(a[first+2*p+1]);
   if(cv.k==VK::Err)return cv;
   crit[p]=criterion(cv);
  }
  if(target&&target->k!=VK::Range)return v_err(ERR_VALUE);
  if(target&&!single&&(rows_of(*target)!=R||cols_of(*target)!=C))return v_err(ERR_VALUE);
  i128 total=0,best=0;
  uint32_t count=0;
  bool overflow=false;
  for(uint32_t i=0;i<R;++i)for(uint32_t j=0;j<C;++j){
   bool ok=true;
   for(uint32_t p=0;p<pairs&&ok;++p)ok=meets(crit[p],item(a[first+2*p],i,j));
   if(!ok)continue;
   if(!target){++count;continue;}
   const Val v=item(*target,i,j);
   // SUMIF's sum range: the same shape from its corner
   if(v.k==VK::Err)return v;
   if(v.k!=VK::Num)continue;
   if(!add(total,v.n,total))overflow=true;
   if(!count||(fn==F_MAXIFS&&v.n>best)||(fn==F_MINIFS&&v.n<best))best=v.n;
   ++count;
  }
  if(fn==F_COUNTIF||fn==F_COUNTIFS)return v_num(from_int(count));
  if(fn==F_MAXIFS||fn==F_MINIFS)return v_num(count?best:0);
  if(overflow)return v_err(ERR_NUM);
  if(fn==F_SUMIF||fn==F_SUMIFS)return v_num(total);
  if(!count)return v_err(ERR_DIV0);
  i128 avg;
  if(!book::div(total,from_int(count),avg))return v_err(ERR_NUM);
  return v_num(avg);
 }
 // ---- lookups ----
 // Compares a cell with the value looked for; -2 when they are of different kinds.
 static int lookup_compare(const Val& cell,const Val& key){
  auto kind=[](VK k){return k==VK::Num?0:k==VK::Text?1:k==VK::Bool?2:3;};
  if(kind(cell.k)!=kind(key.k)||kind(cell.k)==3)return -2;
  return compare(cell,key);
 }
 static bool lookup_equal(const Val& cell,const Val& key,bool wildcards){
  if(wildcards&&key.k==VK::Text)return cell.k==VK::Text&&wild(key.t,key.tlen,cell.t,cell.tlen);
  return lookup_compare(cell,key)==0;
 }
 // Position in a list of n values: mode 0 exact (wildcards if text), 1 the largest not above
 // the key, -1 the smallest not below it. last: on ties take the last (sorted searches).
 template<class Get> static int find(Get get,uint32_t n,const Val& key,int mode,bool wildcards,bool last){
  int found=-1;
  Val best{};
  for(uint32_t i=0;i<n;++i){
   const Val v=get(i);
   if(mode==0){if(lookup_equal(v,key,wildcards))return int(i);continue;}
   const int r=lookup_compare(v,key);
   if(r==-2)continue;
   if(r==0){if(!last)return int(i);found=int(i);best=v;continue;}
   if((mode>0&&r<0)||(mode<0&&r>0)){
    const int against=found<0?0:compare(v,best);
    if(found<0||(mode>0&&against>0)||(mode<0&&against<0)||(last&&against==0)){found=int(i);best=v;}
   }
  }
  return found;
 }
 Val lookup_call(uint8_t fn,Val* a,uint32_t argc){
  uint8_t err=ERR_NONE;
  switch(fn){
   case F_VLOOKUP:case F_HLOOKUP:{
    const Val key=scalar(a[0]);
    if(key.k==VK::Err)return key;
    const Val& table=a[1];
    i128 idx;
    if(!to_num(scalar(a[2]),idx,err))return v_err(err);
    bool approx=true;
    if(argc>3&&!truth(scalar(a[3]),approx,err))return v_err(err);
    const int64_t k=to_int(idx);
    if(k<1)return v_err(ERR_VALUE);
    const bool v=fn==F_VLOOKUP;
    if(uint64_t(k)>(v?cols_of(table):rows_of(table)))return v_err(ERR_REF);
    const uint32_t n=v?rows_of(table):cols_of(table);
    const int at=find([&](uint32_t i){return v?item(table,i,0):item(table,0,i);},n,key,approx?1:0,!approx,true);
    if(at<0)return v_err(ERR_NA);
    const Val out=v?item(table,uint32_t(at),uint32_t(k-1)):item(table,uint32_t(k-1),uint32_t(at));
    return out.k==VK::Empty?v_num(0):out;
   }
   case F_MATCH:{
    const Val key=scalar(a[0]);
    if(key.k==VK::Err)return key;
    const Val& list=a[1];
    i128 t=one;
    if(!num_arg(a,argc,2,one,t,err))return v_err(err);
    if(rows_of(list)!=1&&cols_of(list)!=1)return v_err(ERR_NA);
    const bool across=rows_of(list)==1;
    const uint32_t n=across?cols_of(list):rows_of(list);
    const int mode=t>0?1:t<0?-1:0;
    const int at=find([&](uint32_t i){return across?item(list,0,i):item(list,i,0);},n,key,mode,mode==0,true);
    if(at<0)return v_err(ERR_NA);
    return v_num(from_int(at+1));
   }
   case F_INDEX:{
    const Val& r=a[0];
    i128 ri,ci=0;
    if(!to_num(scalar(a[1]),ri,err))return v_err(err);
    if(argc>2&&!to_num(scalar(a[2]),ci,err))return v_err(err);
    int64_t row=to_int(ri),col=argc>2?to_int(ci):0;
    if(row<0||col<0)return v_err(ERR_VALUE);
    if(argc==2){if(rows_of(r)==1){col=row;row=1;}else if(cols_of(r)==1)col=1;}
    if(rows_of(r)==1&&!row)row=1;
    if(cols_of(r)==1&&!col)col=1;
    if(!row||!col)return v_err(ERR_VALUE);
    // a whole row or column is not one value
    if(uint64_t(row)>rows_of(r)||uint64_t(col)>cols_of(r))return v_err(ERR_REF);
    const Val out=item(r,uint32_t(row-1),uint32_t(col-1));
    return out.k==VK::Empty?v_num(0):out;
   }
   case F_XLOOKUP:{
    const Val key=scalar(a[0]);
    if(key.k==VK::Err)return key;
    const Val& look=a[1];
    const Val& ret=a[2];
    if(rows_of(look)!=1&&cols_of(look)!=1)return v_err(ERR_VALUE);
    const bool across=rows_of(look)==1;
    const uint32_t n=across?cols_of(look):rows_of(look);
    if((across?cols_of(ret):rows_of(ret))!=n||(across?rows_of(ret):cols_of(ret))!=1)return v_err(ERR_VALUE);
    i128 m=0;
    if(!num_arg(a,argc,4,0,m,err))return v_err(err);
    const int64_t mode=to_int(m);
    if(m<0&&mode==0)return v_err(ERR_VALUE);
    const int64_t signed_mode=mode;
    if(signed_mode<-1||signed_mode>2)return v_err(ERR_VALUE);
    const int at=find([&](uint32_t i){return across?item(look,0,i):item(look,i,0);},n,key,signed_mode==2?0:-int(signed_mode),signed_mode==2,false);   // -1 next smaller, 1 next larger
    if(at<0){if(argc>3&&a[3].k!=VK::Empty)return scalar(a[3]);return v_err(ERR_NA);}
    const Val out=across?item(ret,0,uint32_t(at)):item(ret,uint32_t(at),0);
    return out.k==VK::Empty?v_num(0):out;
   }
   case F_CHOOSE:{
    i128 i;
    if(!to_num(scalar(a[0]),i,err))return v_err(err);
    const int64_t k=to_int(i);
    if(k<1||uint64_t(k)>=argc)return v_err(ERR_VALUE);
    return scalar(a[k]);
   }
  }
  return v_err(ERR_NAME);
 }
 // ---- text ----
 Val text_call(uint8_t fn,Val* a,uint32_t argc){
  uint8_t err=ERR_NONE;
  char t[2*max_input+128];
  uint32_t l=0;
  auto text_of=[&](uint32_t k,char* out,uint32_t& n)->bool{const Val c=scalar(a[k]);if(c.k==VK::Err){err=c.e;return false;}n=to_text(c,out);return true;};
  auto count_arg=[&](uint32_t k,int64_t fallback,int64_t& out)->bool{
   if(k>=argc){out=fallback;return true;}
   i128 x;
   if(!to_num(scalar(a[k]),x,err))return false;
   out=to_int(x);
   if(x<0&&out==0)out=-1;
   return true;
  };
  switch(fn){
   case F_LEFT:case F_RIGHT:{
    if(!text_of(0,t,l))return v_err(err);
    int64_t n;
    if(!count_arg(1,1,n))return v_err(err);
    if(n<0)return v_err(ERR_VALUE);
    if(uint64_t(n)>l)n=l;
    return keep_text(fn==F_LEFT?t:t+l-uint32_t(n),uint32_t(n));
   }
   case F_MID:{
    if(!text_of(0,t,l))return v_err(err);
    int64_t s,n;
    if(!count_arg(1,1,s)||!count_arg(2,0,n))return v_err(err);
    if(s<1||n<0)return v_err(ERR_VALUE);
    if(uint64_t(s)>l)return keep_text(t,0);
    if(uint64_t(n)>l-uint32_t(s-1))n=l-uint32_t(s-1);
    return keep_text(t+s-1,uint32_t(n));
   }
   case F_TRIM:{
    if(!text_of(0,t,l))return v_err(err);
    uint32_t o=0;
    for(uint32_t i=0;i<l;++i){if(t[i]==' '&&(!o||t[o-1]==' '))continue;t[o++]=t[i];}
    while(o&&t[o-1]==' ')--o;
    return keep_text(t,o);
   }
   case F_PROPER:{
    if(!text_of(0,t,l))return v_err(err);
    bool start=true;
    for(uint32_t i=0;i<l;++i){const char c=t[i];const bool letter=(c>='a'&&c<='z')||(c>='A'&&c<='Z');
     if(letter){t[i]=start?up(c):(c>='A'&&c<='Z'?char(c+32):c);start=false;}else start=!is_digit(c)&&c!='\'';
     }
    return keep_text(t,l);
   }
   case F_CONCAT:case F_CONCATENATE:{
    for(uint32_t k=0;k<argc;++k){
     each(a[k],[&](const Val& v,bool){
      if(v.k==VK::Err){err=v.e;return false;}
      char piece[max_input+64];
      const uint32_t n=to_text(v,piece);
      if(l+n>max_input){err=ERR_VALUE;return false;}
      copy(t+l,piece,n);
      l+=n;
      return true;
     });
     if(err)return v_err(err);
    }
    return keep_text(t,l);
   }
   case F_FIND:case F_SEARCH:{
    char w[max_input+64];
    uint32_t wl;
    if(!text_of(0,w,wl)||!text_of(1,t,l))return v_err(err);
    int64_t s;
    if(!count_arg(2,1,s))return v_err(err);
    if(s<1||uint64_t(s)>l+1)return v_err(ERR_VALUE);
    for(uint32_t i=uint32_t(s-1);i+(fn==F_FIND?wl:0)<=l;++i){
     if(fn==F_FIND){uint32_t k=0;while(k<wl&&t[i+k]==w[k])++k;if(k==wl)return v_num(from_int(i+1));}
     else for(uint32_t e=i;e<=l;++e)if(wild(w,wl,t+i,e-i)){
      // SEARCH: the shortest match starting here counts, so "a*" finds the first a
      return v_num(from_int(i+1));
     }
    }
    return v_err(ERR_VALUE);
   }
   case F_SUBSTITUTE:{
    char o[max_input+64],nw[max_input+64];
    uint32_t ol,nl;
    if(!text_of(0,t,l)||!text_of(1,o,ol)||!text_of(2,nw,nl))return v_err(err);
    int64_t which=0;
    if(!count_arg(3,0,which))return v_err(err);
    if(argc>3&&which<1)return v_err(ERR_VALUE);
    if(!ol)return keep_text(t,l);
    char out[2*max_input+128];
    uint32_t n=0;
    int64_t seen=0;
    for(uint32_t i=0;i<l;){
     uint32_t k=0;
     while(k<ol&&i+k<l&&t[i+k]==o[k])++k;
     if(k==ol){
      const bool replace=!which||++seen==which;
      const char* put=replace?nw:o;
      const uint32_t pl=replace?nl:ol;
      if(n+pl>max_input)return v_err(ERR_VALUE);
      copy(out+n,put,pl);
      n+=pl;
      i+=ol;
      continue;
     }
     if(n+1>max_input)return v_err(ERR_VALUE);
     out[n++]=t[i++];
    }
    return keep_text(out,n);
   }
   case F_REPLACE:{
    char nw[max_input+64];
    uint32_t nl;
    if(!text_of(0,t,l)||!text_of(3,nw,nl))return v_err(err);
    int64_t s,n;
    if(!count_arg(1,1,s)||!count_arg(2,0,n))return v_err(err);
    if(s<1||n<0)return v_err(ERR_VALUE);
    uint32_t from=uint64_t(s-1)>l?l:uint32_t(s-1);
    uint32_t cut=uint64_t(n)>l-from?l-from:uint32_t(n);
    if(l-cut+nl>max_input)return v_err(ERR_VALUE);
    char out[2*max_input+128];
    copy(out,t,from);
    copy(out+from,nw,nl);
    copy(out+from+nl,t+from+cut,l-from-cut);
    return keep_text(out,l-cut+nl);
   }
   case F_REPT:{
    char w[max_input+64];
    uint32_t wl;
    if(!text_of(0,w,wl))return v_err(err);
    int64_t n;
    if(!count_arg(1,0,n))return v_err(err);
    if(n<0)return v_err(ERR_VALUE);
    if(uint64_t(n)*wl>max_input)return v_err(ERR_VALUE);
    for(int64_t i=0;i<n;++i){copy(t+l,w,wl);l+=wl;}
    return keep_text(t,l);
   }
   case F_VALUE:{
    const Val c=scalar(a[0]);
    if(c.k==VK::Err)return c;
    if(c.k==VK::Num)return c;
    if(c.k==VK::Empty)return v_num(0);
    if(c.k!=VK::Text)return v_err(ERR_VALUE);
    uint32_t s=0,e=c.tlen;
    while(s<e&&c.t[s]==' ')++s;
    while(e>s&&c.t[e-1]==' ')--e;
    i128 x;
    if(e>s&&parse_plain(c.t+s,e-s,x)==e-s)return v_num(x);
    char clean[300];
    uint32_t cl;
    uint8_t kind;
    if(e>s&&recognise(c.t+s,e-s,clean,cl,kind)&&parse_plain(clean,cl,x)==cl)return v_num(x);   // 15% reads as 0.15
    return v_err(ERR_VALUE);
   }
   case F_EXACT:{
    char w[max_input+64];
    uint32_t wl;
    if(!text_of(0,t,l)||!text_of(1,w,wl))return v_err(err);
    if(l!=wl)return v_bool(false);
    for(uint32_t i=0;i<l;++i)if(t[i]!=w[i])return v_bool(false);
    return v_bool(true);
   }
   case F_CHAR:{
    i128 x;
    if(!to_num(scalar(a[0]),x,err))return v_err(err);
    const int64_t c=to_int(x);
    if(c<32||c>126)return v_err(ERR_VALUE);
    t[0]=char(c);
    return keep_text(t,1);
   }
   case F_CODE:{if(!text_of(0,t,l))return v_err(err);if(!l)return v_err(ERR_VALUE);return v_num(from_int(uint8_t(t[0])));}
   case F_TEXT:case F_FIXED:case F_DOLLAR:{
    i128 x;
    if(!to_num(scalar(a[0]),x,err))return v_err(err);
    int dec=2;
    bool commas=true,pct=false;
    char prefix[32]="",suffix[32]="";
    if(fn==F_TEXT){
     char f[max_input+64];
     uint32_t fl;
     if(!text_of(1,f,fl))return v_err(err);
     f[fl]=0;
     uint32_t i=0,p=0;
     while(i<fl&&f[i]!='0'&&f[i]!='#'&&f[i]!='.'&&f[i]!=','&&p<31)prefix[p++]=f[i++];
     prefix[p]=0;
     if(i<fl&&(f[i]!='0'&&f[i]!='#'&&f[i]!='.'&&f[i]!=','))return v_err(ERR_VALUE);
     const uint32_t body=i;
     commas=false;
     bool point=false;
     dec=0;
     while(i<fl&&(f[i]=='0'||f[i]=='#'||f[i]=='.'||f[i]==',')){if(f[i]==',')commas=true;else if(f[i]=='.'){if(point)return v_err(ERR_VALUE);point=true;}else if(point)++dec;++i;}
     if(i==body){                                       // no number pattern: General or text
      if((fl==1&&f[0]=='@')||(fl==7&&up(f[0])=='G'&&up(f[1])=='E'&&up(f[2])=='N')){l=to_text(scalar(a[0]),t);return keep_text(t,l);}
      return v_err(ERR_VALUE);
     }
     uint32_t s=0;
     while(i<fl&&s<31){if(f[i]=='%')pct=true;suffix[s++]=f[i++];}suffix[s]=0;
     if(i<fl||dec>12)return v_err(ERR_VALUE);
    }else{
     i128 d=from_int(2);
     if(!num_arg(a,argc,1,from_int(2),d,err))return v_err(err);
     const int64_t di=to_int(d);
     dec=di>12?12:di<-25?-25:int(di);
     if(fn==F_FIXED&&argc>2){bool no;if(!truth(scalar(a[2]),no,err))return v_err(err);commas=!no;}
     if(fn==F_DOLLAR){prefix[0]='$';prefix[1]=0;}
    }
    if(pct&&!mul(x,from_int(100),x))return v_err(ERR_NUM);
    i128 r;
    if(!round_to(x,dec,r))return v_err(ERR_NUM);
    char num[96];
    const uint32_t nl=format_fixed(r,dec<0?0:dec,commas,num);
    const bool neg=num[0]=='-';
    if(neg)t[l++]='-';
    for(const char* q=prefix;*q;++q)t[l++]=*q;
    copy(t+l,num+(neg?1:0),nl-(neg?1:0));
    l+=nl-(neg?1:0);
    for(const char* q=suffix;*q;++q)t[l++]=*q;
    return keep_text(t,l);
   }
  }
  return v_err(ERR_NAME);
 }
 // ---- money: rate per period, number of periods (whole), payment, present and future value ----
 // (1+rate)^periods, exact to 12 decimal places at each step.
 static bool growth(i128 rate,i128 periods,i128& out){
  if(!is_whole(periods))return false;
  i128 base;
  if(!add(one,rate,base))return false;
  return power_int(base,to_int(periods),out);
 }
 static bool fin_pmt(i128 r,i128 n,i128 pv,i128 fv,bool start,i128& out){
  if(!n)return false;
  if(!r){i128 s;if(!add(pv,fv,s)||!book::div(s,n,out))return false;out=-out;return true;}
  i128 f,a,b,c,d;
  if(!growth(r,n,f)||!mul(pv,f,a)||!add(a,fv,a)||!mul(r,a,a))return false;
  if(!sub(f,one,b))return false;
  if(start){if(!add(one,r,c)||!mul(c,b,b))return false;}
  if(!b)return false;
  if(!book::div(a,b,d))return false;
  out=-d;
  return true;
 }
 static bool fin_fv(i128 r,i128 n,i128 pmt,i128 pv,bool start,i128& out){
  if(!r){i128 a;if(!mul(pmt,n,a)||!add(pv,a,a))return false;out=-a;return true;}
  i128 f,a,b;
  if(!growth(r,n,f)||!mul(pv,f,a)||!sub(f,one,b)||!book::div(b,r,b)||!mul(pmt,b,b))return false;
  if(start){i128 c;if(!add(one,r,c)||!mul(b,c,b))return false;}
  if(!add(a,b,a))return false;
  out=-a;
  return true;
 }
 static bool fin_pv(i128 r,i128 n,i128 pmt,i128 fv,bool start,i128& out){
  if(!r){i128 a;if(!mul(pmt,n,a)||!add(fv,a,a))return false;out=-a;return true;}
  i128 f,b;
  if(!growth(r,n,f)||!sub(f,one,b)||!book::div(b,r,b)||!mul(pmt,b,b))return false;
  if(start){i128 c;if(!add(one,r,c)||!mul(b,c,b))return false;}
  if(!add(fv,b,b)||!book::div(b,f,b))return false;
  out=-b;
  return true;
 }
 Val money_call(uint8_t fn,Val* a,uint32_t argc){
  uint8_t err=ERR_NONE;
  i128 r;
  if(!to_num(scalar(a[0]),r,err))return v_err(err);
  if(fn==F_NPV){
   i128 total=0,f=one,base;
   if(!add(one,r,base)||!base)return v_err(ERR_NUM);
   for(uint32_t k=1;k<argc&&!err;++k)each(a[k],[&](const Val& v,bool in_range){
    if(v.k==VK::Err){err=v.e;return false;}
    i128 x;
    if(v.k==VK::Num)x=v.n;
    else if(in_range||v.k==VK::Empty)return true;
    else if(v.k==VK::Bool)x=v.b?one:0;
    else if(!text_number(v,x)){err=ERR_VALUE;return false;}
    i128 q;
    if(!mul(f,base,f)||!book::div(x,f,q)||!add(total,q,total)){err=ERR_NUM;return false;}
    return true;
   });
   if(err)return v_err(err);
   return v_num(total);
  }
  // PMT(rate, periods, pv, [fv], [type])  FV(rate, periods, pmt, [pv], [type])  PV(rate, periods, pmt, [fv], [type])
  i128 b,c,d=0,e=0;
  if(!to_num(scalar(a[1]),b,err)||!to_num(scalar(a[2]),c,err))return v_err(err);
  if(fn!=F_IPMT&&fn!=F_PPMT&&(!num_arg(a,argc,3,0,d,err)||!num_arg(a,argc,4,0,e,err)))return v_err(err);
  i128 out;
  switch(fn){
   case F_PMT:if(!fin_pmt(r,b,c,d,e!=0,out))return v_err(ERR_NUM);
   break;
   case F_FV:if(!fin_fv(r,b,c,d,e!=0,out))return v_err(ERR_NUM);
   break;
   case F_PV:if(!fin_pv(r,b,c,d,e!=0,out))return v_err(ERR_NUM);
   break;
   default:{                                          // IPMT, PPMT(rate, period, periods, pv, [fv], [type])
    i128 pv,fv=0,type=0;
    if(!to_num(scalar(a[3]),pv,err)||!num_arg(a,argc,4,0,fv,err)||!num_arg(a,argc,5,0,type,err))return v_err(err);
    const bool start=type!=0;
    if(!is_whole(b)||!is_whole(c)||b<one||b>c)return v_err(ERR_NUM);
    i128 pmt;
    if(!fin_pmt(r,c,pv,fv,start,pmt))return v_err(ERR_NUM);
    i128 interest;
    if(start&&b==one)interest=0;
    else{
     i128 bal;
     if(!fin_fv(r,b-one,pmt,pv,start,bal)||!mul(bal,r,interest))return v_err(ERR_NUM);
     if(start){i128 g;if(!add(one,r,g)||!book::div(interest,g,interest))return v_err(ERR_NUM);}
    }
    if(fn==F_IPMT)out=interest;
    else if(!sub(pmt,interest,out))return v_err(ERR_NUM);
   }
  }
  return v_num(out);
 }
 // ---- numbers and statistics ----
 Val math_call(uint8_t fn,Val* a,uint32_t argc){
  uint8_t err=ERR_NONE;
  switch(fn){
   case F_PI:return v_num(3141592653590ll);
   case F_PRODUCT:case F_SUMSQ:case F_MEDIAN:case F_MODE:case F_STDEV:case F_STDEVP:case F_VAR:case F_VARP:{
    uint32_t n;
    if(!gather(a,argc,n,err))return v_err(err);
    if(fn==F_PRODUCT){i128 p=one;if(!n)return v_num(0);for(uint32_t i=0;i<n;++i)if(!mul(p,nums[i],p))return v_err(ERR_NUM);return v_num(p);}
    if(fn==F_SUMSQ){i128 s=0;for(uint32_t i=0;i<n;++i){i128 q;if(!mul(nums[i],nums[i],q)||!add(s,q,s))return v_err(ERR_NUM);}return v_num(s);}
    if(!n)return v_err(fn==F_MEDIAN||fn==F_MODE?ERR_NUM:ERR_DIV0);
    if(fn==F_MEDIAN){
     sort_nums(n);
     if(n%2)return v_num(nums[n/2]);
     i128 s;
     if(!add(nums[n/2-1],nums[n/2],s)||!book::div(s,from_int(2),s))return v_err(ERR_NUM);
     return v_num(s);
    }
    if(fn==F_MODE){
     // the value seen most often; among equally common ones, the first in the data
     for(uint32_t i=0;i<n;++i)nums2[i]=nums[i];
     sort_nums(n);
     uint32_t best=0;
     for(uint32_t i=0,run=0;i<n;++i){run=(i&&nums[i]==nums[i-1])?run+1:1;if(run>best)best=run;}
     if(best<2)return v_err(ERR_NA);
     for(uint32_t i=0;i<n;++i){
      uint32_t lo=0,hi=n;
      while(lo<hi){const uint32_t m=(lo+hi)/2;if(nums[m]<nums2[i])lo=m+1;else hi=m;}
      uint32_t c=0;
      while(lo+c<n&&nums[lo+c]==nums2[i])++c;
      if(c==best)return v_num(nums2[i]);
     }
     return v_err(ERR_NA);
    }
    // variance: mean first, then the squared differences
    const bool sample=fn==F_STDEV||fn==F_VAR;
    if(sample&&n<2)return v_err(ERR_DIV0);
    i128 s=0;
    for(uint32_t i=0;i<n;++i)if(!add(s,nums[i],s))return v_err(ERR_NUM);
    i128 mean;
    if(!book::div(s,from_int(n),mean))return v_err(ERR_NUM);
    i128 ss=0;
    for(uint32_t i=0;i<n;++i){i128 d,q;if(!sub(nums[i],mean,d)||!mul(d,d,q)||!add(ss,q,ss))return v_err(ERR_NUM);}
    i128 var;
    if(!book::div(ss,from_int(sample?n-1:n),var))return v_err(ERR_NUM);
    if(fn==F_VAR||fn==F_VARP)return v_num(var);
    i128 sd;
    if(!book::sqrt(var,sd))return v_err(ERR_NUM);
    return v_num(sd);
   }
   case F_LARGE:case F_SMALL:{
    uint32_t n;
    if(!gather(a,1,n,err))return v_err(err);
    i128 k;
    if(!to_num(scalar(a[1]),k,err))return v_err(err);
    const int64_t idx=to_int(k)+(is_whole(k)||k<0?0:1);
    // a fractional k rounds up
    if(idx<1||uint64_t(idx)>n)return v_err(ERR_NUM);
    sort_nums(n);
    return v_num(fn==F_SMALL?nums[idx-1]:nums[n-uint32_t(idx)]);
   }
   case F_RANK:{
    i128 x;
    if(!to_num(scalar(a[0]),x,err))return v_err(err);
    uint32_t n;
    if(!gather(a+1,1,n,err))return v_err(err);
    i128 o=0;
    if(!num_arg(a,argc,2,0,o,err))return v_err(err);
    uint32_t better=0;
    bool present=false;
    for(uint32_t i=0;i<n;++i){if(nums[i]==x)present=true;else if(o?nums[i]<x:nums[i]>x)++better;}
    if(!present)return v_err(ERR_NA);
    return v_num(from_int(better+1));
   }
   case F_SUMPRODUCT:{
    const uint32_t R=rows_of(a[0]),C=cols_of(a[0]);
    for(uint32_t k=1;k<argc;++k)if(rows_of(a[k])!=R||cols_of(a[k])!=C)return v_err(ERR_VALUE);
    if(uint64_t(R)*C>uint64_t(max_rows)*max_cols)return v_err(ERR_NUM);
    i128 total=0;
    for(uint32_t i=0;i<R;++i)for(uint32_t j=0;j<C;++j){
     i128 p=one;
     for(uint32_t k=0;k<argc;++k){const Val v=item(a[k],i,j);if(v.k==VK::Err)return v;if(v.k!=VK::Num){p=0;continue;}if(p&&!mul(p,v.n,p))return v_err(ERR_NUM);}
     if(!add(total,p,total))return v_err(ERR_NUM);
    }
    return v_num(total);
   }
   case F_COUNTBLANK:{
    const Val& r=a[0];
    if(r.k!=VK::Range)return v_err(ERR_VALUE);
    uint32_t blanks=0;
    for(uint32_t i=0;i<rows_of(r);++i)for(uint32_t j=0;j<cols_of(r);++j){const Val v=item(r,i,j);if(v.k==VK::Empty||(v.k==VK::Text&&!v.tlen))++blanks;}
    return v_num(from_int(blanks));
   }
   case F_IFERROR:case F_IFNA:{
    const Val v=scalar(a[0]);
    if(v.k==VK::Err&&(fn==F_IFERROR||v.e==ERR_NA)){const Val alt=scalar(a[1]);return alt.k==VK::Empty?v_num(0):alt;}
    return v.k==VK::Empty?v_num(0):v;
   }
   case F_ISBLANK:case F_ISNUMBER:case F_ISTEXT:case F_ISERROR:case F_ISNA:case F_ISLOGICAL:{
    const Val v=scalar(a[0]);
    switch(fn){
     case F_ISBLANK:return v_bool(v.k==VK::Empty);
     case F_ISNUMBER:return v_bool(v.k==VK::Num);
     case F_ISTEXT:return v_bool(v.k==VK::Text);
     case F_ISERROR:return v_bool(v.k==VK::Err);
     case F_ISNA:return v_bool(v.k==VK::Err&&v.e==ERR_NA);
     default:return v_bool(v.k==VK::Bool);
    }
   }
  }
  // one or two numbers
  i128 x=0,y=0;
  if(!to_num(scalar(a[0]),x,err))return v_err(err);
  const bool has_y=argc>1;
  if(has_y&&!to_num(scalar(a[1]),y,err))return v_err(err);
  i128 r=0;
  switch(fn){
   case F_ROUNDUP:case F_ROUNDDOWN:case F_TRUNC:{
    const int64_t places=has_y?to_int(y):0;
    if(places>=12)return v_num(x);
    if(places<-25)return v_num(0);
    u128 unit=1;
    for(int64_t i=0;i<12-places;++i)unit*=10;
    u128 q,rem;
    if(!div256_128(widen(magnitude(x)),unit,q,rem))return v_err(ERR_NUM);
    if(fn==F_ROUNDUP&&rem)++q;
    const U256 big=mul128(q,unit);
    if(big.w[2]||big.w[3])return v_err(ERR_NUM);
    const u128 v=(u128(big.w[1])<<64)|big.w[0];
    if(v>u128(max_value))return v_err(ERR_NUM);
    return v_num(x<0?-i128(v):i128(v));
   }
   case F_CEILING:case F_FLOOR:{
    if(!has_y)y=x<0?-one:one;
    if(!y)return v_num(0);
    if(x>0&&y<0)return v_err(ERR_NUM);
    // exact: the whole number of steps, from the raw values
    u128 q,rem;
    if(!div256_128(widen(magnitude(x)),magnitude(y),q,rem))return v_err(ERR_NUM);
    const bool positive=(x<0)==(y<0)||!x;
    // |x/y| truncated is q; ceiling moves away from zero when the ratio is positive, floor when negative
    if(rem&&((fn==F_CEILING&&positive)||(fn==F_FLOOR&&!positive)))++q;
    const U256 big=mul128(q,magnitude(y));
    if(big.w[2]||big.w[3])return v_err(ERR_NUM);
    const u128 v=(u128(big.w[1])<<64)|big.w[0];
    if(v>u128(max_value))return v_err(ERR_NUM);
    const bool neg=positive?y<0:true;
    // sign of q*y
    return v_num(v&&neg?-i128(v):i128(v));
   }
   case F_SIGN:return v_num(x>0?one:x<0?-one:0);
   case F_QUOTIENT:{
    if(!y)return v_err(ERR_DIV0);
    u128 q,rem;
    if(!div256_128(widen(magnitude(x)),magnitude(y),q,rem))return v_err(ERR_NUM);
    if(q>u128(100000000000000ull)*1000000000000ull)return v_err(ERR_NUM);
    // 10^26
    const i128 v=i128(q)*one;
    return v_num((x<0)!=(y<0)?-v:v);
   }
   case F_FACT:{
    if(x<0)return v_err(ERR_NUM);
    const int64_t n=to_int(x);
    if(n>25)return v_err(ERR_NUM);
    r=one;
    for(int64_t i=2;i<=n;++i)if(!mul(r,from_int(i),r))return v_err(ERR_NUM);
    return v_num(r);
   }
   case F_EVEN:case F_ODD:{
    const bool neg=x<0;
    uint64_t rem;
    u128 q=udiv64(magnitude(x),scale,rem);
    if(rem)++q;
    if(fn==F_EVEN&&(q&1))++q;
    if(fn==F_ODD&&!(q&1))++q;
    const u128 v=q*scale;
    if(v>u128(max_value))return v_err(ERR_NUM);
    return v_num(neg?-i128(v):i128(v));
   }
  }
  return v_err(ERR_NAME);
 }
 Val call_more(uint8_t fn,Val* a,uint32_t argc){
  switch(fn){
   case F_SUMIF:case F_COUNTIF:case F_AVERAGEIF:case F_SUMIFS:case F_COUNTIFS:case F_AVERAGEIFS:case F_MAXIFS:case F_MINIFS:return criteria_call(fn,a,argc);
   case F_VLOOKUP:case F_HLOOKUP:case F_MATCH:case F_INDEX:case F_XLOOKUP:case F_CHOOSE:return lookup_call(fn,a,argc);
   case F_LEFT:case F_RIGHT:case F_MID:case F_TRIM:case F_PROPER:case F_CONCAT:case F_CONCATENATE:case F_FIND:case F_SEARCH:
   case F_SUBSTITUTE:case F_REPLACE:case F_REPT:case F_VALUE:case F_EXACT:case F_TEXT:case F_FIXED:case F_DOLLAR:case F_CHAR:case F_CODE:return text_call(fn,a,argc);
   case F_PMT:case F_FV:case F_PV:case F_NPV:case F_IPMT:case F_PPMT:return money_call(fn,a,argc);
   default:return math_call(fn,a,argc);
  }
 }
 // x^y: whole exponents exactly; an exponent of one half is a square root; other
 // fractional exponents are not supported (#NUM!).
 static Val power_val(i128 x,i128 y){
  i128 r;
  if(is_whole(y)){if(!x&&y<0)return v_err(ERR_DIV0);if(!power_int(x,to_int(y),r))return v_err(ERR_NUM);return v_num(r);}
  if(y==one/2){if(x<0||!sqrt(x,r))return v_err(ERR_NUM);return v_num(r);}
  return v_err(ERR_NUM);
 }
 Val evaluate(const Cell& cell){
  if(!cell.code_len)return cell.val;
  Val st[max_stack+1];uint32_t sp=0;
  const uint8_t* p=code+cell.code_off;uint32_t pc=0;
  auto rd16=[&](uint32_t at){return uint16_t(p[at]|p[at+1]<<8);};
  for(;;){
   const uint8_t op=p[pc];
   if(op==OP_END)break;
   if(sp>max_stack)return v_err(ERR_SYNTAX);
   switch(op){
    case OP_NUM:{u128 v=0;for(int k=15;k>=0;--k)v=(v<<8)|p[pc+1+k];st[sp++]=v_num(i128(v));pc+=17;continue;}
    case OP_INT:{const uint32_t w=uint32_t(p[pc+1])|uint32_t(p[pc+2])<<8|uint32_t(p[pc+3])<<16|uint32_t(p[pc+4])<<24;st[sp++]=v_num(from_int(w));pc+=5;continue;}
    case OP_STR:st[sp++]=v_text(reinterpret_cast<const char*>(p+pc+2),p[pc+1]);pc+=2u+p[pc+1];continue;
    case OP_BOOL:st[sp++]=v_bool(p[pc+1]!=0);pc+=2;continue;
    case OP_ERR:st[sp++]=v_err(p[pc+1]);pc+=2;continue;
    case OP_REF:{const uint16_t r=rd16(pc+2),c=rd16(pc+4);Val v{};v.k=VK::Range;v.p=p[pc+1];v.r1=v.r2=r;v.c1=v.c2=c;st[sp++]=v;pc+=6;continue;}
    case OP_RANGE:{Val v{};v.k=VK::Range;v.p=p[pc+1];v.r1=rd16(pc+2);v.c1=rd16(pc+4);v.r2=rd16(pc+6);v.c2=rd16(pc+8);st[sp++]=v;pc+=10;continue;}
    case OP_FUNC:{
     const uint8_t fn=p[pc+1],argc=p[pc+2];pc+=3;
     if(argc>sp)return v_err(ERR_SYNTAX);
     sp-=argc;st[sp]=fn==fn_unknown?v_err(ERR_NAME):call(fn,st+sp,argc);++sp;continue;
    }
    case OP_NEG:case OP_PCT:{
     if(!sp)return v_err(ERR_SYNTAX);
     const Val a=scalar(st[sp-1]);uint8_t err=ERR_NONE;i128 n;
     if(!to_num(a,n,err))st[sp-1]=v_err(err);
     else if(op==OP_NEG)st[sp-1]=v_num(-n);
     else{i128 r;st[sp-1]=div(n,from_int(100),r)?v_num(r):v_err(ERR_NUM);}
     ++pc;continue;
    }
    default:break;
   }
   // binary operators
   if(sp<2)return v_err(ERR_SYNTAX);
   const Val a=scalar(st[sp-2]),b=scalar(st[sp-1]);--sp;Val& out=st[sp-1];++pc;
   if(a.k==VK::Err){out=a;continue;}
   if(b.k==VK::Err){out=b;continue;}
   if(op==OP_CAT){
    char t[2*max_input+128];uint32_t l=to_text(a,t);l+=to_text(b,t+l);
    out=keep_text(t,l);continue;
   }
   if(op>=OP_EQ&&op<=OP_GE){
    const int c=compare(a,b);
    out=v_bool(op==OP_EQ?c==0:op==OP_NE?c!=0:op==OP_LT?c<0:op==OP_GT?c>0:op==OP_LE?c<=0:c>=0);continue;
   }
   uint8_t err=ERR_NONE;i128 x,y,r=0;
   if(!to_num(a,x,err)||!to_num(b,y,err)){out=v_err(err);continue;}
   bool ok=true;
   switch(op){
    case OP_ADD:ok=add(x,y,r);break;
    case OP_SUB:ok=sub(x,y,r);break;
    case OP_MUL:ok=mul(x,y,r);break;
    case OP_DIV:if(!y){out=v_err(ERR_DIV0);continue;}ok=div(x,y,r);break;
    case OP_POW:out=power_val(x,y);continue;
    default:ok=false;break;
   }
   out=ok?v_num(r):v_err(ERR_NUM);
  }
  if(sp!=1)return v_err(ERR_SYNTAX);
  const Val v=st[0];
  if(v.k==VK::Range)return scalar(v);
  if(v.k==VK::Text&&!(v.t>=vtext&&v.t<vtext+text_arena))return keep_text(v.t,v.tlen);   // strings from the code arena
  return v;
 }

 // ---- display -------------------------------------------------------------------
 // What a cell shows. Returns the length (out holds >= 300 bytes).
 uint32_t display(uint32_t r,uint32_t c,char* out)const{
  const Cell* x=at(r,c);out[0]=0;
  if(!x)return 0;
  return display_value(x->val,x->fmt,out);
 }
 uint32_t display_value(const Val& v,const Fmt& f,char* out)const{
  uint32_t n=0;
  switch(v.k){
   case VK::Num:n=format_number(v.n,f,out);break;
   case VK::Text:copy(out,v.t,v.tlen);n=v.tlen;break;
   case VK::Bool:{const char* s=v.b?"TRUE":"FALSE";n=slen(s);copy(out,s,n);break;}
   case VK::Err:{const char* s=v.e<ERR_COUNT?err_names[v.e]:"#ERROR!";n=slen(s);copy(out,s,n);break;}
   default:break;
  }
  out[n]=0;return n;
 }
};

// ---- files ---------------------------------------------------------------------------
// Native format (.BKS), little-endian. Version 2 (0.17.4 and later):
//   8-byte magic "\0BOOKKP2", u16 column count (64), u8 page count, u8 current page,
//   then per page: u8 name length, the name, and a u16 width per column;
//   u32 cell count, then per cell: u8 page, u16 row, u16 col, 7 format bytes (number
//   format, decimals, alignment, font family, flags, text colour, fill colour), u16
//   length and the input as typed; then u8 chart count and per chart: u8 page, u8 type,
//   u16 r1 c1 r2 c2 (data range), u16 row col (top left cell), u16 width height.
// Version 3 ("\0BOOKKP3", 0.19.2 and later) is the same with an 8th format byte, the font
// size (0 = 11 pt, else 1 + index into 8 10 11 12 14 18 24 36). It is written only when a
// cell uses a size other than 11 pt, so other workbooks still open in older Bookkeepers.
// Version 1 ("\0BOOKKP1", one page: no page fields) is still read.
// Inputs are stored, not results: formulas are recalculated when the file is opened.
constexpr uint8_t bks_magic[8]={0,'B','O','O','K','K','P','2'};
constexpr uint8_t bks_magic1[8]={0,'B','O','O','K','K','P','1'};
constexpr uint8_t bks_magic3[8]={0,'B','O','O','K','K','P','3'};
constexpr uint32_t bks_cell_head3=1+2+2+8+2;
constexpr uint32_t bks_cell_head=1+2+2+7+2,bks_chart=1+1+8*2,bks_cell_head1=2+2+7+2,bks_chart1=1+8*2;
constexpr uint32_t bks_max=8+2+2+max_pages*(1+max_page_name+2*max_cols)+4+max_cells*(bks_cell_head3+max_input)+1+max_charts*bks_chart;
constexpr uint32_t file_buffer=8u<<20;              // room for the largest .BKS file or CSV export
static_assert(bks_max<=file_buffer,"a .BKS file must fit the file buffer");
inline void put16(uint8_t* p,uint32_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline uint32_t get16(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8;}
inline void put32b(uint8_t* p,uint32_t v){put16(p,v);put16(p+2,v>>16);}
inline uint32_t get32b(const uint8_t* p){return get16(p)|get16(p+2)<<16;}
inline int bks_version(const uint8_t* s,uint32_t n){
 if(n<8)return 0;
 bool v1=true,v2=true,v3=true;for(int i=0;i<8;++i){if(s[i]!=bks_magic1[i])v1=false;if(s[i]!=bks_magic[i])v2=false;if(s[i]!=bks_magic3[i])v3=false;}
 return v3?3:v2?2:v1?1:0;
}
inline bool is_bks(const uint8_t* s,uint32_t n){return bks_version(s,n)!=0;}
inline uint32_t save_bks(const Sheet& sh,uint8_t* out){
 bool sized=false;
 for(uint32_t p=0;p<sh.pages.count&&!sized;++p)for(uint32_t r=0;r<max_rows&&!sized;++r)for(uint32_t c=0;c<max_cols;++c){const Cell* x=sh.at_page(p,r,c);if(x&&x->fmt.size){sized=true;break;}}
 const uint32_t head=sized?bks_cell_head3:bks_cell_head;
 uint32_t o=0;for(int i=0;i<8;++i)out[o++]=sized?bks_magic3[i]:bks_magic[i];
 put16(out+o,max_cols);o+=2;out[o++]=sh.pages.count;out[o++]=sh.cur;
 for(uint32_t p=0;p<sh.pages.count;++p){
  out[o++]=sh.pages.len[p];copy(reinterpret_cast<char*>(out+o),sh.pages.name[p],sh.pages.len[p]);o+=sh.pages.len[p];
  const uint16_t* w=sh.widths_of(p);for(uint32_t c=0;c<max_cols;++c){put16(out+o,w[c]);o+=2;}
 }
 const uint32_t count_at=o;o+=4;uint32_t count=0;
 for(uint32_t p=0;p<sh.pages.count;++p)for(uint32_t r=0;r<max_rows;++r)for(uint32_t c=0;c<max_cols;++c){   // in order: stable files
  const Cell* x=sh.at_page(p,r,c);if(!x)continue;
  out[o]=uint8_t(p);put16(out+o+1,r);put16(out+o+3,c);
  const Fmt& f=x->fmt;out[o+5]=f.num;out[o+6]=f.dec;out[o+7]=f.align;out[o+8]=f.family;out[o+9]=f.flags;out[o+10]=f.fg;out[o+11]=f.bg;
  if(sized)out[o+12]=f.size;
  put16(out+o+head-2,x->in_len);o+=head;copy(reinterpret_cast<char*>(out+o),x->in,x->in_len);o+=x->in_len;++count;
 }
 put32b(out+count_at,count);
 uint32_t charts=0;const uint32_t chart_at=o++;
 for(const Chart& ch:sh.charts)if(ch.used){
  out[o]=ch.page;out[o+1]=ch.type;const uint16_t v[8]={ch.r1,ch.c1,ch.r2,ch.c2,ch.row,ch.col,ch.w,ch.h};
  for(int k=0;k<8;++k)put16(out+o+2+2*k,v[k]);
  o+=bks_chart;++charts;
 }
 out[chart_at]=uint8_t(charts);
 return o;
}
// Checks the whole file first, then replaces the workbook. On failure it is untouched
// and a message is returned.
inline const char* load_bks(Sheet& sh,const uint8_t* s,uint32_t n){
 const char* damaged="THE SHEET FILE IS DAMAGED.";
 const int version=bks_version(s,n);
 if(!version||n<8+2+4+1)return damaged;
 const bool paged=version>=2;
 const uint32_t head=version==3?bks_cell_head3:paged?bks_cell_head:bks_cell_head1,chart_size=paged?bks_chart:bks_chart1;
 uint32_t o=8;
 if(get16(s+o)!=max_cols)return damaged;
 o+=2;
 uint32_t count_pages=1,current=0;
 if(paged){if(n-o<2)return damaged;count_pages=s[o];current=s[o+1];o+=2;if(!count_pages||count_pages>max_pages||current>=count_pages)return damaged;}
 uint32_t page_at[max_pages];
 for(uint32_t p=0;p<count_pages;++p){
  page_at[p]=o;
  uint32_t nl=0;
  if(paged){if(n-o<1)return damaged;nl=s[o];if(n-o-1<nl||!page_name_ok(reinterpret_cast<const char*>(s+o+1),nl))return damaged;
   for(uint32_t q=0;q<p;++q){const uint32_t ql=s[page_at[q]];if(ql!=nl)continue;uint32_t k=0;while(k<nl&&up(char(s[page_at[q]+1+k]))==up(char(s[o+1+k])))++k;if(k==nl)return damaged;}
   o+=1+nl;}
  if(n-o<2*max_cols)return damaged;
  for(uint32_t c=0;c<max_cols;++c){const uint32_t w=get16(s+o+2*c);if(w<min_width||w>max_width)return damaged;}
  o+=2*max_cols;
 }
 if(n-o<4)return damaged;
 const uint32_t count=get32b(s+o);o+=4;
 if(count>max_cells)return damaged;
 const uint32_t cells_at=o;uint64_t last=0;bool first=true;
 for(uint32_t k=0;k<count;++k){
  if(n-o<head)return damaged;
  const uint8_t* q=s+o+(paged?1:0);
  const uint32_t pg=paged?s[o]:0,r=get16(q),c=get16(q+2),len=get16(q+(version==3?12:11));
  const Fmt f{q[4],q[5],q[6],q[7],q[8],q[9],q[10],uint8_t(version==3?q[11]:0)};
  if(pg>=count_pages||r>=max_rows||c>=max_cols||!fmt_valid(f)||len>max_input||n-o-head<len)return damaged;
  const uint64_t key=(uint64_t(pg)*max_rows+r)*max_cols+c;if(!first&&key<=last)return damaged;   // in order, no repeats
  last=key;first=false;o+=head+len;
 }
 if(n-o<1)return damaged;
 const uint32_t charts=s[o++];
 if(charts>max_charts||n-o!=charts*chart_size)return damaged;
 for(uint32_t k=0;k<charts;++k){
  const uint8_t* q=s+o+k*chart_size;
  if(paged){if(q[0]>=count_pages)return damaged;++q;}
  if(q[0]>CHART_LINE)return damaged;
  const uint32_t r1=get16(q+1),c1=get16(q+3),r2=get16(q+5),c2=get16(q+7),row=get16(q+9),col=get16(q+11),w=get16(q+13),h=get16(q+15);
  if(r1>r2||c1>c2||r2>=max_rows||c2>=max_cols||row>=max_rows||col>=max_cols||w<chart_min_w||h<chart_min_h||w>4000||h>4000)return damaged;
 }
 // Everything checks out: replace the workbook.
 sh.clear();sh.undo_frozen=true;
 sh.pages.count=uint8_t(count_pages);
 for(uint32_t p=0;p<count_pages;++p){
  uint32_t at=page_at[p];
  if(paged){sh.set_page_name(p,reinterpret_cast<const char*>(s+at+1),s[at]);at+=1+s[at];}
  for(uint32_t c=0;c<max_cols;++c)sh.page_widths[p][c]=uint16_t(get16(s+at+2*c));
 }
 o=cells_at;
 for(uint32_t k=0;k<count;++k){
  const uint8_t* q=s+o+(paged?1:0);
  const uint32_t pg=paged?s[o]:0,r=get16(q),c=get16(q+2),len=get16(q+(version==3?12:11));
  const Fmt f{q[4],q[5],q[6],q[7],q[8],q[9],q[10],uint8_t(version==3?q[11]:0)};
  sh.cur=uint8_t(pg);sh.raw_set(r,c,reinterpret_cast<const char*>(s+o+head),len,f);o+=head+len;
 }
 ++o;
 for(uint32_t k=0;k<charts;++k){
  const uint8_t* q=s+o+k*chart_size;uint8_t pg=0;
  if(paged){pg=q[0];++q;}
  sh.charts[k]={true,q[0],uint16_t(get16(q+1)),uint16_t(get16(q+3)),uint16_t(get16(q+5)),uint16_t(get16(q+7)),uint16_t(get16(q+9)),uint16_t(get16(q+11)),uint16_t(get16(q+13)),uint16_t(get16(q+15)),pg};
 }
 sh.cur=uint8_t(current);
 for(uint32_t c=0;c<max_cols;++c)sh.width[c]=sh.page_widths[current][c];
 sh.undo_frozen=false;sh.modified=false;sh.recalc();
 return nullptr;
}

// CSV (RFC 4180): values, not formulas. Numbers are written exactly, text is quoted
// when it holds a comma, quote, line break or edge spaces. Returns the length, or 0
// if it does not fit in cap.
inline uint32_t format_exact(i128 v,char* out){
 uint32_t n=format_fixed(v,12,false,out);
 while(n&&out[n-1]=='0')--n;
 if(n&&out[n-1]=='.')--n;
 if(n==2&&out[0]=='-'&&out[1]=='0'){out[0]='0';n=1;}
 out[n]=0;return n;
}
inline uint32_t save_csv(const Sheet& sh,uint8_t* out,uint32_t cap){
 int last_r,last_c;sh.extent(last_r,last_c);
 uint32_t o=0;
 auto put=[&](const char* p,uint32_t l){if(o+l>cap){o=cap+1;return;}copy(reinterpret_cast<char*>(out+o),p,l);o+=l;};
 for(int r=0;r<=last_r&&o<=cap;++r){
  for(int c=0;c<=last_c&&o<=cap;++c){
   if(c)put(",",1);
   const Cell* x=sh.at(uint32_t(r),uint32_t(c));if(!x)continue;
   char b[400];uint32_t l=0;const Val& v=x->val;
   if(v.k==VK::Num){l=format_exact(v.n,b);put(b,l);continue;}
   l=sh.display_value(v,x->fmt,b);
   bool quote=l&&(b[0]==' '||b[l-1]==' ');
   for(uint32_t i=0;i<l;++i)if(b[i]==','||b[i]=='"'||b[i]=='\n'||b[i]=='\r')quote=true;
   if(!quote){put(b,l);continue;}
   put("\"",1);for(uint32_t i=0;i<l;++i){if(b[i]=='"')put("\"",1);put(b+i,1);}put("\"",1);
  }
  put("\r\n",2);
 }
 return o>cap?0:o;
}
struct CsvInfo{uint32_t rows,cols;bool cut_rows,cut_cols,cut_text;};
// Reads CSV into the sheet (cleared first). A field that looks like a number becomes
// a number ($1,234.50 and 15% are recognised as when typing); a field starting with
// = or ' is kept as text, so opening a CSV never creates formulas.
inline CsvInfo load_csv(Sheet& sh,const uint8_t* s,uint32_t n){
 CsvInfo info{};
 sh.clear();sh.undo_frozen=true;
 uint32_t i=0,r=0,c=0;
 if(n>=3&&s[0]==0xEF&&s[1]==0xBB&&s[2]==0xBF)i=3;                 // byte order mark
 char field[max_input+2];
 bool any_in_row=false;
 while(i<n){
  uint32_t fl=0;bool quoted=false,long_field=false;
  if(s[i]=='"'){
   quoted=true;++i;
   while(i<n){
    if(s[i]=='"'){if(i+1<n&&s[i+1]=='"'){if(fl<max_input)field[fl++]='"';else long_field=true;i+=2;continue;}++i;break;}
    if(fl<max_input)field[fl++]=char(s[i]);else long_field=true;++i;
   }
   while(i<n&&s[i]!=','&&s[i]!='\n'&&s[i]!='\r'){if(fl<max_input)field[fl++]=char(s[i]);else long_field=true;++i;}   // text after a closing quote
  }else{
   while(i<n&&s[i]!=','&&s[i]!='\n'&&s[i]!='\r'){if(fl<max_input)field[fl++]=char(s[i]);else long_field=true;++i;}
  }
  (void)quoted;
  if(long_field)info.cut_text=true;
  if(fl){
   if(r>=max_rows)info.cut_rows=true;
   else if(c>=max_cols)info.cut_cols=true;
   else{
    // printable ASCII only, as in the rest of MOKI64
    for(uint32_t k=0;k<fl;++k)if((uint8_t(field[k])<32&&field[k]!='\t')||uint8_t(field[k])>126)field[k]='?';   // tabs in a cell are kept (0.28.0)
    char clean[max_input+2];uint32_t cl=fl;uint8_t kind=NF_GENERAL;Fmt f=default_fmt;
    const char* text=field;uint32_t tl=fl;
    i128 v;
    if(field[0]=='='||field[0]=='\''){clean[0]='\'';copy(clean+1,field,fl<max_input?fl:max_input-1);text=clean;tl=fl<max_input?fl+1:max_input;}
    else if(parse_plain(field,fl,v)!=fl&&Sheet::recognise(field,fl,clean,cl,kind)){f.num=kind;f.dec=Sheet::decimals_in(field,fl);text=clean;tl=cl;}
    if(!sh.raw_set(r,c,text,tl,f)){info.cut_rows=true;}
    else{if(r+1>info.rows)info.rows=r+1;if(c+1>info.cols)info.cols=c+1;}
   }
   any_in_row=true;
  }
  if(i>=n)break;
  if(s[i]==','){++c;++i;continue;}
  // end of record: \r\n, \n or \r
  if(s[i]=='\r'&&i+1<n&&s[i+1]=='\n')++i;
  ++i;++r;c=0;any_in_row=false;
 }
 (void)any_in_row;
 sh.undo_frozen=false;sh.modified=false;sh.recalc();
 return info;
}

// ---- chart data ------------------------------------------------------------------------
// From the chart's range: series are the columns (or the rows, when there are more
// columns than rows). A first row of text names the series; a first column of text
// labels the points.
constexpr uint32_t chart_series=8,chart_points=64;
struct ChartData{
 uint32_t series,points;bool rows_are_series;
 i128 v[chart_series][chart_points];bool has[chart_series][chart_points];
 char name[chart_series][24];char label[chart_points][24];
 i128 lo,hi,step;                                       // the value axis
};
inline bool is_textual(const Val& v){return v.k==VK::Text;}
// A tidy axis: from lo to hi in steps of 1, 2 or 5 times a power of ten.
inline void nice_axis(i128 mn,i128 mx,bool include_zero,i128& lo,i128& hi,i128& step){
 if(include_zero){if(mn>0)mn=0;if(mx<0)mx=0;}
 if(mn==mx){if(mx==0)mx=one;else if(mx>0)mn=0;else mx=0;}
 if(mn==mx)mx=mn+one;
 const u128 span=u128(mx-mn);
 u128 p=1,best=1;
 for(int k=0;k<40;++k){
  bool done=false;
  constexpr uint32_t mults[3]={1,2,5};
  for(const uint32_t m:mults){const u128 s=p*m;if(s*5>=span){best=s;done=true;break;}}
  if(done)break;
  if(p>u128(max_value))break;
  p*=10;
 }
 step=i128(best);
 // lo = floor(mn/step)*step, hi = ceil(mx/step)*step
 auto floor_div=[&](i128 a)->i128{u128 q=0,r=0;div256_128(widen(magnitude(a)),best,q,r);i128 f=i128(q);if(a<0){f=-f;if(r)f-=1;}return f;};
 lo=floor_div(mn)*step;
 i128 h=floor_div(mx);if(h*step<mx)h+=1;hi=h*step;
 if(hi==lo)hi=lo+step;
}
// Where v falls between lo and hi on a scale of `pixels` (0 at lo).
inline int scale_to(i128 v,i128 lo,i128 hi,int pixels){
 if(v<=lo)return 0;
 if(v>=hi)return pixels;
 const U256 p=mul128(u128(v-lo),u128(pixels));u128 q=0,r=0;
 if(!div256_128(p,u128(hi-lo),q,r))return pixels;
 return int(q);
}
inline void chart_data(const Sheet& sh,const Chart& ch,ChartData& d){
 d.series=d.points=0;
 const uint32_t rows=ch.r2-ch.r1+1u,cols=ch.c2-ch.c1+1u;
 auto at=[&](uint32_t r,uint32_t c){return sh.page_value(ch.page,ch.r1+r,ch.c1+c);};
 // a first column (row) of labels: some text, no numbers, below the header
 bool label_col=false,header_row=false;
 if(cols>1){bool text=false,num=false;for(uint32_t r=1;r<rows;++r){const Val v=at(r,0);text|=is_textual(v);num|=v.k==VK::Num;}label_col=text&&!num;}
 if(rows>1){bool text=false,num=false;for(uint32_t c=label_col?1:0;c<cols;++c){const Val v=at(0,c);text|=is_textual(v);num|=v.k==VK::Num;}header_row=text&&!num;}
 if(rows==1||cols==1){label_col=label_col&&cols>1;header_row=header_row&&rows>1;}
 const uint32_t dr=header_row?1:0,dc=label_col?1:0;
 const uint32_t data_rows=rows-dr,data_cols=cols-dc;
 d.rows_are_series=data_cols>data_rows;
 d.series=d.rows_are_series?data_rows:data_cols;d.points=d.rows_are_series?data_cols:data_rows;
 if(d.series>chart_series)d.series=chart_series;
 if(d.points>chart_points)d.points=chart_points;
 auto name_from=[&](const Val& v,char* out,uint32_t fallback,const char* prefix){
  uint32_t l=0;
  if(v.k==VK::Text){l=v.tlen<23?v.tlen:23;copy(out,v.t,l);}
  else if(v.k==VK::Num){char b[80];l=format_general(v.n,b);if(l>23)l=23;copy(out,b,l);}
  else{const uint32_t pl=slen(prefix);copy(out,prefix,pl);l=pl+write_uint(fallback,out+pl);}
  out[l]=0;
 };
 i128 mn=0,mx=0;bool any=false;
 for(uint32_t s=0;s<d.series;++s){
  name_from(d.rows_are_series?(label_col?at(dr+s,0):v_empty()):(header_row?at(0,dc+s):v_empty()),d.name[s],s+1,"Series ");
  for(uint32_t p=0;p<d.points;++p){
   const Val v=d.rows_are_series?at(dr+s,dc+p):at(dr+p,dc+s);
   d.has[s][p]=v.k==VK::Num;d.v[s][p]=v.k==VK::Num?v.n:0;
   if(d.has[s][p]){if(!any||d.v[s][p]<mn)mn=d.v[s][p];if(!any||d.v[s][p]>mx)mx=d.v[s][p];any=true;}
  }
 }
 for(uint32_t p=0;p<d.points;++p)
  name_from(d.rows_are_series?(header_row?at(0,dc+p):v_empty()):(label_col?at(dr+p,0):v_empty()),d.label[p],p+1,"");
 nice_axis(any?mn:0,any?mx:one,ch.type==CHART_BAR,d.lo,d.hi,d.step);
}

}
