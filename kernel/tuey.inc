// TUEY 64: native word processor window.
#ifndef WS_PROGRAM   // 0.66.14: this file is also compiled into the Wordsmith program (apps/user/wordsmith_app.cpp), which supplies these names itself
#include "recent.inc"   // 0.28.0: the three newest files, for the File menus
#include "search_path.inc"   // 0.28.1: folders searched for a file given by name
#endif
// Editing rules live in include/tuey.hpp (unit-tested on the host). This file
// only adds one more desktop window: painting, input, menus and dialogs.
// Documents are stored through the existing JoeFS `filesystem`; no second
// file system is introduced.
// Phase 2: eleven fonts, eight sizes, bold, italic, underline.
// Text is drawn from assets/fonts/tuey-fonts.bin, embedded by arch/x86_64/logo.S,
// as are the TUEY icons (scripts/make_tuey_icon.py).
#ifndef WS_PROGRAM
extern "C" const uint8_t tuey_fonts_blob[],tuey_fonts_blob_end[],tuey_icon_48[],tuey_icon_16[];
tuey::Fonts tfonts{tuey_fonts_blob};
#else
tuey::Fonts tfonts;
#endif
tuey::Doc tdoc;
#ifndef WS_PROGRAM
#define WS_RICH_PUSH(n)
#define WS_RICH_PULL()
#endif
uint8_t tclip[tuey::max_clip];tuey::Style tclip_attr[tuey::max_clip];uint32_t tclip_len=0,tclip_serial=0;   // TUEY's own copy, with styles
[[maybe_unused]] uint8_t tfile[tuey::max_file];[[maybe_unused]] tuey::Style tstyles[tuey::max_doc];
// The desktop's title-bar control state (kernel/desktop.inc), used to draw TUEY's own frame.
#ifndef WS_PROGRAM
extern int console_control_pressed,control_window;
#endif
// Counting clicks for double and triple clicks: a click counts as the next one
// of a series when it lands within 4 pixels of the last, on the same target,
// within the desktop's double-click time (1.2 s).
struct TuClick{uint64_t at,second;int x,y,key,count;};
int tu_click_count(TuClick& c,int key){
 const uint64_t now=click_time(),second=clock_now();
 const int dx=pointer_x-c.x,dy=pointer_y-c.y;
 const bool next=c.count>0&&c.key==key&&dx>=-4&&dx<=4&&dy>=-4&&dy<=4&&
  folder_elapsed(now,c.at)<folder_interval(double_click_limit_ms)&&second>=c.second&&second-c.second<=2;
 c.count=next?c.count+1:1;c.at=now;c.second=second;c.x=pointer_x;c.y=pointer_y;c.key=key;
 return c.count;
}

#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
enum class TuModal:uint8_t{None,Confirm,Message,Open,Save,Help,Spell};
enum class TuAct:uint8_t{None,New,Open,OpenPath,Close};
struct TuRow{char name[128];bool dir;uint32_t size;};
#endif
struct TuRect{int x,y,w,h;};
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
struct TuState{
 char path[1024],name[128];
 int menu,menu_item,top;
 bool hide_status,hide_ruler,follow,caret,mouse_select,thumb_drag,size_open,font_open;
 // Ruler: the kind of stop a click adds, and a stop being dragged (tab_drag).
 uint8_t tab_kind;bool tab_drag,tab_removing,tab_existing;uint32_t tab_pos;uint8_t tab_drag_kind;int tab_grab;
 tuey::TabSet tab_before;TuClick ruler_click;
 int font_hi,hover_control;
 TuClick text_click,list_click;
 int thumb_grab,button;
 uint64_t caret_at;
 TuModal modal;TuAct pending,then;
 char pending_path[1024];
 char title[48],message[600],note[120];
 // Open / Save As dialog
 char folder[1024],target[1024],dlg_error[200];
 tuey::Field field;
 int sel,list_top;unsigned rows;bool focus_list,replace,fresh_field;
};
TuState tu{};
TuRow tu_rows[1024];

constexpr int tu_ruler=24,tu_menubar=24,tu_toolbar=34,tu_line=22,tu_pad=12,tu_sbw=16,tu_status=24,tu_item_h=26,tu_drop_w=290;
#ifdef WS_PROGRAM
constexpr int tu_menu_count=6;     // File Edit View Format Tools Help: spell check lives in Tools
#else
constexpr int tu_menu_count=5;
#endif
enum {TC_NEW,TC_OPEN,TC_SAVE,TC_SAVEAS,TC_CLOSE,TC_UNDO,TC_CUT,TC_COPY,TC_PASTE,TC_ALL,TC_STATUS,TC_TOP,TC_END,TC_KEYS,TC_ABOUT,
      TC_BOLD,TC_ITALIC,TC_UNDER,TC_FONT,TC_BIGGER,TC_SMALLER,TC_PLAIN,TC_RULER,TC_TAB_LEFT,TC_TAB_CENTER,TC_TAB_RIGHT,TC_TABS_CLEAR,TC_PRINT,TC_RECENT0,TC_RECENT1,TC_RECENT2,TC_REDO,TC_FIND,TC_FINDNEXT,TC_REPLACE,TC_OUTLINE,TC_OUTLINE_DEC,TC_RENUMBER,TC_UNNUMBER,TC_SPELL,TC_SPELL_LIVE,TC_AUTOCORRECT,TC_SPELL_PICK0,TC_SPELL_PICK1,TC_SPELL_PICK2,TC_SPELL_PICK3,TC_SPELL_PICK4,TC_SPELL_IGNORE,TC_SPELL_ADD,TC_PREVIEW};
#ifdef WS_PROGRAM
// 0.66.22: spell check (kernel/spell.inc, included below the dialog helpers)
void sp_start();uint32_t sp_line_bad(uint32_t a,uint32_t b,spell::Span* out,uint32_t cap);void sp_squiggle(int x0,int x1,int y);
void sp_before_type(char c);void sp_begin();void sp_context_items();void sp_ctx_pick(int i);void sp_ctx_ignore();void sp_ctx_add();void tu_message(const char* title,const char* text);
struct SpellState{
 bool live=true,fix=true,loaded=false;
 uint32_t ws=0,we=0,from=0,begun=0;bool wrapped=false;       // the word being shown, where the check goes on from, where it began
 char word[spell::max_word];
 char sug[spell::max_suggest][spell::max_word];uint32_t nsug=0;int sel=0;
 uint32_t checked=0,changed=0;
 bool typing=false;                                          // the last thing done was typing a letter (the word being typed is not marked)
};
SpellState sp;
#endif
bool tu_outline_on=false,tu_outline_dec=false;   // outline mode and style (kept between documents)
inline tuey::outline::Fmt tu_outline_fmt(){return tu_outline_dec?tuey::outline::Fmt::Decimal:tuey::outline::Fmt::Traditional;}
// Printing (kernel/print.inc, included later).
#endif
bool print_busy();bool print_room();
#ifndef MOKI_USERLAND
void print_start();
#ifdef WS_PROGRAM
void print_preview();
#endif
struct TuItem{const char* label;const char* keys;int cmd;};
const TuItem tu_file[]={{"New","Ctrl+N",TC_NEW},{"Open...","Ctrl+O",TC_OPEN},{"Save","Ctrl+S",TC_SAVE},{"Save As...","Ctrl+Shift+S",TC_SAVEAS},{"Print...","Ctrl+P",TC_PRINT},{"Print Preview...","",TC_PREVIEW},{"Close Wordsmith","",TC_CLOSE}};
const TuItem tu_edit[]={{"Undo","Ctrl+Z",TC_UNDO},{"Redo","Ctrl+Y",TC_REDO},{"Cut","Ctrl+X",TC_CUT},{"Copy","Ctrl+C",TC_COPY},{"Paste","Ctrl+V",TC_PASTE},{"Select All","Ctrl+A",TC_ALL},{"Find...","Ctrl+F",TC_FIND},{"Find Next","F3",TC_FINDNEXT},{"Replace...","Ctrl+H",TC_REPLACE}};
const TuItem tu_view[]={{"Ruler","",TC_RULER},{"Status Bar","",TC_STATUS},{"Go to Top","Ctrl+Home",TC_TOP},{"Go to End","Ctrl+End",TC_END}};
const TuItem tu_format[]={{"Bold","Ctrl+B",TC_BOLD},{"Italic","Ctrl+I",TC_ITALIC},{"Underline","Ctrl+U",TC_UNDER},
 {"Font...","",TC_FONT},
 {"Bigger Text","Ctrl+]",TC_BIGGER},{"Smaller Text","Ctrl+[",TC_SMALLER},{"Plain Text","Ctrl+Space",TC_PLAIN},
 {"Left Tab","",TC_TAB_LEFT},{"Center Tab","",TC_TAB_CENTER},{"Right Tab","",TC_TAB_RIGHT},{"Clear All Tabs","",TC_TABS_CLEAR},
 {"Outline Numbering","",TC_OUTLINE},{"Decimal Outline Style","",TC_OUTLINE_DEC},{"Renumber Outline","",TC_RENUMBER},{"Remove Outline Numbers","",TC_UNNUMBER}};
const TuItem tu_tools[]={{"Spelling...","F7",TC_SPELL},{"Check Spelling as I Type","",TC_SPELL_LIVE},{"Autocorrect","",TC_AUTOCORRECT}};
const TuItem tu_help[]={{"Keyboard Shortcuts","",TC_KEYS},{"About Wordsmith","",TC_ABOUT}};
#ifdef WS_PROGRAM
const char* const tu_menu_names[tu_menu_count]={"File","Edit","View","Format","Tools","Help"};
#else
const char* const tu_menu_names[tu_menu_count]={"File","Edit","View","Format","Help"};
#endif
// 0.28.0: the File menu starts with the three most recent documents (kernel/recent.inc).
TuItem tu_file_now[recent::keep+7];char tu_recent_labels[recent::keep][40];
const TuItem* tu_items(int menu,int& count){
 if(menu==0){
  int n=0;const int r=recent_count(recent::WORDSMITH);
  for(int k=0;k<r;++k){recent_label(recent::WORDSMITH,k,tu_recent_labels[k],sizeof tu_recent_labels[k],26);tu_file_now[n++]={tu_recent_labels[k],"",TC_RECENT0+k};}
  for(const TuItem& it:tu_file)tu_file_now[n++]=it;
  count=n;return tu_file_now;
 }
 if(menu==1){count=9;return tu_edit;}
 if(menu==2){count=4;return tu_view;}
 if(menu==3){count=15;return tu_format;}
#ifdef WS_PROGRAM
 if(menu==4){count=3;return tu_tools;}
#endif
 count=2;return tu_help;
}
// Alt+F, E, V, O, H open the menus (O for Format, as in other word processors).
#ifdef WS_PROGRAM
int tu_menu_for_letter(char l){return l=='f'?0:l=='e'?1:l=='v'?2:l=='o'?3:l=='t'?4:l=='h'?5:-1;}
#else
int tu_menu_for_letter(char l){return l=='f'?0:l=='e'?1:l=='v'?2:l=='o'?3:l=='h'?4:-1;}
#endif

#endif
void tu_cat(char* out,unsigned cap,const char* s){append(out,cap,s);}
void tu_cat_num(char* out,unsigned cap,uint64_t v){char n[24];decimal(v,n);append(out,cap,n);}
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
void tu_note(const char* s){copystr(tu.note,s,sizeof tu.note);}

void tu_reset(){
 const bool keep=tu.hide_status,keep_ruler=tu.hide_ruler;const uint8_t keep_kind=tu.tab_kind;
 tu=TuState{};tu.hide_status=keep;tu.hide_ruler=keep_ruler;tu.tab_kind=keep_kind;tu.menu=-1;tu.caret=true;tu.sel=-1;tu.hover_control=-1;
 tdoc.clear();tdoc.set_metrics(tuey::font_metrics(tfonts));copystr(tu.name,"Untitled",sizeof tu.name);
 tu.caret_at=click_time();
}

// ---- geometry ----------------------------------------------------------------
// text_w/text_h: the area text is laid out in, in pixels. rows: lines that fit
// completely from tu.top (set by tu_sync, used by Page Up/Down).
// ---- Find and Replace bar (0.28.2) ------------------------------------------------------
// A bar under the page (not a pop-up, so the page stays visible). focus: 0 the document,
// 1 the Find box, 2 the Replace box. The text and options outlive New and Open.
struct TuFind{bool open,replace_row,match_case;int focus;tuey::Field find,repl;};
TuFind tf{};
constexpr int tu_find_row=34;
int tu_find_height(){return tf.replace_row?2*tu_find_row+4:tu_find_row+4;}
struct TuView{int paper_x,paper_y,paper_w,paper_h,text_x,text_y,text_w,text_h,sb_x,status_y,rows;};
int tu_toolbar_y(const Window& w){return w.y+30+tu_menubar;}
TuView tu_view_of(const Window& w){
 TuView v{};
 v.paper_x=w.x+6;v.paper_y=tu_toolbar_y(w)+tu_toolbar+(tu.hide_ruler?0:tu_ruler)+4;v.paper_w=w.w-12;
 const int bottom=w.y+w.h-6-(tu.hide_status?0:tu_status+4)-(tf.open?tu_find_height()+4:0);
 v.paper_h=bottom-v.paper_y;if(v.paper_h<40)v.paper_h=40;
 v.status_y=w.y+w.h-6-tu_status;
 v.text_x=v.paper_x+tu_pad;v.text_y=v.paper_y+8;
 v.text_w=v.paper_w-tu_sbw-2*tu_pad;if(v.text_w<40)v.text_w=40;
 v.text_h=v.paper_h-16;if(v.text_h<20)v.text_h=20;
 v.sb_x=v.paper_x+v.paper_w-tu_sbw;v.rows=1;
 return v;
}
int tu_title_w(int i){return int(jfs::length(tu_menu_names[i]))*10+24;}
int tu_title_x(const Window& w,int i){int x=w.x+8;for(int k=0;k<i;++k)x+=tu_title_w(k);return x;}
// Bottom edge (document y) of a line.
uint32_t tu_line_bottom(uint32_t line){return tdoc.line_y[line]+tdoc.line_height(line);}
// Smallest top line that still shows all of `line` in h pixels (or `line` itself if it is taller).
int tu_top_showing(uint32_t line,int h){
 uint32_t a=0,b=line;
 const uint32_t bottom=tu_line_bottom(line);
 while(a<b){const uint32_t m=(a+b)/2;if(bottom-tdoc.line_y[m]<=uint32_t(h))b=m;else a=m+1;}
 return int(a);
}
int tu_max_top(int h){return tu_top_showing(tdoc.lines-1,h);}
// Lines fully visible from tu.top (at least one).
int tu_rows_from_top(int h){
 const uint32_t top=uint32_t(tu.top),base=tdoc.line_y[top];
 uint32_t a=top,b=tdoc.lines;   // last fully visible line is in [a,b)
 while(b-a>1){const uint32_t m=(a+b)/2;if(tu_line_bottom(m)-base<=uint32_t(h))a=m;else b=m;}
 return int(a-top)+1;
}
// Bring layout, scroll position and cursor visibility up to date.
TuView tu_sync(){
 const auto& w=windows[tuey_window];
 TuView v=tu_view_of(w);
 tdoc.layout(uint32_t(v.text_w)*tuey::px64);
 if(tu.follow){
  const int cl=int(tdoc.line_of(tdoc.cursor));
  if(cl<tu.top)tu.top=cl;
  else{const int need=tu_top_showing(uint32_t(cl),v.text_h);if(need>tu.top)tu.top=need;}
  tu.follow=false;
 }
 const int max_top=tu_max_top(v.text_h);
 if(tu.top>max_top)tu.top=max_top;
 if(tu.top<0)tu.top=0;
 v.rows=tu_rows_from_top(v.text_h);
 return v;
}
void tu_thumb(const TuView& v,int& y,int& h){
 const uint32_t total=tdoc.height;
 const int max_top=tu_max_top(v.text_h);
 if(total<=uint32_t(v.text_h)||max_top<=0){y=v.paper_y+2;h=v.paper_h-4;return;}
 h=int(uint64_t(v.paper_h)*uint32_t(v.text_h)/total);if(h<24)h=24;if(h>v.paper_h)h=v.paper_h;
 const int range=v.paper_h-h;const uint32_t span=tdoc.line_y[max_top];
 y=v.paper_y+int(uint64_t(range)*tdoc.line_y[tu.top]/(span?span:1));
}
const char* tu_title_text(){
 static char t[200];
 copystr(t,"Wordsmith - ",sizeof t);tu_cat(t,sizeof t,tu.name[0]?tu.name:"Untitled");
 if(tdoc.modified)tu_cat(t,sizeof t," *");
 return t;
}

// ---- toolbar ---------------------------------------------------------------------
// 0.28.3: Undo, Redo, Find and Replace buttons, with their names on them, after the text buttons.
enum {TB_FONT,TB_SIZE,TB_SMALLER,TB_BIGGER,TB_BOLD,TB_ITALIC,TB_UNDER,TB_UNDO,TB_REDO,TB_FIND,TB_REPLACE,TB_COUNT};
constexpr int tu_tool_w[TB_COUNT]={150,76,34,34,34,34,34,52,52,52,84};
constexpr int tu_tool_gap[TB_COUNT]={4,4,4,12,4,4,16,4,16,4,0};
constexpr int tu_size_item=24,tu_font_item=24,tu_font_list_w=200;
TuRect tu_tool_rect(const Window& w,int i){
 int x=w.x+8;for(int k=0;k<i;++k)x+=tu_tool_w[k]+tu_tool_gap[k];
 return {x,tu_toolbar_y(w)+3,tu_tool_w[i],28};
}
bool tu_tool_visible(const Window& w,int i){const TuRect r=tu_tool_rect(w,i);return r.x+r.w<=w.x+w.w-8;}
TuRect tu_size_list(const Window& w){const TuRect b=tu_tool_rect(w,TB_SIZE);return {b.x,b.y+b.h+2,b.w,int(tuey::size_count)*tu_size_item+8};}
TuRect tu_font_list(const Window& w){const TuRect b=tu_tool_rect(w,TB_FONT);return {b.x,b.y+b.h+2,tu_font_list_w,int(tuey::family_count)*tu_font_item+8};}
// The font shown in the toolbar, or -1 when the selection mixes fonts.
int tu_shown_family(){const uint8_t f=tuey::family_of(tdoc.typing);return tdoc.all_styled(tuey::st_family,tuey::with_family(0,f))?int(f):-1;}
// The size shown in the toolbar, or -1 when the selection mixes sizes.
int tu_shown_size(){const uint8_t s=tuey::size_index(tdoc.typing);return tdoc.all_styled(tuey::st_size,s)?int(s):-1;}
bool tu_tool_on(int i){
 if(i==TB_FONT)return tu.font_open;
 if(i==TB_BOLD)return tdoc.all_styled(tuey::st_bold,tuey::st_bold);
 if(i==TB_ITALIC)return tdoc.all_styled(tuey::st_italic,tuey::st_italic);
 if(i==TB_UNDER)return tdoc.all_styled(tuey::st_underline,tuey::st_underline);
 if(i==TB_SIZE)return tu.size_open;
 if(i==TB_FIND)return tf.open&&!tf.replace_row;
 if(i==TB_REPLACE)return tf.open&&tf.replace_row;
 return false;
}

// ---- painting --------------------------------------------------------------------
// Anti-aliased text. Each glyph is 8-bit coverage blended over whatever is already
// drawn, so one routine serves white pages, selections and dark panels.
#endif
TuRect tu_clip{0,0,0x40000000,0x40000000};
void tu_blend(int x,int y,const uint8_t* bits,int gw,int gh,uint32_t rgb){
 const unsigned ir=(rgb>>16)&255,ig=(rgb>>8)&255,ib=rgb&255;
 const unsigned rs=fb->red_mask_shift,gs=fb->green_mask_shift,bs=fb->blue_mask_shift;
 const uint32_t keep=~((255u<<rs)|(255u<<gs)|(255u<<bs));
 int x0=x,y0=y,x1=x+gw,y1=y+gh;
 if(x0<tu_clip.x)x0=tu_clip.x;if(y0<tu_clip.y)y0=tu_clip.y;
 if(x1>tu_clip.x+tu_clip.w)x1=tu_clip.x+tu_clip.w;if(y1>tu_clip.y+tu_clip.h)y1=tu_clip.y+tu_clip.h;
 if(x0<0)x0=0;if(y0<0)y0=0;if(x1>width)x1=width;if(y1>height)y1=height;
 for(int py=y0;py<y1;++py){
  uint32_t* row=buffer+py*width;const uint8_t* g=bits+(py-y)*gw;
  for(int px=x0;px<x1;++px){
   const unsigned a=g[px-x];
   if(!a)continue;
   const uint32_t p=row[px];
   const unsigned r=(ir*a+((p>>rs)&255)*(255-a)+127)/255;
   const unsigned gr=(ig*a+((p>>gs)&255)*(255-a)+127)/255;
   const unsigned bl=(ib*a+((p>>bs)&255)*(255-a)+127)/255;
   row[px]=(p&keep)|(r<<rs)|(gr<<gs)|(bl<<bs);
  }
 }
}
void tu_glyph(int x,int y,unsigned code,uint32_t rgb){
 if(code<32||code>126)code='?';
 tu_blend(x,y,tuey_font[code-32],10,20,rgb);
}
// Blend one pixel of colour rgb with coverage a (0..255) into the canvas, inside tu_clip.
void tu_mix(int x,int y,uint32_t rgb,unsigned a){
 if(!a||x<tu_clip.x||y<tu_clip.y||x>=tu_clip.x+tu_clip.w||y>=tu_clip.y+tu_clip.h||x<0||y<0||x>=width||y>=height)return;
 const unsigned rs=fb->red_mask_shift,gs=fb->green_mask_shift,bs=fb->blue_mask_shift;
 const uint32_t keep=~((255u<<rs)|(255u<<gs)|(255u<<bs));
 uint32_t& p=buffer[y*width+x];
 const unsigned r=(((rgb>>16)&255)*a+((p>>rs)&255)*(255-a)+127)/255;
 const unsigned g=(((rgb>>8)&255)*a+((p>>gs)&255)*(255-a)+127)/255;
 const unsigned b=((rgb&255)*a+((p>>bs)&255)*(255-a)+127)/255;
 p=(p&keep)|(r<<rs)|(g<<gs)|(b<<bs);
}
// One character of document text with its baseline at `base` (4-bit coverage glyphs).
void tu_rich_glyph(int x,int base,tuey::Style st,uint8_t c,uint32_t rgb){
 const tuey::Glyph g=tfonts.glyph(st,c);
 if(!g.bits)return;
 const int gx=x+g.x,gy=base+g.y;
 int y0=gy,y1=gy+g.h;
 if(y0<tu_clip.y)y0=tu_clip.y;
 if(y1>tu_clip.y+tu_clip.h)y1=tu_clip.y+tu_clip.h;
 for(int py=y0;py<y1;++py)for(int px=0;px<g.w;++px)tu_mix(gx+px,py,rgb,g.coverage(px,py-gy)*17);
}
// Text in a document font; returns the width drawn in pixels. Stops before max_w
// (adding "..." when it has to cut) when max_w > 0.
int tu_text_width(tuey::Style st,const char* s){uint32_t x=0;for(;*s;++s)x+=tfonts.glyph(st,uint8_t(*s)).advance;return int((x+32)/tuey::px64);}
int tu_text(int x,int base,tuey::Style st,const char* s,uint32_t rgb,int max_w=0){
 const uint32_t dots=3*tfonts.glyph(st,'.').advance;
 const bool cut=max_w>0&&tu_text_width(st,s)>max_w;
 uint32_t xx=0;
 for(;*s;++s){
  const uint32_t adv=tfonts.glyph(st,uint8_t(*s)).advance;
  if(cut&&int((xx+adv+dots)/tuey::px64)>max_w)break;
  tu_rich_glyph(x+int((xx+32)/tuey::px64),base,st,uint8_t(*s),rgb);xx+=adv;
 }
 if(cut)for(int k=0;k<3;++k){tu_rich_glyph(x+int((xx+32)/tuey::px64),base,st,'.',rgb);xx+=tfonts.glyph(st,'.').advance;}
 return int((xx+32)/tuey::px64);
}
void tu_clip_box(int x,int y,int w,int h,uint32_t rgb){
 int x1=x+w,y1=y+h;
 if(x<tu_clip.x)x=tu_clip.x;if(y<tu_clip.y)y=tu_clip.y;
 if(x1>tu_clip.x+tu_clip.w)x1=tu_clip.x+tu_clip.w;if(y1>tu_clip.y+tu_clip.h)y1=tu_clip.y+tu_clip.h;
 if(x1>x&&y1>y)box(x,y,x1-x,y1-y,rgb);
}
void tu_label(int x,int y,const char* s,uint32_t rgb=0xe9eef2,int limit=10000,int right=-1){
 if(right<0||right>width)right=width;
 for(int n=0;*s&&n<limit;++s,++n,x+=10){
  if(x+10>right)break;
  if(*s!=' ')tu_glyph(x,y,uint8_t(*s),rgb);
 }
}
[[maybe_unused]] void tu_multiline(int x,int y,const char* s,int right,int bottom){
 const int start=x;
 for(;*s&&y+20<=bottom;++s){
  if(*s=='\n'){x=start;y+=24;continue;}
  if(x+10>right){x=start;y+=24;}
  if(y+20>bottom)break;
  if(*s!=' ')tu_glyph(x,y,uint8_t(*s),0xe9eef2);
  x+=10;
 }
}
void tu_button(int x,int y,int w,const char* s,bool hot=false){
 if(press_button(x,y,w,30)){press_face(x,y,w,30);tu_label(x+10,y+7,s,0xffffff,(w-12)/10);return;}   // 0.27.0: held down: pressed in
 box(x,y,w,30,hot?0x466e83:0x354452);
 tu_label(x+8,y+5,s,0xffffff,(w-12)/10);
}
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
bool tu_caret_active(){
 return focus==tuey_window&&tu.modal==TuModal::None&&tu.menu<0&&!tu.size_open&&!tu.font_open&&!(tf.open&&tf.focus);
}
// Screen x of document position pos on `line` (pixels; x units are 1/64 pixel).
int tu_x_of(const TuView& v,uint32_t line,uint32_t pos){return v.text_x+int((tdoc.col_in_line(line,pos)+32)/tuey::px64);}
TuRect tu_text_clip(const TuView& v){return {v.paper_x,v.paper_y+2,v.paper_w-tu_sbw,v.paper_h-4};}
// Paint one visual line whose top is at screen y. Everything is clipped to the paper.
void tu_paint_line(const TuView& v,uint32_t line,int y){
 const TuRect saved=tu_clip;tu_clip=tu_text_clip(v);
 const int lh=int(tdoc.line_height(line)),base=y+tdoc.line_asc[line];
 tu_clip_box(v.paper_x,y,v.paper_w-tu_sbw,lh,0xffffff);
 const uint32_t ink=0x1b1f23;
 const uint32_t s=tdoc.line_start[line],e=line+1<tdoc.lines?tdoc.line_start[line+1]:tdoc.len;
 const bool sel=tdoc.has_selection();const uint32_t lo=tdoc.lo(),hi=tdoc.hi();
 uint32_t x=0;
#ifdef WS_PROGRAM
 spell::Span bad[24];const uint32_t nbad=sp_line_bad(s,e,bad,24);uint32_t bi=0;int sq0=-1;
#endif
 for(uint32_t i=s;i<e;++i){
  const uint8_t c=tdoc.text[i];const tuey::Style st=tdoc.attr[i];
  const int px=v.text_x+int((x+32)/tuey::px64);
  if(c=='\n'){if(sel&&i>=lo&&i<hi)tu_clip_box(px,y,8,lh,0xa9cde9);break;}
  const uint32_t w=tdoc.advance_at(i,x);
  const int nx=v.text_x+int((x+w+32)/tuey::px64);
  if(sel&&i>=lo&&i<hi)tu_clip_box(px,y,nx-px,lh,0xa9cde9);
  if(c!=' '&&c!='\t')tu_rich_glyph(px,base,st,c,ink);
  if(st&tuey::st_underline)tu_clip_box(px,base+tfonts.underline_offset(st),nx-px,tfonts.underline_thickness(st),ink);
#ifdef WS_PROGRAM
  while(bi<nbad&&bad[bi].e<=i)++bi;
  if(bi<nbad&&i>=bad[bi].s){
   if(sq0<0)sq0=px;
   if(i+1>=bad[bi].e||i+1>=e){sp_squiggle(sq0,nx,base+tfonts.underline_offset(st)+tfonts.underline_thickness(st)+1);sq0=-1;++bi;}
  }
#endif
  x+=w;
 }
 if(tu.caret&&tu_caret_active()&&line==tdoc.line_of(tdoc.cursor)){
  // The caret is as tall as the text it would type, standing on the line's baseline.
  const tuey::Style st=tdoc.typing;
  int top=base-tfonts.ascent(st),h=tfonts.ascent(st)+tfonts.descent(st);
  if(top<y){h-=y-top;top=y;}if(top+h>y+lh)h=y+lh-top;
  tu_clip_box(tu_x_of(v,line,tdoc.cursor),top,2,h,0x000000);
 }
 tu_clip=saved;
}
// Paint the visible lines from tu.top down to the bottom of the paper.
void tu_paint_text(const TuView& v){
 const uint32_t base=tdoc.line_y[tu.top];
 for(uint32_t line=uint32_t(tu.top);line<tdoc.lines;++line){
  const int y=v.text_y+int(tdoc.line_y[line]-base);
  if(y>=v.paper_y+v.paper_h)break;
  tu_paint_line(v,line,y);
 }
}
void tu_style_name(char* out,unsigned cap,tuey::Style st){
 copystr(out,tuey::family_name(tuey::family_of(st)),cap);tu_cat(out,cap," ");
 tu_cat_num(out,cap,tuey::point_sizes[tuey::size_index(st)]);tu_cat(out,cap," pt");
 if(st&tuey::st_bold)tu_cat(out,cap," Bold");
 if(st&tuey::st_italic)tu_cat(out,cap," Italic");
 if(st&tuey::st_underline)tu_cat(out,cap," Underline");
}
void tu_paint_status(const Window& w,const TuView& v){
 if(tu.hide_status)return;
 box(w.x+4,v.status_y,w.w-8,tu_status,0x2d3d49);
 const uint32_t line=tdoc.line_of(tdoc.cursor);
 char s[200];
 copystr(s,"Page ",sizeof s);tu_cat_num(s,sizeof s,tdoc.page_of_line(line)+1);
 tu_cat(s,sizeof s," of ");tu_cat_num(s,sizeof s,tdoc.pages());
 tu_cat(s,sizeof s,"   Line ");tu_cat_num(s,sizeof s,line+1);
 tu_cat(s,sizeof s,"   Col ");tu_cat_num(s,sizeof s,tdoc.cursor-tdoc.line_start[line]+1);
 if(tdoc.has_selection()){tu_cat(s,sizeof s,"   ");tu_cat_num(s,sizeof s,tdoc.hi()-tdoc.lo());tu_cat(s,sizeof s," selected");}
 const int left=w.x+12;
 tu_label(left,v.status_y+2,s,0xe9eef2,(w.w-24)/10);
 const char* right=tu.note[0]?tu.note:tdoc.modified?"Modified":tu.path[0]?"Saved":"New document";
 const int rw=int(jfs::length(right))*10,rx=w.x+w.w-12-rw;
 if(rx>left+int(jfs::length(s))*10+20)tu_label(rx,v.status_y+2,right,tu.note[0]?0xf3d283:0xb7c7d1);
}
struct TuFindGeo{TuRect bar,find_box,repl_box,next,prev,check,close,rep,all;int row1;};
TuFindGeo tu_find_geo(const Window& w){
 TuFindGeo g{};
 const int bx=w.x+6,bw=w.w-12;
 const int by=w.y+w.h-6-(tu.hide_status?0:tu_status+4)-tu_find_height();
 g.bar={bx,by,bw,tu_find_height()};
 int fw=bw-(8+90)-(66+4+66+12)-(20+110)-(30+10);if(fw>300)fw=300;if(fw<90)fw=90;
 const int fx=bx+98,y0=by+4,y1=by+4+tu_find_row;g.row1=y1;
 g.find_box={fx,y0,fw,30};
 g.next={fx+fw+8,y0,66,30};g.prev={fx+fw+8+70,y0,66,30};
 g.check={fx+fw+8+70+66+14,y0,130,30};
 g.close={bx+bw-34,y0,30,30};
 g.repl_box={fx,y1,fw,30};
 g.rep={fx+fw+8,y1,90,30};g.all={fx+fw+8+94,y1,136,30};
 return g;
}
void tu_paint_find_field(const TuRect& r,const tuey::Field& f,bool focused){
 box(r.x-2,r.y-2,r.w+4,r.h+4,focused?0x6fa8c4:0x101820);box(r.x,r.y,r.w,r.h,0x101820);
 const int chars=(r.w-12)/10;int start=0;
 if(int(f.cursor)>=chars)start=int(f.cursor)-chars+1;
 tu_label(r.x+6,r.y+4,f.text+start,0xffffff,chars);
 if(focused)box(r.x+6+(int(f.cursor)-start)*10,r.y+4,2,20,0xffffff);
}
void tu_paint_find(const Window& w){
 if(!tf.open)return;
 const TuFindGeo g=tu_find_geo(w);
 box(g.bar.x,g.bar.y,g.bar.w,g.bar.h,0x2d3d49);
 tu_label(g.bar.x+8,g.find_box.y+4,"Find:",0xb7c7d1);
 tu_paint_find_field(g.find_box,tf.find,tf.focus==1);
 tu_button(g.next.x,g.next.y,g.next.w,"Next");tu_button(g.prev.x,g.prev.y,g.prev.w,"Prev");
 box(g.check.x,g.check.y+6,18,18,0x8a9aa6);box(g.check.x+1,g.check.y+7,16,16,0x101820);
 if(tf.match_case)box(g.check.x+4,g.check.y+10,10,10,0x6fc08f);
 tu_label(g.check.x+26,g.check.y+4,"Match case",0xe9eef2);
 tu_button(g.close.x,g.close.y,g.close.w,"X");
 if(tf.replace_row){
  tu_label(g.bar.x+8,g.repl_box.y+4,"Replace:",0xb7c7d1);
  tu_paint_find_field(g.repl_box,tf.repl,tf.focus==2);
  tu_button(g.rep.x,g.rep.y,g.rep.w,"Replace");tu_button(g.all.x,g.all.y,g.all.w,"Replace All");
 }
}
void tu_find_close(){tf.open=false;tf.focus=0;tu.follow=true;}
void tu_find_open(bool replace){
 if(tdoc.has_selection()&&tdoc.hi()-tdoc.lo()<=100){      // start from the selected words
  bool plain=true;for(uint32_t i=tdoc.lo();i<tdoc.hi();++i)if(tdoc.text[i]<32||tdoc.text[i]>126)plain=false;
  if(plain){char t[128];uint32_t n=0;for(uint32_t i=tdoc.lo();i<tdoc.hi();++i)t[n++]=char(tdoc.text[i]);t[n]=0;tf.find.set(t);}
 }
 if(replace)tf.replace_row=true;else if(!tf.open)tf.replace_row=false;   // Ctrl+F keeps an open Replace row
 tf.open=true;tf.focus=1;tf.find.cursor=tf.find.len;tu.follow=true;
}
// Find the next (or previous) match and select it.
void tu_find_step(bool forward){
 if(!tf.find.len){tu_note("Type the text to find");return;}
 bool wrapped=false;
 if(tdoc.find_and_select(reinterpret_cast<const uint8_t*>(tf.find.text),tf.find.len,forward,tf.match_case,&wrapped)){
  tu.follow=true;
  if(wrapped)tu_note(forward?"Reached the end - continued from the top":"Reached the top - continued from the end");else tu.note[0]=0;
 }else tu_note("Not found");
}
// F3 / Shift+F3: with no text to find yet, open the bar instead.
void tu_find_again(bool forward){if(!tf.find.len){tu_find_open(false);return;}tu_find_step(forward);}
void tu_replace_one(){
 if(!tf.find.len){tu_note("Type the text to find");return;}
 const uint8_t* pat=reinterpret_cast<const uint8_t*>(tf.find.text);
 const uint8_t* rep=reinterpret_cast<const uint8_t*>(tf.repl.text);
 if(tdoc.selection_matches(pat,tf.find.len,tf.match_case)){
  if(!tdoc.replace_selected(pat,tf.find.len,rep,tf.repl.len,tf.match_case)){tu_note("Document is full (256 KB limit)");return;}
  tu.follow=true;
  // Carry on to the next match, past the text just put in.
  tdoc.cursor=tdoc.anchor=tdoc.hi();
  bool wrapped=false;
  if(tdoc.find_and_select(pat,tf.find.len,true,tf.match_case,&wrapped)){tu.follow=true;tu_note(wrapped?"Replaced - continued from the top":"Replaced");}
  else tu_note("Replaced - no more matches");
 }else tu_find_step(true);
}
void tu_replace_all(){
 if(!tf.find.len){tu_note("Type the text to find");return;}
 const uint32_t n=tdoc.replace_all(reinterpret_cast<const uint8_t*>(tf.find.text),tf.find.len,
  reinterpret_cast<const uint8_t*>(tf.repl.text),tf.repl.len,tf.match_case,tfile,tstyles);
 tu.follow=true;
 if(n==tuey::none)tu_note("Not replaced - the result would be over 256 KB");
 else if(!n)tu_note("Not found");
 else{char m[64];copystr(m,"Replaced ",sizeof m);tu_cat_num(m,sizeof m,n);tu_cat(m,sizeof m,n==1?" match":" matches");tu_note(m);}
}
// Keys while the Find or Replace box has the keyboard.
void tu_find_key(char c){
 tuey::Field& f=tf.focus==2?tf.repl:tf.find;
 if(c==27){tu_find_close();return;}
 if(c=='\t'){if(tf.replace_row)tf.focus=tf.focus==1?2:1;return;}
 if(c=='\n'){
  if(tf.focus==1)tu_find_step(!key_shift);
  else if(key_ctrl)tu_replace_all();
  else tu_replace_one();
  return;
 }
 if(key_ctrl||key_alt)return;
 if(c==3)f.left();else if(c==4)f.right();else if(c==5)f.home();else if(c==6)f.end();
 else if(c==7)f.del();else if(c==8)f.backspace();
 else if(c>=32&&c<=126)f.insert(c);
}
// A click inside the bar. Returns true if it was in the bar.
bool tu_find_click(const Window& w){
 if(!tf.open)return false;
 const TuFindGeo g=tu_find_geo(w);
 if(!hit(g.bar.x,g.bar.y,g.bar.w,g.bar.h))return false;
 auto in=[&](const TuRect& r){return hit(r.x,r.y,r.w,r.h);};
 auto place=[&](const TuRect& r,tuey::Field& f){
  const int chars=(r.w-12)/10;int start=0;if(int(f.cursor)>=chars)start=int(f.cursor)-chars+1;
  int at=start+(pointer_x-(r.x+6)+5)/10;if(at<0)at=0;if(at>int(f.len))at=int(f.len);f.cursor=uint32_t(at);
 };
 if(in(g.find_box)){tf.focus=1;place(g.find_box,tf.find);}
 else if(tf.replace_row&&in(g.repl_box)){tf.focus=2;place(g.repl_box,tf.repl);}
 else if(in(g.next))tu_find_step(true);
 else if(in(g.prev))tu_find_step(false);
 else if(in(g.check))tf.match_case=!tf.match_case;
 else if(in(g.close))tu_find_close();
 else if(tf.replace_row&&in(g.rep))tu_replace_one();
 else if(tf.replace_row&&in(g.all))tu_replace_all();
 return true;
}
bool tu_enabled(int cmd){
 if(cmd==TC_FINDNEXT)return tf.find.len>0;
 if(cmd==TC_UNDO)return tdoc.can_undo();
 if(cmd==TC_REDO)return tdoc.can_redo();
 if(cmd==TC_CUT||cmd==TC_COPY)return tdoc.has_selection();
 if(cmd==TC_PASTE)return tclip_len>0||clip_has();
 if(cmd==TC_TABS_CLEAR)return tdoc.tabs.count>0;
 if(cmd==TC_PRINT)return print_room();
 if(cmd==TC_PREVIEW)return tdoc.len>0;
 return true;
}
bool tu_checked(int cmd){
 if(cmd==TC_STATUS)return !tu.hide_status;
 if(cmd==TC_RULER)return !tu.hide_ruler;
 if(cmd==TC_OUTLINE)return tu_outline_on;
#ifdef WS_PROGRAM
 if(cmd==TC_SPELL_LIVE)return sp.live;
 if(cmd==TC_AUTOCORRECT)return sp.fix;
#endif
 if(cmd==TC_OUTLINE_DEC)return tu_outline_dec;
 if(cmd==TC_TAB_LEFT)return tu.tab_kind==tuey::tab_left;
 if(cmd==TC_TAB_CENTER)return tu.tab_kind==tuey::tab_center;
 if(cmd==TC_TAB_RIGHT)return tu.tab_kind==tuey::tab_right;
 if(cmd==TC_BOLD)return tu_tool_on(TB_BOLD);
 if(cmd==TC_ITALIC)return tu_tool_on(TB_ITALIC);
 if(cmd==TC_UNDER)return tu_tool_on(TB_UNDER);
 return false;
}
void tu_paint_menus(const Window& w){
 box(w.x+4,w.y+30,w.w-8,tu_menubar,0x2d3d49);
 for(int i=0;i<tu_menu_count;++i){
  if(tu.menu==i)box(tu_title_x(w,i),w.y+30,tu_title_w(i),tu_menubar,0x426f87);
  tu_label(tu_title_x(w,i)+12,w.y+32,tu_menu_names[i]);
 }
}
void tu_down_arrow(int x,int y){for(int k=0;k<4;++k)box(x+k,y+k,8-2*k,1,0xe9eef2);}
void tu_paint_toolbar(const Window& w){
 const int y=tu_toolbar_y(w);
 box(w.x+4,y,w.w-8,tu_toolbar,0x23303b);
 const tuey::Style bstyle=tuey::default_style|tuey::st_bold;
 for(int i=0;i<TB_COUNT;++i){
  if(!tu_tool_visible(w,i))continue;
  const TuRect r=tu_tool_rect(w,i);const bool on=tu_tool_on(i);
  box(r.x,r.y,r.w,r.h,on?0x426f87:0x354452);
  box(r.x,r.y,r.w,1,on?0x6f9bb3:0x4b606d);box(r.x,r.y+r.h-1,r.w,1,0x17242d);
  const int base=r.y+20;
  if(i==TB_FONT){
   // The font box shows the font's name in that font.
   const int f=tu_shown_family();
   const TuRect saved=tu_clip;tu_clip={r.x+2,r.y,r.w-22,r.h};
   if(f>=0)tu_text(r.x+8,base,tuey::with_family(tuey::with_size(tuey::default_style,2),uint8_t(f)),tuey::family_name(uint8_t(f)),0xffffff,r.w-30);
   else tu_label(r.x+8,r.y+4,"--",0xffffff);
   tu_clip=saved;
   tu_down_arrow(r.x+r.w-16,r.y+12);
  }else if(i==TB_SIZE){
   char s[16];const int sz=tu_shown_size();
   if(sz>=0){decimal(tuey::point_sizes[sz],s);tu_cat(s,sizeof s," pt");}else copystr(s,"--",sizeof s);
   tu_label(r.x+8,r.y+4,s,0xffffff,5);
   tu_down_arrow(r.x+r.w-16,r.y+12);
  }else if(i==TB_SMALLER||i==TB_BIGGER){
   const tuey::Style st=tuey::with_size(tuey::default_style,i==TB_SMALLER?1:5);
   const tuey::Glyph g=tfonts.glyph(st,'A');
   tu_rich_glyph(r.x+(r.w-int(g.advance/tuey::px64))/2,base+(i==TB_SMALLER?0:2),st,'A',0xffffff);
  }else if(i>=TB_UNDO){
   static const char* const names[4]={"Undo","Redo","Find","Replace"};
   const char* nm=names[i-TB_UNDO];
   const bool usable=i==TB_UNDO?tdoc.can_undo():i==TB_REDO?tdoc.can_redo():true;
   tu_label(r.x+(r.w-int(jfs::length(nm))*10)/2,r.y+4,nm,usable?0xffffff:0x7d8b96);
  }else{
   const tuey::Style st=i==TB_ITALIC?tuey::Style(tuey::with_family(tuey::default_style,tuey::family_serif)|tuey::st_italic|tuey::st_bold):bstyle;
   const uint8_t c=i==TB_BOLD?'B':i==TB_ITALIC?'I':'U';
   const tuey::Glyph g=tfonts.glyph(st,c);const int x=r.x+(r.w-int(g.advance/tuey::px64))/2;
   tu_rich_glyph(x,base,st,c,0xffffff);
   if(i==TB_UNDER)box(x,base+2,int(g.advance/tuey::px64),2,0xffffff);
  }
 }
}
// The font list: every font's name written in that font.
void tu_paint_font_list(const Window& w){
 if(!tu.font_open)return;
 const TuRect r=tu_font_list(w);
 box(r.x-1,r.y-1,r.w+2,r.h+2,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 const int shown=tu_shown_family();
 for(int i=0;i<int(tuey::family_count);++i){
  const int iy=r.y+4+i*tu_font_item;
  if(i==tu.font_hi)box(r.x+3,iy,r.w-6,tu_font_item-2,0x426f87);
  if(i==shown)box(r.x+8,iy+8,6,6,0xe9eef2);
  tu_text(r.x+22,iy+17,tuey::with_family(tuey::default_style,uint8_t(i)),tuey::family_name(uint8_t(i)),0xffffff,r.w-30);
 }
}
void tu_paint_size_list(const Window& w){
 if(!tu.size_open)return;
 const TuRect r=tu_size_list(w);
 box(r.x-1,r.y-1,r.w+2,r.h+2,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 const int shown=tu_shown_size();
 for(int i=0;i<int(tuey::size_count);++i){
  const int iy=r.y+4+i*tu_size_item;
  if(i==shown)box(r.x+3,iy,r.w-6,tu_size_item-2,0x426f87);
  char s[16];decimal(tuey::point_sizes[i],s);tu_cat(s,sizeof s," pt");
  tu_label(r.x+10,iy+1,s,0xffffff);
 }
}
void tu_paint_dropdown(const Window& w){
 if(tu.menu<0)return;
 int n;const TuItem* it=tu_items(tu.menu,n);
 const int x=tu_title_x(w,tu.menu),y=w.y+30+tu_menubar,h=n*tu_item_h+8;
 box(x-1,y-1,tu_drop_w+2,h+2,0x101820);box(x,y,tu_drop_w,h,0x2d3d49);
 for(int i=0;i<n;++i){
  const int iy=y+4+i*tu_item_h;const bool on=tu_enabled(it[i].cmd);
  if(i==tu.menu_item&&on)box(x+3,iy,tu_drop_w-6,tu_item_h-2,0x426f87);
  tu_label(x+22,iy+3,it[i].label,on?0xffffff:0x7d8b96);
  const int kw=int(jfs::length(it[i].keys))*10;
  tu_label(x+tu_drop_w-14-kw,iy+3,it[i].keys,on?0xb7c7d1:0x6a7782);
  if(tu_checked(it[i].cmd))box(x+8,iy+9,8,8,0xe9eef2);
  if(it[i].cmd>=TC_RECENT0&&it[i].cmd<=TC_RECENT2&&i+1<n&&!(it[i+1].cmd>=TC_RECENT0&&it[i+1].cmd<=TC_RECENT2))box(x+10,iy+tu_item_h-1,tu_drop_w-20,1,0x4b606d);
 }
}
int tu_text_lines(const char* s,int cols){
 int lines=1,col=0;
 for(;*s;++s){if(*s=='\n'){++lines;col=0;continue;}if(col>=cols){++lines;col=0;}++col;}
 return lines;
}
// A centred box with a message and a row of buttons.
TuRect tu_box_rect(const Window& w,const char* message){
 int bw=500;if(bw>w.w-24)bw=w.w-24;
 const int lines=tu_text_lines(message,(bw-32)/10);
 int bh=28+16+lines*24+16+46;if(bh>w.h-12)bh=w.h-12;
 return {w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};
}
TuRect tu_box_button(const TuRect& r,const char* const* labels,int count,int i){
 int x=r.x+16;
 for(int k=0;k<i;++k)x+=int(jfs::length(labels[k]))*10+36+12;
 (void)count;
 return {x,r.y+r.h-46,int(jfs::length(labels[i]))*10+36,30};
}
void tu_paint_box(const Window& w,const char* title,const char* message,const char* const* labels,int count,int focused){
 const TuRect r=tu_box_rect(w,message);
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,title,0xffffff,(r.w-20)/10);
 tu_multiline(r.x+16,r.y+44,message,r.x+r.w-16,r.y+r.h-50);
 for(int i=0;i<count;++i){const TuRect b=tu_box_button(r,labels,count,i);tu_button(b.x,b.y,b.w,labels[i],i==focused);}
}
const char* const tu_confirm_labels[3]={"Save","Don't Save","Cancel"};
const char* const tu_replace_labels[2]={"Replace","Cancel"};
const char* const tu_ok_labels[1]={"OK"};
const char* const tu_close_labels[1]={"Close"};
const char* const tu_keys_text=
 "Ctrl+N  New            Ctrl+O  Open\n"
 "Ctrl+S  Save           Ctrl+Shift+S  Save As\n"
 "Ctrl+P  Print\n"
 "Ctrl+Z  Undo           Ctrl+Y  Redo (also Ctrl+Shift+Z)\n"
 "Ctrl+A  Select All\n"
 "Ctrl+F  Find           Ctrl+H  Find and Replace\n"
 "F3  Find Next          Shift+F3  Find Previous\n"
 "Ctrl+X  Cut            Ctrl+C  Copy\n"
 "Ctrl+V  Paste\n"
 "Ctrl+B  Bold           Ctrl+I  Italic\n"
 "Ctrl+U  Underline      Ctrl+Space  Plain text\n"
 "Ctrl+]  Bigger text    Ctrl+[  Smaller text\n"
 "Outline (Format menu): Enter next number,\n"
 "Tab go in, Shift+Tab go out.\n"
 "Arrows, Home, End, Page Up, Page Down move.\n"
 "Shift with a movement key selects text.\n"
 "Ctrl+Left/Right moves by word.\n"
 "Ctrl+Home/End jumps to top or end.\n"
 "F7  Spelling (Tools menu)\n"
 "Alt+F, E, V, O, H open the menus.\n"
 "Ruler: click to add a tab, drag to move it, drag it\n"
 "off the ruler to remove it, double-click to change it.";

// Open / Save As dialog geometry.
struct TuDlg{TuRect box;int list_y,list_h,rows,name_y,err_y,btn_y;};
TuDlg tu_dlg_geometry(const Window& w){
 TuDlg d{};
 int bw=640;if(bw>w.w-24)bw=w.w-24;
 int bh=360;if(bh>w.h-12)bh=w.h-12;
 d.box={w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};
 d.list_y=d.box.y+62;d.list_h=bh-62-100;if(d.list_h<66)d.list_h=66;
 d.rows=d.list_h/tu_line;
 d.name_y=d.box.y+bh-92;d.err_y=d.box.y+bh-58;d.btn_y=d.box.y+bh-40;
 return d;
}
void tu_dlg_reveal(const TuDlg& d){
 if(tu.sel<0)return;
 if(tu.sel<tu.list_top)tu.list_top=tu.sel;
 if(tu.sel>=tu.list_top+d.rows)tu.list_top=tu.sel-d.rows+1;
 if(tu.list_top<0)tu.list_top=0;
}
const char* tu_dlg_action_label(){return tu.modal==TuModal::Save?"Save":"Open";}
void tu_paint_dialog(const Window& w){
 const TuDlg d=tu_dlg_geometry(w);const TuRect& r=d.box;
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,tu.modal==TuModal::Save?"Save Document As":"Open Document",0xffffff);
 // Show the tail of a long folder name.
 tu_label(r.x+14,r.y+36,"Folder:",0xb7c7d1);
 const int room=(r.w-120)/10;const int fl=int(jfs::length(tu.folder));
 tu_label(r.x+94,r.y+36,fl>room?tu.folder+(fl-room):tu.folder,0xffffff,room);
 box(r.x+14,d.list_y,r.w-28,d.list_h,0x16202a);
 for(int k=0;k<d.rows;++k){
  const int i=tu.list_top+k;if(i>=int(tu.rows))break;
  const int y=d.list_y+k*tu_line;
  if(i==tu.sel)box(r.x+14,y,r.w-28,tu_line,0x426f87);
  char nm[140];nm[0]=0;
  if(tu_rows[i].dir){copystr(nm,"[",sizeof nm);tu_cat(nm,sizeof nm,tu_rows[i].name);tu_cat(nm,sizeof nm,"]");}
  else copystr(nm,tu_rows[i].name,sizeof nm);
  tu_label(r.x+22,y+1,nm,tu_rows[i].dir?0xf3d283:0xe9eef2,(r.w-200)/10);
  if(!tu_rows[i].dir){
   char sz[32];decimal(tu_rows[i].size,sz);tu_cat(sz,sizeof sz," bytes");
   tu_label(r.x+r.w-22-int(jfs::length(sz))*10,y+1,sz,0xb7c7d1);
  }
 }
 if(tu.rows==0)tu_label(r.x+22,d.list_y+1,"(This folder is empty)",0x7d8b96);
 tu_label(r.x+14,d.name_y+3,"Name:",0xb7c7d1);
 const int fx=r.x+80,fw=r.w-94;
 box(fx,d.name_y,fw,28,0x101820);
 if(tu.fresh_field)box(fx+3,d.name_y+3,int(tu.field.len)*10+6<fw-6?int(tu.field.len)*10+6:fw-6,22,0x426f87);
 const int chars=(fw-12)/10;int start=0;
 if(int(tu.field.cursor)>=chars)start=int(tu.field.cursor)-chars+1;
 tu_label(fx+6,d.name_y+4,tu.field.text+start,0xffffff,chars);
 box(fx+6+(int(tu.field.cursor)-start)*10,d.name_y+4,2,20,0xffffff);
 if(tu.dlg_error[0])tu_label(r.x+14,d.err_y,tu.dlg_error,0xff9d8f,(r.w-28)/10);
 tu_button(r.x+r.w-14-100-10-100,d.btn_y,100,tu_dlg_action_label(),false);
 tu_button(r.x+r.w-14-100,d.btn_y,100,"Cancel",false);
 if(tu.replace){
  char m[1100];copystr(m,tuey::leaf(tu.target),sizeof m);tu_cat(m,sizeof m," already exists.\nReplace it?");
  tu_paint_box(w,"Replace document?",m,tu_replace_labels,2,tu.button);
 }
}
#ifdef WS_PROGRAM
#include "spell.inc"
#endif
void tu_paint_modal(const Window& w){
 if(tu.modal==TuModal::Confirm){
  char m[300];copystr(m,"Save changes to ",sizeof m);tu_cat(m,sizeof m,tu.name[0]?tu.name:"Untitled");tu_cat(m,sizeof m,"?");
  tu_paint_box(w,"Wordsmith",m,tu_confirm_labels,3,tu.button);
 }else if(tu.modal==TuModal::Message)tu_paint_box(w,tu.title,tu.message,tu_ok_labels,1,0);
 else if(tu.modal==TuModal::Help)tu_paint_box(w,"Keyboard Shortcuts",tu_keys_text,tu_close_labels,1,0);
 else if(tu.modal==TuModal::Open||tu.modal==TuModal::Save)tu_paint_dialog(w);
#ifdef WS_PROGRAM
 else if(tu.modal==TuModal::Spell)sp_paint(w);
#endif
}
void tu_paint_scrollbar(const TuView& v){
 box(v.sb_x,v.paper_y,tu_sbw,v.paper_h,0xd7dde2);
 int ty,th;tu_thumb(v,ty,th);
 box(v.sb_x+2,ty,tu_sbw-4,th,tdoc.height>uint32_t(v.text_h)?0x6f8a9b:0xc4ccd2);
}
// ---- ruler --------------------------------------------------------------------------
// Under the toolbar: inches from the left edge of the text, eighth-inch ticks, the
// document's tab stops, grey marks for the default stops, and at its right end (over
// the scroll bar's column) the kind of stop a click adds. Click to add a stop, drag a
// stop to move it, drag it off the ruler to remove it, double-click it to change its kind.
constexpr int tu_px_inch=96,tu_tab_snap=6;          // stops snap to 1/16 inch
int tu_ruler_y(const Window& w){return tu_toolbar_y(w)+tu_toolbar;}
TuRect tu_ruler_rect(const Window& w,const TuView& v){return {v.paper_x,tu_ruler_y(w)+2,v.paper_w,tu_ruler-4};}
TuRect tu_tab_selector(const Window& w,const TuView& v){const TuRect r=tu_ruler_rect(w,v);return {v.sb_x-6,r.y+1,20,r.h-2};}
// Screen x of a stop.
int tu_stop_x(const TuView& v,uint32_t pos){return v.text_x+int((pos+32)/tuey::px64);}
// A stop marker: left is an L, right a reversed L, center an upside-down T, standing on `base`.
// Drawn inside tu_clip, so stops past the visible width stay off the screen.
void tu_tab_marker(int x,int base,uint8_t kind,uint32_t ink){
 tu_clip_box(x-1,base-7,2,8,ink);
 if(kind==tuey::tab_left)tu_clip_box(x-1,base-1,7,2,ink);
 else if(kind==tuey::tab_right)tu_clip_box(x-6,base-1,7,2,ink);
 else tu_clip_box(x-5,base-1,11,2,ink);
}
// "1.25 in" for a stop position.
void tu_inches(char* out,unsigned cap,uint32_t pos){
 const uint32_t hundredths=(pos*100/tuey::px64+tu_px_inch/2)/tu_px_inch;
 char n[24];decimal(hundredths/100,n);copystr(out,n,cap);tu_cat(out,cap,".");
 n[0]=char('0'+hundredths%100/10);n[1]=char('0'+hundredths%10);n[2]=0;tu_cat(out,cap,n);tu_cat(out,cap," in");
}
void tu_paint_ruler(const Window& w,const TuView& v){
 if(tu.hide_ruler)return;
 box(w.x+4,tu_ruler_y(w),w.w-8,tu_ruler,0x23303b);
 const TuRect r=tu_ruler_rect(w,v);
 box(r.x,r.y,r.w,r.h,0xc3ced6);                                  // margins
 box(v.text_x,r.y,v.text_w,r.h,0xf6f8fa);                        // the text width
 const TuRect saved=tu_clip;tu_clip={v.text_x-7,r.y,v.text_w+14,r.h};
 const uint32_t ink=0x3b4a55;const int bottom=r.y+r.h;
 for(int k=0;k*tu_px_inch/8<=v.text_w;++k){
  const int x=v.text_x+k*tu_px_inch/8;
  if(k%8==0){
   if(k){char n[8];decimal(uint64_t(k/8),n);const tuey::Style st=tuey::with_size(tuey::default_style,0);
    tu_text(x-tu_text_width(st,n)/2,r.y+11,st,n,ink);}
  }else box(x,bottom-(k%4==0?8:k%2==0?5:3)-3,1,k%4==0?8:k%2==0?5:3,0x8394a1);
 }
 // Default stops (after the last custom stop) as small grey marks along the bottom.
 const uint32_t last=tdoc.tabs.count?tdoc.tabs.stop[tdoc.tabs.count-1].pos:0;
 const uint32_t step=tdoc.metrics.tab?tdoc.metrics.tab:1;
 for(uint32_t pos=(last/step+1)*step;tu_stop_x(v,pos)<=v.text_x+v.text_w;pos+=step)tu_clip_box(tu_stop_x(v,pos),bottom-2,1,2,0x9aa8b3);
 for(uint32_t k=0;k<tdoc.tabs.count;++k)tu_tab_marker(tu_stop_x(v,tdoc.tabs.stop[k].pos),bottom-2,tdoc.tabs.stop[k].kind,0x1b1f23);
 tu_clip=saved;
 // The kind of stop the next click adds.
 const TuRect sel=tu_tab_selector(w,v);
 box(sel.x,sel.y,sel.w,sel.h,0x8a9aa6);box(sel.x+1,sel.y+1,sel.w-2,sel.h-2,0xffffff);
 tu_tab_marker(sel.x+(tu.tab_kind==tuey::tab_left?7:tu.tab_kind==tuey::tab_right?13:10),sel.y+sel.h-4,tu.tab_kind,0x1b5a7c);
}
// While a stop is dragged, a dotted line down the page shows where it will go.
void tu_paint_tab_guide(const TuView& v){
 if(!tu.tab_drag||tu.tab_removing)return;
 const int x=tu_stop_x(v,tu.tab_pos);
 if(x<v.paper_x||x>=v.sb_x)return;
 for(int y=v.paper_y+2;y<v.paper_y+v.paper_h-2;y+=2)box(x,y,1,1,0x6f8a9b);
}
// The stops as they are while dragging: the original minus the dragged one, plus it at its new place.
uint32_t tu_tab_origin=0;                         // where the dragged stop started
tuey::TabSet tu_dragged_tabs(){
 tuey::TabSet t=tu.tab_before;
 if(tu.tab_existing){const int i=t.find(tu_tab_origin);if(i>=0)t.remove(uint32_t(i));}
 if(!tu.tab_removing)t.add(tu.tab_pos,tu.tab_drag_kind);
 return t;
}
void paint_tuey(const Window& w){
 const TuView v=tu_sync();
 box(w.x+4,w.y+30,w.w-8,w.h-34,0x23303b);
 tu_paint_menus(w);
 tu_paint_toolbar(w);
 tu_paint_ruler(w,v);
 box(v.paper_x-1,v.paper_y-1,v.paper_w+2,v.paper_h+2,0x101820);
 box(v.paper_x,v.paper_y,v.paper_w,v.paper_h,0xffffff);
 tu_paint_text(v);
 tu_paint_tab_guide(v);
 tu_paint_scrollbar(v);
 tu_paint_status(w,v);
 tu_paint_find(w);
 tu_paint_size_list(w);
 tu_paint_font_list(w);
 tu_paint_dropdown(w);
 tu_paint_modal(w);
}

// ---- file operations --------------------------------------------------------------
void tu_message(const char* title,const char* text){
 copystr(tu.title,title,sizeof tu.title);copystr(tu.message,text,sizeof tu.message);
 tu.modal=TuModal::Message;tu.button=0;dirty=true;
}
void tu_log_file(const char* what,const char* path,uint64_t bytes){
 char l[1300];copystr(l,"TUEY: ",sizeof l);tu_cat(l,sizeof l,what);tu_cat(l,sizeof l," ");tu_cat(l,sizeof l,path);
 tu_cat(l,sizeof l," ");tu_cat_num(l,sizeof l,bytes);tu_cat(l,sizeof l," bytes\n");log(l);
}
// Milliseconds since `start` (click_time() ticks).
uint64_t tu_ms_since(uint64_t start){const uint64_t per=folder_interval(1);return per?folder_elapsed(click_time(),start)/per:0;}
// Save the document to `path`; returns an error text or nullptr. Unformatted
// documents are written as plain text; formatted ones in the rich format.
uint8_t tsave[tuey::max_file];
const char* tu_save_to(const char* path){
 const uint64_t started=click_time();
 const bool rich=!tdoc.plain();
 const char* err;
 if(is_b_path(path)){const uint8_t* bytes=tdoc.text;uint32_t n=tdoc.len;if(rich){n=tuey::encode_rich(tdoc,tsave);bytes=tsave;}err=b_write_all(path,bytes,n);}
 else err=tuey::save_file(filesystem,path,tdoc,tsave);
 const uint64_t disk_ms=tu_ms_since(started);
 if(err){char l[600];copystr(l,"TUEY: save failed ",sizeof l);tu_cat(l,sizeof l,err);tu_cat(l,sizeof l,"\n");log(l);return err;}
 tdoc.modified=false;
 copystr(tu.path,path,sizeof tu.path);copystr(tu.name,tuey::leaf(path),sizeof tu.name);
 const uint64_t listing=click_time();
 if(windows[navigator_window].open)refresh();
 const uint64_t list_ms=tu_ms_since(listing);
 // Timing is shown so slow saves can be diagnosed: disk = writing and verifying, list = Files refresh.
 char n[200];copystr(n,"Saved ",sizeof n);tu_cat(n,sizeof n,tu.name);tu_cat(n,sizeof n," (disk ");tu_cat_num(n,sizeof n,disk_ms);tu_cat(n,sizeof n," ms, list ");tu_cat_num(n,sizeof n,list_ms);tu_cat(n,sizeof n," ms)");tu_note(n);
 char t[200];copystr(t,"TUEY: save timing disk_ms=",sizeof t);tu_cat_num(t,sizeof t,disk_ms);tu_cat(t,sizeof t," list_ms=");tu_cat_num(t,sizeof t,list_ms);tu_cat(t,sizeof t,"\n");log(t);
 tu_log_file(rich?"saved formatted":"saved",path,tdoc.len);
 recent_add(recent::WORDSMITH,path);
 return nullptr;
}
const char* tu_load_from(const char* path){
 const char* err;
 if(is_b_path(path)){
  uint64_t size=0;err=b_read_all(path,tfile,tuey::max_file,size);
  if(!err)err=tuey::decode(tfile,uint32_t(size),tdoc,tstyles);
 }else err=tuey::load_file(filesystem,path,tdoc,tfile,tuey::max_file,tstyles);
 if(err){char l[600];copystr(l,"TUEY: open failed ",sizeof l);tu_cat(l,sizeof l,err);tu_cat(l,sizeof l,"\n");log(l);return err;}
 copystr(tu.path,path,sizeof tu.path);copystr(tu.name,tuey::leaf(path),sizeof tu.name);
 tu.top=0;tu.follow=false;
 char n[160];copystr(n,"Opened ",sizeof n);tu_cat(n,sizeof n,tu.name);tu_note(n);
 tu_log_file(tdoc.plain()?"loaded":"loaded formatted",path,tdoc.len);
 recent_add(recent::WORDSMITH,path);
 return nullptr;
}
void tu_close_now(){
 auto& w=windows[tuey_window];
 w.open=false;w.hidden=false;tu.modal=TuModal::None;tu.menu=-1;
 focus_visible_window();log("TUEY: closed\n");dirty=true;
}
int tu_compare(const TuRow& a,const TuRow& b){
 if(a.dir!=b.dir)return a.dir?-1:1;
 return name_order(a.name,b.name);
}
void tu_dlg_rebuild(){
 tu.rows=0;tu.sel=-1;tu.list_top=0;
 if(is_b_path(tu.folder)){   // 0.27.0: browse B: as well
  if(b_kind(tu.folder)!=2)copystr(tu.folder,drive_root(tu.folder),sizeof tu.folder);
  if(tu.folder[3]){copystr(tu_rows[0].name,"..",sizeof tu_rows[0].name);tu_rows[0].dir=true;tu_rows[0].size=0;tu.rows=1;}
  if(!tu.folder[3]){char dc[3][4];const unsigned dn=drive_choices(tu.folder,dc);for(unsigned d=0;d<dn;++d){copystr(tu_rows[tu.rows].name,dc[d],sizeof tu_rows[0].name);tu_rows[tu.rows].dir=true;tu_rows[tu.rows].size=0;++tu.rows;}}
  const unsigned first=tu.rows;
  b_list(tu.folder,[&](const char* name,bool dir,uint32_t size){if(tu.rows>=1024)return false;auto& row=tu_rows[tu.rows++];copystr(row.name,name,sizeof row.name);row.dir=dir;row.size=size;return true;});
  for(unsigned i=first+1;i<tu.rows;++i){const TuRow key=tu_rows[i];unsigned j=i;while(j>first&&tu_compare(tu_rows[j-1],key)>0){tu_rows[j]=tu_rows[j-1];--j;}tu_rows[j]=key;}
  return;
 }
 const int folder=filesystem.resolve(tu.folder);
 if(folder<0||filesystem.entries()[folder].kind!=2){
  copystr(tu.folder,"C:\\",sizeof tu.folder);
  if(filesystem.resolve(tu.folder)<0)return;
 }
 const int id=filesystem.resolve(tu.folder);
 if(tu.folder[3]){copystr(tu_rows[0].name,"..",sizeof tu_rows[0].name);tu_rows[0].dir=true;tu_rows[0].size=0;tu.rows=1;}
  if(!tu.folder[3]){char dc[3][4];const unsigned dn=drive_choices(tu.folder,dc);for(unsigned d=0;d<dn;++d){copystr(tu_rows[tu.rows].name,dc[d],sizeof tu_rows[0].name);tu_rows[tu.rows].dir=true;tu_rows[tu.rows].size=0;++tu.rows;}}
 const unsigned first=tu.rows;
 for(unsigned n=1;n<jfs::capacity&&tu.rows<1024;++n){
  const auto& e=filesystem.entries()[n];
  if(!e.kind||e.parent!=unsigned(id))continue;
  auto& row=tu_rows[tu.rows++];
  copystr(row.name,e.name,sizeof row.name);row.dir=e.kind==2;row.size=uint32_t(e.size);
 }
 for(unsigned i=first+1;i<tu.rows;++i){
  const TuRow key=tu_rows[i];unsigned j=i;
  while(j>first&&tu_compare(tu_rows[j-1],key)>0){tu_rows[j]=tu_rows[j-1];--j;}
  tu_rows[j]=key;
 }
}
#ifndef WS_PROGRAM
#include "accounts_core.inc"
#endif
// 0.66.33: the folder a document goes to by default is the person's own DOCUMENTS folder (a program asks the kernel, call 83).
#ifdef WS_PROGRAM
bool tu_docs_default(char* out,unsigned cap){out[0]=0;sys3(83,(u64)out,cap,0);return out[0]!=0;}
#else
bool tu_docs_default(char* out,unsigned cap){return user_docs_folder(out,cap);}
#endif
void tu_open_dialog(bool save){
 tu.modal=save?TuModal::Save:TuModal::Open;tu.menu=-1;tu.dlg_error[0]=0;tu.replace=false;tu.focus_list=false;tu.button=0;tu.list_click.count=0;
 if(tu.path[0]){copystr(tu.folder,tu.path,sizeof tu.folder);
  uint32_t n=jfs::length(tu.folder);while(n&&tu.folder[n-1]!='\\'&&tu.folder[n-1]!='/')--n;
  if(n>3)--n;
  tu.folder[n]=0;
 }else if(!tu.folder[0]){
  if(!tu_docs_default(tu.folder,sizeof tu.folder)){
  copystr(tu.folder,"C:\\DOCS\\TUEY",sizeof tu.folder);
  const int id=filesystem.mounted?filesystem.resolve(tu.folder):-1;
  if(id<0||filesystem.entries()[id].kind!=2)copystr(tu.folder,"C:\\",sizeof tu.folder);}
 }
 tu_dlg_rebuild();
 tu.fresh_field=save;
 if(save)tu.field.set(tu.name[0]&&tu.path[0]?tu.name:"Untitled.TUI");else tu.field.set("");
 dirty=true;
}
void tu_perform(TuAct a){
 if(a==TuAct::New){
  tdoc.clear();tu.path[0]=0;copystr(tu.name,"Untitled",sizeof tu.name);tu.top=0;tu_note("New document");log("TUEY: new document\n");
 }else if(a==TuAct::Open)tu_open_dialog(false);
 else if(a==TuAct::OpenPath){
  const char* err=tu_load_from(tu.pending_path);
  if(err){
   char m[700];copystr(m,"Could not open the document.\n\n",sizeof m);tu_cat(m,sizeof m,err);
   const int before=recent_count(recent::WORDSMITH);recent_remove(recent::WORDSMITH,tu.pending_path);
   if(recent_count(recent::WORDSMITH)<before)tu_cat(m,sizeof m,"\n\nIt was taken off the recent files list.");
   tu_message("Wordsmith",m);
  }
 }else if(a==TuAct::Close)tu_close_now();
 dirty=true;
}
void tu_guard(TuAct a,const char* path=nullptr){
 if(path)copystr(tu.pending_path,path,sizeof tu.pending_path);
 if(!tdoc.modified){tu_perform(a);return;}
 tu.pending=a;tu.modal=TuModal::Confirm;tu.menu=-1;tu.button=0;dirty=true;
}
void tu_confirm_choice(int choice){
 const TuAct act=tu.pending;tu.pending=TuAct::None;
 if(choice==2){tu.modal=TuModal::None;dirty=true;return;}
 if(choice==1){tu.modal=TuModal::None;tu_perform(act);return;}
 if(tu.path[0]){
  const char* err=tu_save_to(tu.path);
  if(err){char m[700];copystr(m,"Could not save the document.\n\n",sizeof m);tu_cat(m,sizeof m,err);tu_message("Wordsmith",m);return;}
  tu.modal=TuModal::None;tu_perform(act);return;
 }
 tu.then=act;tu_open_dialog(true);
}
void tu_dlg_enter_row(int i){
 if(i<0||i>=int(tu.rows)||!tu_rows[i].dir)return;
 if(tu_rows[i].name[1]==':')copystr(tu.folder,tu_rows[i].name,sizeof tu.folder);
 else if(tu_rows[i].name[0]=='.'&&tu_rows[i].name[1]=='.')tuey::parent_folder(tu.folder);
 else{char next[1024];if(!tuey::join(next,sizeof next,tu.folder,tu_rows[i].name)){copystr(tu.dlg_error,"That folder path is too long.",sizeof tu.dlg_error);return;}copystr(tu.folder,next,sizeof tu.folder);}
 tu.dlg_error[0]=0;tu_dlg_rebuild();
}
void tu_dlg_pick(int i){
 if(i<0||i>=int(tu.rows))return;
 tu.sel=i;tu.focus_list=true;tu.dlg_error[0]=0;
 if(!tu_rows[i].dir){tu.field.set(tu_rows[i].name);tu.fresh_field=false;}
}
void tu_dlg_store(const char* full){
 const char* err=tu_save_to(full);
 if(err){copystr(tu.dlg_error,err,sizeof tu.dlg_error);tu.replace=false;return;}
 tu.modal=TuModal::None;tu.replace=false;
 const TuAct then=tu.then;tu.then=TuAct::None;
 if(then!=TuAct::None)tu_perform(then);
}
void tu_dlg_accept(){
 tu.dlg_error[0]=0;
 if(tu.focus_list&&tu.sel>=0&&tu.sel<int(tu.rows)&&tu_rows[tu.sel].dir){tu_dlg_enter_row(tu.sel);return;}
 if(!tu.field.len){copystr(tu.dlg_error,"Type a document name first.",sizeof tu.dlg_error);return;}
 char full[1024];
 if(tuey::is_absolute(tu.field.text)&&any_folder(tu.field.text)){   // typing B:\ (or any folder) goes there
  copystr(tu.folder,tu.field.text,sizeof tu.folder);if(!tu.folder[2]&&tu.folder[1]==':'){tu.folder[2]='\\';tu.folder[3]=0;}
  tu_dlg_rebuild();tu.field.set("");return;}
 if(tuey::is_absolute(tu.field.text))copystr(full,tu.field.text,sizeof full);
 else if(!tuey::join(full,sizeof full,tu.folder,tu.field.text)){copystr(tu.dlg_error,"That path is too long.",sizeof tu.dlg_error);return;}
 if(tu.modal==TuModal::Open){
  // 0.28.1: a bare name that is not in this folder is looked for in the search path
  {bool bare=true;for(const char* p=tu.field.text;*p;++p)if(*p=='\\'||*p==':')bare=false;
   char found[1024];if(bare&&!sp_is_file(full)&&search_path_find(tu.field.text,found,sizeof found))copystr(full,found,sizeof full);}
  const char* err=tu_load_from(full);
  if(err){copystr(tu.dlg_error,err,sizeof tu.dlg_error);return;}
  tu.modal=TuModal::None;tu.then=TuAct::None;dirty=true;return;
 }
 if(!tuey::ensure_extension(full,sizeof full)){copystr(tu.dlg_error,"That path is too long.",sizeof tu.dlg_error);return;}
 if(!jfs::name_ok(tuey::leaf(full))){copystr(tu.dlg_error,"That is not a valid document name.",sizeof tu.dlg_error);return;}
 const int kind=is_b_path(full)?b_kind(full):(filesystem.mounted&&filesystem.resolve(full)>=0?int(filesystem.entries()[filesystem.resolve(full)].kind):0);
 if(kind==2){copystr(tu.dlg_error,"That name belongs to a folder.",sizeof tu.dlg_error);return;}
 if(kind==1&&!(tu.path[0]&&jfs::same(tu.path,full))){copystr(tu.target,full,sizeof tu.target);tu.replace=true;tu.button=0;return;}
 tu_dlg_store(full);
}


// ---- commands ------------------------------------------------------------------------
void tu_copy(bool cut){
 if(!tdoc.has_selection())return;
 const uint32_t n=tdoc.copy_selection(tclip,tuey::max_clip,tclip_attr);
 if(n==tuey::none){tu_note("Selection is too large to copy (128 KB limit)");return;}
 tclip_len=n;
 clip_put(tuey_window,reinterpret_cast<const char*>(tclip),n);tclip_serial=clip_serial;   // plain text for other programs
 WS_RICH_PUSH(n);   // 0.66.17: the Wordsmith program also hands its styled copy to the kernel
 if(cut)tdoc.delete_selection();
 char s[100];copystr(s,cut?"Cut ":"Copied ",sizeof s);tu_cat_num(s,sizeof s,n);tu_cat(s,sizeof s," characters");tu_note(s);
 tu.follow=true;
}
// Paste TUEY's own copy (with its styles) if it is still what is on the clipboard, else the
// clipboard's plain text, for example cells copied in Bookkeeper.
uint8_t tu_plain[tuey::max_clip];
void tu_paste(){
 WS_RICH_PULL();
 if(tclip_len&&tclip_serial==clip_serial){
  if(!tdoc.insert(tclip,tclip_len,tuey::Kind::Other,tclip_attr))tu_note("Document is full (256 KB limit)");
  else tu.note[0]=0;
 }else if(clip_has()){
  uint32_t n=0;
  for(uint32_t i=0;i<clip_text_len&&n<tuey::max_clip;++i){
   const uint8_t c=uint8_t(clip_text[i]);
   if(c=='\r'){if(i+1<clip_text_len&&clip_text[i+1]=='\n')continue;tu_plain[n++]='\n';continue;}
   if(c=='\n'||c=='\t'||(c>=32&&c<127))tu_plain[n++]=c;
  }
  if(!tdoc.insert(tu_plain,n,tuey::Kind::Other))tu_note("Document is full (256 KB limit)");
  else{char m[80];copystr(m,"Pasted ",sizeof m);tu_cat_num(m,sizeof m,n);tu_cat(m,sizeof m," characters");tu_note(m);}
 }
 tu.follow=true;
}
// Formatting acts on the selection, or on what is typed next when nothing is selected.
void tu_format_note(){char s[100];tu_style_name(s,sizeof s,tdoc.typing);tu_note(s);}
void tu_set_family(uint8_t f){tdoc.restyle(tuey::st_family,tuey::with_family(0,f));tu.font_open=false;tu.follow=true;tu_format_note();}
void tu_open_font_list(){
 tu.font_open=true;tu.size_open=false;tu.menu=-1;
 const int f=tu_shown_family();tu.font_hi=f>=0?f:tuey::family_of(tdoc.typing);
}
void tu_set_size(int s){tdoc.restyle(tuey::st_size,uint8_t(s));tu.size_open=false;tu.follow=true;tu_format_note();}
void tu_command(int cmd){
 tu.menu=-1;tu.size_open=false;tu.font_open=false;dirty=true;
 if(cmd==TC_NEW)tu_guard(TuAct::New);
 else if(cmd>=TC_RECENT0&&cmd<=TC_RECENT2){char p[recent::path_max];copystr(p,recent_path(recent::WORDSMITH,cmd-TC_RECENT0),sizeof p);if(p[0])tu_guard(TuAct::OpenPath,p);}
 else if(cmd==TC_OPEN)tu_guard(TuAct::Open);
 else if(cmd==TC_SAVE){
  if(tu.path[0]){const char* err=tu_save_to(tu.path);if(err){char m[700];copystr(m,"Could not save the document.\n\n",sizeof m);tu_cat(m,sizeof m,err);tu_message("Wordsmith",m);}}
  else{tu.then=TuAct::None;tu_open_dialog(true);}
 }else if(cmd==TC_SAVEAS){tu.then=TuAct::None;tu_open_dialog(true);}
 else if(cmd==TC_CLOSE)tu_guard(TuAct::Close);
 else if(cmd==TC_PRINT)print_start();
#ifdef WS_PROGRAM
 else if(cmd==TC_PREVIEW)print_preview();
#else
 else if(cmd==TC_PREVIEW)print_start();
#endif
 else if(cmd==TC_UNDO){tu_sync();if(tdoc.undo_step()){tu.follow=true;tu_note("Undone");}else tu_note("Nothing to undo");}
 else if(cmd==TC_FIND)tu_find_open(false);
#ifdef WS_PROGRAM
 else if(cmd>=TC_SPELL_PICK0&&cmd<=TC_SPELL_PICK4)sp_ctx_pick(cmd-TC_SPELL_PICK0);
 else if(cmd==TC_SPELL_IGNORE)sp_ctx_ignore();
 else if(cmd==TC_SPELL_ADD)sp_ctx_add();
 else if(cmd==TC_SPELL)sp_begin();
 else if(cmd==TC_SPELL_LIVE){sp.live=!sp.live;tu_note(sp.live?"Spelling is checked as you type":"Spelling is not checked as you type");}
 else if(cmd==TC_AUTOCORRECT){sp.fix=!sp.fix;tu_note(sp.fix?"Autocorrect is on":"Autocorrect is off");}
#endif
 else if(cmd==TC_REPLACE)tu_find_open(true);
 else if(cmd==TC_FINDNEXT)tu_find_again(true);
 else if(cmd==TC_REDO){tu_sync();if(tdoc.redo_step()){tu.follow=true;tu_note("Redone");}else tu_note("Nothing to redo");}
 else if(cmd==TC_CUT)tu_copy(true);
 else if(cmd==TC_COPY)tu_copy(false);
 else if(cmd==TC_PASTE)tu_paste();
 else if(cmd==TC_ALL){tdoc.select_all();tu.follow=false;}
 else if(cmd==TC_STATUS)tu.hide_status=!tu.hide_status;
 else if(cmd==TC_RULER)tu.hide_ruler=!tu.hide_ruler;
 else if(cmd==TC_TAB_LEFT||cmd==TC_TAB_CENTER||cmd==TC_TAB_RIGHT){
  tu.tab_kind=cmd==TC_TAB_LEFT?tuey::tab_left:cmd==TC_TAB_CENTER?tuey::tab_center:tuey::tab_right;
  tu_note(cmd==TC_TAB_LEFT?"Clicks on the ruler add left tabs":cmd==TC_TAB_CENTER?"Clicks on the ruler add center tabs":"Clicks on the ruler add right tabs");
 }
 else if(cmd==TC_TABS_CLEAR){tuey::TabSet none{};if(tdoc.set_tabs(none))tu_note("All tab stops cleared");}
 else if(cmd==TC_TOP){tu_sync();tdoc.doc_start(false);tu.follow=true;}
 else if(cmd==TC_END){tu_sync();tdoc.doc_end(false);tu.follow=true;}
 else if(cmd==TC_KEYS){tu.modal=TuModal::Help;tu.button=0;}
 else if(cmd==TC_ABOUT)tu_message("About Wordsmith","Wordsmith, the MOKI 64 word processor\n(formerly TUEY 64). Eleven fonts, sizes from\n8 to 36 pt, bold, italic and underline, and a\nruler with left, center and right tab stops.\nDocuments are saved as .TUI files on the\nMOKI 64 disk.\nNo Windows. No Gates. No Problems.");
 else if(cmd==TC_BOLD||cmd==TC_ITALIC||cmd==TC_UNDER){
  tdoc.toggle(cmd==TC_BOLD?tuey::st_bold:cmd==TC_ITALIC?tuey::st_italic:tuey::st_underline);tu.follow=true;tu_format_note();
 }
 else if(cmd==TC_FONT)tu_open_font_list();
 else if(cmd==TC_BIGGER||cmd==TC_SMALLER){tdoc.step_size(cmd==TC_BIGGER?1:-1);tu.follow=true;tu_format_note();}
 else if(cmd==TC_OUTLINE){
  tu_outline_on=!tu_outline_on;
  if(tu_outline_on){tuey::outline::start(tdoc,tu_outline_fmt());tu_note("Outline on: Enter adds the next number, Tab goes in, Shift+Tab goes out");}
  else tu_note("Outline off");
  tu.follow=true;
 }
 else if(cmd==TC_OUTLINE_DEC){
  tu_outline_dec=!tu_outline_dec;
  tuey::outline::renumber(tdoc,tu_outline_fmt(),tdoc.cursor);
  tu_note(tu_outline_dec?"Outline style: 1. 1.1 1.1.1":"Outline style: I. A. 1. a.");tu.follow=true;
 }
 else if(cmd==TC_RENUMBER){
  if(tuey::outline::renumber(tdoc,tu_outline_fmt(),tdoc.cursor))tu_note("Outline renumbered");
  else tu_note(tuey::outline::item_at_ok(tdoc)?"Numbers are already right":"Put the cursor in a numbered outline first");
  tu.follow=true;
 }
 else if(cmd==TC_UNNUMBER){
  if(tuey::outline::strip(tdoc,tdoc.cursor))tu_note("Outline numbers removed");else tu_note("Put the cursor in a numbered outline first");
  tu.follow=true;
 }
 else if(cmd==TC_PLAIN){tdoc.restyle(tuey::st_all,tuey::default_style);tu.follow=true;tu_format_note();}
}

// ---- keyboard ----------------------------------------------------------------------------
void tu_confirm_like_key(char c,int count,int& button,int& choice){
 choice=-1;
 if(c==3||c==1){if(button>0)--button;}
 else if(c==4||c==2||c=='\t'){if(button<count-1)++button;}
 else if(c=='\n'||c==' ')choice=button;
 else if(c==27)choice=count-1;
}
void tu_dlg_key(char c){
 if(tu.replace){
  int choice;tu_confirm_like_key(c,2,tu.button,choice);
  if(c=='y'||c=='Y')choice=0;else if(c=='n'||c=='N')choice=1;
  if(choice==0)tu_dlg_store(tu.target);else if(choice==1)tu.replace=false;
  return;
 }
 const TuDlg d=tu_dlg_geometry(windows[tuey_window]);
 if(c==27){tu.modal=TuModal::None;tu.then=TuAct::None;return;}
 if(c=='\n'){tu_dlg_accept();return;}
 if(c==1||c==2||c==12||c==13){
  if(!tu.rows)return;
  int step=c==1?-1:c==2?1:c==12?-d.rows:d.rows;
  int next=(tu.sel<0?(step>0?-1:int(tu.rows)):tu.sel)+step;
  if(next<0)next=0;if(next>=int(tu.rows))next=int(tu.rows)-1;
  tu_dlg_pick(next);tu_dlg_reveal(d);return;
 }
 tu.focus_list=false;tu.dlg_error[0]=0;
 if(tu.fresh_field){
  // The suggested name is replaced by the first typed character or Backspace.
  if((c>=32&&c<=126&&!key_ctrl&&!key_alt)||c==8||c==7)tu.field.set("");
  tu.fresh_field=false;
 }
 if(c==3)tu.field.left();else if(c==4)tu.field.right();
 else if(c==5)tu.field.home();else if(c==6)tu.field.end();
 else if(c==7)tu.field.del();else if(c==8)tu.field.backspace();
 else if(c>=32&&c<=126&&!key_ctrl&&!key_alt)tu.field.insert(c);
}
void tu_modal_key(char c){
 if(tu.modal==TuModal::Open||tu.modal==TuModal::Save){tu_dlg_key(c);return;}
#ifdef WS_PROGRAM
 if(tu.modal==TuModal::Spell){sp_key(c);return;}
#endif
 if(tu.modal==TuModal::Confirm){
  int choice;tu_confirm_like_key(c,3,tu.button,choice);
  if(c=='s'||c=='S'||c=='y'||c=='Y')choice=0;else if(c=='n'||c=='N')choice=1;
  if(choice>=0)tu_confirm_choice(choice);
  return;
 }
 if(c=='\n'||c==' '||c==27)tu.modal=TuModal::None;
}
void tu_menu_key(char c){
 int n;const TuItem* it=tu_items(tu.menu,n);
 const char l=(c>='A'&&c<='Z')?char(c+32):c;
 if(c==27){tu.menu=-1;return;}
 if(c==3){tu.menu=(tu.menu+tu_menu_count-1)%tu_menu_count;tu.menu_item=0;return;}
 if(c==4){tu.menu=(tu.menu+1)%tu_menu_count;tu.menu_item=0;return;}
 if(key_alt&&!key_ctrl&&tu_menu_for_letter(l)>=0){tu.menu=tu_menu_for_letter(l);tu.menu_item=0;return;}
 if(c==1||c==2){
  const int dir=c==1?-1:1;int i=tu.menu_item;
  for(int tries=0;tries<n;++tries){i=(i+dir+n)%n;if(tu_enabled(it[i].cmd)){tu.menu_item=i;break;}}
  return;
 }
 if(tu.menu==0&&c>='1'&&c<='3'&&c-'1'<recent_count(recent::WORDSMITH)&&!key_ctrl&&!key_alt){tu_command(TC_RECENT0+(c-'1'));return;}
 if(c=='\n'&&tu_enabled(it[tu.menu_item].cmd))tu_command(it[tu.menu_item].cmd);
}
// The size list: Up/Down move through sizes, Enter picks, Esc closes.
void tu_size_key(char c){
 int s=tu_shown_size();if(s<0)s=tuey::size_index(tdoc.typing);
 if(c==27){tu.size_open=false;return;}
 if(c==1&&s>0)tu_set_size(s-1),tu.size_open=true;
 else if(c==2&&s<int(tuey::size_count)-1)tu_set_size(s+1),tu.size_open=true;
 else if(c=='\n')tu.size_open=false;
}
// The font list: Up/Down move the highlight, Enter applies it, Esc closes.
void tu_font_key(char c){
 const int n=int(tuey::family_count);
 if(c==27)tu.font_open=false;
 else if(c==1)tu.font_hi=(tu.font_hi+n-1)%n;
 else if(c==2)tu.font_hi=(tu.font_hi+1)%n;
 else if(c=='\n')tu_set_family(uint8_t(tu.font_hi));
}
void tuey_key(char c){
 dirty=true;tu.caret=true;tu.caret_at=click_time();
#ifdef WS_PROGRAM
 sp.typing=false;
#endif
 if(tu.modal!=TuModal::None){tu_modal_key(c);return;}
 if(tu.menu>=0){tu_menu_key(c);return;}
 if(tu.size_open){tu_size_key(c);return;}
 if(tu.font_open){tu_font_key(c);return;}
 const bool ctrl=key_ctrl,alt=key_alt,shift=key_shift;
 const char l=(c>='A'&&c<='Z')?char(c+32):c;
 const TuView v=tu_sync();
 if(alt&&!ctrl){
  const int m=tu_menu_for_letter(l);
  if(m>=0){tu.menu=m;tu.menu_item=0;}
  return;
 }
 if(alt)return;
 tu.note[0]=0;
 if(c==19){tu_find_again(!shift);return;}                       // F3, Shift+F3
#ifdef WS_PROGRAM
 if(c==21){sp_begin();return;}                                   // F7: the Spelling window
#endif
 if(ctrl&&(l=='f'||l=='h')){tu_find_open(l=='h');return;}
 if(tf.open&&tf.focus){tu_find_key(c);return;}
 if(ctrl){
  if(c==3){tdoc.word_left(shift);tu.follow=true;}
  else if(c==4){tdoc.word_right(shift);tu.follow=true;}
  else if(c==5){tdoc.doc_start(shift);tu.follow=true;}
  else if(c==6){tdoc.doc_end(shift);tu.follow=true;}
  else if(l=='n')tu_command(TC_NEW);
  else if(l=='o')tu_command(TC_OPEN);
  else if(l=='s')tu_command(shift?TC_SAVEAS:TC_SAVE);
  else if(l=='a')tu_command(TC_ALL);
  else if(l=='p')tu_command(TC_PRINT);
  else if(l=='c')tu_command(TC_COPY);
  else if(l=='x')tu_command(TC_CUT);
  else if(l=='v')tu_command(TC_PASTE);
  else if(l=='z')tu_command(shift?TC_REDO:TC_UNDO);
  else if(l=='y')tu_command(TC_REDO);
  else if(l=='b')tu_command(TC_BOLD);
  else if(l=='i')tu_command(TC_ITALIC);
  else if(l=='u')tu_command(TC_UNDER);
  else if(c==']'||c=='}')tu_command(TC_BIGGER);
  else if(c=='['||c=='{')tu_command(TC_SMALLER);
  else if(c==' ')tu_command(TC_PLAIN);
  return;
 }
 if(c==8){
  if(!(tu_outline_on&&tuey::outline::backspace(tdoc,tu_outline_fmt()))){
   tdoc.backspace();
   if(tu_outline_on)tuey::outline::renumber(tdoc,tu_outline_fmt(),tdoc.cursor);
  }
 }
 else if(c==7){
  tdoc.delete_forward();
  if(tu_outline_on)tuey::outline::renumber(tdoc,tu_outline_fmt(),tdoc.cursor);
 }
 else if(c=='\n'&&tu_outline_on&&tuey::outline::enter(tdoc,tu_outline_fmt())){}
 else if(c=='\t'&&tu_outline_on&&tuey::outline::shift_level(tdoc,tu_outline_fmt(),shift?-1:1)){}
 else if(c=='\t'&&tu_outline_on&&tuey::outline::item_at_ok(tdoc)){}
 else if(c=='\n'||c=='\t'||(c>=32&&c<=126)){
#ifdef WS_PROGRAM
  sp_before_type(c);
#endif
  if(!tdoc.type(uint8_t(c)))tu_note("Document is full (256 KB limit)");
#ifdef WS_PROGRAM
  else sp.typing=true;
#endif
 }else{
  if(c==3)tdoc.left(shift);
  else if(c==4)tdoc.right(shift);
  else if(c==1)tdoc.up(shift);
  else if(c==2)tdoc.down(shift);
  else if(c==5)tdoc.home(shift);
  else if(c==6)tdoc.end(shift);
  else if(c==12)tdoc.vertical(-v.rows,shift);
  else if(c==13)tdoc.vertical(v.rows,shift);
  else return;
 }
 tu.follow=true;
}

// ---- mouse ---------------------------------------------------------------------------------
// Document position under the pointer. While dragging past the top or bottom
// of the paper (clamp_scroll), the view scrolls one line.
uint32_t tu_pos_at_pointer(const TuView& v,bool clamp_scroll){
 const int dy=pointer_y-v.text_y;
 uint32_t line;
 if(dy<0){
  if(clamp_scroll&&tu.top>0)--tu.top;
  line=uint32_t(tu.top);
 }else{
  if(clamp_scroll&&dy>=v.text_h&&tu.top<tu_max_top(v.text_h))++tu.top;
  line=tdoc.line_at_y(tdoc.line_y[tu.top]+uint32_t(dy));
 }
 const int dx=pointer_x-v.text_x;
 return tdoc.pos_nearest(line,dx>0?uint32_t(dx)*tuey::px64:0);
}
// Index of the character under the pointer (for double and triple clicks).
uint32_t tu_char_at_pointer(const TuView& v){
 const int dy=pointer_y-v.text_y;
 const uint32_t line=dy<0?uint32_t(tu.top):tdoc.line_at_y(tdoc.line_y[tu.top]+uint32_t(dy));
 const int dx=pointer_x-v.text_x;
 return tdoc.pos_at(line,dx>0?uint32_t(dx)*tuey::px64:0);
}
const char* const tu_tab_names[3]={"Left","Center","Right"};
// Finish dragging a stop: the whole drag (or the new stop) becomes one undo step.
void tu_tab_drop(){
 const tuey::TabSet now=tu_dragged_tabs();
 tdoc.tabs=tu.tab_before;tdoc.layout_valid=false;
 tu.tab_drag=false;
 if(!tdoc.set_tabs(now))return;
 char n[80];
 if(tu.tab_removing)copystr(n,"Tab stop removed",sizeof n);
 else{copystr(n,tu_tab_names[tu.tab_drag_kind],sizeof n);tu_cat(n,sizeof n," tab at ");char in[24];tu_inches(in,sizeof in,tu.tab_pos);tu_cat(n,sizeof n,in);}
 tu_note(n);
}
// Move the dragged stop under the pointer, snapped to 1/16 inch; well above or below
// the ruler it is being dragged off (and will be removed when dropped).
void tu_tab_follow(const TuView& v){
 const auto& w=windows[tuey_window];const TuRect r=tu_ruler_rect(w,v);
 int px=pointer_x-tu.tab_grab-v.text_x;
 if(px<0)px=0;if(px>v.text_w)px=v.text_w;
 px=(px+tu_tab_snap/2)/tu_tab_snap*tu_tab_snap;
 tu.tab_pos=uint32_t(px)*tuey::px64;
 tu.tab_removing=pointer_y<r.y-16||pointer_y>r.y+r.h+16;
 tdoc.tabs=tu_dragged_tabs();tdoc.layout_valid=false;   // the text follows while dragging
}
void tuey_mouse(bool held){
 const TuView v=tu_sync();
 if(tu.tab_drag){if(held)tu_tab_follow(v);else tu_tab_drop();dirty=true;return;}
 if(!held){tu.mouse_select=false;tu.thumb_drag=false;dirty=true;return;}
 if(tu.mouse_select){tdoc.set_cursor(tu_pos_at_pointer(v,true),true);tu.caret=true;}
 else if(tu.thumb_drag){
  int ty,th;tu_thumb(v,ty,th);
  const int max_top=tu_max_top(v.text_h),range=v.paper_h-th;
  if(range>0&&max_top>0){
   int pos=pointer_y-tu.thumb_grab-v.paper_y;if(pos<0)pos=0;if(pos>range)pos=range;
   const uint32_t target=uint32_t(uint64_t(pos)*tdoc.line_y[max_top]/uint32_t(range));
   tu.top=int(tdoc.line_at_y(target));if(pos==range||tu.top>max_top)tu.top=max_top;
  }
 }
 dirty=true;
}
bool tuey_mouse_active(){return tu.mouse_select||tu.thumb_drag||tu.tab_drag;}
bool tu_dlg_click(const Window& w){
 const TuDlg d=tu_dlg_geometry(w);const TuRect& r=d.box;
 if(tu.replace){
  char m[1100];copystr(m,tuey::leaf(tu.target),sizeof m);tu_cat(m,sizeof m," already exists.\nReplace it?");
  const TuRect br=tu_box_rect(w,m);
  for(int i=0;i<2;++i){const TuRect b=tu_box_button(br,tu_replace_labels,2,i);if(hit(b.x,b.y,b.w,b.h)){if(i==0)tu_dlg_store(tu.target);else tu.replace=false;return true;}}
  return true;
 }
 if(hit(r.x+r.w-14-100-10-100,d.btn_y,100,30)){tu_dlg_accept();return true;}
 if(hit(r.x+r.w-14-100,d.btn_y,100,30)){tu.modal=TuModal::None;tu.then=TuAct::None;return true;}
 if(hit(r.x+14,d.list_y,r.w-28,d.list_h)){
  const int i=tu.list_top+(pointer_y-d.list_y)/tu_line;
  if(i>=0&&i<int(tu.rows)){
   // One click selects; a double click opens the file (or saves to it), or enters the folder.
   const int clicks=tu_click_count(tu.list_click,i);
   tu_dlg_pick(i);
   if(clicks>=2){
    tu.list_click.count=0;           // the next click starts a new series
    if(tu_rows[i].dir)tu_dlg_enter_row(i);
    else tu_dlg_accept();
   }
  }
  return true;
 }
 return true;
}
// Toolbar and size list clicks. Returns true when the click was theirs.
// A press on the ruler: the kind selector, an existing stop (drag it; a double click
// changes its kind) or empty ruler (add a stop there and drag it).
void tu_ruler_click(const Window& w,const TuView& v){
 const TuRect sel=tu_tab_selector(w,v);
 if(hit(sel.x,sel.y,sel.w,sel.h)){
  tu.tab_kind=uint8_t((tu.tab_kind+1)%tuey::tab_kinds);
  char n[60];copystr(n,"Clicks on the ruler add ",sizeof n);tu_cat(n,sizeof n,tu.tab_kind==tuey::tab_left?"left":tu.tab_kind==tuey::tab_center?"center":"right");tu_cat(n,sizeof n," tabs");tu_note(n);
  return;
 }
 const int px=pointer_x-v.text_x;
 if(px<-6||px>v.text_w+6)return;
 int best=-1,best_d=6;
 for(uint32_t k=0;k<tdoc.tabs.count;++k){
  int d=pointer_x-tu_stop_x(v,tdoc.tabs.stop[k].pos);if(d<0)d=-d;
  if(d<best_d){best=int(k);best_d=d;}
 }
 const int clicks=tu_click_count(tu.ruler_click,best>=0?int(tdoc.tabs.stop[best].pos/tuey::px64)+1:0);
 if(best>=0&&clicks>=2){                                  // double click: next kind
  tuey::TabSet t=tdoc.tabs;t.stop[best].kind=uint8_t((t.stop[best].kind+1)%tuey::tab_kinds);
  if(tdoc.set_tabs(t)){char n[60];copystr(n,tu_tab_names[t.stop[best].kind],sizeof n);tu_cat(n,sizeof n," tab");tu_note(n);}
  tu.ruler_click.count=0;tu.follow=false;return;
 }
 tu.tab_before=tdoc.tabs;tu.tab_drag=true;tu.tab_removing=false;
 if(best>=0){
  tu.tab_existing=true;tu_tab_origin=tdoc.tabs.stop[best].pos;tu.tab_drag_kind=tdoc.tabs.stop[best].kind;
  tu.tab_grab=pointer_x-tu_stop_x(v,tu_tab_origin);tu.tab_pos=tu_tab_origin;
 }else{
  if(tdoc.tabs.count>=tuey::max_tabs){tu.tab_drag=false;tu_note("A document can have up to 32 tab stops");return;}
  tu.tab_existing=false;tu.tab_drag_kind=tu.tab_kind;tu.tab_grab=0;
  tu_tab_follow(v);
 }
}
bool tu_toolbar_click(const Window& w){
 const bool font_was_open=tu.font_open;
 if(tu.font_open){
  const TuRect r=tu_font_list(w);
  if(hit(r.x,r.y,r.w,r.h)){
   const int i=(pointer_y-r.y-4)/tu_font_item;
   if(i>=0&&i<int(tuey::family_count))tu_set_family(uint8_t(i));
   return true;
  }
  // Elsewhere: close the list. On the toolbar the click goes on to its button;
  // on the page it does nothing else, so the selection the list was for is kept.
  tu.font_open=false;
  if(!hit(w.x+4,tu_toolbar_y(w),w.w-8,tu_toolbar))return true;
 }
 if(tu.size_open){
  const TuRect r=tu_size_list(w);
  if(hit(r.x,r.y,r.w,r.h)){
   const int i=(pointer_y-r.y-4)/tu_size_item;
   if(i>=0&&i<int(tuey::size_count))tu_set_size(i);
   return true;
  }
  tu.size_open=false;   // as for the font list
  if(!hit(w.x+4,tu_toolbar_y(w),w.w-8,tu_toolbar))return true;
  if(hit(tu_tool_rect(w,TB_SIZE).x,tu_tool_rect(w,TB_SIZE).y,tu_tool_rect(w,TB_SIZE).w,tu_tool_rect(w,TB_SIZE).h))return true;   // the size box itself toggles it shut
 }
 if(!hit(w.x+4,tu_toolbar_y(w),w.w-8,tu_toolbar))return false;
 for(int i=0;i<TB_COUNT;++i){
  if(!tu_tool_visible(w,i))continue;
  const TuRect r=tu_tool_rect(w,i);
  if(!hit(r.x,r.y,r.w,r.h))continue;
  if(i==TB_FONT){if(!font_was_open)tu_open_font_list();}
  else if(i==TB_SIZE){tu.size_open=true;tu.font_open=false;tu.menu=-1;}
  else if(i==TB_SMALLER)tu_command(TC_SMALLER);
  else if(i==TB_BIGGER)tu_command(TC_BIGGER);
  else if(i==TB_BOLD)tu_command(TC_BOLD);
  else if(i==TB_ITALIC)tu_command(TC_ITALIC);
  else if(i==TB_UNDER)tu_command(TC_UNDER);
  else if(i==TB_UNDO)tu_command(TC_UNDO);
  else if(i==TB_REDO)tu_command(TC_REDO);
  else if(i==TB_FIND)tu_command(TC_FIND);
  else tu_command(TC_REPLACE);
  break;
 }
 return true;
}
void tuey_click(const Window& w){
 dirty=true;tu.caret=true;tu.caret_at=click_time();
#ifdef WS_PROGRAM
 sp.typing=false;
#endif
 if(tu.modal==TuModal::Open||tu.modal==TuModal::Save){tu_dlg_click(w);return;}
#ifdef WS_PROGRAM
 if(tu.modal==TuModal::Spell){sp_click(w);return;}
#endif
 if(tu.modal!=TuModal::None){
  const char* const* labels=tu.modal==TuModal::Confirm?tu_confirm_labels:tu.modal==TuModal::Help?tu_close_labels:tu_ok_labels;
  const int count=tu.modal==TuModal::Confirm?3:1;
  char m[300];
  const char* text=tu.message;
  if(tu.modal==TuModal::Confirm){copystr(m,"Save changes to ",sizeof m);tu_cat(m,sizeof m,tu.name[0]?tu.name:"Untitled");tu_cat(m,sizeof m,"?");text=m;}
  else if(tu.modal==TuModal::Help)text=tu_keys_text;
  const TuRect r=tu_box_rect(w,text);
  for(int i=0;i<count;++i){
   const TuRect b=tu_box_button(r,labels,count,i);
   if(hit(b.x,b.y,b.w,b.h)){if(tu.modal==TuModal::Confirm)tu_confirm_choice(i);else tu.modal=TuModal::None;return;}
  }
  return;
 }
 // Menu bar and open drop-down.
 int hit_title=-1;
 for(int i=0;i<tu_menu_count;++i)if(hit(tu_title_x(w,i),w.y+30,tu_title_w(i),tu_menubar))hit_title=i;
 if(tu.menu>=0){
  int n;const TuItem* it=tu_items(tu.menu,n);
  const int x=tu_title_x(w,tu.menu),y=w.y+30+tu_menubar;
  if(hit(x,y,tu_drop_w,n*tu_item_h+8)){
   const int i=(pointer_y-y-4)/tu_item_h;
   if(i>=0&&i<n&&tu_enabled(it[i].cmd))tu_command(it[i].cmd);
   return;
  }
  if(hit_title>=0&&hit_title!=tu.menu){tu.menu=hit_title;tu.menu_item=0;}else tu.menu=-1;
  return;
 }
 if(hit_title>=0){tu.menu=hit_title;tu.menu_item=0;tu.size_open=false;tu.font_open=false;return;}
 if(tu_toolbar_click(w))return;
 if(tu_find_click(w))return;
 const TuView v=tu_sync();
 if(!tu.hide_ruler){
  const TuRect r=tu_ruler_rect(w,v);
  if(hit(r.x,r.y-2,r.w,r.h+4)){tu_ruler_click(w,v);return;}
 }
 if(hit(v.sb_x,v.paper_y,tu_sbw,v.paper_h)){
  int ty,th;tu_thumb(v,ty,th);
  if(pointer_y>=ty&&pointer_y<ty+th){tu.thumb_drag=true;tu.thumb_grab=pointer_y-ty;}
  else if(pointer_y<ty)tu.top-=v.rows;else tu.top+=v.rows;
  return;
 }
 if(hit(v.paper_x,v.paper_y,v.paper_w-tu_sbw,v.paper_h)){
  tu.note[0]=0;tf.focus=0;
  const int clicks=key_shift?1:tu_click_count(tu.text_click,0);
  if(clicks==2)tdoc.select_word(tu_char_at_pointer(v));             // double click: the word
  else if(clicks>=3)tdoc.select_paragraph(tu_char_at_pointer(v));   // triple click: the paragraph
  else{tdoc.set_cursor(tu_pos_at_pointer(v,false),key_shift);tu.mouse_select=true;}
 }
}
// Hover feedback for the drop-down; returns true when the screen must repaint.
bool tu_update_hover_control();
bool tuey_hover(){
 if(tu_update_hover_control())return true;
 if(tu.menu<0||tu.modal!=TuModal::None)return false;
 const auto& w=windows[tuey_window];
 if(!w.open||w.hidden)return false;
 for(int i=0;i<tu_menu_count;++i)if(i!=tu.menu&&hit(tu_title_x(w,i),w.y+30,tu_title_w(i),tu_menubar)){tu.menu=i;tu.menu_item=0;return true;}
 int n;const TuItem* it=tu_items(tu.menu,n);
 const int x=tu_title_x(w,tu.menu),y=w.y+30+tu_menubar;
 if(!hit(x,y,tu_drop_w,n*tu_item_h+8))return false;
 const int i=(pointer_y-y-4)/tu_item_h;
 if(i>=0&&i<n&&i!=tu.menu_item&&tu_enabled(it[i].cmd)){tu.menu_item=i;return true;}
 return false;
}
void tuey_wheel(int ticks){
 auto& w=windows[tuey_window];
 if(focus!=tuey_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=tuey_window)return;
 if(tu.modal==TuModal::Open||tu.modal==TuModal::Save){
  tu.list_top-=3*ticks;
  if(tu.list_top<0)tu.list_top=0;
  const TuDlg d=tu_dlg_geometry(w);
  const int limit=int(tu.rows)>d.rows?int(tu.rows)-d.rows:0;
  if(tu.list_top>limit)tu.list_top=limit;
  dirty=true;return;
 }
 if(tu.modal!=TuModal::None||tu.menu>=0||tu.size_open||tu.font_open)return;
 tu.top-=3*ticks;dirty=true;
}
// Called when another window takes focus.
void tuey_blur(){if(tu.menu>=0||tu.size_open||tu.font_open){tu.menu=-1;tu.size_open=false;tu.font_open=false;dirty=true;}tu.mouse_select=false;tu.thumb_drag=false;if(tu.tab_drag){tu_tab_drop();dirty=true;}}

#endif
#ifndef WS_PROGRAM
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
// ---- caret blink: repaints only the caret's line ------------------------------------------
void tuey_tick(){
 auto& w=windows[tuey_window];
 if(!w.open||w.hidden||!tu_caret_active()||menu||file_menu||file_dialog!=FileDialog::None||drag>=0)return;
 const uint64_t now=click_time();
 if(folder_elapsed(now,tu.caret_at)<folder_interval(530))return;
 tu.caret_at=now;tu.caret=!tu.caret;
 if(!tdoc.layout_valid||tu.top<0||uint32_t(tu.top)>=tdoc.lines)return;
 const TuView v=tu_view_of(w);
 const uint32_t line=tdoc.line_of(tdoc.cursor);
 if(line<uint32_t(tu.top))return;
 const int y=v.text_y+int(tdoc.line_y[line]-tdoc.line_y[tu.top]);
 const TuRect clip=tu_text_clip(v);
 if(y>=clip.y+clip.h)return;
 fb=&canvas;tu_paint_line(v,line,y);fb=screen;
 restore_pointer();
 int y0=y<clip.y?clip.y:y,y1=y+int(tdoc.line_height(line));
 if(y1>clip.y+clip.h)y1=clip.y+clip.h;
 for(int yy=y0;yy<y1&&yy<height;++yy){
  auto* dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+yy*screen->pitch);
  for(int x=clip.x;x<clip.x+clip.w&&x<width;++x)dst[x]=buffer[yy*width+x];
 }
 present_pointer();
}

// ---- launching -----------------------------------------------------------------------------------
void tuey_launch(){
 menu=false;
 auto& w=windows[tuey_window];
 if(!w.open){tu_reset();w.open=true;log("TUEY: opened\n");}
 focus_window(tuey_window);dirty=true;
}
void tuey_request_close(){tu_guard(TuAct::Close);}
// 0.66.18: what people click (icon, Start menu, taskbar, a document in Files) opens the Wordsmith PROGRAM; if it cannot start,
// the built-in Wordsmith below opens instead. Ruth still types into the built-in one until she is moved over.
void tuey_open_file(const char* full_path);
#ifdef MOKI_USERLAND
bool ws_launch(const char* path);
void wordsmith_open(const char* path){
 if(ws_launch(path))return;
 if(path&&path[0])tuey_open_file(path);else tuey_launch();
}
#else
void wordsmith_open(const char* path){if(path&&path[0])tuey_open_file(path);else tuey_launch();}   // the tests have no Wordsmith program
#endif
void tuey_open_file(const char* full_path){
 tuey_launch();
 tu_guard(TuAct::OpenPath,full_path);
}

// ---- the TUEY window frame -------------------------------------------------------------------
// TUEY draws its own frame (kernel/desktop.inc calls paint_tuey_frame instead of the plain
// one): a soft shadow, rounded corners, a shaded title bar with the TUEY icon and a
// proportional bold title, and drawn minimize / maximize / close buttons that light up
// under the pointer. The buttons keep exactly the positions the desktop uses for them.
#endif
#ifdef MOKI_USERLAND   // 0.66.65: what the desktop still calls; Wordsmith is the program now
bool ws_launch(const char* path);
void wordsmith_open(const char* path){
 if(ws_launch(path))return;
 show_dialog("Wordsmith","The Wordsmith program did not load. In the Console type APP INSTALL, then restart.");
}
void tuey_launch(){wordsmith_open(nullptr);}
void tuey_open_file(const char* full_path){wordsmith_open(full_path);}
void tuey_request_close(){windows[tuey_window].open=false;focus_visible_window();}
void tuey_tick(){}
void paint_tuey(const Window&){}
void paint_tuey_frame(const Window&){}
const char* tu_title_text(){return "Wordsmith";}
void tuey_click(const Window&){}
void tuey_key(char){}
bool tuey_hover(){return false;}
void tuey_wheel(int){}
void tuey_mouse(bool){}
bool tuey_mouse_active(){return false;}
void tuey_blur(){}
#endif
// Blend an RGBA image (size x size, straight alpha) onto the canvas.
void tu_rgba(int x,int y,const uint8_t* px,int size){
 for(int yy=0;yy<size;++yy)for(int xx=0;xx<size;++xx){
  const uint8_t* q=px+4*(yy*size+xx);
  tu_mix(x+xx,y+yy,uint32_t(q[0])<<16|uint32_t(q[1])<<8|q[2],q[3]);
 }
}
// Darken a rectangle (for shadows).
void tu_shade(int x,int y,int w,int h,unsigned a){for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)tu_mix(xx,yy,0x0a1218,a);}
uint32_t tu_lerp(uint32_t a,uint32_t b,int t,int n){
 uint32_t out=0;
 for(int sh=0;sh<24;sh+=8){const int ca=int((a>>sh)&255),cb=int((b>>sh)&255);out|=uint32_t(ca+(cb-ca)*t/(n?n:1))<<sh;}
 return out;
}
TuRect tu_control_rect(const Window& w,int i){return {w.x+w.w-98+32*i,w.y+5,28,23};}
// Rounded corners: for each of the 7 rows nearest a corner, how many pixels are left out
// and how much of the pixel at the curve is covered (worked out for a radius of 7).
uint32_t tu_frame_color(int yy,bool focused){                             // the frame's color in this row (0.102.0: remote.inc needs it too)
 const uint32_t top=focused?0x5296b8:0x5c6973,bottom=focused?0x2c637e:0x3b4650;
 if(yy==0)return focused?0x86bcd6:0x7a8790;                                // a light top edge
 if(yy==30)return 0x17242d;                                               // under the title bar
 return yy<30?tu_lerp(top,bottom,yy,29):0x23303b;
}
constexpr int tu_corner_rows=7;
constexpr int tu_corner_inset[tu_corner_rows]={5,3,2,1,1,1,1};
constexpr unsigned tu_corner_edge[tu_corner_rows]={153,84,92,16,137,214,250};
void tu_frame_row(const Window& w,int yy,uint32_t rgb,bool round){
 int inset=0;unsigned edge=0;
 if(round){
  const int k=yy<tu_corner_rows?yy:w.h-1-yy<tu_corner_rows?w.h-1-yy:-1;
  if(k>=0){inset=tu_corner_inset[k];edge=tu_corner_edge[k];}
 }
 box(w.x+inset,w.y+yy,w.w-2*inset,1,rgb);
 if(edge){tu_mix(w.x+inset-1,w.y+yy,rgb,edge);tu_mix(w.x+w.w-inset,w.y+yy,rgb,edge);}
}
// Shared by TUEY and Bookkeeper: `id` is the window, `hover` the button under the pointer.
void tu_paint_control(const Window& w,int id,int i,int hover){
 const TuRect r=tu_control_rect(w,i);
 const bool pressed=console_control_pressed==i&&control_window==id&&hit(r.x,r.y,r.w,r.h);
 const bool hot=hover==i||pressed;
 if(hot){
  const uint32_t bg=i==2?(pressed?0xa83a36:0xd64b45):(pressed?0x2a5a72:0x5d9ab8);
  box(r.x+1,r.y,r.w-2,r.h,bg);box(r.x,r.y+1,1,r.h-2,bg);box(r.x+r.w-1,r.y+1,1,r.h-2,bg);
 }
 const uint32_t ink=0xffffff;const int cx=r.x+r.w/2,cy=r.y+r.h/2;
 if(i==0)box(cx-5,cy+3,10,2,ink);                                      // minimize: a bar
 else if(i==1&&!w.max){box(cx-5,cy-5,11,2,ink);box(cx-5,cy-3,1,8,ink);box(cx+5,cy-3,1,8,ink);box(cx-5,cy+4,11,1,ink);}
 else if(i==1){                                                         // restore: two windows
  box(cx-2,cy-6,9,2,ink);box(cx+6,cy-4,1,6,ink);box(cx+3,cy+1,4,1,ink);
  box(cx-6,cy-2,9,2,ink);box(cx-6,cy,1,6,ink);box(cx+2,cy,1,6,ink);box(cx-6,cy+5,9,1,ink);
 }else{
  // close: an anti-aliased X, coverage from the distance to each diagonal (half-pixel units)
  for(int yy=-6;yy<=6;++yy)for(int xx=-6;xx<=6;++xx){
   const int ux=2*xx,uy=2*yy;
   const int d1=ux-uy<0?uy-ux:ux-uy,d2=ux+uy<0?-(ux+uy):ux+uy,d=d1<d2?d1:d2;   // |x-y|, |x+y|
   const int dist=d*707/1000;                                         // in half pixels
   const unsigned a=dist<=2?255:dist>=4?0:unsigned((4-dist)*255/2);
   if(a&&xx>=-5&&xx<=5&&yy>=-5&&yy<=5)tu_mix(cx+xx,cy+yy,ink,a);
  }
 }
}
// The frame of an application window (TUEY, Bookkeeper): shadow, rounded corners, shaded
// title bar with a 16 px icon and a bold title, and the three buttons.
// close_only: message boxes have just the close button.
constexpr int tu_shadow_n=6;struct TuShadow{int x,y,w,h;unsigned a;};       // soft shadow, below and right; it is drawn in this order
void tu_shadow(const Window& w,TuShadow* s){
 s[0]={w.x+3,w.y+w.h,w.w-2,2,46};s[1]={w.x+5,w.y+w.h+2,w.w-6,2,26};s[2]={w.x+7,w.y+w.h+4,w.w-10,2,12};
 s[3]={w.x+w.w,w.y+5,2,w.h-3,46};s[4]={w.x+w.w+2,w.y+7,2,w.h-7,26};s[5]={w.x+w.w+4,w.y+9,2,w.h-11,12};
}
void tu_paint_frame(const Window& w,int id,const char* title,const uint8_t* icon16,int hover,bool close_only=false){
 const bool focused=focus==id,round=!w.max;
 const TuRect saved=tu_clip;tu_clip={0,0,width,height};
 if(round){TuShadow s[tu_shadow_n];tu_shadow(w,s);for(const auto& r:s)tu_shade(r.x,r.y,r.w,r.h,r.a);}
 for(int yy=0;yy<w.h;++yy)tu_frame_row(w,yy,tu_frame_color(yy,focused),round);
 if(round){box(w.x,w.y+30,1,w.h-30-tu_corner_rows,0x3a4c58);box(w.x+w.w-1,w.y+30,1,w.h-30-tu_corner_rows,0x3a4c58);}
 // icon, title (bold Sans, with a soft shadow), buttons
 tu_rgba(w.x+9,w.y+7,icon16,16);
 const tuey::Style st=tuey::with_size(tuey::default_style|tuey::st_bold,2);
 const int max_w=w.w-(close_only?34:98)-40;
 if(max_w>20){
  tu_text(w.x+33,w.y+21,st,title,0x0f2a38,max_w);
  tu_text(w.x+32,w.y+20,st,title,focused?0xffffff:0xd5dde2,max_w);
 }
 for(int i=close_only?2:0;i<3;++i)tu_paint_control(w,id,i,hover);
 tu_clip=saved;
}
#ifndef MOKI_USERLAND
void paint_tuey_frame(const Window& w){tu_paint_frame(w,tuey_window,tu_title_text(),tuey_icon_16,tu.hover_control);}
#endif
// Which title-bar button of window id is under the pointer (-1 for none).
int tu_control_under_pointer(int id){
 const auto& w=windows[id];
 if(!w.open||w.hidden||window_at_pointer()!=id)return -1;
 for(int i=0;i<3;++i){const TuRect r=tu_control_rect(w,i);if(hit(r.x,r.y,r.w,r.h))return i;}
 return -1;
}
// Which title-bar button is under the pointer (-1 for none). Returns true when that changed.
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Wordsmith is not in the kernel any more (the program and host tests still build it)
bool tu_update_hover_control(){
 const int now=tu_control_under_pointer(tuey_window);
 if(now==tu.hover_control)return false;
 tu.hover_control=now;return true;
}
#else
[[maybe_unused]] bool tu_update_hover_control(){return false;}
#endif

// ---- the TUEY icon on the desktop ---------------------------------------------------------------
// Drawn on the desktop background at the top right, clear of where the windows open.
// One click selects it, a double click starts TUEY. Windows are drawn over it.
bool tu_icon_selected=false;
TuClick tu_icon_click{};
TuRect tu_desktop_icon_rect(){return {width-104,16,88,88};}
void tuey_paint_desktop_icon(){
 const TuRect r=tu_desktop_icon_rect(),saved=tu_clip;tu_clip={0,0,width,height-panel};
 if(tu_icon_selected){
  for(int yy=r.y;yy<r.y+r.h;++yy)for(int xx=r.x;xx<r.x+r.w;++xx)tu_mix(xx,yy,0x3d8fd1,52);
  box(r.x+1,r.y,r.w-2,1,0x7fb0d3);box(r.x+1,r.y+r.h-1,r.w-2,1,0x7fb0d3);box(r.x,r.y+1,1,r.h-2,0x7fb0d3);box(r.x+r.w-1,r.y+1,1,r.h-2,0x7fb0d3);
 }
 tu_rgba(r.x+(r.w-48)/2,r.y+8,tuey_icon_48,48);
 const tuey::Style st=tuey::with_size(tuey::default_style|tuey::st_bold,2);
 const char* name="Wordsmith";
 tu_text(r.x+(r.w-tu_text_width(st,name))/2,r.y+74,st,name,tu_icon_selected?0x0f3f5c:0x1b2733);
 tu_clip=saved;
}
// A press on empty desktop. Returns true when the screen must be repainted.
bool tuey_desktop_press(){
 const TuRect r=tu_desktop_icon_rect();
 if(hit(r.x,r.y,r.w,r.h)){
  const int clicks=tu_click_count(tu_icon_click,1);
  tu_icon_selected=true;
  if(clicks>=2){tu_icon_click.count=0;log("TUEY: desktop icon\n");wordsmith_open(nullptr);}
  return true;
 }
 tu_icon_click.count=0;
 if(tu_icon_selected){tu_icon_selected=false;return true;}
 return false;
}

#endif
