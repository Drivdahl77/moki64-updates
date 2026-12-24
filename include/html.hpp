// The MOKI 64 web browser's page engine (0.21.0): reads HTML into a list of words and
// breaks, then lays them out into lines for a given width. No drawing and no I/O here, so
// tests/html.cpp can check it on the host; kernel/web.inc draws the lines.
//
// What it understands: headings, paragraphs, line breaks, bold/italic/underline, code and
// <pre>, links, lists (numbered and not, nested), block quotes, definition lists, simple
// tables (one row per line), horizontal rules, image descriptions (alt text) and the page
// title. Scripts, styles and everything in <head> except the title are skipped. Text is
// shown with the 95 printable ASCII characters the fonts have: entities and UTF-8 are
// turned into their nearest ASCII ("e" for e-acute, quotes for curly quotes, and so on).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "css.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"   // short guarded statements share lines

namespace html {

// Looks: a font size (index into 8 10 11 12 14 18 24 36 pt) and these flags.
enum : uint8_t{F_BOLD=1,F_ITALIC=2,F_UNDER=4,F_MONO=8,F_LINK=16,F_GRAY=32,F_BULLET=64,F_IMG=128};
constexpr uint8_t body_size=3;                 // 12 pt

enum Kind:uint8_t{
 K_WORD,      // text (no line break allowed inside; adjacent WORDs stick together)
 K_SPACE,     // a place where the line may break; as wide as a space
 K_BREAK,     // end the current line, if it has anything on it
 K_NEWLINE,   // end the current line, even an empty one (<br>, lines of <pre>)
 K_GAP,       // a paragraph gap: end the line and leave some space
 K_INDENT,    // indent further by `extra` pixels
 K_OUTDENT,   // undo the last INDENT
 K_BULLET,    // a list item's marker: a dot, or the number text in the pool
 K_HR,        // a horizontal rule
 K_CELL,      // the gap between two table cells
 K_BGSET,     // from here on, lines are filled with palette color `extra` (0: none)
 K_ALIGN,     // from here on, lines are aligned: extra 0 left, 1 center, 2 right
 K_BOX,       // a block with margins, padding, width or borders opens: extra indexes Doc::boxes
 K_BOXEND,    // ...and closes
 K_IMG,       // a picture: extra indexes Doc::imgs; len items after it are the alt text, shown when the picture is not
};
// For a WORD: pad is its text color and extra its background color (indexes into Doc::pal, 0 = the default).
// A block's box (K_BOX): what the style sheet said about its margins, padding, width and borders. bg: its fill color (palette index, 0 none).
struct Box{int16_t ml,mr,mt,mb,pl,pr,pt,pb;uint16_t w,maxw,h;uint8_t flags,bt,bb,bl,br,bc,bg,flt;};   // h: least height of the content; flt: 1 floats left
enum : uint8_t{BX_W_PCT=1,BX_MAXW_PCT=2,BX_AUTO_L=4,BX_AUTO_R=8,BX_HAS_W=16,BX_HAS_MAXW=32,BX_HAS_BG=64,BX_HAS_H=128};
struct Item{uint8_t kind,size,flags,pad;uint16_t link;uint16_t extra;uint32_t text,len;};

inline char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline bool space(char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\f'||c=='\v';}

// The nearest ASCII for a Unicode code point. Returns the text (may be empty).
inline const char* ascii_for(uint32_t cp,char* one){
 one[0]=0;one[1]=0;
 if(cp>=32&&cp<127){one[0]=char(cp);return one;}
 if(cp=='\t'||cp=='\n'||cp=='\r')return " ";
 switch(cp){
  case 0xa0:case 0x2002:case 0x2003:case 0x2009:case 0x200a:case 0x202f:return " ";
  case 0x200b:case 0x200c:case 0x200d:case 0xfeff:case 0xad:return "";
  case 0x2018:case 0x2019:case 0x201a:case 0x2032:case 0xb4:return "'";
  case 0x201c:case 0x201d:case 0x201e:case 0x2033:return "\"";
  case 0x2010:case 0x2011:case 0x2012:case 0x2013:case 0x2212:return "-";
  case 0x2014:case 0x2015:return "--";
  case 0x2026:return "...";
  case 0x2022:case 0xb7:case 0x2027:case 0x25cf:return "*";
  case 0xab:return "<<";case 0xbb:return ">>";case 0x2039:return "<";case 0x203a:return ">";
  case 0xa9:return "(c)";case 0xae:return "(R)";case 0x2122:return "(TM)";
  case 0xd7:return "x";case 0xf7:return "/";case 0xb0:return " deg";case 0xb1:return "+/-";
  case 0xa2:return "c";case 0xa3:return "GBP";case 0xa5:return "JPY";case 0x20ac:return "EUR";
  case 0xa7:return "S";case 0xb6:return "P";case 0xbc:return "1/4";case 0xbd:return "1/2";case 0xbe:return "3/4";
  case 0xb2:return "2";case 0xb3:return "3";case 0xb9:return "1";case 0xbf:return "?";case 0xa1:return "!";
  case 0x2190:return "<-";case 0x2192:return "->";case 0x2191:return "^";case 0x2193:return "v";
  case 0x2264:return "<=";case 0x2265:return ">=";case 0x2260:return "!=";case 0x2248:return "~";
  case 0xdf:return "ss";case 0xc6:return "AE";case 0xe6:return "ae";case 0x152:return "OE";case 0x153:return "oe";
  case 0xd0:return "D";case 0xf0:return "d";case 0xde:return "Th";case 0xfe:return "th";
  default:break;
 }
 // Latin letters with accents: the plain letter
 static const char latin[]="AAAAAAACEEEEIIII"   // c0-cf
                           "DNOOOOOxOUUUUYPs"   // d0-df
                           "aaaaaaaceeeeiiii"   // e0-ef
                           "dnooooo/ouuuuypy";  // f0-ff
 if(cp>=0xc0&&cp<=0xff){one[0]=latin[cp-0xc0];return one;}
 if(cp>=0x100&&cp<=0x17f){                      // Latin Extended-A: pairs of upper/lower
  static const char ext[]="AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
  const uint32_t i=cp-0x100;if(i<sizeof ext-1){one[0]=ext[i];return one;}
 }
 return "?";
}

// Named entities (the common ones) to code points; 0 if unknown.
inline uint32_t entity(const char* n,uint32_t len){
 struct E{const char* name;uint32_t cp;};
 static const E table[]={{"amp",'&'},{"lt",'<'},{"gt",'>'},{"quot",'"'},{"apos",'\''},{"nbsp",0xa0},{"copy",0xa9},
  {"reg",0xae},{"trade",0x2122},{"hellip",0x2026},{"mdash",0x2014},{"ndash",0x2013},{"lsquo",0x2018},{"rsquo",0x2019},
  {"sbquo",0x201a},{"ldquo",0x201c},{"rdquo",0x201d},{"bdquo",0x201e},{"bull",0x2022},{"middot",0xb7},{"laquo",0xab},
  {"raquo",0xbb},{"lsaquo",0x2039},{"rsaquo",0x203a},{"times",0xd7},{"divide",0xf7},{"deg",0xb0},{"plusmn",0xb1},
  {"cent",0xa2},{"pound",0xa3},{"yen",0xa5},{"euro",0x20ac},{"sect",0xa7},{"para",0xb6},{"frac14",0xbc},{"frac12",0xbd},
  {"frac34",0xbe},{"sup2",0xb2},{"sup3",0xb3},{"iexcl",0xa1},{"iquest",0xbf},{"larr",0x2190},{"rarr",0x2192},
  {"uarr",0x2191},{"darr",0x2193},{"le",0x2264},{"ge",0x2265},{"ne",0x2260},{"minus",0x2212},{"shy",0xad},
  {"ensp",0x2002},{"emsp",0x2003},{"thinsp",0x2009},{"zwj",0x200d},{"zwnj",0x200c},{"szlig",0xdf},{"AElig",0xc6},{"aelig",0xe6},
  {"Agrave",0xc0},{"Aacute",0xc1},{"Acirc",0xc2},{"Atilde",0xc3},{"Auml",0xc4},{"Aring",0xc5},{"Ccedil",0xc7},
  {"Egrave",0xc8},{"Eacute",0xc9},{"Ecirc",0xca},{"Euml",0xcb},{"Igrave",0xcc},{"Iacute",0xcd},{"Icirc",0xce},{"Iuml",0xcf},
  {"Ntilde",0xd1},{"Ograve",0xd2},{"Oacute",0xd3},{"Ocirc",0xd4},{"Otilde",0xd5},{"Ouml",0xd6},{"Oslash",0xd8},
  {"Ugrave",0xd9},{"Uacute",0xda},{"Ucirc",0xdb},{"Uuml",0xdc},{"Yacute",0xdd},
  {"agrave",0xe0},{"aacute",0xe1},{"acirc",0xe2},{"atilde",0xe3},{"auml",0xe4},{"aring",0xe5},{"ccedil",0xe7},
  {"egrave",0xe8},{"eacute",0xe9},{"ecirc",0xea},{"euml",0xeb},{"igrave",0xec},{"iacute",0xed},{"icirc",0xee},{"iuml",0xef},
  {"ntilde",0xf1},{"ograve",0xf2},{"oacute",0xf3},{"ocirc",0xf4},{"otilde",0xf5},{"ouml",0xf6},{"oslash",0xf8},
  {"ugrave",0xf9},{"uacute",0xfa},{"ucirc",0xfb},{"uuml",0xfc},{"yacute",0xfd},{"yuml",0xff}};
 for(const E& e:table){
  uint32_t i=0;while(i<len&&e.name[i]&&e.name[i]==n[i])++i;
  if(i==len&&!e.name[i])return e.cp;
 }
 return 0;
}

// ---- the parsed page ---------------------------------------------------------------------------
struct Doc{
 static constexpr uint32_t max_items=160000,pool_size=1600u*1024,max_links=8000;
 Item items[max_items];uint32_t count=0;
 char pool[pool_size];uint32_t used=0;
 uint32_t link_text[max_links];uint32_t links=0;   // each link's address (pool offset, NUL-terminated)
 char title[160]{};
 bool truncated=false;

 // ---- building ----
 uint8_t bold=0,italic=0,under=0,mono=0,gray=0,heading=0,small=0,big=0;
 uint16_t link=0;
 // ---- style (0.66.72) ----
 css::Sheet sheet;
 uint32_t pal[256];uint16_t npal=1;                       // colors used by the page; index 0 is "the default"
 uint8_t fg=0,bg=0,blockbg=0,align=0;                     // the text color, the word background, the line fill, the alignment now
 int8_t css_bold=-1,css_italic=-1,css_under=-1,css_mono=-1,css_size=-1;   // -1: as the tag says
 int hide=0;                                              // inside display:none
 int last_bgset=-1;int8_t css_nolist=0,css_tt=0;                            // list-style:none, text-transform
 static constexpr uint32_t max_boxes=6000;
 Box boxes[max_boxes];uint32_t nbox=0;
 int ul_indent=-1;                                        // the list/quote indent the style asks for (-1: the usual)
 bool has_page_bg=false;uint32_t page_bg=0;
 static constexpr int stack_max=96;
 struct Elem{css::Node node;uint8_t tag,sv_fg,sv_bg,sv_blockbg,sv_align;int8_t sv_bold,sv_italic,sv_under,sv_mono,sv_size,sv_nolist,sv_tt;bool hid,blk,box;};
 Elem stack[stack_max];css::Node nodes[stack_max];int sp=0;
 // <img>: where the picture is and how big the page says it is (0: not said; pct: a percentage of the width).
 // The Browser tells how far each picture is: slot[i].state 0 not known, 1 loaded (natural size sw x sh), 2 failed.
 static constexpr uint32_t max_imgs=48;
 struct ImgRef{char src[512];uint16_t w,h;bool wpct;};
 struct ImgSlot{uint8_t state;uint16_t sw,sh;};
 ImgRef imgs[max_imgs];ImgSlot slot[max_imgs];uint32_t nimg=0;
 static constexpr int max_sheet_links=6;
 char sheet_link[max_sheet_links][512];uint32_t nsheet_link=0;   // <link rel=stylesheet href=...> found on the page
 uint8_t color_index(uint32_t rgb){
  for(uint32_t i=1;i<npal;++i)if(pal[i]==rgb)return uint8_t(i);
  if(npal>=255)return 0;
  pal[npal]=rgb;return uint8_t(npal++);
 }
 int pre=0;
 bool pending_space=false,in_word=false;
 uint32_t word_start=0;
 uint8_t word_size=0,word_flags=0,word_fg=0,word_bg=0;uint16_t word_link=0;
 struct Open{uint8_t tag;uint16_t number;bool ordered;};   // lists, quotes, dd: for INDENT/OUTDENT
 Open open[64];int depth=0;
 bool row_has_cell=false,dd_open=false,pre_first=false;
 int th=0;

 uint8_t look_size()const{
  if(css_size>=0)return uint8_t(css_size);
  if(heading){static const uint8_t h[7]={3,6,5,4,3,2,1};return h[heading];}
  if(mono||css_mono==1)return 2;                                      // 11 pt monospace sits well with 12 pt text
  int s=body_size+(big?1:0)-(small?1:0);if(s<0)s=0;return uint8_t(s);
 }
 uint8_t look_flags()const{
  uint8_t f=0;
  if(bold||heading||th)f|=F_BOLD;if(italic)f|=F_ITALIC;if(under)f|=F_UNDER;if(mono||pre)f|=F_MONO;if(gray)f|=F_GRAY;
  if(link)f|=F_LINK|F_UNDER;
  if(css_bold==1)f|=F_BOLD;else if(css_bold==0)f&=uint8_t(~F_BOLD);
  if(css_italic==1)f|=F_ITALIC;else if(css_italic==0)f&=uint8_t(~F_ITALIC);
  if(css_under==1)f|=F_UNDER;else if(css_under==0)f&=uint8_t(~F_UNDER);
  if(css_mono==1)f|=F_MONO;else if(css_mono==0&&!pre)f&=uint8_t(~F_MONO);
  return f;
 }
 bool room(uint32_t bytes){if(used+bytes+1>=pool_size||count+4>=max_items){truncated=true;return false;}return true;}
 Item& add(Kind k){Item& it=items[count++];it={uint8_t(k),look_size(),look_flags(),0,link,0,0,0};return it;}
 void add_state(Kind k,uint8_t v){end_word();if(count+1<max_items){Item& it=add(k);it.extra=v;}}
 Item* last(){return count?&items[count-1]:nullptr;}
 void end_word(){
  if(!in_word)return;
  in_word=false;
  const uint32_t len=used-word_start;
  if(!len)return;
  pool[used++]=0;
  Item& it=items[count++];it={K_WORD,word_size,word_flags,word_fg,word_link,word_bg,word_start,len};
 }
 void put_char(char c){
  if(truncated||hide)return;
  if(css_tt&&c>=32){if(css_tt==1&&c>='a'&&c<='z')c=char(c-32);else if(css_tt==2&&c>='A'&&c<='Z')c=char(c+32);else if(css_tt==3&&!in_word&&c>='a'&&c<='z')c=char(c-32);}
  if(!pre&&space(c)){end_word();if(count&&(items[count-1].kind==K_WORD||items[count-1].kind==K_BULLET||items[count-1].kind==K_CELL))pending_space=items[count-1].kind==K_WORD;return;}
  const uint8_t s=look_size(),f=look_flags();
  if(in_word&&(s!=word_size||f!=word_flags||link!=word_link||fg!=word_fg||bg!=word_bg))end_word();
  if(!in_word){
   if(!room(64))return;
   if(pending_space){pending_space=false;Item& sp=add(K_SPACE);sp.size=items[count-2].size;sp.flags=items[count-2].flags&~(F_LINK|F_UNDER);
    if(items[count-2].link&&link==items[count-2].link){sp.link=link;sp.flags=items[count-2].flags;}else sp.link=0;
    sp.pad=items[count-2].pad;sp.extra=items[count-2].kind==K_WORD&&items[count-2].extra==bg?bg:0;}
   in_word=true;word_start=used;word_size=s;word_flags=f;word_link=link;word_fg=fg;word_bg=bg;
  }
  if(used+2>=pool_size){truncated=true;return;}
  pool[used++]=c;
 }
 void put_text(const char* s){while(*s)put_char(*s++);}
 void put_cp(uint32_t cp){char one[2];put_text(ascii_for(cp,one));}
 // Block structure
 void brk(Kind k){
  end_word();pending_space=false;
  if(truncated||count+2>=max_items)return;
  if(k==K_NEWLINE){add(K_NEWLINE);return;}
  // the last item that is not an indent change
  uint32_t at=count;while(at&&(items[at-1].kind==K_INDENT||items[at-1].kind==K_OUTDENT||items[at-1].kind==K_BGSET||items[at-1].kind==K_ALIGN))--at;
  if(!at)return;                                        // nothing yet: no break or gap at the top
  Item* l=&items[at-1];
  if(k==K_GAP){
   if(l->kind==K_GAP)return;
   if(l->kind==K_BREAK){l->kind=K_GAP;return;}
   add(K_GAP);return;
  }
  if(l->kind==K_BREAK||l->kind==K_GAP)return;
  add(K_BREAK);
 }
 void indent(uint8_t tag,uint16_t px,bool ordered=false,uint16_t start=1){
  end_word();pending_space=false;
  if(depth>=64||count+2>=max_items){++depth;return;}
  open[depth++]={tag,start,ordered};
  Item& it=add(K_INDENT);it.extra=px;
 }
 void outdent(uint8_t tag){
  // close back to the most recent `tag` (closing anything opened inside it)
  end_word();pending_space=false;
  int k=depth-1;while(k>=0&&(k>=64||open[k].tag!=tag))--k;
  if(k<0)return;
  while(depth>k){--depth;if(depth<64&&count+1<max_items)add(K_OUTDENT);}
 }
 int list_level()const{int n=0;for(int i=0;i<depth&&i<64;++i)if(open[i].tag==T_UL||open[i].tag==T_OL)++n;return n;}

 // ---- tags ----
 enum Tag:uint8_t{T_OTHER,T_P,T_BR,T_H,T_B,T_I,T_U,T_CODE,T_PRE,T_A,T_UL,T_OL,T_LI,T_DL,T_DT,T_DD,T_BLOCKQUOTE,T_DIV,
  T_HR,T_TABLE,T_TR,T_TD,T_TH,T_IMG,T_TITLE,T_SKIP,T_HEAD,T_SMALL,T_BIG,T_INPUT,T_BUTTON,T_SUB,T_CAPTION,T_S};
 static Tag tag_of(const char* n,uint32_t len,int& level){
  level=0;
  auto is=[&](const char* s){uint32_t i=0;while(i<len&&s[i]&&s[i]==n[i])++i;return i==len&&!s[i];};
  if(len==2&&n[0]=='h'&&n[1]>='1'&&n[1]<='6'){level=n[1]-'0';return T_H;}
  if(is("p"))return T_P;if(is("br"))return T_BR;
  if(is("b")||is("strong"))return T_B;
  if(is("i")||is("em")||is("cite")||is("var")||is("dfn")||is("address"))return T_I;
  if(is("u")||is("ins"))return T_U;
  if(is("s")||is("strike")||is("del"))return T_S;
  if(is("code")||is("tt")||is("kbd")||is("samp"))return T_CODE;
  if(is("pre")||is("listing")||is("xmp")||is("plaintext"))return T_PRE;
  if(is("a"))return T_A;if(is("ul")||is("menu")||is("dir"))return T_UL;if(is("ol"))return T_OL;if(is("li"))return T_LI;
  if(is("dl"))return T_DL;if(is("dt"))return T_DT;if(is("dd"))return T_DD;if(is("blockquote"))return T_BLOCKQUOTE;
  if(is("div")||is("section")||is("article")||is("header")||is("footer")||is("nav")||is("main")||is("aside")||is("figure")||
     is("figcaption")||is("form")||is("center")||is("fieldset")||is("legend")||is("details")||is("summary")||is("hgroup")||
     is("tbody")||is("thead")||is("tfoot")||is("noscript")||is("label")||is("body")||is("html")||is("frameset"))return T_DIV;
  if(is("hr"))return T_HR;if(is("table"))return T_TABLE;if(is("tr"))return T_TR;if(is("td"))return T_TD;if(is("th"))return T_TH;
  if(is("caption"))return T_CAPTION;
  if(is("img"))return T_IMG;if(is("title"))return T_TITLE;if(is("head"))return T_HEAD;
  if(is("small"))return T_SMALL;if(is("big"))return T_BIG;if(is("sub")||is("sup"))return T_SUB;
  if(is("input"))return T_INPUT;if(is("button"))return T_BUTTON;
  if(is("script")||is("style")||is("template")||is("svg")||is("math")||is("select")||is("textarea")||is("iframe")||
     is("object")||is("canvas")||is("noembed")||is("noframes")||is("audio")||is("video")||is("map"))return T_SKIP;
  return T_OTHER;
 }
 static uint8_t dec(uint8_t& v){if(v)--v;return v;}

 // Reads one attribute value of the tag text [a,b) into out (entities decoded). False if absent.
 static bool attribute(const char* a,const char* b,const char* name,char* out,uint32_t cap){
  const char* p=a;
  while(p<b&&!space(*p)&&*p!='>'&&*p!='/')++p;            // the tag name
  while(p<b){
   while(p<b&&(space(*p)||*p=='/'))++p;
   const char* n=p;while(p<b&&!space(*p)&&*p!='='&&*p!='>'&&*p!='/')++p;
   const uint32_t nl=uint32_t(p-n);
   while(p<b&&space(*p))++p;
   const char* v=nullptr;uint32_t vl=0;
   if(p<b&&*p=='='){
    ++p;while(p<b&&space(*p))++p;
    if(p<b&&(*p=='"'||*p=='\'')){const char q=*p++;v=p;while(p<b&&*p!=q)++p;vl=uint32_t(p-v);if(p<b)++p;}
    else{v=p;while(p<b&&!space(*p)&&*p!='>')++p;vl=uint32_t(p-v);}
   }
   if(!nl){if(p<b)++p;continue;}
   uint32_t i=0;while(i<nl&&name[i]&&lower(n[i])==name[i])++i;
   if(i==nl&&!name[i]){
    uint32_t o=0;
    for(uint32_t k=0;k<vl&&o+1<cap;++k){
     if(v[k]=='&'){uint32_t cp=0,used=0;if(decode_entity(v+k,vl-k,cp,used)){char one[2];const char* t=ascii_for(cp,one);while(*t&&o+1<cap)out[o++]=*t++;k+=used-1;continue;}}
     char c=v[k];if(c=='\n'||c=='\r'||c=='\t')continue;out[o++]=c;
    }
    while(o&&out[o-1]==' ')--o;
    uint32_t s=0;while(s<o&&out[s]==' ')++s;
    for(uint32_t k=s;k<o;++k)out[k-s]=out[k];
    out[o-s]=0;return true;
   }
  }
  return false;
 }
 // &name; &#123; &#x7b; at s: the code point and how many bytes it took.
 static bool decode_entity(const char* s,uint32_t n,uint32_t& cp,uint32_t& took){
  if(n<3||s[0]!='&')return false;
  uint32_t i=1;
  if(s[1]=='#'){
   i=2;uint32_t v=0,digits=0;const bool hex=i<n&&(s[i]=='x'||s[i]=='X');if(hex)++i;
   while(i<n&&digits<8){const char c=s[i];int d=c>='0'&&c<='9'?c-'0':hex&&c>='a'&&c<='f'?c-'a'+10:hex&&c>='A'&&c<='F'?c-'A'+10:-1;if(d<0)break;v=v*(hex?16:10)+uint32_t(d);++i;++digits;}
   if(!digits)return false;
   if(i<n&&s[i]==';')++i;
   if(v==0||v>0x10ffff)v='?';
   if(v>=0x80&&v<0xa0){static const uint16_t w1252[32]={0x20ac,0,0x201a,0x192,0x201e,0x2026,0x2020,0x2021,0x2c6,0x2030,0x160,0x2039,0x152,0,0x17d,0,0,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x2dc,0x2122,0x161,0x203a,0x153,0,0x17e,0x178};v=w1252[v-0x80]?w1252[v-0x80]:'?';}
   cp=v;took=i;return true;
  }
  while(i<n&&i<12&&((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')))++i;
  uint32_t v=entity(s+1,i-1);
  if(v){if(i<n&&s[i]==';')++i;cp=v;took=i;return true;}
  if(i<n&&s[i]==';')return false;                       // a complete name we do not know
  if(i>=4)for(uint32_t l=i-2;l>=2;--l){v=entity(s+1,l);if(v){cp=v;took=1+l;return true;}}   // "&copy2": an old-style name with no ";"
  return false;
 }
 // One UTF-8 character at s (falling back to Latin-1 for a byte that is not valid UTF-8).
 static uint32_t utf8(const char* s,uint32_t n,uint32_t& took){
  const uint8_t c=uint8_t(s[0]);took=1;
  if(c<0x80)return c;
  int len=c>=0xf0&&c<0xf8?4:c>=0xe0?3:c>=0xc2&&c<0xe0?2:0;
  if(!len||uint32_t(len)>n)return c;
  uint32_t v=c&(len==2?0x1f:len==3?0x0f:0x07);
  for(int k=1;k<len;++k){const uint8_t d=uint8_t(s[k]);if((d&0xc0)!=0x80)return c;v=(v<<6)|(d&0x3f);}
  took=uint32_t(len);return v;
 }

 void reset(){
  count=0;used=1;pool[0]=0;links=0;title[0]=0;truncated=false;
  bold=italic=under=mono=gray=heading=small=big=0;link=0;pre=0;pending_space=in_word=false;depth=0;row_has_cell=dd_open=pre_first=false;th=0;
  sheet.clear();npal=1;pal[0]=0;fg=bg=blockbg=align=0;css_bold=css_italic=css_under=css_mono=css_size=-1;hide=0;has_page_bg=false;page_bg=0;sp=0;nsheet_link=0;nimg=0;for(uint32_t i=0;i<max_imgs;++i)slot[i]={0,0,0};nbox=0;css_nolist=css_tt=0;ul_indent=-1;
 }
 void text(const char* s,uint32_t n){
  if(hide)return;
  for(uint32_t i=0;i<n&&!truncated;){
   if(s[i]=='&'){uint32_t cp,took;if(decode_entity(s+i,n-i,cp,took)){put_cp(cp);i+=took;continue;}put_char('&');++i;continue;}
   if(pre&&s[i]=='\r'){++i;continue;}
   if(pre&&s[i]=='\n'){
    if(pre_first){pre_first=false;++i;continue;}
    end_word();if(count+1<max_items)add(K_NEWLINE);++i;continue;
   }
   if(pre&&s[i]=='\t'){end_word();for(int k=0;k<4;++k)put_char(' ');++i;continue;}
   pre_first=false;
   uint32_t took;const uint32_t cp=utf8(s+i,n-i,took);
   if(cp<32&&!space(char(cp))){}                          // control characters are not shown
   else if(cp<0x80)put_char(char(cp));else put_cp(cp);
   i+=took;
  }
 }
 static const char* find_ci(const char* p,const char* end,const char* needle){
  for(;p<end;++p){uint32_t k=0;while(needle[k]&&p+k<end&&lower(p[k])==needle[k])++k;if(!needle[k])return p;}
  return end;
 }

 // Reads a whole HTML page.
 void parse(const char* s,uint32_t n,const char* extra_css=nullptr,uint32_t extra_n=0){
  reset();
  if(extra_css&&extra_n)sheet.add_text(extra_css,extra_n);
  const char* p=s;const char* end=s+n;
  bool in_head=false;
  while(p<end&&!truncated){
   if(*p!='<'){
    const char* q=p;while(q<end&&*q!='<')++q;
    if(!in_head)text(p,uint32_t(q-p));
    p=q;continue;
   }
   // a tag, comment or declaration
   if(end-p>=4&&p[1]=='!'&&p[2]=='-'&&p[3]=='-'){const char* q=find_ci(p+4,end,"-->");p=q<end?q+3:end;continue;}
   if(end-p>=2&&(p[1]=='!'||p[1]=='?')){while(p<end&&*p!='>')++p;if(p<end)++p;continue;}
   const bool closing=end-p>=2&&p[1]=='/';
   const char* name=p+(closing?2:1);
   if(name>=end||!((*name>='a'&&*name<='z')||(*name>='A'&&*name<='Z'))){
    if(!in_head)put_char('<');                          // a lone "<" is text
    ++p;continue;
   }
   const char* q=name;char tn[16];uint32_t tl=0;
   while(q<end&&((*q>='a'&&*q<='z')||(*q>='A'&&*q<='Z')||(*q>='0'&&*q<='9')||*q=='-')){if(tl<15)tn[tl++]=lower(*q);++q;}
   // the end of the tag, skipping > inside quoted attribute values
   const char* attrs=name;const char* r=q;char quote=0;
   while(r<end){if(quote){if(*r==quote)quote=0;}else if(*r=='"'||*r=='\''){if(r>q&&(r[-1]=='='||space(r[-1])))quote=*r;}else if(*r=='>')break;++r;}
   const char* tag_end=r;p=r<end?r+1:end;
   const bool self_closing=tag_end>attrs&&tag_end[-1]=='/';
   int level=0;const Tag t=tag_of(tn,tl,level);
   if(!closing&&tl==4&&css::is(tn,4,"link")){          // <link rel="stylesheet" href="...">: the Browser fetches it and parses the page again with it
    char rel[40],href[512],media[40];
    if(attribute(attrs,tag_end,"rel",rel,sizeof rel)&&attribute(attrs,tag_end,"href",href,sizeof href)&&href[0]){
     bool sheet_rel=false;for(uint32_t i=0;rel[i];++i)if(css::starts(rel+i,40,"stylesheet")){sheet_rel=true;break;}
     const bool print=attribute(attrs,tag_end,"media",media,sizeof media)&&css::starts(media,sizeof media,"print");
     if(sheet_rel&&!print&&nsheet_link<uint32_t(max_sheet_links)){uint32_t k=0;while(href[k]&&k+1<sizeof sheet_link[0]){sheet_link[nsheet_link][k]=href[k];++k;}sheet_link[nsheet_link][k]=0;++nsheet_link;}
    }
    continue;
   }
   if(!closing&&tl==5&&css::is(tn,5,"style")&&!self_closing){   // <style>: read the rules (unless it is only for printing)
    const char* e=find_ci(p,end,"</style");
    char media[40];const bool print=attribute(attrs,tag_end,"media",media,sizeof media)&&css::starts(media,sizeof media,"print");
    if(!print)sheet.add_text(p,uint32_t(e-p));
    p=e<end?e:end;while(p<end&&*p!='>')++p;if(p<end)++p;
    continue;
   }
   if(t==T_HEAD){in_head=!closing;continue;}
   if(t==T_DIV&&tl==4&&tn[0]=='b'&&tn[1]=='o'){in_head=false;}   // <body>
   if(t==T_TITLE&&!closing){
    const char* e=find_ci(p,end,"</title");
    uint32_t o=0;bool sp=false;
    for(const char* c=p;c<e&&o+2<sizeof title;){
     if(*c=='&'){uint32_t cp,took;if(decode_entity(c,uint32_t(e-c),cp,took)){if(sp&&o+2<sizeof title){title[o++]=' ';sp=false;}char one[2];const char* a=ascii_for(cp,one);while(*a&&o+2<sizeof title)title[o++]=*a++;c+=took;continue;}}
     if(space(*c)){if(o)sp=true;++c;continue;}
     if(sp){title[o++]=' ';sp=false;}
     uint32_t took;const uint32_t cp=utf8(c,uint32_t(e-c),took);char one[2];const char* a=ascii_for(cp,one);while(*a&&o+2<sizeof title)title[o++]=*a++;c+=took;
    }
    title[o]=0;
    p=e<end?e:end;while(p<end&&*p!='>')++p;if(p<end)++p;
    continue;
   }
   if(t==T_SKIP&&!closing&&!self_closing){
    char close[20]="</";uint32_t k=2;for(uint32_t i=0;i<tl;++i)close[k++]=tn[i];close[k]=0;
    const char* e=find_ci(p,end,close);
    p=e<end?e:end;while(p<end&&*p!='>')++p;if(p<end)++p;
    continue;
   }
   if(in_head&&t!=T_DIV)continue;
   if(in_head)in_head=false;                            // content outside an explicit body
   if(closing){
    int f=sp-1;const uint32_t h=css::hash(tn,tl,true);while(f>=0&&stack[f].node.tag!=h)--f;
    if(!hide)element(t,level,true,self_closing,attrs,tag_end);
    if(f>=0)pop_to(f);
   }else open_element(t,level,tn,tl,self_closing,attrs,tag_end);
  }
  end_word();
  while(depth>0){--depth;if(count+1<max_items)add(K_OUTDENT);}
  trim();
 }
 // No breaks or gaps at the very end (they would only add empty space).
 void trim(){
  while(count&&(items[count-1].kind==K_BGSET||items[count-1].kind==K_ALIGN))--count;
  uint32_t k=count;
  while(k&&(items[k-1].kind==K_BREAK||items[k-1].kind==K_GAP||items[k-1].kind==K_OUTDENT)){
   if(items[k-1].kind==K_OUTDENT){
    // keep the OUTDENTs, drop the breaks before them
    uint32_t j=k-1;while(j&&items[j-1].kind==K_OUTDENT)--j;
    if(j&&(items[j-1].kind==K_BREAK||items[j-1].kind==K_GAP)){for(uint32_t m=j-1;m+1<count;++m)items[m]=items[m+1];--count;k=count;continue;}
    break;
   }
   --k;count=k;
  }
 }

 // ---- style: the stack of open elements and what each one changed (0.66.72) ----
 static bool is_block(uint8_t t){
  switch(t){case T_P:case T_H:case T_DIV:case T_UL:case T_OL:case T_LI:case T_DL:case T_DT:case T_DD:case T_BLOCKQUOTE:case T_PRE:case T_TR:case T_CAPTION:return true;default:return false;}
 }
 void restore(const Elem& e){
  fg=e.sv_fg;bg=e.sv_bg;css_bold=e.sv_bold;css_italic=e.sv_italic;css_under=e.sv_under;css_mono=e.sv_mono;css_size=e.sv_size;css_nolist=e.sv_nolist;css_tt=e.sv_tt;
  if(e.hid&&hide)--hide;
  if(!hide){
   if(e.blk)brk(K_BREAK);
   if(e.box){brk(K_BREAK);add_state(K_BOXEND,0);}
   if(blockbg!=e.sv_blockbg){blockbg=e.sv_blockbg;add_state(K_BGSET,blockbg);}
   if(align!=e.sv_align){align=e.sv_align;add_state(K_ALIGN,align);}
  }else{blockbg=e.sv_blockbg;align=e.sv_align;}
 }
 void pop_to(int idx){while(sp>idx&&sp>0){--sp;restore(stack[sp]);}}
 // Elements whose end tag may be left out are closed when the next one of their kind starts.
 void implicit_close(Tag t){
  auto find=[&](Tag a,Tag b,Tag stop1,Tag stop2){for(int i=sp-1;i>=0;--i){const uint8_t g=stack[i].tag;if(g==a||g==b)return i;if(g==stop1||g==stop2)return -1;}return -1;};
  int f=-1;
  if(t==T_LI)f=find(T_LI,T_LI,T_UL,T_OL);
  else if(t==T_TD||t==T_TH)f=find(T_TD,T_TH,T_TR,T_TABLE);
  else if(t==T_TR)f=find(T_TR,T_TR,T_TABLE,T_TABLE);
  else if(t==T_DT||t==T_DD)f=find(T_DT,T_DD,T_DL,T_DL);
  if(f<0&&(is_block(t)||t==T_TABLE)){   // a block closes an open paragraph (looking through inline elements only)
   for(int i=sp-1;i>=0;--i){const uint8_t g=stack[i].tag;if(g==T_P){f=i;break;}if(is_block(g)||g==T_TABLE||g==T_TD||g==T_TH)break;}
  }
  if(f>=0)pop_to(f);
 }
 static uint8_t nearest_size(int32_t pt10){
  static const int16_t pts[8]={80,100,110,120,140,180,240,360};
  uint8_t best=0;int32_t bd=1<<30;
  for(uint8_t i=0;i<8;++i){int32_t d=pt10-pts[i];if(d<0)d=-d;if(d<bd){bd=d;best=i;}}
  return best;
 }
 static bool void_name(const char* n,uint32_t l){
  return css::is(n,l,"meta")||css::is(n,l,"area")||css::is(n,l,"base")||css::is(n,l,"col")||css::is(n,l,"embed")||css::is(n,l,"param")||css::is(n,l,"source")||css::is(n,l,"track")||css::is(n,l,"wbr");
 }
 void open_element(Tag t,int level,const char* tn,uint32_t tl,bool self_closing,const char* attrs,const char* tag_end){
  if(self_closing||t==T_BR||t==T_HR||t==T_IMG||t==T_INPUT||void_name(tn,tl)){if(!hide)element(t,level,false,self_closing,attrs,tag_end);return;}
  implicit_close(t);
  Elem* e=nullptr;
  if(sp<stack_max){
   e=&stack[sp];nodes[sp]=css::Node();++sp;
   e->node=css::Node();e->node.tag=css::hash(tn,tl,true);e->tag=uint8_t(t);
   e->sv_fg=fg;e->sv_bg=bg;e->sv_blockbg=blockbg;e->sv_align=align;e->sv_bold=css_bold;e->sv_italic=css_italic;e->sv_under=css_under;e->sv_mono=css_mono;e->sv_size=int8_t(css_size);e->sv_nolist=css_nolist;e->sv_tt=css_tt;
   e->hid=false;e->blk=false;e->box=false;
   char idv[64];if(attribute(attrs,tag_end,"id",idv,sizeof idv)&&idv[0])e->node.id=css::hash(idv,uint32_t(css_len(idv)),false);
   char cl[256];
   if(attribute(attrs,tag_end,"class",cl,sizeof cl)){
    for(uint32_t i=0;cl[i]&&e->node.ncls<6;){
     while(cl[i]==' ')++i;uint32_t a=i;while(cl[i]&&cl[i]!=' ')++i;
     if(i>a)e->node.cls[e->node.ncls++]=css::hash(cl+a,i-a,false);
    }
   }
   nodes[sp-1]=e->node;
  }
  // what the style says: old attributes first, then the sheet's rules by specificity, then style=""
  css::Props m;
  const bool body_like=css::is(tn,tl,"body")||css::is(tn,tl,"html");
  { char v[48];uint32_t c;bool tr;
    if(attribute(attrs,tag_end,"bgcolor",v,sizeof v)&&css::color(v,uint32_t(css_len(v)),c,tr)&&!tr){m.bg=c;m.mask|=css::Props::BG;}
    if(body_like&&attribute(attrs,tag_end,"text",v,sizeof v)&&css::color(v,uint32_t(css_len(v)),c,tr)&&!tr){m.fg=c;m.mask|=css::Props::FG;}
    if(css::is(tn,tl,"font")){
     if(attribute(attrs,tag_end,"color",v,sizeof v)&&css::color(v,uint32_t(css_len(v)),c,tr)&&!tr){m.fg=c;m.mask|=css::Props::FG;}
     if(attribute(attrs,tag_end,"size",v,sizeof v)&&v[0]>='1'&&v[0]<='7'){static const int16_t fp[8]={0,80,100,120,140,180,240,360};m.size_pt10=fp[v[0]-'0'];m.size_mul=0;m.mask|=css::Props::SIZE;}
    }
    if(attribute(attrs,tag_end,"align",v,sizeof v)){
     if(css::is(v,uint32_t(css_len(v)),"center")){m.align=1;m.mask|=css::Props::ALIGN;}
     else if(css::is(v,uint32_t(css_len(v)),"right")){m.align=2;m.mask|=css::Props::ALIGN;}
     else if(css::is(v,uint32_t(css_len(v)),"left")){m.align=0;m.mask|=css::Props::ALIGN;}
    }
    if(css::is(tn,tl,"center")){m.align=1;m.mask|=css::Props::ALIGN;}
  }
  css::Props ip,ii;
  { char st[1024];if(attribute(attrs,tag_end,"style",st,sizeof st))css::declarations(st,uint32_t(css_len(st)),ip,ii);}
  struct Hit{uint16_t spec,order;uint32_t idx;};Hit hits[48];uint32_t nh=0;
  if(e&&sheet.n){
   for(uint32_t r=0;r<sheet.n&&nh<48;++r){
    const css::Rule& R=sheet.rules[r];
    if(css::matches(R,nodes,sp-1)){
     Hit h{R.spec,R.order,r};uint32_t k=nh++;
     while(k&&(hits[k-1].spec>h.spec||(hits[k-1].spec==h.spec&&hits[k-1].order>h.order))){hits[k]=hits[k-1];--k;}
     hits[k]=h;
    }
   }
  }
  // order of strength: ordinary rules, style="", !important rules, style="" with !important
  { uint32_t k=0;
    for(;k<nh&&hits[k].spec<1000;++k)m.merge(sheet.rules[hits[k].idx].p);
    m.merge(ip);
    for(;k<nh;++k)m.merge(sheet.rules[hits[k].idx].p);
    m.merge(ii);
  }
  if(m.mask&css::Props::DISPLAY&&m.display==1){if(e){e->hid=true;if(!hide&&is_block(t)){brk(K_BREAK);e->blk=true;}}++hide;}
  if(hide)return;
  ul_indent=-1;
  if(t==T_UL||t==T_OL||t==T_BLOCKQUOTE||t==T_DD){if(m.box.set&(css::BoxP::PL|css::BoxP::ML))ul_indent=0;}   // the style gives the indent
  element(t,level,false,self_closing,attrs,tag_end);
  ul_indent=-1;
  if(m.mask&css::Props::LISTNONE)css_nolist=m.list_none;
  if(m.mask&css::Props::TRANSFORM)css_tt=m.transform;
  if(m.mask&css::Props::FG)fg=color_index(m.fg);
  if(m.mask&css::Props::BG&&!m.bg_none){
   if(body_like){has_page_bg=true;page_bg=m.bg;}
   else{
    const uint8_t ci=color_index(m.bg);
    if(is_block(t)&&t!=T_TABLE){if(blockbg!=ci){blockbg=ci;add_state(K_BGSET,ci);last_bgset=int(count)-1;}}else bg=ci;
   }
  }
  if(m.mask&css::Props::BOLD)css_bold=m.bold;
  if(m.mask&css::Props::ITALIC)css_italic=m.italic;
  if(m.mask&css::Props::UNDER)css_under=m.under;
  if(m.mask&css::Props::MONO)css_mono=m.mono;
  if(m.mask&css::Props::SIZE){
   static const int16_t pts[8]={80,100,110,120,140,180,240,360};
   const int32_t cur=pts[look_size()];
   css_size=int8_t(nearest_size(m.size_mul>0?cur*m.size_mul/1000:m.size_pt10));
  }
  if(m.mask&css::Props::ALIGN&&(is_block(t)||t==T_TD||t==T_TH)&&align!=uint8_t(m.align)){align=uint8_t(m.align);add_state(K_ALIGN,align);}
  if(m.mask&css::Props::DISPLAY&&m.display==2&&!is_block(t)&&e){brk(K_BREAK);e->blk=true;}
  if(e&&(is_block(t)||body_like)&&m.box.set&&nbox<max_boxes&&count+3<max_items){
   const css::BoxP& b=m.box;Box x{};
   x.ml=b.ml;x.mr=b.mr;x.mt=b.mt;x.mb=b.mb;x.pl=b.pl;x.pr=b.pr;x.pt=b.pt;x.pb=b.pb;
   // the old rule: a block's own padding is inside its fill; an unmarked left padding on a list is already its indent
   if(b.set&css::BoxP::W){x.w=b.w;x.flags|=BX_HAS_W;if(b.w_pct)x.flags|=BX_W_PCT;}
   if(b.set&css::BoxP::MAXW){x.maxw=b.maxw;x.flags|=BX_HAS_MAXW;if(b.maxw_pct)x.flags|=BX_MAXW_PCT;}
   if(b.set&css::BoxP::AUTO_L)x.flags|=BX_AUTO_L;
   if(b.set&css::BoxP::AUTO_R)x.flags|=BX_AUTO_R;
   x.bt=b.bt;x.bb=b.bb;x.bl=b.bl;x.br=b.br;
   { const uint16_t hh=b.h>b.minh?b.h:b.minh;if(hh){x.h=hh;x.flags|=BX_HAS_H;} }
   x.flt=b.flt==1?1:0;
   x.bc=color_index((b.set&css::BoxP::BCOLOR)?b.bcolor:0x888888);
   if(m.mask&css::Props::BG&&!m.bg_none&&!body_like){x.bg=blockbg;if(x.bg)x.flags|=BX_HAS_BG;}
   const bool any=x.ml||x.mr||x.mt||x.mb||x.pl||x.pr||x.pt||x.pb||x.bt||x.bb||x.bl||x.br||x.flt||(x.flags&(BX_HAS_W|BX_HAS_MAXW|BX_HAS_H|BX_AUTO_L|BX_AUTO_R));
   if(any){boxes[nbox]=x;e->box=true;
    // the block's own fill is carried by the box (so its padding is filled too); the plain fill item comes off again
    if((x.flags&BX_HAS_BG)&&last_bgset==int(count)-1)--count;
    brk(K_BREAK);add_state(K_BOX,0);items[count-1].extra=uint16_t(nbox);++nbox;}
  }
 }
 static uint32_t css_len(const char* s){uint32_t n=0;while(s[n])++n;return n;}
 void element(Tag t,int level,bool closing,bool self_closing,const char* attrs,const char* tag_end){
  switch(t){
   case T_P:brk(K_GAP);break;
   case T_BR:if(!closing){end_word();pending_space=false;if(count+1<max_items)add(K_NEWLINE);}break;
   case T_H:brk(K_GAP);heading=closing?0:uint8_t(level);break;
   case T_B:if(closing)dec(bold);else ++bold;break;
   case T_I:if(closing)dec(italic);else ++italic;break;
   case T_U:if(closing)dec(under);else ++under;break;
   case T_S:if(closing)dec(gray);else ++gray;break;
   case T_CODE:if(closing)dec(mono);else ++mono;break;
   case T_SMALL:case T_SUB:if(closing)dec(small);else ++small;break;
   case T_BIG:if(closing)dec(big);else ++big;break;
   case T_PRE:brk(K_GAP);if(closing){if(pre)--pre;}else{++pre;pre_first=true;}break;
   case T_A:
    if(closing){end_word();link=0;break;}
    { char href[2048];
      if(attribute(attrs,tag_end,"href",href,sizeof href)&&href[0]&&links<max_links){
       uint32_t l=0;while(href[l])++l;
       if(room(l+1)){end_word();link_text[links]=used;for(uint32_t i=0;i<=l;++i)pool[used++]=href[i];++links;link=uint16_t(links);}
      }else{end_word();link=0;}
    }
    break;
   case T_UL:case T_OL:
    if(closing){brk(list_level()<=1?K_GAP:K_BREAK);outdent(t==T_UL?T_UL:T_OL);break;}
    brk(list_level()==0?K_GAP:K_BREAK);
    { char st[16];uint16_t start=1;if(t==T_OL&&attribute(attrs,tag_end,"start",st,sizeof st)){int v=0;for(char* c=st;*c>='0'&&*c<='9';++c)v=v*10+(*c-'0');if(v>0&&v<60000)start=uint16_t(v);}
      indent(uint8_t(t),uint16_t(ul_indent>=0?ul_indent:28),t==T_OL,start);}
    break;
   case T_LI:{
    if(closing){brk(K_BREAK);break;}
    brk(K_BREAK);
    int k=depth-1;while(k>=0&&(k>=64||(open[k].tag!=T_UL&&open[k].tag!=T_OL)))--k;
    if(count+1>=max_items)break;
    if(css_nolist)break;
    if(k>=0&&open[k].ordered){
     char num[12];uint32_t v=open[k].number++,nn=0;char tmp[8];do{tmp[nn++]=char('0'+v%10);v/=10;}while(v&&nn<7);
     uint32_t o=0;while(nn)num[o++]=tmp[--nn];num[o++]='.';num[o]=0;
     if(!room(o+1))break;
     Item& b=add(K_BULLET);b.flags=F_BULLET;b.text=used;b.len=o;for(uint32_t i=0;i<=o;++i)pool[used++]=num[i];b.link=0;
    }else{Item& b=add(K_BULLET);b.flags=F_BULLET;b.extra=uint16_t(list_level());b.link=0;b.size=body_size;}
    break;}
   case T_DL:brk(K_GAP);if(closing){if(dd_open){outdent(T_DD);dd_open=false;}}break;
   case T_DT:if(closing)break;if(dd_open){outdent(T_DD);dd_open=false;}brk(K_BREAK);break;
   case T_DD:
    if(closing){brk(K_BREAK);if(dd_open){outdent(T_DD);dd_open=false;}break;}
    brk(K_BREAK);if(dd_open)outdent(T_DD);indent(T_DD,uint16_t(ul_indent>=0?ul_indent:32));dd_open=true;break;
   case T_BLOCKQUOTE:brk(K_GAP);if(closing)outdent(T_BLOCKQUOTE);else indent(T_BLOCKQUOTE,uint16_t(ul_indent>=0?ul_indent:32));break;
   case T_DIV:brk(K_BREAK);break;
   case T_HR:brk(K_BREAK);end_word();if(count+1<max_items)add(K_HR);break;
   case T_TABLE:brk(K_GAP);row_has_cell=false;break;
   case T_CAPTION:brk(K_BREAK);break;
   case T_TR:brk(K_BREAK);row_has_cell=false;break;
   case T_TD:case T_TH:
    if(closing){if(t==T_TH&&th)--th;break;}
    end_word();pending_space=false;
    if(row_has_cell&&count+1<max_items)add(K_CELL);
    row_has_cell=true;if(t==T_TH)++th;
    break;
   case T_IMG:{
    char alt[200];
    uint32_t img_at=0;bool is_pic=false;
    if(!closing&&nimg<max_imgs&&room(8)){
     char src[512];
     if(attribute(attrs,tag_end,"src",src,sizeof src)&&src[0]){
      end_word();
      ImgRef& r=imgs[nimg];uint32_t k=0;while(src[k]&&k+1<sizeof r.src){r.src[k]=src[k];++k;}r.src[k]=0;
      r.w=0;r.h=0;r.wpct=false;
      char num[16];
      if(attribute(attrs,tag_end,"width",num,sizeof num)){uint32_t v=0;const char* q=num;while(*q==' ')++q;while(*q>='0'&&*q<='9'&&v<20000){v=v*10+uint32_t(*q-'0');++q;}r.w=uint16_t(v);r.wpct=*q=='%';}
      if(attribute(attrs,tag_end,"height",num,sizeof num)){uint32_t v=0;const char* q=num;while(*q==' ')++q;while(*q>='0'&&*q<='9'&&v<20000){v=v*10+uint32_t(*q-'0');++q;}if(*q!='%')r.h=uint16_t(v);}
      img_at=count;Item& im=add(K_IMG);im.extra=uint16_t(nimg);im.len=0;++nimg;is_pic=true;
     }
    }
    if(attribute(attrs,tag_end,"alt",alt,sizeof alt)&&alt[0]){++gray;put_char('[');put_text(alt);put_char(']');end_word();--gray;}
    else if(link){++gray;put_text("[image]");end_word();--gray;}
    if(is_pic)items[img_at].len=count-img_at-1;
    break;}
   case T_INPUT:{
    char ty[24],val[120];
    if(attribute(attrs,tag_end,"type",ty,sizeof ty)&&(ty[0]=='s'||ty[0]=='S'||ty[0]=='b'||ty[0]=='B')&&attribute(attrs,tag_end,"value",val,sizeof val)&&val[0]){
     ++gray;put_char('[');put_text(val);put_char(']');end_word();--gray;}
    break;}
   case T_BUTTON:if(closing){put_char(']');end_word();dec(gray);}else{++gray;put_char('[');}break;
   default:break;
  }
  (void)self_closing;
 }
 // A plain text file: shown as written, in the monospace font.
 void plain(const char* s,uint32_t n){
  reset();pre=1;
  text(s,n);end_word();pre=0;
  while(count&&items[count-1].kind==K_NEWLINE)--count;  // no empty lines at the end
 }
 const char* link_address(uint16_t id)const{return id&&id<=links?pool+link_text[id-1]:"";}
};

// ---- laying out --------------------------------------------------------------------------------
struct Frag{int32_t x;uint32_t text;uint16_t len;uint8_t size,flags;uint16_t link;uint16_t width;uint8_t fg,bg;uint16_t height;};   // F_IMG: text is the picture, width x height its size on the page   // fg, bg: colors, indexes into Doc::pal (0: the default)
struct Line{int32_t y;uint16_t h,base;uint32_t first,count;bool rule;int32_t indent;uint8_t bg,align;int16_t fl,fr;uint8_t bar,barw;int16_t barx;uint8_t barr;};   // bg: the fill behind the line, from fl to fr; bar: a vertical bar (a left border) at barx
constexpr int margin=16;

// Measure provides: int width(uint8_t size,uint8_t flags,const char* s,uint32_t n);
//                   int ascent(uint8_t size,uint8_t flags); int descent(uint8_t size,uint8_t flags);
struct Layout{
 static constexpr uint32_t max_frags=200000,max_lines=60000;
 Frag frags[max_frags];uint32_t nfrag=0;
 Line lines[max_lines];uint32_t nline=0,nmain=0;   // lines[nmain..nline) belong to floated boxes (they overlap the others in y)
 int32_t height=0;int width=0;bool truncated=false;

 template<class M> void run(const Doc& d,int w,M& m){
  width=w;nfrag=0;nline=0;nmain=0;truncated=false;
  const int body_line=line_height(m,body_size,0);
  int indent[66];int depth=0;indent[0]=margin;
  int y=8,x=margin;uint8_t cur_bg=0,cur_align=0;
  int box_l=0,box_r=0,bg_l=0,bg_r=w;uint8_t cur_bar=0,cur_barw=0,cur_barr=0;int cur_barx=0;
  struct BoxSave{int idx,dl,dr,fl,fr;uint8_t bg;int bg_l,bg_r;uint8_t bar,barw;int barx;uint8_t barr;int content_top,start_y,mr;bool flt;};
  BoxSave bstack[32];int nb=0;
  // a box floated to the left: the text after it runs beside it until fl_bottom; its own lines are moved to the end when done
  int fl_w=0,fl_bottom=0,float_depth=0;uint32_t fr_lo[8],fr_hi[8];int nfr=0;
  uint32_t line_first=0;bool rule=false;
  int max_asc=0,max_desc=0;bool gap_pending=false;
  int right=w-margin;
  auto base0=[&](){return indent[depth<65?depth:65]+box_l;};
  auto line_start=[&](){return base0()+((y<fl_bottom&&!float_depth)?fl_w:0);};
  auto finish=[&](bool force){
   const uint32_t n=nfrag-line_first;
   if(!n&&!force&&!rule)return;
   if(nline>=max_lines){truncated=true;nfrag=line_first;return;}
   Line& L=lines[nline++];
   if(gap_pending&&nline>1)y+=body_line/2;
   gap_pending=false;
   int h,base;
   if(rule){h=18;base=9;}
   else if(!n){h=body_line;base=m.ascent(body_size,0)+(body_line-m.ascent(body_size,0)-m.descent(body_size,0))/2;}
   else{const int lead=(max_asc+max_desc)/4;h=max_asc+max_desc+lead;base=lead/2+max_asc;}
   L={y,uint16_t(h),uint16_t(base),line_first,n,rule,line_start(),cur_bg,cur_align,int16_t(bg_l),int16_t(bg_r),cur_bar,cur_barw,int16_t(cur_barx),cur_barr};
   if(!rule&&n&&cur_align){      // centered or right-aligned text: move the line over
    int mx=0;for(uint32_t k=line_first;k<nfrag;++k){const int ex=frags[k].x+frags[k].width;if(ex>mx)mx=ex;}
    const int room=right-mx;
    if(room>0){const int shift=cur_align==1?room/2:room;for(uint32_t k=line_first;k<nfrag;++k)frags[k].x+=shift;}
   }
   y+=h;line_first=nfrag;rule=false;max_asc=max_desc=0;x=line_start();
  };
  auto place=[&](const Item& it,const char* s,uint32_t len,int fw,int32_t at){
   if(nfrag>=max_frags){truncated=true;return;}
   const int a=m.ascent(it.size,it.flags),dsc=m.descent(it.size,it.flags);if(a>max_asc)max_asc=a;if(dsc>max_desc)max_desc=dsc;
   frags[nfrag++]={at,uint32_t(s-d.pool),uint16_t(len),it.size,it.flags,it.link,uint16_t(fw>65535?65535:fw),it.kind==K_BULLET?uint8_t(0):it.pad,it.kind==K_BULLET?uint8_t(0):uint8_t(it.extra),0};
  };
  for(uint32_t i=0;i<d.count&&!truncated;){
   const Item& it=d.items[i];
   switch(it.kind){
    case K_WORD:{
     // a group of WORDs with no SPACE between them must stay together
     uint32_t j=i;int gw=0;
     while(j<d.count&&d.items[j].kind==K_WORD){gw+=m.width(d.items[j].size,d.items[j].flags,d.pool+d.items[j].text,d.items[j].len);++j;}
     const bool any=nfrag>line_first;
     if(any&&x+gw>right)finish(false);
     for(uint32_t k=i;k<j;++k){
      const Item& wd=d.items[k];const char* s=d.pool+wd.text;uint32_t len=wd.len;
      int ww=m.width(wd.size,wd.flags,s,len);
      if(x+ww<=right){place(wd,s,len,ww,x);x+=ww;continue;}
      // too wide for a whole line: split by characters
      while(len&&!truncated){
       uint32_t fit=0;int fw=0;
       while(fit<len){const int cw=m.width(wd.size,wd.flags,s+fit,1);if(x+fw+cw>right&&(fit||nfrag>line_first))break;fw+=cw;++fit;}
       if(!fit){finish(false);continue;}
       place(wd,s,fit,fw,x);x+=fw;s+=fit;len-=fit;
       if(len)finish(false);
      }
     }
     i=j;continue;}
    case K_SPACE:{
     const int sw=m.width(it.size,it.flags,"   ",1);
     if(nfrag>line_first&&x+sw<right){
      // an underlined space inside a link is drawn so the underline is unbroken
      if(it.link&&(it.flags&F_UNDER))place(it,d.pool,0,sw,x);
      x+=sw;
     }
     break;}
    case K_CELL:if(nfrag>line_first)x+=24;break;
    case K_BREAK:finish(false);break;
    case K_NEWLINE:finish(true);break;
    case K_GAP:finish(false);gap_pending=true;break;
    case K_INDENT:finish(false);if(depth<65){++depth;indent[depth]=indent[depth-1]+it.extra;if(indent[depth]+box_l>right-120)indent[depth]=indent[depth-1];}else ++depth;x=line_start();break;
    case K_OUTDENT:finish(false);if(depth)--depth;x=line_start();break;
    case K_BULLET:{
     finish(false);
     const int bx=line_start()-(it.len?m.width(body_size,0,d.pool+it.text,it.len)+6:14);
     place(it,d.pool+it.text,it.len,it.len?m.width(body_size,0,d.pool+it.text,it.len):8,bx<4?4:bx);
     x=line_start();
     break;}
    case K_HR:finish(false);rule=true;finish(true);break;
    case K_BGSET:finish(false);cur_bg=uint8_t(it.extra);bg_l=box_l;bg_r=w-box_r;break;
    case K_IMG:{
     const Doc::ImgRef& r=d.imgs[it.extra<Doc::max_imgs?it.extra:0];const Doc::ImgSlot& sl=d.slot[it.extra<Doc::max_imgs?it.extra:0];
     const int avail=right-line_start();
     int dw=r.w,dh=r.h;if(r.wpct)dw=int(int64_t(avail)*dw/100);
     int iw=0,ih=0;bool show=false;
     if(sl.state==1&&sl.sw>0&&sl.sh>0){
      if(dw&&dh){iw=dw;ih=dh;}
      else if(dw){iw=dw;ih=int(int64_t(sl.sh)*dw/sl.sw);}
      else if(dh){ih=dh;iw=int(int64_t(sl.sw)*dh/sl.sh);}
      else{iw=sl.sw;ih=sl.sh;}
      show=true;
     }else if(sl.state!=2&&dw>0&&dh>0){iw=dw;ih=dh;show=true;}      // a space is kept for it while it comes
     if(show&&iw>0&&ih>0){
      if(iw>avail){ih=int(int64_t(ih)*avail/(iw?iw:1));iw=avail;}
      if(iw<1)iw=1;if(ih<1)ih=1;if(ih>6000)ih=6000;
      uint32_t j=i+1;const uint32_t stop=i+1+it.len<d.count?i+1+it.len:d.count;
      if(j<stop&&d.items[j].kind==K_SPACE){const int sw=m.width(d.items[j].size,d.items[j].flags,"   ",1);if(nfrag>line_first&&x+sw<right)x+=sw;++j;}
      if(nfrag>line_first&&x+iw>right)finish(false);
      if(nfrag>=max_frags){truncated=true;break;}
      if(ih>max_asc)max_asc=ih;if(max_desc<3)max_desc=3;
      frags[nfrag++]={x,it.extra,0,it.size,uint8_t(F_IMG|(it.link?F_LINK:0)),it.link,uint16_t(iw),0,0,uint16_t(ih)};
      x+=iw;
      i=stop;continue;
     }
     break;}
    case K_ALIGN:finish(false);cur_align=uint8_t(it.extra);break;
    case K_BOX:{
     finish(false);
     if(nb>=32||it.extra>=d.nbox)break;
     const Box& b=d.boxes[it.extra];
     const bool is_float=b.flt&&!float_depth&&nb<31&&nfr<8;
     const int start_y=y;
     if(is_float&&y<fl_bottom)y=fl_bottom;   // one float at a time: a second goes below
     const int avail=right-base0();
     const int chrome=b.pl+b.pr+b.bl+b.br;
     int ml=b.ml<0?0:b.ml,mr=b.mr<0?0:b.mr,cw;
     if(b.flags&BX_HAS_W)cw=(b.flags&BX_W_PCT)?avail*b.w/100:b.w;else cw=is_float?(avail-chrome)/3:avail-ml-mr-chrome;
     if(b.flags&BX_HAS_MAXW){const int mw=(b.flags&BX_MAXW_PCT)?avail*b.maxw/100:b.maxw;if(cw>mw)cw=mw;}
     if(cw>avail-chrome)cw=avail-chrome;
     if(cw<40)cw=avail-chrome<40?avail-chrome:40;
     if(cw<1)cw=1;
     const int rest=avail-cw-chrome;
     if((b.flags&BX_AUTO_L)&&(b.flags&BX_AUTO_R)){ml=rest>0?rest/2:0;mr=rest>0?rest-ml:0;}
     else if(b.flags&BX_AUTO_L){ml=rest-mr;if(ml<0)ml=0;}
     else if(b.flags&BX_AUTO_R){mr=rest-ml;if(mr<0)mr=0;}
     const int left0=base0();
     const int fill_l=left0+ml,content_l=fill_l+b.bl+b.pl,content_r=content_l+cw;
     const int fill_r=content_r+b.pr+b.br;
     const int dl=content_l-left0;int dr=right-content_r;if(dr<0)dr=0;
     bstack[nb]={int(it.extra),dl,dr,fill_l,fill_r,cur_bg,bg_l,bg_r,cur_bar,cur_barw,cur_barx,cur_barr,0,start_y,mr,is_float};++nb;
     if(is_float){++float_depth;fr_lo[nfr]=nline;}
     auto bar_line=[&](int h,uint8_t color){if(h<=0||nline>=max_lines)return;Line& L=lines[nline++];L={y,uint16_t(h),0,nfrag,0,false,left0+dl,color,0,int16_t(fill_l),int16_t(fill_r),0,0,0,0};y+=h;line_first=nfrag;};
     y+=b.mt;
     if(b.bt)bar_line(b.bt,b.bc);
     // the box's own fill and left border apply from here on, padding included
     if(b.flags&BX_HAS_BG){cur_bg=b.bg;bg_l=fill_l;bg_r=fill_r;}
     if(b.bl||b.br){cur_bar=b.bc;cur_barw=uint8_t(b.bl);cur_barr=b.br;cur_barx=fill_l;}
     box_l+=dl;box_r+=dr;right=w-margin-box_r;
     if(b.pt>0){
      if((cur_bg||cur_barw||cur_barr)&&nline<max_lines){Line& L=lines[nline++];L={y,uint16_t(b.pt),0,nfrag,0,false,line_start(),cur_bg,0,int16_t(bg_l),int16_t(bg_r),cur_bar,cur_barw,int16_t(cur_barx),cur_barr};y+=b.pt;line_first=nfrag;}
      else y+=b.pt;
     }
     if(b.bt||b.pt>0||is_float)gap_pending=false;
     bstack[nb-1].content_top=y;
     x=line_start();
     break;}
    case K_BOXEND:{
     finish(false);
     if(!nb)break;
     const BoxSave& sv=bstack[nb-1];const Box& b=d.boxes[sv.idx];
     if((b.flags&BX_HAS_H)&&y-sv.content_top<b.h){       // a box is at least as tall as it was told to be
      const int fill=b.h-(y-sv.content_top);
      if((cur_bg||cur_barw||cur_barr)&&nline<max_lines){Line& L=lines[nline++];L={y,uint16_t(fill),0,nfrag,0,false,line_start(),cur_bg,0,int16_t(bg_l),int16_t(bg_r),cur_bar,cur_barw,int16_t(cur_barx),cur_barr};line_first=nfrag;}
      y+=fill;
     }
     if(b.pb>0){
      if((cur_bg||cur_barw||cur_barr)&&nline<max_lines){Line& L=lines[nline++];L={y,uint16_t(b.pb),0,nfrag,0,false,line_start(),cur_bg,0,int16_t(bg_l),int16_t(bg_r),cur_bar,cur_barw,int16_t(cur_barx),cur_barr};y+=b.pb;line_first=nfrag;}
      else y+=b.pb;
     }
     if(b.bb&&nline<max_lines){Line& L=lines[nline++];L={y,uint16_t(b.bb),0,nfrag,0,false,line_start(),b.bc,0,int16_t(sv.fl),int16_t(sv.fr),0,0,0,0};y+=b.bb;line_first=nfrag;}
     y+=b.mb;
     box_l-=sv.dl;box_r-=sv.dr;right=w-margin-box_r;
     cur_bg=sv.bg;bg_l=sv.bg_l;bg_r=sv.bg_r;cur_bar=sv.bar;cur_barw=sv.barw;cur_barx=sv.barx;cur_barr=sv.barr;
     if(sv.flt){
      fr_hi[nfr]=nline;++nfr;--float_depth;
      fl_bottom=y;                       // the text beside it stops here
      y=sv.start_y;gap_pending=false;
      --nb;
      fl_w=sv.fr+sv.mr-base0();if(fl_w<0)fl_w=0;
      x=line_start();
      break;
     }
     --nb;x=line_start();
     break;}
   }
   ++i;
  }
  finish(false);
  if(fl_bottom>y)y=fl_bottom;
  height=y+16;
  // the lines of floated boxes go to the end, so the others stay in order from top to bottom
  { uint32_t end=nline,gone=0;
    auto rev=[&](uint32_t a,uint32_t b2){while(a+1<b2){--b2;Line t=lines[a];lines[a]=lines[b2];lines[b2]=t;++a;}};
    for(int r=0;r<nfr;++r){
     const uint32_t a=fr_lo[r]-gone,b2=fr_hi[r]-gone;
     if(a>=b2||b2>end)continue;
     rev(a,b2);rev(b2,end);rev(a,end);
     gone+=b2-a;end-=b2-a;
    }
    nmain=end;
  }
 }
 template<class M> static int line_height(M& m,uint8_t size,uint8_t flags){const int a=m.ascent(size,flags),dd=m.descent(size,flags);return a+dd+(a+dd)/4;}
 // The first line at or below y (lines are in order).
 uint32_t line_at(int32_t y)const{
  uint32_t lo=0,hi=nmain;
  while(lo<hi){const uint32_t mid=(lo+hi)/2;if(lines[mid].y+lines[mid].h<=y)lo=mid+1;else hi=mid;}
  return lo;
 }
 // The link under (x,y) in page coordinates, or 0.
 uint16_t link_at(int32_t x,int32_t y)const{
  for(uint32_t fl=nmain;fl<nline;++fl){const Line& F=lines[fl];if(y<F.y||y>=F.y+F.h)continue;for(uint32_t k=F.first;k<F.first+F.count;++k){const Frag& f=frags[k];if(f.link&&x>=f.x&&x<f.x+f.width)return f.link;}}
  const uint32_t l=line_at(y);if(l>=nmain||y<lines[l].y)return 0;
  const Line& L=lines[l];
  for(uint32_t k=L.first;k<L.first+L.count;++k){const Frag& f=frags[k];if(f.link&&x>=f.x&&x<f.x+f.width)return f.link;}
  return 0;
 }
};

// ---- addresses ----------------------------------------------------------------------------------
// Resolves `href` against the page address `base` (an absolute http:// address) into out.
// Returns false for addresses the browser cannot follow (mailto:, javascript:, ...); then out
// holds the reason's scheme.
inline bool resolve(const char* base,const char* href,char* out,uint32_t cap){
 auto copy=[&](uint32_t& o,const char* s,uint32_t n){for(uint32_t i=0;i<n&&s[i]&&o+1<cap;++i)out[o++]=s[i];out[o]=0;};
 auto len=[](const char* s){uint32_t n=0;while(s[n])++n;return n;};
 while(*href==' ')++href;
 uint32_t o=0;out[0]=0;
 // a scheme?
 uint32_t k=0;while(href[k]&&((href[k]>='a'&&href[k]<='z')||(href[k]>='A'&&href[k]<='Z')||(k&&(href[k]=='+'||href[k]=='-'||href[k]=='.'||(href[k]>='0'&&href[k]<='9')))))++k;
 if(k&&href[k]==':'){
  char scheme[16];uint32_t n=0;for(uint32_t i=0;i<k&&n<15;++i)scheme[n++]=lower(href[i]);scheme[n]=0;
  const bool web=(n==4&&scheme[0]=='h'&&scheme[1]=='t'&&scheme[2]=='t'&&scheme[3]=='p')||(n==5&&scheme[0]=='h'&&scheme[1]=='t'&&scheme[2]=='t'&&scheme[3]=='p'&&scheme[4]=='s');
  if(!web&&!(n==1)){copy(o,scheme,n);return false;}     // n==1: a drive letter such as C:
  copy(o,href,len(href));return true;
 }
 // the base's parts: scheme://host[:port] and path (no query)
 const char* b=base;const char* host_start=b;
 for(const char* q=b;*q;++q)if(q[0]==':'&&q[1]=='/'&&q[2]=='/'){host_start=q+3;break;}
 const char* path_start=host_start;while(*path_start&&*path_start!='/'&&*path_start!='?'&&*path_start!='#')++path_start;
 const uint32_t origin=uint32_t(path_start-b);
 if(href[0]=='/'&&href[1]=='/'){                         // //host/path: the base's scheme
  uint32_t sl=uint32_t(host_start-b);if(sl>=2)sl-=2;copy(o,b,sl);copy(o,href,len(href));return true;
 }
 if(href[0]=='#'||!href[0]){                             // the same page
  uint32_t e=0;while(b[e]&&b[e]!='#')++e;copy(o,b,e);copy(o,href,len(href));return true;
 }
 char path[2048];uint32_t pl=0;
 if(href[0]=='/'){for(uint32_t i=0;href[i]&&href[i]!='?'&&href[i]!='#'&&pl+1<sizeof path;++i)path[pl++]=href[i];}
 else if(href[0]=='?'){
  for(const char* q=path_start;*q&&*q!='?'&&*q!='#'&&pl+1<sizeof path;++q)path[pl++]=*q;
  if(!pl)path[pl++]='/';
 }else{
  // the base's directory, then href's path
  const char* q=path_start;const char* last_slash=nullptr;
  for(const char* r=q;*r&&*r!='?'&&*r!='#';++r)if(*r=='/')last_slash=r;
  if(last_slash)for(const char* r=q;r<=last_slash&&pl+1<sizeof path;++r)path[pl++]=*r;
  else path[pl++]='/';
  for(uint32_t i=0;href[i]&&href[i]!='?'&&href[i]!='#'&&pl+1<sizeof path;++i)path[pl++]=href[i];
 }
 path[pl]=0;
 // remove "." and ".." segments
 uint32_t seg_at[256],seg_len[256];uint32_t segs=0;bool trailing=false;
 for(uint32_t i=0;i<pl;){
  uint32_t j=i+1;while(j<pl&&path[j]!='/')++j;          // the segment path[i+1..j)
  const uint32_t sl=j-i-1;const char* seg=path+i+1;
  trailing=false;
  if(sl==1&&seg[0]=='.')trailing=true;
  else if(sl==2&&seg[0]=='.'&&seg[1]=='.'){if(segs)--segs;trailing=true;}
  else if(sl||j<pl){if(segs<256){seg_at[segs]=i+1;seg_len[segs]=sl;++segs;}}
  else trailing=true;                                   // the path ends with "/"
  i=j;
 }
 copy(o,b,origin);
 for(uint32_t i=0;i<segs;++i){copy(o,"/",1);copy(o,path+seg_at[i],seg_len[i]);}
 if(!segs||trailing)copy(o,"/",1);
 // the query and fragment from href
 const char* rest=href;while(*rest&&*rest!='?'&&*rest!='#')++rest;
 copy(o,rest,len(rest));
 return true;
}

} // namespace html
#pragma GCC diagnostic pop
