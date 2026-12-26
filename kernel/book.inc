// Bookkeeper: the MOKI64 spreadsheet window.
// The sheet itself (cells, formulas, recalculation, undo, files) is include/book.hpp,
// unit-tested on the host. This file is the window: drawing, keyboard, mouse, menus,
// dialogs and charts. It uses TUEY's fonts and drawing helpers (kernel/tuey.inc).
extern "C" const uint8_t book_icon_48[],book_icon_16[];
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Bookkeeper is not in the kernel any more (the program and host tests still build it)
book::Sheet bsheet;
uint8_t bfile[book::file_buffer];

enum class BkModal:uint8_t{None,Confirm,Message,Open,Save,Export,Help,Function,Rename,DeletePage,ColWidth};
enum class BkAct:uint8_t{None,New,Open,OpenPath,Close};
enum BkDrag{BD_NONE,BD_CELLS,BD_ROWS,BD_COLS,BD_WIDTH,BD_CHART_MOVE,BD_CHART_SIZE,BD_VTHUMB,BD_HTHUMB,BD_POINT};
struct BkState{
 char path[1024],name[128];bool from_csv;
 int menu,menu_item;
 int ar,ac,er,ec;                  // the active cell, and the other corner of the selection
 int top,left;                     // first row and column on screen
 bool editing,caret_mode;          // caret_mode: Left/Right move inside the text (F2, double click)
 tuey::Field field;
 int point_at,point_len,point_r,point_c;   // a reference being pointed at while typing a formula
 int drag,drag_col,drag_x0,drag_w0,chart_sel,grab_x,grab_y,thumb_grab;
 book::Chart chart_start;
 int palette;                      // 0 closed, 1 text colour, 2 fill colour
 bool font_open,size_open,marquee;int font_hi,size_hi;
 BkModal modal;BkAct pending,then;char pending_path[1024];
 char title[48],message[700],note[140];int button;
 char folder[1024],target[1024],dlg_error[200];tuey::Field dfield;int sel,list_top;unsigned rows;bool focus_list,replace,fresh_field,export_mode;
 TuClick grid_click,list_click,header_click;int hover_control;
 int tab_start;                    // Tab moves right; Enter then returns to this column (-1: none)
 int fn_group,fn_sel,fn_top;TuClick fn_click;   // the Insert Function list
 int edit_page;                    // the page of the cell being typed in (pointing may show another)
 int tab_first;TuClick tab_click;  // the page tabs
 int page_view[book::max_pages][6];// each page's selection and scroll: ar ac er ec top left
 // 0.28.0
 int drag_c1,drag_c2;uint16_t drag_ws[book::max_cols];   // columns resized together, and their widths before
 int width_c1,width_c2;                                  // the Column Width dialog's columns
 bool painting;int paint_page,paint_r,paint_c;           // Copy Format: waiting for the cells to paint
};
struct BkRow{char name[128];bool dir;uint32_t size;};
BkState bk{};
// 0.28.5: the Find / Replace bar, between the formula bar and the cells
struct BkFind{bool open,replace_row,match_case;int focus;tuey::Field find,repl;};
BkFind bf{};
constexpr int bk_find_row=34;
int bk_find_h(){return bf.open?(bf.replace_row?2*bk_find_row+4:bk_find_row+4):0;}
BkRow bk_rows[1024];
extern int bk_fmt_rows,bk_fmt_cols;   // Copy Format (below)
uint32_t bk_clip_serial=0;   // the desktop clipboard serial when Bookkeeper last copied
void bk_open_functions();
void bk_page_command(int cmd);void bk_follow_page(int was);void bk_show_page(int p);void bk_tab_reveal();


constexpr int bk_menubar=24,bk_toolbar=34,bk_fbar=28,bk_hdr=22,bk_rowh=22,bk_rowhdr=46,bk_sb=14,bk_status=24,bk_item_h=26,bk_drop_w=300,bk_menu_count=6,bk_tabs=26;
enum {BC_NEW,BC_OPEN,BC_SAVE,BC_SAVEAS,BC_EXPORT,BC_CLOSE,BC_UNDO,BC_CUT,BC_COPY,BC_PASTE,BC_DELETE,BC_FILLDOWN,BC_FILLRIGHT,BC_ALL,
 BC_BOLD,BC_ITALIC,BC_UNDER,BC_FONT,BC_LEFT,BC_CENTER,BC_RIGHT,BC_GENERAL,BC_NUMBER,BC_CURRENCY,BC_PERCENT,BC_COMMA,BC_MOREDEC,BC_LESSDEC,
 BC_TEXTCOLOR,BC_FILLCOLOR,BC_CLEARFMT,BC_BAR,BC_LINE,BC_DELCHART,BC_KEYS,BC_FUNCS,BC_ABOUT,BC_SUM,BC_INSERTFN,
 BC_PAGE_NEW,BC_PAGE_RENAME,BC_PAGE_DELETE,BC_PAGE_LEFT,BC_PAGE_RIGHT,BC_PAGE_NEXT,BC_PAGE_PREV,BC_SIZE,BC_BIGGER,BC_SMALLER,BC_PRINT,
 BC_COPYFMT,BC_PASTEFMT,BC_COLWIDTH,BC_AUTOFIT,BC_RECENT0,BC_RECENT1,BC_RECENT2,
 BC_INSROW,BC_INSCOL,BC_DELROW,BC_DELCOL,BC_SORTUP,BC_SORTDOWN,
 BC_REDO,BC_FIND,BC_FINDNEXT,BC_FINDPREV,BC_REPLACE,BC_PREVIEW};   // 0.28.5
void print_sheet();   // kernel/print.inc
#ifdef BK_PROGRAM
void print_preview_sheet();
#endif
struct BkItem{const char* label;const char* keys;int cmd;};
const BkItem bk_file[]={{"New","Ctrl+N",BC_NEW},{"Open...","Ctrl+O",BC_OPEN},{"Save","Ctrl+S",BC_SAVE},{"Save As...","Ctrl+Shift+S",BC_SAVEAS},{"Export CSV...","",BC_EXPORT},{"Print...","Ctrl+P",BC_PRINT},{"Print Preview...","",BC_PREVIEW},{"Close Bookkeeper","",BC_CLOSE}};
const BkItem bk_edit[]={{"Undo","Ctrl+Z",BC_UNDO},{"Redo","Ctrl+Y",BC_REDO},{"Cut","Ctrl+X",BC_CUT},{"Copy","Ctrl+C",BC_COPY},{"Paste","Ctrl+V",BC_PASTE},{"Delete","Del",BC_DELETE},
 {"Fill Down","Ctrl+D",BC_FILLDOWN},{"Fill Right","Ctrl+R",BC_FILLRIGHT},{"Select All","Ctrl+A",BC_ALL},{"Find...","Ctrl+F",BC_FIND},{"Find Next","Ctrl+G",BC_FINDNEXT},{"Replace...","Ctrl+H",BC_REPLACE},{"Insert Function...","Shift+F3",BC_INSERTFN},
 {"Copy Format","Ctrl+Shift+C",BC_COPYFMT},{"Paste Format","Ctrl+Shift+V",BC_PASTEFMT},
 {"Insert Row","",BC_INSROW},{"Insert Column","",BC_INSCOL},{"Delete Row","",BC_DELROW},{"Delete Column","",BC_DELCOL},
 {"Sort A to Z","",BC_SORTUP},{"Sort Z to A","",BC_SORTDOWN}};
const BkItem bk_format_menu[]={{"Bold","Ctrl+B",BC_BOLD},{"Italic","Ctrl+I",BC_ITALIC},{"Underline","Ctrl+U",BC_UNDER},{"Font...","",BC_FONT},
 {"Font Size...","",BC_SIZE},{"Bigger Text","Ctrl+]",BC_BIGGER},{"Smaller Text","Ctrl+[",BC_SMALLER},
 {"Align Left","",BC_LEFT},{"Align Center","",BC_CENTER},{"Align Right","",BC_RIGHT},
 {"General","",BC_GENERAL},{"Number","",BC_NUMBER},{"Currency","",BC_CURRENCY},{"Percent","",BC_PERCENT},{"Thousands","",BC_COMMA},
 {"More Decimals","",BC_MOREDEC},{"Fewer Decimals","",BC_LESSDEC},{"Text Color...","",BC_TEXTCOLOR},{"Fill Color...","",BC_FILLCOLOR},{"Clear Formats","",BC_CLEARFMT},
 {"Column Width...","Ctrl+W",BC_COLWIDTH},{"AutoFit Column Width","",BC_AUTOFIT}};
const BkItem bk_chart[]={{"Bar Chart","",BC_BAR},{"Line Chart","",BC_LINE},{"Delete Chart","Del",BC_DELCHART}};
const BkItem bk_page_menu[]={{"New Page","Shift+F11",BC_PAGE_NEW},{"Rename Page...","",BC_PAGE_RENAME},{"Delete Page...","",BC_PAGE_DELETE},
 {"Move Page Left","",BC_PAGE_LEFT},{"Move Page Right","",BC_PAGE_RIGHT},{"Next Page","Ctrl+PgDn",BC_PAGE_NEXT},{"Previous Page","Ctrl+PgUp",BC_PAGE_PREV}};
const BkItem bk_help[]={{"Keyboard Shortcuts","",BC_KEYS},{"Functions...","",BC_FUNCS},{"About Bookkeeper","",BC_ABOUT}};
const char* const bk_menu_names[bk_menu_count]={"File","Edit","Format","Chart","Page","Help"};
// 0.28.0: the File menu starts with the three most recent sheets (kernel/recent.inc). The counts
// come from the lists themselves (the Format menu used to stop three items short).
BkItem bk_file_now[recent::keep+8];char bk_recent_labels[recent::keep][40];
#define BK_COUNT(a) int(sizeof a/sizeof a[0])
const BkItem* bk_items(int m,int& n){
 if(m==0){
  n=0;const int r=recent_count(recent::BOOKKEEPER);
  for(int k=0;k<r;++k){recent_label(recent::BOOKKEEPER,k,bk_recent_labels[k],sizeof bk_recent_labels[k],27);bk_file_now[n++]={bk_recent_labels[k],"",BC_RECENT0+k};}
  for(const BkItem& it:bk_file)bk_file_now[n++]=it;
  return bk_file_now;
 }
 if(m==1){n=BK_COUNT(bk_edit);return bk_edit;}if(m==2){n=BK_COUNT(bk_format_menu);return bk_format_menu;}if(m==3){n=BK_COUNT(bk_chart);return bk_chart;}
 if(m==4){n=BK_COUNT(bk_page_menu);return bk_page_menu;}
 n=BK_COUNT(bk_help);return bk_help;
}
int bk_menu_for_letter(char l){return l=='f'?0:l=='e'?1:l=='o'?2:l=='c'?3:l=='p'?4:l=='h'?5:-1;}
// Palette: text colours (0 is the default black) and fill colours (0 is no fill).
constexpr uint32_t bk_text_colors[book::palette_size]={0x1b1f23,0xffffff,0xc0392b,0xd35400,0xb7950b,0x1e8449,0x117a65,0x1f618d,
 0x7d3c98,0x7f8c8d,0x922b21,0x145a32,0x1b2631,0x784212,0xc2185b,0x34495e};
constexpr uint32_t bk_fill_colors[book::palette_size]={0xffffff,0xfff2b3,0xd5f5e3,0xd6eaf8,0xfadbd8,0xfdebd0,0xe8daef,0xeaeded,
 0xf9e79f,0xabebc6,0xaed6f1,0xf5b7b1,0xd5d8dc,0xa3e4d7,0xf8c471,0x5d6d7e};
constexpr uint32_t bk_series_colors[book::chart_series]={0x4e79a7,0xf28e2b,0xe15759,0x76b7b2,0x59a14f,0xedc948,0xb07aa1,0xff9da7};

void bk_note(const char* s){copystr(bk.note,s,sizeof bk.note);}
void bk_reset(){
 bf=BkFind{};bk=BkState{};bk.menu=-1;bk.chart_sel=-1;bk.sel=-1;bk.hover_control=-1;bk.tab_start=-1;bk.edit_page=-1;
 bsheet.clear();copystr(bk.name,"Untitled",sizeof bk.name);
}
const char* bk_title_text(){
 static char t[200];copystr(t,"Bookkeeper - ",sizeof t);tu_cat(t,sizeof t,bk.name[0]?bk.name:"Untitled");
 if(bsheet.modified)tu_cat(t,sizeof t," *");
 return t;
}
// The selection as row and column bounds.
int bk_r1(){return bk.ar<bk.er?bk.ar:bk.er;}int bk_r2(){return bk.ar<bk.er?bk.er:bk.ar;}
int bk_c1(){return bk.ac<bk.ec?bk.ac:bk.ec;}int bk_c2(){return bk.ac<bk.ec?bk.ec:bk.ac;}
bool bk_multi(){return bk.ar!=bk.er||bk.ac!=bk.ec;}

// ---- geometry -------------------------------------------------------------------------
struct BkView{int toolbar_y,fbar_y,gx,gy,gw,gh,cx,cy,cw,ch,vsb_x,hsb_y,status_y,tabs_y;};
BkView bk_view(const Window& w){
 BkView v{};
 v.toolbar_y=w.y+30+bk_menubar;v.fbar_y=v.toolbar_y+bk_toolbar;
 v.gx=w.x+5;v.gy=v.fbar_y+bk_fbar+2+bk_find_h();
 v.status_y=w.y+w.h-5-bk_status;v.tabs_y=v.status_y-bk_tabs;v.hsb_y=v.tabs_y-bk_sb-1;v.vsb_x=w.x+w.w-5-bk_sb;
 v.gw=v.vsb_x-v.gx;v.gh=v.hsb_y-v.gy;if(v.gh<bk_hdr+bk_rowh)v.gh=bk_hdr+bk_rowh;
 v.cx=v.gx+bk_rowhdr;v.cy=v.gy+bk_hdr;v.cw=v.gw-bk_rowhdr;v.ch=v.gh-bk_hdr;
 return v;
}
// ---- row heights -----------------------------------------------------------------------------
// A row is 22 pixels tall for text up to 12 pt and grows to fit bigger text in any of its
// cells. Text sits on a shared baseline near the bottom of the row, as in other spreadsheets.
// The numbers come from the tallest ascent and descent of the eleven fonts at each size
// (tests/book_gui.cpp checks them against the font file).
constexpr int bk_size_rowh[book::font_size_count]={22,22,22,22,29,36,46,67};
constexpr int bk_size_drop[book::font_size_count]={6,6,6,6,7,9,12,17};   // baseline to the row's bottom edge
int bk_rh(int r){return bk_size_rowh[bsheet.row_size(uint32_t(r))];}
int bk_base(int r,int y){return y+bk_size_rowh[bsheet.row_size(uint32_t(r))]-bk_size_drop[bsheet.row_size(uint32_t(r))];}
// Rows that fit completely on screen from bk.top down (at least 1).
int bk_full_rows(const BkView& v){
 int n=0,y=0;for(int r=bk.top;r<int(book::max_rows);++r){y+=bk_rh(r);if(y>v.ch)break;++n;}
 return n<1?1:n;
}
// Screen x of the left edge of column c (left of the cells when c < bk.left).
int bk_col_x(const BkView& v,int c){
 int x=v.cx;
 if(c>=bk.left){for(int k=bk.left;k<c;++k)x+=bsheet.width[k];}
 else for(int k=c;k<bk.left;++k)x-=bsheet.width[k];
 return x;
}
int bk_row_y(const BkView& v,int r){
 int y=v.cy;
 if(r>=bk.top){for(int k=bk.top;k<r;++k){y+=bk_rh(k);if(y>v.cy+v.ch+4000)break;}}   // far below the screen: stop counting
 else for(int k=r;k<bk.top;++k){y-=bk_rh(k);if(y<v.cy-4000)break;}
 return y;
}
// Column / row under a screen position (clamped to the sheet), for cells right of the headers.
int bk_col_at(const BkView& v,int x){
 int c=bk.left,cx=v.cx;
 if(x<cx)return bk.left>0?bk.left-1:0;
 while(c<int(book::max_cols)-1&&x>=cx+bsheet.width[c]){cx+=bsheet.width[c];++c;}
 return c;
}
int bk_row_at(const BkView& v,int y){
 if(y<v.cy)return bk.top>0?bk.top-1:0;
 int r=bk.top,ry=v.cy;
 while(r<int(book::max_rows)-1&&y>=ry+bk_rh(r)){ry+=bk_rh(r);++r;}
 return r;
}
// Scroll so that (r,c) is fully on screen.
void bk_reveal(int r,int c){
 const BkView v=bk_view(windows[book_window]);
 if(r<bk.top)bk.top=r;
 else while(bk.top<r&&bk_row_y(v,r)+bk_rh(r)>v.cy+v.ch)++bk.top;
 if(c<bk.left)bk.left=c;
 else{while(bk.left<c&&bk_col_x(v,c)+bsheet.width[c]>v.cx+v.cw)++bk.left;}
 if(bk.top<0)bk.top=0;if(bk.left<0)bk.left=0;
}
int bk_last_row(){int r,c;bsheet.extent(r,c);return r;}
int bk_scroll_rows(const BkView& v){int t=bk_last_row()+1;if(t<bk.top+bk_full_rows(v))t=bk.top+bk_full_rows(v);t+=bk_full_rows(v);if(t>int(book::max_rows))t=int(book::max_rows);return t;}

// ---- cell drawing ----------------------------------------------------------------------
tuey::Style bk_style(const book::Fmt& f){
 tuey::Style st=tuey::with_family(tuey::with_size(0,book::size_index(f)),f.family);
 if(f.flags&book::FL_BOLD)st|=tuey::st_bold;
 if(f.flags&book::FL_ITALIC)st|=tuey::st_italic;
 if(f.flags&book::FL_UNDERLINE)st|=tuey::st_underline;
 return st;
}
// Numbers to the right, text to the left, TRUE/FALSE and errors centred, unless the cell says otherwise.
uint8_t bk_align_of(const book::Cell& x){
 if(x.fmt.align!=book::AL_AUTO)return x.fmt.align;
 if(x.val.k==book::VK::Num)return book::AL_RIGHT;
 if(x.val.k==book::VK::Bool||x.val.k==book::VK::Err)return book::AL_CENTER;
 return book::AL_LEFT;
}
bool bk_has_input(int r,int c){const book::Cell* x=bsheet.at(uint32_t(r),uint32_t(c));return x&&x->in_len;}
// ---- tabs inside a cell (0.28.0) -------------------------------------------------------------------
// Ctrl+Tab while typing (or Tab while editing inside a cell) puts a tab in the text. Each tab moves
// on to the next stop, every bk_tab_px (48) pixels from where the cell's text starts, so tabbed columns
// line up from row to row. The text is drawn (and measured) a piece at a time between the tabs.
constexpr int bk_tab_px=48;
int bk_tab_stop(int x){return (x/bk_tab_px+1)*bk_tab_px;}
// Width of s, or of its first `upto` characters (-1: all of it).
int bk_text_w(tuey::Style st,const char* s,int upto=-1){
 int x=0;char seg[512];
 for(int i=0;;){
  unsigned n=0;while(s[i]&&s[i]!='\t'&&(upto<0||i<upto)&&n+1<sizeof seg)seg[n++]=s[i++];
  seg[n]=0;x+=tu_text_width(st,seg);
  if(!s[i]||(upto>=0&&i>=upto))return x;
  if(s[i]=='\t'){x=bk_tab_stop(x);++i;}
 }
}
// Draw s at (x, base); returns its width.
int bk_text(int x,int base,tuey::Style st,const char* s,uint32_t ink){
 int at=0;char seg[512];
 for(int i=0;;){
  unsigned n=0;while(s[i]&&s[i]!='\t'&&n+1<sizeof seg)seg[n++]=s[i++];
  seg[n]=0;if(n)at+=tu_text(x+at,base,st,seg,ink);
  if(!s[i])return at;
  if(s[i]=='\t'){at=bk_tab_stop(at);++i;}
 }
}
// For printing: each tab becomes enough spaces to reach roughly the same stop.
void bk_expand_tabs(tuey::Style st,char* s,unsigned cap){
 char out[512];unsigned o=0;const int space=tu_text_width(st," ")>0?tu_text_width(st," "):4;
 for(unsigned i=0;s[i]&&o+1<sizeof out;++i){
  if(s[i]!='\t'){out[o++]=s[i];continue;}
  out[o]=0;const int at=bk_text_w(st,out),stop=bk_tab_stop(at);
  int k=(stop-at+space/2)/space;if(k<1)k=1;
  while(k--&&o+1<sizeof out)out[o++]=' ';
 }
 out[o]=0;copystr(s,out,cap);
}
void bk_paint_cells(const BkView& v){
 const TuRect saved=tu_clip;tu_clip={v.cx,v.cy,v.cw,v.ch};
 for(int r=bk.top,y=v.cy;r<int(book::max_rows)&&y<v.cy+v.ch;y+=bk_rh(r),++r){
  const int rh=bk_rh(r),base=bk_base(r,y);
  // backgrounds and grid lines
  for(int c=bk.left,x=v.cx;c<int(book::max_cols)&&x<v.cx+v.cw;x+=bsheet.width[c],++c){
   const book::Fmt f=bsheet.fmt_at(uint32_t(r),uint32_t(c));
   tu_clip_box(x,y,bsheet.width[c],rh,f.bg?bk_fill_colors[f.bg]:0xffffff);
   tu_clip_box(x+bsheet.width[c]-1,y,1,rh,0xdde3e8);
   tu_clip_box(x,y+rh-1,bsheet.width[c],1,0xdde3e8);
  }
  // contents
  for(int c=bk.left,x=v.cx;c<int(book::max_cols)&&x<v.cx+v.cw;x+=bsheet.width[c],++c){
   const book::Cell* cell=bsheet.at(uint32_t(r),uint32_t(c));
   if(!cell||!cell->in_len)continue;
   if(bk.editing&&r==bk.ar&&c==bk.ac)continue;
   char s[400];const uint32_t n=bsheet.display(uint32_t(r),uint32_t(c),s);if(!n)continue;
   const tuey::Style st=bk_style(cell->fmt);
   const int wcol=bsheet.width[c];
   int tw=bk_text_w(st,s);
   const uint8_t align=bk_align_of(*cell);
   // A General number that does not fit drops decimal places first (the value itself is kept).
   if(cell->val.k==book::VK::Num&&tw>wcol-6&&cell->fmt.num==book::NF_GENERAL){
    for(int dec=9;dec>=0&&tw>wcol-6;--dec){
     uint32_t m=book::format_fixed(cell->val.n,uint8_t(dec),false,s);
     bool point=false;for(uint32_t j=0;j<m;++j)if(s[j]=='.')point=true;
     if(point){while(m&&s[m-1]=='0')--m;if(m&&s[m-1]=='.')--m;s[m]=0;}
     if(m==2&&s[0]=='-'&&s[1]=='0'){s[0]='0';s[1]=0;}
     tw=tu_text_width(st,s);
    }
   }
   // A number that still does not fit shows as ####.
   if(cell->val.k==book::VK::Num&&tw>wcol-6){
    const int hw=tu_text_width(st,"#");int k=hw>0?(wcol-6)/hw:0;if(k<1)k=1;if(k>40)k=40;
    for(int j=0;j<k;++j)s[j]='#';s[k]=0;tw=tu_text_width(st,s);
   }
   // Left-aligned text runs on over empty cells to its right.
   int span=wcol;
   if(align==book::AL_LEFT&&cell->val.k!=book::VK::Num)
    for(int cc=c+1;tw>span-6&&cc<int(book::max_cols)&&!bk_has_input(r,cc)&&x+span<v.cx+v.cw;++cc){
     const book::Fmt nf=bsheet.fmt_at(uint32_t(r),uint32_t(cc));
     tu_clip_box(x+span-1,y,1,rh-1,nf.bg?bk_fill_colors[nf.bg]:0xffffff);   // hide the grid line under the text
     span+=bsheet.width[cc];
    }
   const int tx=align==book::AL_RIGHT?x+wcol-4-tw:align==book::AL_CENTER?x+(wcol-tw)/2:x+4;
   const TuRect cell_clip=tu_clip;
   int cl=x+1,cr=x+span-1;if(cl<v.cx)cl=v.cx;if(cr>v.cx+v.cw)cr=v.cx+v.cw;
   tu_clip={cl,y,cr-cl,rh-1};
   const uint32_t ink=bk_text_colors[cell->fmt.fg];
   const int drawn=bk_text(tx,base,st,s,ink);
   if(st&tuey::st_underline)tu_clip_box(tx,base+2+(tfonts.pixels(st)>30?1:0),drawn,tfonts.pixels(st)>30?2:1,ink);
   tu_clip=cell_clip;
  }
 }
 tu_clip=saved;
}
void bk_selection_frame(int x0,int y0,int x1,int y1,uint32_t rgb,int t){
 tu_clip_box(x0,y0,x1-x0,t,rgb);tu_clip_box(x0,y1-t,x1-x0,t,rgb);tu_clip_box(x0,y0,t,y1-y0,rgb);tu_clip_box(x1-t,y0,t,y1-y0,rgb);
}
void bk_paint_selection(const BkView& v){
 const TuRect saved=tu_clip;tu_clip={v.cx,v.cy,v.cw,v.ch};
 const int r1=bk_r1(),r2=bk_r2(),c1=bk_c1(),c2=bk_c2();
 int x0=bk_col_x(v,c1),x1=bk_col_x(v,c2)+bsheet.width[c2],y0=bk_row_y(v,r1),y1=bk_row_y(v,r2)+bk_rh(r2);
 if(x1>v.cx+v.cw+4)x1=v.cx+v.cw+4;if(y1>v.cy+v.ch+4)y1=v.cy+v.ch+4;if(x0<v.cx-4)x0=v.cx-4;if(y0<v.cy-4)y0=v.cy-4;
 if(bk_multi()){
  const int ax=bk_col_x(v,bk.ac),ay=bk_row_y(v,bk.ar),aw=bsheet.width[bk.ac];
  for(int y=y0;y<y1;++y){if(y<v.cy||y>=v.cy+v.ch)continue;for(int x=x0;x<x1;++x){if(x>=ax&&x<ax+aw&&y>=ay&&y<ay+bk_rh(bk.ar))continue;tu_mix(x,y,0x3d8fd1,46);}}
 }
 bk_selection_frame(x0-1,y0-1,x1+1,y1+1,0x1f6fb2,2);
 tu_clip_box(x1-3,y1-3,5,5,0x1f6fb2);                         // the corner handle
 if(bk.marquee&&bsheet.has_clip()){
  // a dashed frame around what was copied
  const int mr1=bsheet.clip.src_r,mc1=bsheet.clip.src_c,mr2=mr1+bsheet.clip.rows-1,mc2=mc1+bsheet.clip.cols-1;
  const int mx0=bk_col_x(v,mc1),mx1=bk_col_x(v,mc2)+bsheet.width[mc2],my0=bk_row_y(v,mr1),my1=bk_row_y(v,mr2)+bk_rh(mr2);
  for(int x=mx0;x<mx1;x+=6){tu_clip_box(x,my0,3,2,0x1f6fb2);tu_clip_box(x,my1-2,3,2,0x1f6fb2);}
  for(int y=my0;y<my1;y+=6){tu_clip_box(mx0,y,2,3,0x1f6fb2);tu_clip_box(mx1-2,y,2,3,0x1f6fb2);}
 }
 if(bk.painting&&bk.paint_page==int(bsheet.cur)&&bk_fmt_rows){
  // Copy Format: a dashed gold frame around the cells whose format was copied
  const int pr2=bk.paint_r+bk_fmt_rows-1,pc2=bk.paint_c+bk_fmt_cols-1;
  const int mx0=bk_col_x(v,bk.paint_c),mx1=bk_col_x(v,pc2)+bsheet.width[pc2],my0=bk_row_y(v,bk.paint_r),my1=bk_row_y(v,pr2)+bk_rh(pr2);
  for(int x=mx0;x<mx1;x+=6){tu_clip_box(x,my0,3,2,0xd4a017);tu_clip_box(x,my1-2,3,2,0xd4a017);}
  for(int y=my0;y<my1;y+=6){tu_clip_box(mx0,y,2,3,0xd4a017);tu_clip_box(mx1-2,y,2,3,0xd4a017);}
 }
 tu_clip=saved;
}
void bk_paint_headers(const BkView& v){
 const tuey::Style st=tuey::with_size(tuey::default_style,1);
 const int r1=bk_r1(),r2=bk_r2(),c1=bk_c1(),c2=bk_c2();
 box(v.gx,v.gy,bk_rowhdr,bk_hdr,0xe4e9ed);                    // the corner: click to select everything
 for(int k=0;k<4;++k)box(v.gx+bk_rowhdr-12+k,v.gy+bk_hdr-5-k,8-k,1,0xb3bec7);
 const TuRect saved=tu_clip;
 tu_clip={v.cx,v.gy,v.cw,bk_hdr};
 for(int c=bk.left,x=v.cx;c<int(book::max_cols)&&x<v.cx+v.cw;x+=bsheet.width[c],++c){
  const bool on=c>=c1&&c<=c2;
  tu_clip_box(x,v.gy,bsheet.width[c],bk_hdr,on?0xcfe0ee:0xeef1f4);
  tu_clip_box(x+bsheet.width[c]-1,v.gy,1,bk_hdr,0xc5cdd4);
  char n[4];const uint32_t l=book::col_letters(uint32_t(c),n);n[l]=0;
  const tuey::Style s2=on?tuey::Style(st|tuey::st_bold):st;
  tu_text(x+(bsheet.width[c]-tu_text_width(s2,n))/2,v.gy+16,s2,n,on?0x1f4e70:0x48555f);
 }
 tu_clip_box(v.cx,v.gy+bk_hdr-1,v.cw,1,0xc5cdd4);
 tu_clip={v.gx,v.cy,bk_rowhdr,v.ch};
 for(int r=bk.top,y=v.cy;r<int(book::max_rows)&&y<v.cy+v.ch;y+=bk_rh(r),++r){
  const int rh=bk_rh(r);const bool on=r>=r1&&r<=r2;
  tu_clip_box(v.gx,y,bk_rowhdr,rh,on?0xcfe0ee:0xeef1f4);
  tu_clip_box(v.gx,y+rh-1,bk_rowhdr,1,0xc5cdd4);
  char n[8];decimal(uint64_t(r+1),n);
  const tuey::Style s2=on?tuey::Style(st|tuey::st_bold):st;
  tu_text(v.gx+bk_rowhdr-6-tu_text_width(s2,n),y+rh-6,s2,n,on?0x1f4e70:0x48555f);
 }
 tu_clip_box(v.gx+bk_rowhdr-1,v.cy,1,v.ch,0xc5cdd4);
 tu_clip=saved;
}
// The cell being edited: its text in a white box that grows to fit, with a caret.
void bk_paint_editor(const BkView& v){
 if(!bk.editing||bk.edit_page!=int(bsheet.cur))return;   // pointing at another page: only the formula bar shows it
 const int x=bk_col_x(v,bk.ac),y=bk_row_y(v,bk.ar);
 if(y<v.cy||y>=v.cy+v.ch)return;
 const book::Fmt f=bsheet.fmt_at(uint32_t(bk.ar),uint32_t(bk.ac));const tuey::Style st=bk_style(f);
 int w=bk_text_w(st,bk.field.text)+12;if(w<bsheet.width[bk.ac])w=bsheet.width[bk.ac];
 const TuRect saved=tu_clip;tu_clip={v.cx,v.cy,v.cw,v.ch};
 const int rh=bk_rh(bk.ar),base=bk_base(bk.ar,y);
 tu_clip_box(x,y,w,rh,0xffffff);bk_selection_frame(x-1,y-1,x+w+1,y+rh+1,0x1f6fb2,2);
 tu_clip={x+1,y,w-2,rh};
 bk_text(x+4,base,st,bk.field.text,bk_text_colors[f.fg]);
 const int up=tfonts.ascent(st),down=tfonts.descent(st);
 tu_clip_box(x+4+bk_text_w(st,bk.field.text,int(bk.field.cursor)),base-up,2,up+down,0x000000);
 tu_clip=saved;
}

// ---- charts --------------------------------------------------------------------------------
book::ChartData bk_chart_buf;
TuRect bk_chart_rect(const BkView& v,const book::Chart& ch){return {bk_col_x(v,ch.col)+2,bk_row_y(v,ch.row)+2,ch.w,ch.h};}
// A 2-pixel line from (x0,y0) to (x1,y1).
void bk_line(int x0,int y0,int x1,int y1,uint32_t rgb){
 int dx=x1-x0,dy=y1-y0;const int sx=dx<0?-1:1,sy=dy<0?-1:1;dx=dx<0?-dx:dx;dy=dy<0?-dy:dy;
 int err=dx-dy;
 for(int guard=0;guard<10000;++guard){
  tu_clip_box(x0,y0,2,2,rgb);
  if(x0==x1&&y0==y1)break;
  const int e2=2*err;
  if(e2>-dy){err-=dy;x0+=sx;}
  if(e2<dx){err+=dx;y0+=sy;}
 }
}
// Axis labels: as many decimals as the step needs (at most 4), with thousands separators.
void bk_axis_label(book::i128 v,book::i128 step,char* out){
 book::Fmt f=book::default_fmt;f.num=book::NF_COMMA;f.dec=0;
 book::i128 s=step;while(f.dec<4&&!book::is_whole(s)){book::i128 t;if(!book::mul(s,book::from_int(10),t))break;s=t;++f.dec;}
 book::format_number(v,f,out);
}
void bk_paint_chart(const BkView& v,int index){
 const book::Chart& ch=bsheet.charts[index];
 const TuRect r=bk_chart_rect(v,ch);
 const TuRect saved=tu_clip;
 int cl=r.x,ct=r.y,cr=r.x+r.w,cb=r.y+r.h;
 if(cl<v.cx)cl=v.cx;if(ct<v.cy)ct=v.cy;if(cr>v.cx+v.cw)cr=v.cx+v.cw;if(cb>v.cy+v.ch)cb=v.cy+v.ch;
 if(cr<=cl||cb<=ct){return;}
 tu_clip={cl,ct,cr-cl,cb-ct};
 book::ChartData& d=bk_chart_buf;book::chart_data(bsheet,ch,d);
 tu_clip_box(r.x+3,r.y+3,r.w,r.h,0xc9d1d7);                      // shadow
 tu_clip_box(r.x,r.y,r.w,r.h,0xffffff);
 bk_selection_frame(r.x,r.y,r.x+r.w,r.y+r.h,0xaab5bf,1);
 const tuey::Style small=tuey::with_size(tuey::default_style,0),title=tuey::with_size(tuey::default_style|tuey::st_bold,3);
 int top=r.y+10;
 if(d.series==1&&d.name[0][0]){tu_text(r.x+(r.w-tu_text_width(title,d.name[0]))/2,r.y+24,title,d.name[0],0x22303a,r.w-20);top=r.y+34;}
 const bool legend=d.series>1;
 const int legend_w=legend?110:0;
 const int px=r.x+56,pw=r.w-56-14-legend_w,py=top,ph=r.y+r.h-28-top;
 if(pw<20||ph<20||!d.points){tu_text(r.x+10,r.y+r.h/2,small,"Select numbers to chart",0x7a8790);tu_clip=saved;return;}
 // grid lines and value labels
 const book::i128 span=d.hi-d.lo;(void)span;
 int lines=0;
 for(book::i128 val=d.lo;val<=d.hi&&lines<20;val+=d.step,++lines){
  const int y=py+ph-book::scale_to(val,d.lo,d.hi,ph);
  tu_clip_box(px,y,pw,1,val==0?0x8a97a1:0xe3e8ec);
  char lab[100];bk_axis_label(val,d.step,lab);
  tu_text(px-6-tu_text_width(small,lab),y+4,small,lab,0x5a6772);
 }
 tu_clip_box(px,py,1,ph+1,0x8a97a1);
 // categories
 const int group=pw/int(d.points)>0?pw/int(d.points):1;
 int every=1;{int widest=0;for(uint32_t p=0;p<d.points;++p){const int w=tu_text_width(small,d.label[p]);if(w>widest)widest=w;}while(every<int(d.points)&&widest+6>group*every)++every;}
 for(uint32_t p=0;p<d.points;p+=uint32_t(every)){
  const int cx=px+group*int(p)+group/2;const int w=tu_text_width(small,d.label[p]);
  tu_text(cx-w/2,py+ph+16,small,d.label[p],0x5a6772);
 }
 const int zero=py+ph-book::scale_to(0,d.lo,d.hi,ph);
 if(ch.type==book::CHART_BAR){
  const int slot=group*7/10/int(d.series)>0?group*7/10/int(d.series):1;
  for(uint32_t p=0;p<d.points;++p)for(uint32_t s=0;s<d.series;++s){
   if(!d.has[s][p])continue;
   const int x=px+group*int(p)+(group-slot*int(d.series))/2+slot*int(s);
   const int y=py+ph-book::scale_to(d.v[s][p],d.lo,d.hi,ph);
   const int y0=y<zero?y:zero,y1=y<zero?zero:y;
   tu_clip_box(x,y0,slot>2?slot-1:slot,y1-y0>0?y1-y0:1,bk_series_colors[s]);
  }
 }else{
  for(uint32_t s=0;s<d.series;++s){
   int lx=0,ly=0;bool have=false;
   for(uint32_t p=0;p<d.points;++p){
    if(!d.has[s][p]){have=false;continue;}
    const int x=px+group*int(p)+group/2,y=py+ph-book::scale_to(d.v[s][p],d.lo,d.hi,ph);
    if(have)bk_line(lx,ly,x,y,bk_series_colors[s]);
    tu_clip_box(x-2,y-2,6,6,bk_series_colors[s]);
    lx=x;ly=y;have=true;
   }
  }
 }
 if(legend){
  const int lx=r.x+r.w-legend_w+4;
  for(uint32_t s=0;s<d.series;++s){
   const int ly=py+4+int(s)*20;
   tu_clip_box(lx,ly,10,10,bk_series_colors[s]);
   tu_text(lx+16,ly+10,small,d.name[s],0x33414b,legend_w-24);
  }
 }
 if(index==bk.chart_sel){
  bk_selection_frame(r.x-1,r.y-1,r.x+r.w+1,r.y+r.h+1,0x1f6fb2,2);
  tu_clip_box(r.x+r.w-8,r.y+r.h-8,9,9,0x1f6fb2);               // the resize handle
 }
 tu_clip=saved;
}

// ---- toolbar ---------------------------------------------------------------------------------
enum {BT_FONT,BT_SIZE,BT_SMALLER,BT_BIGGER,BT_BOLD,BT_ITALIC,BT_UNDER,BT_LEFT,BT_CENTER,BT_RIGHT,BT_CURRENCY,BT_PERCENT,BT_COMMA,BT_MOREDEC,BT_LESSDEC,
 BT_TEXTCOLOR,BT_FILLCOLOR,BT_PAINT,BT_SUM,BT_BAR,BT_LINE,BT_UNDO,BT_REDO,BT_FIND,BT_REPLACE,BT_SORTUP,BT_SORTDOWN,BT_COUNT};
constexpr int bk_tool_w[BT_COUNT]={122,66,28,28,30,30,30,30,30,30,30,30,30,34,34,38,38,30,30,30,30,46,46,46,68,40,40};
constexpr int bk_tool_gap[BT_COUNT]={3,3,3,7,3,3,7,3,3,7,3,3,3,3,7,3,3,7,7,3,0,3,3,3,3,3,0};   // 0.28.0: tighter, to make room for the brush
constexpr int bk_fbar_tools_w=46+46+46+68+40+40+3*5+8;   // 0.28.5: Undo, Redo, Find, Replace, A-Z and Z-A sit at the right end of the formula bar
TuRect bk_tool_rect(const Window& w,int i){
 if(i>=BT_UNDO){int x=w.x+w.w-bk_fbar_tools_w;for(int k=BT_UNDO;k<i;++k)x+=bk_tool_w[k]+3;return {x,w.y+30+bk_menubar+bk_toolbar+3,bk_tool_w[i],bk_fbar-6};}
 int x=w.x+8;for(int k=0;k<i;++k)x+=bk_tool_w[k]+bk_tool_gap[k];return {x,w.y+30+bk_menubar+3,bk_tool_w[i],28};}
bool bk_tool_visible(const Window& w,int i){const TuRect r=bk_tool_rect(w,i);return r.x+r.w<=w.x+w.w-8;}
book::Fmt bk_active_fmt(){return bsheet.fmt_at(uint32_t(bk.ar),uint32_t(bk.ac));}
bool bk_tool_on(int i){
 const book::Fmt f=bk_active_fmt();
 switch(i){
  case BT_FONT:return bk.font_open;case BT_SIZE:return bk.size_open;
  case BT_BOLD:return f.flags&book::FL_BOLD;case BT_ITALIC:return f.flags&book::FL_ITALIC;case BT_UNDER:return f.flags&book::FL_UNDERLINE;
  case BT_LEFT:return f.align==book::AL_LEFT;case BT_CENTER:return f.align==book::AL_CENTER;case BT_RIGHT:return f.align==book::AL_RIGHT;
  case BT_CURRENCY:return f.num==book::NF_CURRENCY;case BT_PERCENT:return f.num==book::NF_PERCENT;case BT_COMMA:return f.num==book::NF_COMMA;
  case BT_TEXTCOLOR:return bk.palette==1;case BT_FILLCOLOR:return bk.palette==2;
  case BT_PAINT:return bk.painting;
  case BT_FIND:return bf.open&&!bf.replace_row;case BT_REPLACE:return bf.open&&bf.replace_row;
  default:return false;
 }
}
// Three short lines for the alignment buttons.
void bk_align_icon(const TuRect& r,int kind){
 const int lens[4]={16,10,16,10};
 for(int k=0;k<4;++k){const int l=lens[k];const int x=kind==0?r.x+7:kind==1?r.x+(r.w-l)/2:r.x+r.w-7-l;box(x,r.y+7+k*4,l,2,0xffffff);}
}
void bk_paint_tools(const Window& w,int from,int to){
 const book::Fmt f=bk_active_fmt();
 const tuey::Style ui=tuey::with_size(tuey::default_style,2),uib=tuey::Style(ui|tuey::st_bold);
 for(int i=from;i<to;++i){
  if(!bk_tool_visible(w,i))continue;
  const TuRect r=bk_tool_rect(w,i);const bool on=bk_tool_on(i);
  box(r.x,r.y,r.w,r.h,on?0x426f87:0x354452);box(r.x,r.y,r.w,1,on?0x6f9bb3:0x4b606d);box(r.x,r.y+r.h-1,r.w,1,0x17242d);
  const int base=r.y+20;
  auto centred=[&](tuey::Style st,const char* s){tu_text(r.x+(r.w-tu_text_width(st,s))/2,base,st,s,0xffffff);};
  switch(i){
   case BT_FONT:{const TuRect sv=tu_clip;tu_clip={r.x+2,r.y,r.w-22,r.h};
    tu_text(r.x+8,base,tuey::with_family(ui,f.family),tuey::family_name(f.family),0xffffff,r.w-30);tu_clip=sv;tu_down_arrow(r.x+r.w-16,r.y+12);break;}
   case BT_SIZE:{char t[12];decimal(book::points(f),t);tu_cat(t,sizeof t," pt");tu_text(r.x+8,base,ui,t,0xffffff);tu_down_arrow(r.x+r.w-16,r.y+12);break;}
   case BT_SMALLER:centred(tuey::with_size(tuey::default_style,1),"A");break;
   case BT_BIGGER:{const tuey::Style big=tuey::with_size(tuey::default_style,5);tu_text(r.x+(r.w-tu_text_width(big,"A"))/2,base+2,big,"A",0xffffff);break;}
   case BT_BOLD:centred(uib,"B");break;
   case BT_ITALIC:centred(tuey::Style(tuey::with_family(uib,tuey::family_serif)|tuey::st_italic),"I");break;
   case BT_UNDER:centred(uib,"U");box(r.x+10,base+2,r.w-20,2,0xffffff);break;
   case BT_LEFT:bk_align_icon(r,0);break;case BT_CENTER:bk_align_icon(r,1);break;case BT_RIGHT:bk_align_icon(r,2);break;
   case BT_CURRENCY:centred(uib,"$");break;case BT_PERCENT:centred(uib,"%");break;case BT_COMMA:centred(uib,",0");break;
   case BT_MOREDEC:centred(tuey::with_size(tuey::default_style,0),".0+");break;
   case BT_LESSDEC:centred(tuey::with_size(tuey::default_style,0),".0-");break;
   case BT_TEXTCOLOR:tu_text(r.x+8,base-2,uib,"A",0xffffff);box(r.x+6,r.y+21,16,4,bk_text_colors[f.fg==0?2:f.fg]);tu_down_arrow(r.x+r.w-12,r.y+12);break;
   case BT_FILLCOLOR:box(r.x+6,r.y+7,16,14,0xffffff);box(r.x+7,r.y+8,14,12,f.bg?bk_fill_colors[f.bg]:0xf9e79f);tu_down_arrow(r.x+r.w-12,r.y+12);break;
   case BT_PAINT:{ // a drawn paint brush: Copy Format
    box(r.x+8,r.y+6,14,8,0xf3d283);box(r.x+8,r.y+6,14,1,0xffffff);box(r.x+8,r.y+13,14,1,0xb7950b);
    box(r.x+13,r.y+14,4,3,0xc9d6df);box(r.x+14,r.y+17,2,7,0xc9d6df);break;}
   case BT_SUM:{ // a drawn sigma
    box(r.x+9,r.y+6,12,2,0xffffff);box(r.x+9,r.y+20,12,2,0xffffff);
    for(int k=0;k<7;++k){box(r.x+10+k,r.y+8+k,2,1,0xffffff);box(r.x+10+k,r.y+20-k,2,1,0xffffff);}
    break;}
   case BT_UNDO:tu_text(r.x+(r.w-tu_text_width(uib,"Undo"))/2,base,uib,"Undo",bsheet.can_undo()?0xffffff:0x7d8a94);break;
   case BT_REDO:tu_text(r.x+(r.w-tu_text_width(uib,"Redo"))/2,base,uib,"Redo",bsheet.can_redo()?0xffffff:0x7d8a94);break;
   case BT_FIND:centred(uib,"Find");break;
   case BT_REPLACE:centred(uib,"Replace");break;
   case BT_SORTUP:centred(uib,"A-Z");break;
   case BT_SORTDOWN:centred(uib,"Z-A");break;
   case BT_BAR:box(r.x+7,r.y+16,4,8,0xf2b46b);box(r.x+13,r.y+10,4,14,0x8fb5d6);box(r.x+19,r.y+6,4,18,0xef8e8f);box(r.x+5,r.y+24,20,1,0xffffff);break;
   case BT_LINE:bk_line(r.x+6,r.y+20,r.x+12,r.y+12,0x8fb5d6);bk_line(r.x+12,r.y+12,r.x+17,r.y+16,0x8fb5d6);bk_line(r.x+17,r.y+16,r.x+23,r.y+6,0x8fb5d6);box(r.x+5,r.y+24,20,1,0xffffff);break;
  }
 }
}
void bk_paint_toolbar(const Window& w){
 box(w.x+4,w.y+30+bk_menubar,w.w-8,bk_toolbar,0x23303b);
 bk_paint_tools(w,0,BT_UNDO);
}
TuRect bk_palette_rect(const Window& w){const TuRect b=bk_tool_rect(w,bk.palette==1?BT_TEXTCOLOR:BT_FILLCOLOR);return {b.x,b.y+b.h+2,4*28+8,4*28+8};}
void bk_paint_palette(const Window& w){
 if(!bk.palette)return;
 const TuRect r=bk_palette_rect(w);
 box(r.x-1,r.y-1,r.w+2,r.h+2,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 const book::Fmt f=bk_active_fmt();const uint8_t cur=bk.palette==1?f.fg:f.bg;
 for(int i=0;i<int(book::palette_size);++i){
  const int x=r.x+4+(i%4)*28,y=r.y+4+(i/4)*28;
  if(i==cur)box(x,y,26,26,0xe9eef2);
  box(x+2,y+2,22,22,bk.palette==1?bk_text_colors[i]:bk_fill_colors[i]);
  if(bk.palette==2&&i==0){for(int k=0;k<20;++k)box(x+3+k,y+3+k,1,1,0xc0392b);}   // no fill
 }
}
TuRect bk_font_list(const Window& w){const TuRect b=bk_tool_rect(w,BT_FONT);return {b.x,b.y+b.h+2,200,int(tuey::family_count)*24+8};}
void bk_paint_font_list(const Window& w){
 if(!bk.font_open)return;
 const TuRect r=bk_font_list(w);
 box(r.x-1,r.y-1,r.w+2,r.h+2,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 const uint8_t cur=bk_active_fmt().family;
 for(int i=0;i<int(tuey::family_count);++i){
  const int y=r.y+4+i*24;
  if(i==bk.font_hi)box(r.x+3,y,r.w-6,22,0x426f87);
  if(i==cur)box(r.x+8,y+8,6,6,0xe9eef2);
  tu_text(r.x+22,y+17,tuey::with_family(tuey::default_style,uint8_t(i)),tuey::family_name(uint8_t(i)),0xffffff,r.w-30);
 }
}

// The size list: 8 to 36 pt, each written at a readable size.
constexpr int bk_size_item=24;
TuRect bk_size_list(const Window& w){const TuRect b=bk_tool_rect(w,BT_SIZE);return {b.x,b.y+b.h+2,b.w+20,int(book::font_size_count)*bk_size_item+8};}
void bk_paint_size_list(const Window& w){
 if(!bk.size_open)return;
 const TuRect r=bk_size_list(w);
 box(r.x-1,r.y-1,r.w+2,r.h+2,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 const uint8_t cur=book::size_index(bk_active_fmt());
 for(int i=0;i<int(book::font_size_count);++i){
  const int y=r.y+4+i*bk_size_item;
  if(i==bk.size_hi)box(r.x+3,y,r.w-6,bk_size_item-2,0x426f87);
  if(i==cur)box(r.x+8,y+8,6,6,0xe9eef2);
  char t[8];decimal(book::font_points[i],t);
  tu_text(r.x+22,y+17,tuey::with_size(tuey::default_style,2),t,0xffffff);
 }
}

// ---- formula bar, menus, status ----------------------------------------------------------------
void bk_selection_name(char* out,unsigned cap){
 char a[16];book::cell_name(uint32_t(bk.ar),uint32_t(bk.ac),a);copystr(out,a,cap);
 if(bk_multi()){char b[16],c[16];book::cell_name(uint32_t(bk_r1()),uint32_t(bk_c1()),b);book::cell_name(uint32_t(bk_r2()),uint32_t(bk_c2()),c);copystr(out,b,cap);tu_cat(out,cap,":");tu_cat(out,cap,c);}
}
TuRect bk_fbar_input(const Window& w){const BkView v=bk_view(w);return {w.x+142,v.fbar_y+3,w.w-150-bk_fbar_tools_w,bk_fbar-6};}
void bk_paint_formula_bar(const Window& w){
 const BkView v=bk_view(w);
 box(w.x+4,v.fbar_y,w.w-8,bk_fbar+2,0x23303b);
 const tuey::Style ui=tuey::with_size(tuey::default_style,2);
 box(w.x+8,v.fbar_y+3,96,bk_fbar-6,0xffffff);
 char name[40];bk_selection_name(name,sizeof name);
 tu_text(w.x+14,v.fbar_y+19,ui,name,0x1b1f23,84);
 tu_text(w.x+112,v.fbar_y+19,tuey::Style(tuey::with_family(ui,tuey::family_serif)|tuey::st_italic),"fx",0xc9d6df);
 const TuRect in=bk_fbar_input(w);
 box(in.x,in.y,in.w,in.h,0xffffff);
 const TuRect saved=tu_clip;tu_clip={in.x+2,in.y,in.w-4,in.h};
 if(bk.editing){
  bk_text(in.x+6,in.y+16,ui,bk.field.text,0x1b1f23);
  if(bk.caret_mode)box(in.x+6+bk_text_w(ui,bk.field.text,int(bk.field.cursor)),in.y+3,2,in.h-6,0x000000);
 }else{
  const book::Cell* x=bsheet.at(uint32_t(bk.ar),uint32_t(bk.ac));
  if(x&&x->in_len){char t[300];copystr(t,x->in,x->in_len+1u);bk_text(in.x+6,in.y+16,ui,t,0x1b1f23);}
 }
 tu_clip=saved;
}
struct BkFindGeo{TuRect bar,find_box,repl_box,next,prev,check,close,rep,all;};
BkFindGeo bk_find_geo(const Window& w){
 BkFindGeo g{};const BkView v=bk_view(w);
 const int bx=w.x+6,bw=w.w-12,by=v.fbar_y+bk_fbar+2;
 g.bar={bx,by,bw,bk_find_h()};
 int fw=bw-(8+90)-(66+4+66+12)-(20+110)-(30+10);if(fw>300)fw=300;if(fw<90)fw=90;
 const int fx=bx+98,y0=by+4,y1=by+4+bk_find_row;
 g.find_box={fx,y0,fw,30};
 g.next={fx+fw+8,y0,66,30};g.prev={fx+fw+8+70,y0,66,30};
 g.check={fx+fw+8+70+66+14,y0,130,30};
 g.close={bx+bw-34,y0,30,30};
 g.repl_box={fx,y1,fw,30};
 g.rep={fx+fw+8,y1,90,30};g.all={fx+fw+8+94,y1,136,30};
 return g;
}
void bk_paint_find(const Window& w){
 if(!bf.open)return;
 const BkFindGeo g=bk_find_geo(w);
 box(g.bar.x,g.bar.y,g.bar.w,g.bar.h,0x2d3d49);
 tu_label(g.bar.x+8,g.find_box.y+4,"Find:",0xb7c7d1);
 tu_paint_find_field(g.find_box,bf.find,bf.focus==1);
 tu_button(g.next.x,g.next.y,g.next.w,"Next");tu_button(g.prev.x,g.prev.y,g.prev.w,"Prev");
 box(g.check.x,g.check.y+6,18,18,0x8a9aa6);box(g.check.x+1,g.check.y+7,16,16,0x101820);
 if(bf.match_case)box(g.check.x+4,g.check.y+10,10,10,0x6fc08f);
 tu_label(g.check.x+26,g.check.y+4,"Match case",0xe9eef2);
 tu_button(g.close.x,g.close.y,g.close.w,"X");
 if(bf.replace_row){
  tu_label(g.bar.x+8,g.repl_box.y+4,"Replace:",0xb7c7d1);
  tu_paint_find_field(g.repl_box,bf.repl,bf.focus==2);
  tu_button(g.rep.x,g.rep.y,g.rep.w,"Replace");tu_button(g.all.x,g.all.y,g.all.w,"Replace All");
 }
}
int bk_title_w(int i){return int(jfs::length(bk_menu_names[i]))*10+24;}
int bk_title_x(const Window& w,int i){int x=w.x+8;for(int k=0;k<i;++k)x+=bk_title_w(k);return x;}
bool bk_enabled(int cmd){
 if(cmd==BC_PRINT)return print_room();
 if(cmd==BC_PREVIEW)return true;
 if(cmd==BC_UNDO)return bsheet.can_undo();
 if(cmd==BC_REDO)return bsheet.can_redo();
 if(cmd==BC_FINDNEXT||cmd==BC_FINDPREV)return bf.find.len>0;
 if(cmd==BC_PASTE)return bsheet.has_clip()||clip_has();
 if(cmd==BC_DELCHART)return bk.chart_sel>=0;
 if(cmd==BC_PASTEFMT)return bk_fmt_rows>0;
 if(cmd==BC_FILLDOWN)return bk_r2()>bk_r1();
 if(cmd==BC_FILLRIGHT)return bk_c2()>bk_c1();
 if(cmd==BC_INSROW||cmd==BC_DELROW)return bk_r2()-bk_r1()+1<int(book::max_rows);   // not with a whole column selected
 if(cmd==BC_INSCOL||cmd==BC_DELCOL)return bk_c2()-bk_c1()+1<int(book::max_cols);
 if(cmd==BC_PAGE_NEW)return bsheet.pages.count<book::max_pages;
 if(cmd==BC_PAGE_DELETE||cmd==BC_PAGE_NEXT||cmd==BC_PAGE_PREV)return bsheet.pages.count>1&&(cmd!=BC_PAGE_NEXT||bsheet.cur+1<bsheet.pages.count)&&(cmd!=BC_PAGE_PREV||bsheet.cur>0);
 if(cmd==BC_PAGE_LEFT)return bsheet.cur>0;
 if(cmd==BC_PAGE_RIGHT)return bsheet.cur+1<bsheet.pages.count;
 return true;
}
bool bk_checked(int cmd){
 const book::Fmt f=bk_active_fmt();
 switch(cmd){
  case BC_BOLD:return f.flags&book::FL_BOLD;case BC_ITALIC:return f.flags&book::FL_ITALIC;case BC_UNDER:return f.flags&book::FL_UNDERLINE;
  case BC_LEFT:return f.align==book::AL_LEFT;case BC_CENTER:return f.align==book::AL_CENTER;case BC_RIGHT:return f.align==book::AL_RIGHT;
  case BC_GENERAL:return f.num==book::NF_GENERAL;case BC_NUMBER:return f.num==book::NF_NUMBER;case BC_CURRENCY:return f.num==book::NF_CURRENCY;
  case BC_PERCENT:return f.num==book::NF_PERCENT;case BC_COMMA:return f.num==book::NF_COMMA;
  default:return false;
 }
}
void bk_paint_menus(const Window& w){
 box(w.x+4,w.y+30,w.w-8,bk_menubar,0x2d3d49);
 for(int i=0;i<bk_menu_count;++i){
  if(bk.menu==i)box(bk_title_x(w,i),w.y+30,bk_title_w(i),bk_menubar,0x426f87);
  tu_label(bk_title_x(w,i)+12,w.y+32,bk_menu_names[i]);
 }
}
void bk_paint_dropdown(const Window& w){
 if(bk.menu<0)return;
 int n;const BkItem* it=bk_items(bk.menu,n);
 const int x=bk_title_x(w,bk.menu),y=w.y+30+bk_menubar,h=n*bk_item_h+8;
 box(x-1,y-1,bk_drop_w+2,h+2,0x101820);box(x,y,bk_drop_w,h,0x2d3d49);
 for(int i=0;i<n;++i){
  const int iy=y+4+i*bk_item_h;const bool on=bk_enabled(it[i].cmd);
  if(i==bk.menu_item&&on)box(x+3,iy,bk_drop_w-6,bk_item_h-2,0x426f87);
  tu_label(x+22,iy+3,it[i].label,on?0xffffff:0x7d8b96);
  const int kw=int(jfs::length(it[i].keys))*10;
  tu_label(x+bk_drop_w-14-kw,iy+3,it[i].keys,on?0xb7c7d1:0x6a7782);
  if(bk_checked(it[i].cmd))box(x+8,iy+9,8,8,0xe9eef2);
  if(it[i].cmd>=BC_RECENT0&&it[i].cmd<=BC_RECENT2&&i+1<n&&!(it[i+1].cmd>=BC_RECENT0&&it[i+1].cmd<=BC_RECENT2))box(x+10,iy+bk_item_h-1,bk_drop_w-20,1,0x4b606d);
 }
}
// Sum, average and count of the numbers selected, as other spreadsheets show them.
// Sum, average and count of the numbers in a selection ("" for a single cell or no numbers).
void bk_status_text(char* s,unsigned cap){
 s[0]=0;if(!bk_multi())return;
 book::i128 sum=0;uint32_t count=0;bool overflow=false;
 for(uint32_t i=0;i<book::max_cells;++i){
  const book::Cell& x=bsheet.cells[i];
  if(!x.used||x.page!=bsheet.cur||int(x.row)<bk_r1()||int(x.row)>bk_r2()||int(x.col)<bk_c1()||int(x.col)>bk_c2()||x.val.k!=book::VK::Num)continue;
  if(!book::add(sum,x.val.n,sum))overflow=true;++count;
 }
 if(!count)return;
 char n[100];copystr(s,"Sum: ",cap);
 book::Fmt f=book::default_fmt;f.num=book::NF_COMMA;f.dec=2;
 if(overflow)tu_cat(s,cap,"#NUM!");else{book::format_number(sum,f,n);tu_cat(s,cap,n);}
 book::i128 avg;if(!overflow&&book::div(sum,book::from_int(count),avg)){tu_cat(s,cap,"   Average: ");book::format_number(avg,f,n);tu_cat(s,cap,n);}
 tu_cat(s,cap,"   Count: ");tu_cat_num(s,cap,count);
}
int bk_formula_hint();
void bk_paint_status(const Window& w,const BkView& v){
 box(w.x+4,v.status_y,w.w-8,bk_status,0x2d3d49);
 const int hint=bk.editing&&!bk.note[0]?bk_formula_hint():-1;      // the syntax of the function being typed
 char pointing[120];
 if(bk.editing&&!bk.note[0]&&hint<0&&bk.edit_page>=0&&bk.edit_page!=int(bsheet.cur)){
  copystr(pointing,"Click cells to use them; Enter finishes on ",sizeof pointing);tu_cat(pointing,sizeof pointing,bsheet.pages.name[bk.edit_page]);}
 else pointing[0]=0;
 const char* mode=bk.note[0]?bk.note:hint>=0?book::fn_help[hint].syntax:pointing[0]?pointing:bk.editing?"Edit":"Ready";
 tu_label(w.x+12,v.status_y+2,mode,bk.note[0]||hint>=0?0xf3d283:0xb7c7d1,(w.w-24)/10);
 if(bk.note[0]||hint>=0)return;
 char s[200];bk_status_text(s,sizeof s);if(!s[0])return;
 const int sw=int(jfs::length(s))*10;
 if(w.x+w.w-12-sw>w.x+80)tu_label(w.x+w.w-12-sw,v.status_y+2,s,0xe9eef2);
}
void bk_paint_scrollbars(const BkView& v){
 box(v.vsb_x,v.gy,bk_sb,v.gh,0xd7dde2);box(v.gx,v.hsb_y,v.gw,bk_sb,0xd7dde2);
 const int total=bk_scroll_rows(v),rows=bk_full_rows(v);
 int th=v.gh*rows/(total>0?total:1);if(th<20)th=20;if(th>v.gh)th=v.gh;
 const int ty=v.gy+(total>rows?(v.gh-th)*bk.top/(total-rows):0);
 box(v.vsb_x+2,ty,bk_sb-4,th,0x8a9eab);
 int tw=v.gw*6/int(book::max_cols);if(tw<24)tw=24;
 const int tx=v.gx+(v.gw-tw)*bk.left/int(book::max_cols-1);
 box(tx,v.hsb_y+2,tw,bk_sb-4,0x8a9eab);
 box(v.vsb_x,v.hsb_y,bk_sb,bk_sb,0x23303b);
}

// ---- message boxes and file dialogs ----------------------------------------------------------
const char* const bk_keys_text=
 "Arrows move; Shift+arrows select. Tab / Enter move on.\n"
 "Type to replace a cell; F2 or double-click edits it.\n"
 "Esc cancels typing. Delete clears the selection.\n"
 "Ctrl+C / X / V copy, cut, paste. Ctrl+Z undo.\n"
 "Ctrl+D fills down, Ctrl+R fills right. Ctrl+A all.\n"
 "Ctrl+B / I / U bold, italic, underline.\n"
 "Ctrl+] / Ctrl+[ make the text bigger / smaller.\n"
 "Ctrl+Home goes to A1, Ctrl+End to the last cell.\n"
 "While typing a formula, click cells to add them.\n"
 "F3 or the fx button lists all 90 functions.\n"
 "Ctrl+Tab puts a tab inside a cell.\n"
 "Ctrl+Shift+C / V copy and paste a cell's format.\n"
 "Ctrl+W sets the width of the selected columns.\n"
 "Alt+F, E, O, C, P, H open the menus.";
void bk_message(const char* title,const char* text){copystr(bk.title,title,sizeof bk.title);copystr(bk.message,text,sizeof bk.message);bk.modal=BkModal::Message;bk.button=0;dirty=true;}
TuDlg bk_dlg_geometry(const Window& w){return tu_dlg_geometry(w);}
void bk_dlg_reveal(const TuDlg& d){
 if(bk.sel<0)return;
 if(bk.sel<bk.list_top)bk.list_top=bk.sel;
 if(bk.sel>=bk.list_top+d.rows)bk.list_top=bk.sel-d.rows+1;
 if(bk.list_top<0)bk.list_top=0;
}
bool bk_is_sheet_name(const char* n){
 const uint32_t l=uint32_t(jfs::length(n));
 auto ext=[&](const char* e){return l>4&&n[l-4]=='.'&&tuey::upper(n[l-3])==e[0]&&tuey::upper(n[l-2])==e[1]&&tuey::upper(n[l-1])==e[2];};
 return ext("BKS")||ext("CSV");
}
void bk_paint_dialog(const Window& w){
 const TuDlg d=bk_dlg_geometry(w);const TuRect& r=d.box;
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,bk.modal==BkModal::Open?"Open Sheet":bk.modal==BkModal::Export?"Export as CSV":"Save Sheet As",0xffffff);
 tu_label(r.x+14,r.y+36,"Folder:",0xb7c7d1);
 const int room=(r.w-120)/10;const int fl=int(jfs::length(bk.folder));
 tu_label(r.x+94,r.y+36,fl>room?bk.folder+(fl-room):bk.folder,0xffffff,room);
 box(r.x+14,d.list_y,r.w-28,d.list_h,0x16202a);
 for(int k=0;k<d.rows;++k){
  const int i=bk.list_top+k;if(i>=int(bk.rows))break;
  const int y=d.list_y+k*tu_line;
  if(i==bk.sel)box(r.x+14,y,r.w-28,tu_line,0x426f87);
  char nm[140];
  if(bk_rows[i].dir){copystr(nm,"[",sizeof nm);tu_cat(nm,sizeof nm,bk_rows[i].name);tu_cat(nm,sizeof nm,"]");}else copystr(nm,bk_rows[i].name,sizeof nm);
  tu_label(r.x+22,y+1,nm,bk_rows[i].dir?0xf3d283:0xe9eef2,(r.w-200)/10);
  if(!bk_rows[i].dir){char sz[32];decimal(bk_rows[i].size,sz);tu_cat(sz,sizeof sz," bytes");tu_label(r.x+r.w-22-int(jfs::length(sz))*10,y+1,sz,0xb7c7d1);}
 }
 if(!bk.rows)tu_label(r.x+22,d.list_y+1,"(No sheets here)",0x7d8b96);
 tu_label(r.x+14,d.name_y+3,"Name:",0xb7c7d1);
 const int fx=r.x+80,fw=r.w-94;
 box(fx,d.name_y,fw,28,0x101820);
 if(bk.fresh_field)box(fx+3,d.name_y+3,int(bk.dfield.len)*10+6<fw-6?int(bk.dfield.len)*10+6:fw-6,22,0x426f87);
 const int chars=(fw-12)/10;int start=0;if(int(bk.dfield.cursor)>=chars)start=int(bk.dfield.cursor)-chars+1;
 tu_label(fx+6,d.name_y+4,bk.dfield.text+start,0xffffff,chars);
 box(fx+6+(int(bk.dfield.cursor)-start)*10,d.name_y+4,2,20,0xffffff);
 if(bk.dlg_error[0])tu_label(r.x+14,d.err_y,bk.dlg_error,0xff9d8f,(r.w-28)/10);
 tu_button(r.x+r.w-14-100-10-100,d.btn_y,100,bk.modal==BkModal::Open?"Open":bk.modal==BkModal::Export?"Export":"Save",false);
 tu_button(r.x+r.w-14-100,d.btn_y,100,"Cancel",false);
 if(bk.replace){char m[1100];copystr(m,tuey::leaf(bk.target),sizeof m);tu_cat(m,sizeof m," already exists.\nReplace it?");tu_paint_box(w,"Replace file?",m,tu_replace_labels,2,bk.button);}
}
void bk_confirm_text(char* m,unsigned cap){copystr(m,"Save changes to ",cap);tu_cat(m,cap,bk.name[0]?bk.name:"Untitled");tu_cat(m,cap,"?");}
void bk_paint_functions(const Window& w);void bk_paint_rename(const Window& w);void bk_paint_tabs(const Window& w);void bk_paint_colwidth(const Window& w);
const char* const bk_delete_labels[2]={"Delete","Cancel"};void bk_delete_text(char* m,unsigned cap);
void bk_paint_modal(const Window& w){
 if(bk.modal==BkModal::Function){bk_paint_functions(w);return;}
 if(bk.modal==BkModal::Rename){bk_paint_rename(w);return;}
 if(bk.modal==BkModal::ColWidth){bk_paint_colwidth(w);return;}
 if(bk.modal==BkModal::DeletePage){char m[300];bk_delete_text(m,sizeof m);tu_paint_box(w,"Delete Page",m,bk_delete_labels,2,bk.button);return;}
 if(bk.modal==BkModal::Confirm){char m[300];bk_confirm_text(m,sizeof m);tu_paint_box(w,"Bookkeeper",m,tu_confirm_labels,3,bk.button);}
 else if(bk.modal==BkModal::Message)tu_paint_box(w,bk.title,bk.message,tu_ok_labels,1,0);
 else if(bk.modal==BkModal::Help)tu_paint_box(w,bk.title,bk.message,tu_close_labels,1,0);
 else if(bk.modal!=BkModal::None)bk_paint_dialog(w);
}
void paint_book(const Window& w){
 const BkView v=bk_view(w);
 if(bk.top<0)bk.top=0;
 box(w.x+4,w.y+30,w.w-8,w.h-34,0x23303b);
 bk_paint_menus(w);bk_paint_toolbar(w);bk_paint_formula_bar(w);bk_paint_tools(w,BT_UNDO,BT_COUNT);bk_paint_find(w);
 bk_paint_cells(v);
 bk_paint_selection(v);
 for(int i=0;i<int(book::max_charts);++i)if(bsheet.charts[i].used&&bsheet.charts[i].page==bsheet.cur)bk_paint_chart(v,i);
 bk_paint_editor(v);
 bk_paint_headers(v);
 bk_paint_scrollbars(v);
 bk_paint_tabs(w);
 bk_paint_status(w,v);
 bk_paint_palette(w);bk_paint_font_list(w);bk_paint_size_list(w);
 bk_paint_dropdown(w);
 bk_paint_modal(w);
}
#ifndef BK_PROGRAM
void paint_book_frame(const Window& w){tu_paint_frame(w,book_window,bk_title_text(),book_icon_16,bk.hover_control);}
#endif

// ---- file operations ---------------------------------------------------------------------------------
void bk_log(const char* what,const char* path,uint64_t n){char l[1300];copystr(l,"BOOK: ",sizeof l);tu_cat(l,sizeof l,what);tu_cat(l,sizeof l," ");tu_cat(l,sizeof l,path);tu_cat(l,sizeof l," ");tu_cat_num(l,sizeof l,n);tu_cat(l,sizeof l," bytes\n");log(l);}
// The dialogs start in the folder of the last file opened or saved.
void bk_remember_folder(const char* path){copystr(bk.folder,path,sizeof bk.folder);uint32_t n=jfs::length(bk.folder);while(n&&bk.folder[n-1]!='\\')--n;if(n>3)--n;bk.folder[n]=0;}
const char* bk_save_to(const char* path,bool csv){
 const uint32_t n=csv?book::save_csv(bsheet,bfile,book::file_buffer):book::save_bks(bsheet,bfile);
 if(csv&&!n&&(bsheet.used_count))return "THE SHEET IS TOO LARGE TO EXPORT.";
 if(is_b_path(path)){const char* e=b_write_all(path,bfile,n);if(e)return e;}
 else if(!filesystem.store_text(path,bfile,n))return filesystem.error?filesystem.error:"COULD NOT SAVE THE SHEET.";
 if(!csv){bsheet.modified=false;bk.from_csv=false;copystr(bk.path,path,sizeof bk.path);copystr(bk.name,tuey::leaf(path),sizeof bk.name);recent_add(recent::BOOKKEEPER,path);}
 bk_remember_folder(path);
 if(windows[navigator_window].open)refresh();
 char m[200];copystr(m,csv?"Exported ":"Saved ",sizeof m);tu_cat(m,sizeof m,tuey::leaf(path));bk_note(m);
 bk_log(csv?"exported":"saved",path,n);
 return nullptr;
}
const char* bk_load_from(const char* path){
 uint64_t size=0;
 if(is_b_path(path)){const char* e=b_read_all(path,bfile,book::file_buffer,size);if(e)return e;}
 else{
 const int id=filesystem.resolve(path);
 if(id<0)return filesystem.error?filesystem.error:"FILE NOT FOUND.";
 if(filesystem.entries()[id].kind!=1)return "THAT IS A FOLDER, NOT A SHEET.";
 size=filesystem.entries()[id].size;
 if(size>book::file_buffer)return "THE FILE IS TOO LARGE FOR BOOKKEEPER.";
 if(size&&!filesystem.read_at(unsigned(id),0,bfile,size_t(size)))return filesystem.error?filesystem.error:"COULD NOT READ THE FILE.";
 }
 char m[200];
 if(book::is_bks(bfile,uint32_t(size))){
  const char* err=book::load_bks(bsheet,bfile,uint32_t(size));if(err)return err;
  bk.from_csv=false;copystr(bk.path,path,sizeof bk.path);copystr(m,"Opened ",sizeof m);
 }else{
  const book::CsvInfo info=book::load_csv(bsheet,bfile,uint32_t(size));
  // A CSV keeps only values: Save asks for a .BKS name so formulas and formats are not lost.
  bk.from_csv=true;bk.path[0]=0;copystr(m,"Imported ",sizeof m);
  if(info.cut_rows||info.cut_cols||info.cut_text){tu_cat(m,sizeof m,tuey::leaf(path));tu_cat(m,sizeof m," (some data did not fit)");bk_note(m);m[0]=0;}
 }
 copystr(bk.name,tuey::leaf(path),sizeof bk.name);bk_remember_folder(path);
 bk.ar=bk.ac=bk.er=bk.ec=0;bk.top=bk.left=0;bk.chart_sel=-1;bk.editing=false;bk.marquee=false;
 for(auto& pv:bk.page_view)for(int& k:pv)k=0;bk.tab_first=0;bk.edit_page=-1;bk_tab_reveal();
 if(m[0]){tu_cat(m,sizeof m,bk.name);bk_note(m);}
 bk_log("loaded",path,size);
 recent_add(recent::BOOKKEEPER,path);
 return nullptr;
}
void bk_close_now(){auto& w=windows[book_window];w.open=false;w.hidden=false;bk.modal=BkModal::None;bk.menu=-1;focus_visible_window();log("BOOK: closed\n");dirty=true;}
int bk_compare(const BkRow& a,const BkRow& b){if(a.dir!=b.dir)return a.dir?-1:1;return name_order(a.name,b.name);}
void bk_dlg_rebuild(){
 bk.rows=0;bk.sel=-1;bk.list_top=0;
 if(is_b_path(bk.folder)){   // 0.27.0: browse B: as well
  if(b_kind(bk.folder)!=2)copystr(bk.folder,drive_root(bk.folder),sizeof bk.folder);
  if(bk.folder[3]){copystr(bk_rows[0].name,"..",sizeof bk_rows[0].name);bk_rows[0].dir=true;bk_rows[0].size=0;bk.rows=1;}
  if(!bk.folder[3]){char dc[3][4];const unsigned dn=drive_choices(bk.folder,dc);for(unsigned d=0;d<dn;++d){copystr(bk_rows[bk.rows].name,dc[d],sizeof bk_rows[0].name);bk_rows[bk.rows].dir=true;bk_rows[bk.rows].size=0;++bk.rows;}}
  const unsigned first=bk.rows;
  b_list(bk.folder,[&](const char* name,bool dir,uint32_t size){if(bk.rows>=1024)return false;if(!dir&&!bk_is_sheet_name(name))return true;auto& row=bk_rows[bk.rows++];copystr(row.name,name,sizeof row.name);row.dir=dir;row.size=size;return true;});
  for(unsigned i=first+1;i<bk.rows;++i){const BkRow key=bk_rows[i];unsigned j=i;while(j>first&&bk_compare(bk_rows[j-1],key)>0){bk_rows[j]=bk_rows[j-1];--j;}bk_rows[j]=key;}
  return;
 }
 int folder=filesystem.resolve(bk.folder);
 if(folder<0||filesystem.entries()[folder].kind!=2){copystr(bk.folder,"C:\\",sizeof bk.folder);folder=filesystem.resolve(bk.folder);if(folder<0)return;}
 if(bk.folder[3]){copystr(bk_rows[0].name,"..",sizeof bk_rows[0].name);bk_rows[0].dir=true;bk_rows[0].size=0;bk.rows=1;}
  if(!bk.folder[3]){char dc[3][4];const unsigned dn=drive_choices(bk.folder,dc);for(unsigned d=0;d<dn;++d){copystr(bk_rows[bk.rows].name,dc[d],sizeof bk_rows[0].name);bk_rows[bk.rows].dir=true;bk_rows[bk.rows].size=0;++bk.rows;}}
 const unsigned first=bk.rows;
 for(unsigned n=1;n<jfs::capacity&&bk.rows<1024;++n){
  const auto& e=filesystem.entries()[n];
  if(!e.kind||e.parent!=unsigned(folder))continue;
  if(e.kind==1&&!bk_is_sheet_name(e.name))continue;              // folders, .BKS and .CSV only
  auto& row=bk_rows[bk.rows++];copystr(row.name,e.name,sizeof row.name);row.dir=e.kind==2;row.size=uint32_t(e.size);
 }
 for(unsigned i=first+1;i<bk.rows;++i){const BkRow key=bk_rows[i];unsigned j=i;while(j>first&&bk_compare(bk_rows[j-1],key)>0){bk_rows[j]=bk_rows[j-1];--j;}bk_rows[j]=key;}
}
void bk_open_dialog(BkModal kind){
 bk.modal=kind;bk.menu=-1;bk.dlg_error[0]=0;bk.replace=false;bk.focus_list=false;bk.button=0;bk.list_click.count=0;bk.palette=0;bk.font_open=bk.size_open=false;
 if(bk.path[0])bk_remember_folder(bk.path);
 else if(!bk.folder[0]&&tu_docs_default(bk.folder,sizeof bk.folder)){}
 else if(!bk.folder[0]){copystr(bk.folder,"C:\\DOCS",sizeof bk.folder);const int id=filesystem.mounted?filesystem.resolve(bk.folder):-1;if(id<0||filesystem.entries()[id].kind!=2)copystr(bk.folder,"C:\\",sizeof bk.folder);}
 bk_dlg_rebuild();
 bk.fresh_field=kind!=BkModal::Open;
 if(kind==BkModal::Open)bk.dfield.set("");
 else{
  // Suggest the name with the right extension.
  char base[128];copystr(base,bk.name[0]?bk.name:"Untitled",sizeof base);
  uint32_t l=jfs::length(base);if(l>4&&base[l-4]=='.')base[l-4]=0;
  tu_cat(base,sizeof base,kind==BkModal::Export?".CSV":".BKS");bk.dfield.set(base);
 }
 dirty=true;
}
void bk_perform(BkAct a){
 if(a==BkAct::New){bsheet.clear();bk.path[0]=0;bk.from_csv=false;copystr(bk.name,"Untitled",sizeof bk.name);bk.ar=bk.ac=bk.er=bk.ec=bk.top=bk.left=0;bk.chart_sel=-1;bk.editing=false;bk.marquee=false;for(auto& pv:bk.page_view)for(int& k:pv)k=0;bk.tab_first=0;bk.edit_page=-1;bk_note("New sheet");log("BOOK: new sheet\n");}
 else if(a==BkAct::Open)bk_open_dialog(BkModal::Open);
 else if(a==BkAct::OpenPath){const char* err=bk_load_from(bk.pending_path);if(err){
  char m[700];copystr(m,"Could not open the sheet.\n\n",sizeof m);tu_cat(m,sizeof m,err);
  const int before=recent_count(recent::BOOKKEEPER);recent_remove(recent::BOOKKEEPER,bk.pending_path);
  if(recent_count(recent::BOOKKEEPER)<before)tu_cat(m,sizeof m,"\n\nIt was taken off the recent files list.");
  bk_message("Bookkeeper",m);}}
 else if(a==BkAct::Close)bk_close_now();
 dirty=true;
}
void bk_guard(BkAct a,const char* path=nullptr){
 if(path)copystr(bk.pending_path,path,sizeof bk.pending_path);
 if(!bsheet.modified){bk_perform(a);return;}
 bk.pending=a;bk.modal=BkModal::Confirm;bk.menu=-1;bk.button=0;dirty=true;
}
void bk_save_command(){
 if(bk.path[0]&&!bk.from_csv){const char* err=bk_save_to(bk.path,false);if(err){char m[700];copystr(m,"Could not save the sheet.\n\n",sizeof m);tu_cat(m,sizeof m,err);bk_message("Bookkeeper",m);}}
 else{bk.then=BkAct::None;bk_open_dialog(BkModal::Save);}
}
void bk_confirm_choice(int choice){
 const BkAct act=bk.pending;bk.pending=BkAct::None;
 if(choice==2){bk.modal=BkModal::None;dirty=true;return;}
 if(choice==1){bk.modal=BkModal::None;bk_perform(act);return;}
 if(bk.path[0]&&!bk.from_csv){
  const char* err=bk_save_to(bk.path,false);
  if(err){char m[700];copystr(m,"Could not save the sheet.\n\n",sizeof m);tu_cat(m,sizeof m,err);bk_message("Bookkeeper",m);return;}
  bk.modal=BkModal::None;bk_perform(act);return;
 }
 bk.then=act;bk_open_dialog(BkModal::Save);
}
void bk_dlg_enter_row(int i){
 if(i<0||i>=int(bk.rows)||!bk_rows[i].dir)return;
 if(bk_rows[i].name[1]==':')copystr(bk.folder,bk_rows[i].name,sizeof bk.folder);
 else if(bk_rows[i].name[0]=='.'&&bk_rows[i].name[1]=='.')tuey::parent_folder(bk.folder);
 else{char next[1024];if(!tuey::join(next,sizeof next,bk.folder,bk_rows[i].name)){copystr(bk.dlg_error,"That folder path is too long.",sizeof bk.dlg_error);return;}copystr(bk.folder,next,sizeof bk.folder);}
 bk.dlg_error[0]=0;bk_dlg_rebuild();
}
void bk_dlg_pick(int i){if(i<0||i>=int(bk.rows))return;bk.sel=i;bk.focus_list=true;bk.dlg_error[0]=0;if(!bk_rows[i].dir){bk.dfield.set(bk_rows[i].name);bk.fresh_field=false;}}
void bk_dlg_store(const char* full){
 const bool csv=bk.modal==BkModal::Export;
 const char* err=bk_save_to(full,csv);
 if(err){copystr(bk.dlg_error,err,sizeof bk.dlg_error);bk.replace=false;return;}
 bk.modal=BkModal::None;bk.replace=false;
 const BkAct then=bk.then;bk.then=BkAct::None;if(then!=BkAct::None)bk_perform(then);
}
void bk_dlg_accept(){
 bk.dlg_error[0]=0;
 if(bk.focus_list&&bk.sel>=0&&bk.sel<int(bk.rows)&&bk_rows[bk.sel].dir){bk_dlg_enter_row(bk.sel);return;}
 if(!bk.dfield.len){copystr(bk.dlg_error,"Type a file name first.",sizeof bk.dlg_error);return;}
 char full[1024];
 if(tuey::is_absolute(bk.dfield.text)&&any_folder(bk.dfield.text)){   // typing B:\ (or any folder) goes there
  copystr(bk.folder,bk.dfield.text,sizeof bk.folder);if(!bk.folder[2]&&bk.folder[1]==':'){bk.folder[2]='\\';bk.folder[3]=0;}
  bk_dlg_rebuild();bk.dfield.set("");return;}
 if(tuey::is_absolute(bk.dfield.text))copystr(full,bk.dfield.text,sizeof full);
 else if(!tuey::join(full,sizeof full,bk.folder,bk.dfield.text)){copystr(bk.dlg_error,"That path is too long.",sizeof bk.dlg_error);return;}
 if(bk.modal==BkModal::Open){
  // 0.28.1: a bare name that is not in this folder is looked for in the search path
  {bool bare=true;for(const char* p=bk.dfield.text;*p;++p)if(*p=='\\'||*p==':')bare=false;
   char found[1024];if(bare&&!sp_is_file(full)&&search_path_find(bk.dfield.text,found,sizeof found))copystr(full,found,sizeof full);}
  const char* err=bk_load_from(full);
  if(err){copystr(bk.dlg_error,err,sizeof bk.dlg_error);return;}
  bk.modal=BkModal::None;bk.then=BkAct::None;dirty=true;return;
 }
 // Save: add the extension when there is none.
 if(!tuey::has_extension(full)){const uint32_t n=jfs::length(full);if(n+4>=sizeof full){copystr(bk.dlg_error,"That path is too long.",sizeof bk.dlg_error);return;}
  copystr(full+n,bk.modal==BkModal::Export?".CSV":".BKS",5);}
 if(!jfs::name_ok(tuey::leaf(full))){copystr(bk.dlg_error,"That is not a valid file name.",sizeof bk.dlg_error);return;}
 const int kind=is_b_path(full)?b_kind(full):(filesystem.mounted&&filesystem.resolve(full)>=0?int(filesystem.entries()[filesystem.resolve(full)].kind):0);
 if(kind==2){copystr(bk.dlg_error,"That name belongs to a folder.",sizeof bk.dlg_error);return;}
 if(kind==1&&!(bk.modal==BkModal::Save&&bk.path[0]&&jfs::same(bk.path,full))){copystr(bk.target,full,sizeof bk.target);bk.replace=true;bk.button=0;return;}
 bk_dlg_store(full);
}

// ---- commands ----------------------------------------------------------------------------------------
// Formatting the selection. Whole rows or columns are limited to the cells in use.
void bk_format_bounds(uint32_t& r1,uint32_t& c1,uint32_t& r2,uint32_t& c2){
 r1=uint32_t(bk_r1());c1=uint32_t(bk_c1());r2=uint32_t(bk_r2());c2=uint32_t(bk_c2());
 int lr,lc;bsheet.extent(lr,lc);
 const uint32_t area=(r2-r1+1)*(c2-c1+1);
 if(area>4096){
  if(int(r2)>lr&&lr>=int(r1))r2=uint32_t(lr);else if(int(r2)>lr)r2=r1;
  if(int(c2)>lc&&lc>=int(c1))c2=uint32_t(lc);else if(int(c2)>lc)c2=c1;
 }
}
template<class F> void bk_format(F apply){uint32_t r1,c1,r2,c2;bk_format_bounds(r1,c1,r2,c2);bsheet.format_range(r1,c1,r2,c2,apply);}
void bk_set_size(uint8_t i){bk_format([&](book::Fmt& f){book::set_size_index(f,i);});}
// Bigger / Smaller Text: every selected cell moves one size up or down the list.
void bk_step_size(int d){
 bk_format([&](book::Fmt& f){const int i=int(book::size_index(f))+d;if(i>=0&&i<int(book::font_size_count))book::set_size_index(f,uint8_t(i));});
 bk_reveal(bk.ar,bk.ac);
}
void bk_flag(uint8_t flag){const bool on=!(bk_active_fmt().flags&flag);bk_format([&](book::Fmt& f){if(on)f.flags|=flag;else f.flags&=uint8_t(~flag);});}
void bk_numfmt(uint8_t kind){bk_format([&](book::Fmt& f){if(f.num!=kind&&kind!=book::NF_GENERAL)f.dec=kind==book::NF_PERCENT?0:2;f.num=kind;});}
void bk_select(int r,int c,bool extend){
 if(r<0)r=0;if(c<0)c=0;if(r>=int(book::max_rows))r=int(book::max_rows)-1;if(c>=int(book::max_cols))c=int(book::max_cols)-1;
 if(extend){bk.er=r;bk.ec=c;}else{bk.ar=bk.er=r;bk.ac=bk.ec=c;}
 bk.chart_sel=-1;bk.tab_start=-1;bk_reveal(extend?bk.er:bk.ar,extend?bk.ec:bk.ac);dirty=true;
}
void bk_move(int dr,int dc,bool extend);
// Tab and Enter while entering rows of data: Enter goes back to the column the Tabs started in.
void bk_tab(bool back){const int start=bk.tab_start<0?bk.ac:bk.tab_start;bk_move(0,back?-1:1,false);if(!back)bk.tab_start=start;}
void bk_enter(bool back){if(!back&&bk.tab_start>=0){const int c=bk.tab_start;bk_select(bk.ar+1,c,false);return;}bk_move(back?-1:1,0,false);}
// Start typing in the active cell. keep: start from what is there (F2) instead of empty.
void bk_begin_edit(bool keep,bool caret){
 const book::Cell* x=bsheet.at(uint32_t(bk.ar),uint32_t(bk.ac));
 bk.field.set("");
 if(keep&&x){char t[300];copystr(t,x->in,x->in_len+1u);bk.field.set(t);}
 bk.editing=true;bk.caret_mode=caret;bk.point_len=0;bk.marquee=false;bk.chart_sel=-1;bk.edit_page=bsheet.cur;bk.painting=false;
 bk_reveal(bk.ar,bk.ac);dirty=true;
}
void bk_show_page(int p);
bool bk_commit(){
 if(!bk.editing)return true;
 if(bk.edit_page>=0&&bk.edit_page!=int(bsheet.cur))bk_show_page(bk.edit_page);   // back to the cell being typed in
 bk.editing=false;bk.point_len=0;
 if(!bsheet.set_input(uint32_t(bk.ar),uint32_t(bk.ac),bk.field.text,bk.field.len)){bk_note("The sheet is full (16,384 cells)");return false;}
 dirty=true;return true;
}
void bk_cancel_edit(){
 if(bk.edit_page>=0&&bk.edit_page!=int(bsheet.cur))bk_show_page(bk.edit_page);
 bk.editing=false;bk.point_len=0;dirty=true;
}
// Insert a chart of the selection to its right.
void bk_insert_chart(uint8_t type){
 if(bk.chart_sel>=0){book::Chart c=bsheet.charts[bk.chart_sel];c.type=type;bsheet.change_chart(uint32_t(bk.chart_sel),c);return;}
 if(!bk_multi()){bk_note("Select the numbers to chart first");return;}
 int col=bk_c2()+2;if(col>=int(book::max_cols))col=int(book::max_cols)-1;
 const int i=bsheet.add_chart(type,uint32_t(bk_r1()),uint32_t(bk_c1()),uint32_t(bk_r2()),uint32_t(bk_c2()),uint32_t(bk_r1()),uint32_t(col));
 if(i<0){bk_note("A workbook can have up to 16 charts");return;}
 bk.chart_sel=i;bk_note(type==book::CHART_BAR?"Bar chart added: drag it to move, drag its corner to resize":"Line chart added: drag it to move, drag its corner to resize");
}
// AutoSum: =SUM( of the numbers just above (or to the left of) the active cell.
void bk_autosum(){
 int r=bk.ar-1;while(r>=0){const book::Cell* x=bsheet.at(uint32_t(r),uint32_t(bk.ac));if(!x||x->val.k!=book::VK::Num)break;--r;}
 char f[64],a[16],b[16];
 if(r<bk.ar-1){book::cell_name(uint32_t(r+1),uint32_t(bk.ac),a);book::cell_name(uint32_t(bk.ar-1),uint32_t(bk.ac),b);}
 else{
  int c=bk.ac-1;while(c>=0){const book::Cell* x=bsheet.at(uint32_t(bk.ar),uint32_t(c));if(!x||x->val.k!=book::VK::Num)break;--c;}
  if(c==bk.ac-1){bk_begin_edit(false,true);const char* s="=SUM()";for(const char* p=s;*p;++p)bk.field.insert(*p);bk.field.left();return;}
  book::cell_name(uint32_t(bk.ar),uint32_t(c+1),a);book::cell_name(uint32_t(bk.ar),uint32_t(bk.ac-1),b);
 }
 copystr(f,"=SUM(",sizeof f);tu_cat(f,sizeof f,a);tu_cat(f,sizeof f,":");tu_cat(f,sizeof f,b);tu_cat(f,sizeof f,")");
 bk_begin_edit(false,true);for(const char* p=f;*p;++p)bk.field.insert(*p);
 bk_note("Press Enter to add them up");
}
// ---- column widths (0.28.0) --------------------------------------------------------------------------
bool bk_whole_cols(){return bk_r1()==0&&bk_r2()==int(book::max_rows)-1;}
// The columns a width change is for: every selected column when c is one of them (or c<0, the
// Format menu and Ctrl+W: the columns of whatever is selected), otherwise column c alone.
void bk_width_cols(int c,int& c1,int& c2){
 if(c<0||(bk_whole_cols()&&c>=bk_c1()&&c<=bk_c2())){c1=bk_c1();c2=bk_c2();}else c1=c2=c;
}
// "column B" or "columns A to C"
void bk_col_name(int c1,int c2,char* out,unsigned cap){
 char a[4];uint32_t l=book::col_letters(uint32_t(c1),a);a[l]=0;
 if(c1==c2){copystr(out,"column ",cap);tu_cat(out,cap,a);return;}
 char b[4];l=book::col_letters(uint32_t(c2),b);b[l]=0;
 copystr(out,"columns ",cap);tu_cat(out,cap,a);tu_cat(out,cap," to ");tu_cat(out,cap,b);
}
void bk_width_note(int c1,int c2,int w){
 char m[100],n[40];bk_col_name(c1,c2,n,sizeof n);n[0]=char(n[0]-32);
 copystr(m,n,sizeof m);tu_cat(m,sizeof m,": ");tu_cat_num(m,sizeof m,uint64_t(w));tu_cat(m,sizeof m," pixels wide");bk_note(m);
}
// The width that shows everything in column c (the standard width when it is empty).
int bk_fit_width(int c){
 int widest=0;
 for(uint32_t i=0;i<book::max_cells;++i){
  const book::Cell& x=bsheet.cells[i];if(!x.used||x.page!=bsheet.cur||x.col!=uint32_t(c)||!x.in_len)continue;
  char t[400];bsheet.display(x.row,x.col,t);const int tw=bk_text_w(bk_style(x.fmt),t);if(tw>widest)widest=tw;
 }
 int w=widest?widest+10:book::default_width;if(w<book::min_width)w=book::min_width;if(w>book::max_width)w=book::max_width;
 return w;
}
void bk_autofit(int c1,int c2){
 bsheet.begin();for(int c=c1;c<=c2;++c)bsheet.set_width(uint32_t(c),uint16_t(bk_fit_width(c)));bsheet.end();
 char m[80],n[40];bk_col_name(c1,c2,n,sizeof n);copystr(m,"Fitted ",sizeof m);tu_cat(m,sizeof m,n);bk_note(m);
}
// The Column Width dialog: type the width in pixels (Up/Down change it by 1, PgUp/PgDn by 10).
void bk_colwidth_open(int c){
 bk_width_cols(c,bk.width_c1,bk.width_c2);
 const int w0=bsheet.width[bk.width_c1];bool same=true;
 for(int k=bk.width_c1;k<=bk.width_c2;++k)if(bsheet.width[k]!=w0)same=false;
 char t[8];t[0]=0;if(same)decimal(uint64_t(w0),t);
 bk.dfield.set(t);bk.fresh_field=true;bk.dlg_error[0]=0;bk.modal=BkModal::ColWidth;bk.menu=-1;bk.button=0;dirty=true;
}
bool bk_colwidth_value(int& v){
 v=0;bool any=false;
 for(uint32_t i=0;i<bk.dfield.len;++i){const char ch=bk.dfield.text[i];if(ch==' ')continue;if(ch<'0'||ch>'9'||v>10000)return false;v=v*10+(ch-'0');any=true;}
 return any;
}
void bk_colwidth_apply(){
 int v;
 if(!bk_colwidth_value(v)||v<book::min_width||v>book::max_width){copystr(bk.dlg_error,"Type a width from 12 to 600 pixels.",sizeof bk.dlg_error);dirty=true;return;}
 bsheet.set_widths(uint32_t(bk.width_c1),uint32_t(bk.width_c2),uint16_t(v));
 bk.modal=BkModal::None;bk_width_note(bk.width_c1,bk.width_c2,v);dirty=true;
}
void bk_colwidth_key(char c){
 if(c==27){bk.modal=BkModal::None;return;}
 if(c=='\n'){bk_colwidth_apply();return;}
 bk.dlg_error[0]=0;
 if(c==1||c==2||c==12||c==13){
  int v;if(!bk_colwidth_value(v))v=bsheet.width[bk.width_c1];
  v+=c==1?1:c==2?-1:c==12?10:-10;if(v<book::min_width)v=book::min_width;if(v>book::max_width)v=book::max_width;
  char t[8];decimal(uint64_t(v),t);bk.dfield.set(t);bk.fresh_field=false;return;
 }
 if(bk.fresh_field){if((c>='0'&&c<='9')||c==8||c==7)bk.dfield.set("");bk.fresh_field=false;}
 if(c==3)bk.dfield.left();else if(c==4)bk.dfield.right();else if(c==5)bk.dfield.home();else if(c==6)bk.dfield.end();
 else if(c==7)bk.dfield.del();else if(c==8)bk.dfield.backspace();
 else if(c>='0'&&c<='9'&&!key_ctrl&&!key_alt&&bk.dfield.len<4)bk.dfield.insert(c);
}
TuRect bk_colwidth_rect(const Window& w){const int bw=460<w.w-24?460:w.w-24,bh=200;return {w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};}
void bk_paint_colwidth(const Window& w){
 const TuRect r=bk_colwidth_rect(w);
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,"Column Width",0xffffff);
 char n[40],line[80];bk_col_name(bk.width_c1,bk.width_c2,n,sizeof n);
 copystr(line,"Width of ",sizeof line);tu_cat(line,sizeof line,n);tu_cat(line,sizeof line,", in pixels:");
 tu_label(r.x+14,r.y+40,line,0xb7c7d1,(r.w-28)/10);
 const int fx=r.x+14,fy=r.y+68,fw=110;box(fx,fy,fw,28,0x101820);
 if(bk.fresh_field&&bk.dfield.len)box(fx+3,fy+3,int(bk.dfield.len)*10+6,22,0x426f87);
 tu_label(fx+6,fy+4,bk.dfield.text,0xffffff,(fw-12)/10);
 box(fx+6+int(bk.dfield.cursor)*10,fy+4,2,20,0xffffff);
 tu_label(fx+fw+14,fy+4,"12 to 600 (standard 88)",0x8fa1ad,(r.w-fw-42)/10);
 tu_label(r.x+14,r.y+104,"Up/Down: 1 pixel.  PgUp/PgDn: 10.",0x8fa1ad,(r.w-28)/10);
 if(bk.dlg_error[0])tu_label(r.x+14,r.y+128,bk.dlg_error,0xff9d8f,(r.w-28)/10);
 tu_button(r.x+r.w-14-100-10-100,r.y+r.h-44,100,"OK",true);tu_button(r.x+r.w-14-100,r.y+r.h-44,100,"Cancel",false);
}
bool bk_colwidth_click(const Window& w){
 const TuRect r=bk_colwidth_rect(w);
 if(hit(r.x+r.w-14-100-10-100,r.y+r.h-44,100,30))bk_colwidth_apply();
 else if(hit(r.x+r.w-14-100,r.y+r.h-44,100,30))bk.modal=BkModal::None;
 return true;
}

// ---- Copy Format / Paste Format (0.28.0) ---------------------------------------------------------------
// Copy Format remembers the formats of the selection (up to 64 by 64 cells); the next cells selected
// with the mouse (or the selection when Enter is pressed) get them, repeated to fill, as one undo
// step. Paste Format gives them to the selection again at any time. Whole columns also pass on their widths.
constexpr int bk_fmt_max=64;
book::Fmt bk_fmt_pattern[bk_fmt_max*bk_fmt_max];uint16_t bk_fmt_widths[bk_fmt_max];
int bk_fmt_rows=0,bk_fmt_cols=0;bool bk_fmt_whole_cols=false;
void bk_copy_format(){
 uint32_t r1,c1,r2,c2;bk_format_bounds(r1,c1,r2,c2);
 bk_fmt_rows=int(r2-r1+1)<bk_fmt_max?int(r2-r1+1):bk_fmt_max;bk_fmt_cols=int(c2-c1+1)<bk_fmt_max?int(c2-c1+1):bk_fmt_max;
 for(int i=0;i<bk_fmt_rows;++i)for(int j=0;j<bk_fmt_cols;++j)bk_fmt_pattern[i*bk_fmt_cols+j]=bsheet.fmt_at(r1+uint32_t(i),c1+uint32_t(j));
 bk_fmt_whole_cols=bk_whole_cols();for(int j=0;j<bk_fmt_cols;++j)bk_fmt_widths[j]=bsheet.width[c1+uint32_t(j)];
 bk.painting=true;bk.paint_page=bsheet.cur;bk.paint_r=int(r1);bk.paint_c=int(c1);bk.marquee=false;
 bk_note("Format copied: select the cells to paint it on (Esc cancels)");
}
void bk_paste_format(){
 bk.painting=false;
 if(!bk_fmt_rows){bk_note("Copy a format first (Ctrl+Shift+C)");return;}
 uint32_t r1,c1,r2,c2;bk_format_bounds(r1,c1,r2,c2);
 bsheet.begin();
 bsheet.paste_formats(r1,c1,r2,c2,bk_fmt_pattern,uint32_t(bk_fmt_rows),uint32_t(bk_fmt_cols));
 if(bk_fmt_whole_cols&&bk_whole_cols())
  for(int c=bk_c1();c<=bk_c2();++c)bsheet.set_width(uint32_t(c),bk_fmt_widths[(c-bk_c1())%bk_fmt_cols]);
 bsheet.end();
 bk_reveal(bk.ar,bk.ac);bk_note("Format pasted");dirty=true;
}
void bk_cancel_painting(){if(bk.painting){bk.painting=false;bk_note("Copy Format cancelled");dirty=true;}}

// ---- Find, Replace and Redo (0.28.5) ---------------------------------------------------------------
void bk_find_close(){bf.open=false;bf.focus=0;dirty=true;}
void bk_find_open(bool replace){
 if(replace)bf.replace_row=true;else if(!bf.open)bf.replace_row=false;
 bf.open=true;bf.focus=1;bf.find.cursor=bf.find.len;dirty=true;
 // the cells moved down: keep the active one on screen
 bk_reveal(bk.ar,bk.ac);
}
void bk_find_goto(uint32_t r,uint32_t c){
 bk.ar=bk.er=int(r);bk.ac=bk.ec=int(c);bk.chart_sel=-1;bk.marquee=false;bk_reveal(bk.ar,bk.ac);dirty=true;
}
// The next (or previous) cell with the text, after the active cell.
bool bk_find_step(bool forward){
 if(!bf.find.len){bk_note("Type the text to find");return false;}
 uint32_t r,c;bool wrapped=false;
 if(bsheet.find_cell(bf.find.text,bf.find.len,bf.match_case,bk.ar,bk.ac,forward,r,c,wrapped)){
  bk_find_goto(r,c);
  if(wrapped)bk_note(forward?"Reached the end - continued from the top":"Reached the top - continued from the end");else bk.note[0]=0;
  return true;
 }
 bk_note("Not found");return false;
}
void bk_find_again(bool forward){if(!bf.find.len){bk_find_open(false);return;}(void)bk_find_step(forward);}
void bk_replace_one(){
 if(!bf.find.len){bk_note("Type the text to find");return;}
 const book::Cell* x=bsheet.at(uint32_t(bk.ar),uint32_t(bk.ac));
 if(x&&x->in_len&&book::Sheet::find_text(x->in,x->in_len,bf.find.text,bf.find.len,0,bf.match_case)>=0){
  const int rc=bsheet.replace_in_cell(uint32_t(bk.ar),uint32_t(bk.ac),bf.find.text,bf.find.len,bf.repl.text,bf.repl.len,bf.match_case);
  if(rc==2){bk_note("Not replaced - the result would be too long for a cell");return;}
  uint32_t r,c;bool wrapped=false;
  if(bsheet.find_cell(bf.find.text,bf.find.len,bf.match_case,bk.ar,bk.ac,true,r,c,wrapped)&&!(r==uint32_t(bk.ar)&&c==uint32_t(bk.ac)&&wrapped)){bk_find_goto(r,c);bk_note(wrapped?"Replaced - continued from the top":"Replaced");}
  else bk_note("Replaced - no more matches");
  dirty=true;
 }else bk_find_step(true);
}
void bk_replace_all(){
 if(!bf.find.len){bk_note("Type the text to find");return;}
 uint32_t r1=0,c1=0,r2=book::max_rows-1,c2=book::max_cols-1,skipped=0;
 const bool sel=bk_multi();
 if(sel){r1=uint32_t(bk_r1());c1=uint32_t(bk_c1());r2=uint32_t(bk_r2());c2=uint32_t(bk_c2());}
 const uint32_t n=bsheet.replace_all(bf.find.text,bf.find.len,bf.repl.text,bf.repl.len,bf.match_case,r1,c1,r2,c2,skipped);
 if(n==book::Sheet::replace_too_big){bk_note("Not done: it is too big to undo, and Bookkeeper only does what it can undo");return;}
 char m[120],d[16];
 if(!n&&!skipped)copystr(m,sel?"Not found in the selected cells":"Not found",sizeof m);
 else{
  copystr(m,"Replaced in ",sizeof m);decimal(n,d);tu_cat(m,sizeof m,d);tu_cat(m,sizeof m,n==1?" cell":" cells");
  if(sel)tu_cat(m,sizeof m," of the selection");
  if(skipped){tu_cat(m,sizeof m," (");decimal(skipped,d);tu_cat(m,sizeof m,d);tu_cat(m,sizeof m," too long to change)");}
 }
 bk_note(m);dirty=true;
}
// Keys while the Find or Replace box has the keyboard.
void bk_find_key(char c){
 tuey::Field& f=bf.focus==2?bf.repl:bf.find;
 if(c==27){bk_find_close();return;}
 if(c=='\t'){if(bf.replace_row)bf.focus=bf.focus==1?2:1;return;}
 if(c=='\n'){
  if(bf.focus==1)bk_find_step(!key_shift);
  else if(key_ctrl)bk_replace_all();
  else bk_replace_one();
  return;
 }
 if(key_ctrl||key_alt)return;
 if(c==3)f.left();else if(c==4)f.right();else if(c==5)f.home();else if(c==6)f.end();
 else if(c==7)f.del();else if(c==8)f.backspace();
 else if(c>=32&&c<=126)f.insert(c);
}
// A click inside the bar. Returns true if it was in the bar.
bool bk_find_click(const Window& w){
 if(!bf.open)return false;
 const BkFindGeo g=bk_find_geo(w);
 if(!hit(g.bar.x,g.bar.y,g.bar.w,g.bar.h))return false;
 if(bk.editing&&!bk_commit())return true;
 auto in=[&](const TuRect& r){return hit(r.x,r.y,r.w,r.h);};
 auto place=[&](const TuRect& r,tuey::Field& f){
  const int chars=(r.w-12)/10;int start=0;if(int(f.cursor)>=chars)start=int(f.cursor)-chars+1;
  int at=start+(pointer_x-(r.x+6)+5)/10;if(at<0)at=0;if(at>int(f.len))at=int(f.len);f.cursor=uint32_t(at);
 };
 if(in(g.find_box)){bf.focus=1;place(g.find_box,bf.find);}
 else if(bf.replace_row&&in(g.repl_box)){bf.focus=2;place(g.repl_box,bf.repl);}
 else if(in(g.next))bk_find_step(true);
 else if(in(g.prev))bk_find_step(false);
 else if(in(g.check))bf.match_case=!bf.match_case;
 else if(in(g.close))bk_find_close();
 else if(bf.replace_row&&in(g.rep))bk_replace_one();
 else if(bf.replace_row&&in(g.all))bk_replace_all();
 dirty=true;return true;
}
void bk_command(int cmd){
 bk.menu=-1;bk.palette=0;bk.font_open=bk.size_open=false;dirty=true;
 if(bk.editing&&cmd!=BC_UNDO&&cmd!=BC_KEYS&&cmd!=BC_FUNCS&&cmd!=BC_ABOUT&&cmd!=BC_INSERTFN){if(!bk_commit())return;}
 uint32_t r1=uint32_t(bk_r1()),c1=uint32_t(bk_c1()),r2=uint32_t(bk_r2()),c2=uint32_t(bk_c2());
 switch(cmd){
  case BC_NEW:bk_guard(BkAct::New);break;
  case BC_OPEN:bk_guard(BkAct::Open);break;
  case BC_PRINT:print_sheet();break;
#ifdef BK_PROGRAM
  case BC_PREVIEW:print_preview_sheet();break;
#else
  case BC_PREVIEW:print_sheet();break;
#endif
  case BC_SAVE:bk_save_command();break;
  case BC_SAVEAS:bk.then=BkAct::None;bk_open_dialog(BkModal::Save);break;
  case BC_EXPORT:bk.then=BkAct::None;bk_open_dialog(BkModal::Export);break;
  case BC_CLOSE:bk_guard(BkAct::Close);break;
  case BC_UNDO:
   if(bk.editing){bk_cancel_edit();break;}
   {uint32_t a,b,c,d;const int was=bsheet.cur;if(bsheet.undo(a,b,c,d)){bk_follow_page(was);if(a!=0xffff){bk.ar=int(a);bk.ac=int(b);bk.er=int(c);bk.ec=int(d);bk_reveal(bk.ar,bk.ac);}bk_note("Undone");if(bk.chart_sel>=0&&!bsheet.charts[bk.chart_sel].used)bk.chart_sel=-1;}else bk_note("Nothing to undo");}
   break;
  case BC_CUT:case BC_COPY:{
   // the values as text for other programs first (a cut clears the cells)
   static char text[clip_text_max];const uint32_t tl=bsheet.copy_text(r1,c1,r2,c2,text,clip_text_max);
   if(!bsheet.copy_range(r1,c1,r2,c2,cmd==BC_CUT)){bk_note("Too much to copy at once");break;}
   clip_put(book_window,text,tl);bk_clip_serial=clip_serial;}
   bk.marquee=cmd==BC_COPY;bk_note(cmd==BC_CUT?"Cut: paste to move":"Copied");break;

  case BC_REDO:
   {uint32_t a,b,c,d;const int was=bsheet.cur;
    if(bsheet.redo(a,b,c,d)){bk_follow_page(was);if(a!=0xffff){bk.ar=int(a);bk.ac=int(b);bk.er=int(c);bk.ec=int(d);bk_reveal(bk.ar,bk.ac);}bk_note("Redone");if(bk.chart_sel>=0&&!bsheet.charts[bk.chart_sel].used)bk.chart_sel=-1;}
    else bk_note("Nothing to redo");}
   break;
  case BC_FIND:bk_find_open(false);break;
  case BC_REPLACE:bk_find_open(true);break;
  case BC_FINDNEXT:bk_find_again(true);break;
  case BC_FINDPREV:bk_find_again(false);break;
  case BC_INSROW:case BC_DELROW:case BC_INSCOL:case BC_DELCOL:{
   const bool rows=cmd==BC_INSROW||cmd==BC_DELROW,ins=cmd==BC_INSROW||cmd==BC_INSCOL;
   const uint32_t at=rows?r1:c1,n=rows?r2-r1+1:c2-c1+1;
   if(n>=(rows?book::max_rows:book::max_cols)){bk_note(rows?"Select the rows first (click a row number)":"Select the columns first (click a column letter)");break;}
   const int rc=bsheet.change_band(rows,at,n,ins);
   if(rc==book::Sheet::BAND_OFF_SHEET){bk_note(rows?"Not done: there are cells in the last rows that would be pushed off the sheet":"Not done: there are cells in the last columns that would be pushed off the sheet");break;}
   if(rc==book::Sheet::BAND_TOO_BIG){bk_note("Not done: it is too big to undo, and Bookkeeper only does what it can undo");break;}
   if(rc!=book::Sheet::BAND_OK){bk_note("Nothing to do");break;}
   // the selection stays on the new blank rows (or columns); after a delete it is the row that moved up
   if(!ins){if(rows)bk.er=bk.ar=int(at);else bk.ec=bk.ac=int(at);}
   if(bk.chart_sel>=0&&!bsheet.charts[bk.chart_sel].used)bk.chart_sel=-1;
   {char m[96],d[16];copystr(m,ins?"Inserted ":"Deleted ",sizeof m);decimal(n,d);tu_cat(m,sizeof m,d);tu_cat(m,sizeof m,rows?(n==1?" row":" rows"):(n==1?" column":" columns"));
    if(!ins)tu_cat(m,sizeof m,": formulas that used them show #REF!");bk_note(m);}
   bk_reveal(bk.ar,bk.ac);break;}
  case BC_SORTUP:case BC_SORTDOWN:{
   const bool up=cmd==BC_SORTUP;
   int lr,lc;bsheet.extent(lr,lc);
   if(lr<0){bk_note("There is nothing to sort");break;}
   uint32_t sr1=r1,sr2=r2,sc1=c1,sc2=c2;
   const uint32_t key=uint32_t(bk.ac);
   if(!bk_multi()){                                                         // one cell: sort the block of cells around it
    if(!bsheet.current_region(uint32_t(bk.ar),uint32_t(bk.ac),sr1,sc1,sr2,sc2)){bk_note("Click a cell inside the cells to sort");break;}}
   else{if(sr2>uint32_t(lr))sr2=uint32_t(lr);if(sc2>uint32_t(lc))sc2=uint32_t(lc);}
   if(sr2<sr1||sc2<sc1||key<sc1||key>sc2){bk_note("Click a cell in the column to sort by, or select the cells to sort");break;}
   const bool head=bsheet.sort_has_header(sr1,sc1,sr2,sc2);
   const int rc=bsheet.sort_rows(head?sr1+1:sr1,sc1,sr2,sc2,key,up);
   if(rc==book::Sheet::BAND_NOOP){bk_note("Already in that order");break;}
   if(rc==book::Sheet::BAND_TOO_BIG){bk_note("Not done: it is too big to undo");break;}
   if(rc!=book::Sheet::BAND_OK){bk_note("Select the cells to sort");break;}
   {char m[120],cn[8];book::col_letters(key,cn);copystr(m,"Sorted by column ",sizeof m);tu_cat(m,sizeof m,cn);tu_cat(m,sizeof m,up?", A to Z":", Z to A");if(head)tu_cat(m,sizeof m," (row 1 left in place)");bk_note(m);}
   break;}
  case BC_PASTE:
   if(!(bsheet.has_clip()&&bk_clip_serial==clip_serial)){              // text from another program
    if(!clip_has())break;
    uint32_t rows,cols;const bool ok=bsheet.paste_text(r1,c1,clip_text,clip_text_len,rows,cols);
    if(rows&&cols){bk.ar=int(r1);bk.ac=int(c1);bk.er=int(r1+rows-1);bk.ec=int(c1+cols-1);
     if(bk.er>=int(book::max_rows))bk.er=int(book::max_rows)-1;if(bk.ec>=int(book::max_cols))bk.ec=int(book::max_cols)-1;}
    char m[100];copystr(m,ok?"Pasted text: ":"Some text did not fit: ",sizeof m);tu_cat_num(m,sizeof m,rows);tu_cat(m,sizeof m," rows, ");tu_cat_num(m,sizeof m,cols);tu_cat(m,sizeof m," columns");
    bk_note(m);bk.marquee=false;break;
   }
   if(!bsheet.paste(r1,c1,r2,c2))bk_note("Some cells did not fit on the sheet");else bk_note("Pasted");
   if(!bk_multi()||!(bsheet.clip.rows==1&&bsheet.clip.cols==1)){bk.er=bk.ar+bsheet.clip.rows-1;bk.ec=bk.ac+bsheet.clip.cols-1;
    if(bk.er>=int(book::max_rows))bk.er=int(book::max_rows)-1;if(bk.ec>=int(book::max_cols))bk.ec=int(book::max_cols)-1;}
   break;
  case BC_DELETE:if(bk.chart_sel>=0){bsheet.delete_chart(uint32_t(bk.chart_sel));bk.chart_sel=-1;}else bsheet.clear_range(r1,c1,r2,c2);break;
  case BC_FILLDOWN:if(r2>r1)bsheet.fill(r1,c1,r2,c2,true);break;
  case BC_FILLRIGHT:if(c2>c1)bsheet.fill(r1,c1,r2,c2,false);break;
  case BC_ALL:bk.ar=bk.ac=0;bk.er=int(book::max_rows)-1;bk.ec=int(book::max_cols)-1;break;
  case BC_BOLD:bk_flag(book::FL_BOLD);break;case BC_ITALIC:bk_flag(book::FL_ITALIC);break;case BC_UNDER:bk_flag(book::FL_UNDERLINE);break;
  case BC_FONT:bk.font_open=true;bk.size_open=false;bk.font_hi=bk_active_fmt().family;break;
  case BC_SIZE:bk.size_open=true;bk.font_open=false;bk.size_hi=book::size_index(bk_active_fmt());break;
  case BC_BIGGER:case BC_SMALLER:bk_step_size(cmd==BC_BIGGER?1:-1);break;
  case BC_LEFT:case BC_CENTER:case BC_RIGHT:{
   const uint8_t a=cmd==BC_LEFT?book::AL_LEFT:cmd==BC_CENTER?book::AL_CENTER:book::AL_RIGHT;const bool off=bk_active_fmt().align==a;
   bk_format([&](book::Fmt& f){f.align=off?uint8_t(book::AL_AUTO):a;});break;}
  case BC_GENERAL:bk_numfmt(book::NF_GENERAL);break;case BC_NUMBER:bk_numfmt(book::NF_NUMBER);break;
  case BC_CURRENCY:bk_numfmt(book::NF_CURRENCY);break;case BC_PERCENT:bk_numfmt(book::NF_PERCENT);break;case BC_COMMA:bk_numfmt(book::NF_COMMA);break;
  case BC_MOREDEC:case BC_LESSDEC:{
   // General has no fixed decimals: start from Number with 2.
   bk_format([&](book::Fmt& f){if(f.num==book::NF_GENERAL){f.num=book::NF_NUMBER;f.dec=2;}
    if(cmd==BC_MOREDEC&&f.dec<10)++f.dec;if(cmd==BC_LESSDEC&&f.dec>0)--f.dec;});break;}
  case BC_TEXTCOLOR:bk.palette=1;break;case BC_FILLCOLOR:bk.palette=2;break;
  case BC_CLEARFMT:bk_format([&](book::Fmt& f){f=book::default_fmt;});break;
  case BC_BAR:bk_insert_chart(book::CHART_BAR);break;case BC_LINE:bk_insert_chart(book::CHART_LINE);break;
  case BC_DELCHART:if(bk.chart_sel>=0){bsheet.delete_chart(uint32_t(bk.chart_sel));bk.chart_sel=-1;}break;
  case BC_KEYS:copystr(bk.title,"Keyboard Shortcuts",sizeof bk.title);copystr(bk.message,bk_keys_text,sizeof bk.message);bk.modal=BkModal::Help;break;
  case BC_FUNCS:case BC_INSERTFN:bk_open_functions();break;
  case BC_PAGE_NEW:case BC_PAGE_RENAME:case BC_PAGE_DELETE:case BC_PAGE_LEFT:case BC_PAGE_RIGHT:case BC_PAGE_NEXT:case BC_PAGE_PREV:bk_page_command(cmd);break;
  case BC_ABOUT:bk_message("About Bookkeeper","Bookkeeper, the MOKI 64 spreadsheet.\n64 columns by 2,048 rows, formulas with exact decimal arithmetic, cell formatting, bar and line charts. Sheets are saved as .BKS files; CSV can be opened and exported.\nNo Windows. No Gates. No Problems.");break;
  case BC_SUM:bk_autosum();break;
  case BC_COPYFMT:bk_copy_format();break;
  case BC_PASTEFMT:bk_paste_format();break;
  case BC_COLWIDTH:bk_colwidth_open(-1);break;
  case BC_AUTOFIT:{int a,b;bk_width_cols(-1,a,b);bk_autofit(a,b);break;}
  case BC_RECENT0:case BC_RECENT1:case BC_RECENT2:{
   char p[recent::path_max];copystr(p,recent_path(recent::BOOKKEEPER,cmd-BC_RECENT0),sizeof p);
   if(p[0])bk_guard(BkAct::OpenPath,p);break;}
 }
}

// ---- Insert Function --------------------------------------------------------------------------------
// A list of every function by group, with its syntax and what it does. Enter or a double-click
// puts "NAME(" into the cell, ready for the arguments (type them, or click cells).
uint8_t bk_fn_sorted[book::F_COUNT_FN];int bk_fn_sorted_n=0;
int bk_fn_list(int group,uint8_t* out){               // group 0: all; 1..: book::FnGroup+1
 if(!bk_fn_sorted_n){
  for(int i=0;i<book::F_COUNT_FN;++i)bk_fn_sorted[i]=uint8_t(i);
  for(int i=1;i<book::F_COUNT_FN;++i){const uint8_t k=bk_fn_sorted[i];int j=i;
   while(j&&name_order(book::functions[bk_fn_sorted[j-1]].name,book::functions[k].name)>0){bk_fn_sorted[j]=bk_fn_sorted[j-1];--j;}bk_fn_sorted[j]=k;}
  bk_fn_sorted_n=book::F_COUNT_FN;
 }
 int n=0;for(int i=0;i<bk_fn_sorted_n;++i){const uint8_t f=bk_fn_sorted[i];if(!group||book::fn_help[f].group==group-1)out[n++]=f;}
 return n;
}
const char* bk_fn_group_name(int g){return g?book::fn_group_names[g-1]:"All";}
struct BkFnBox{TuRect box;int groups_x,groups_w,list_x,list_w,list_y,list_h,rows,info_y,btn_y,group_h;};
BkFnBox bk_fn_geometry(const Window& w){
 BkFnBox d{};int bw=720;if(bw>w.w-24)bw=w.w-24;int bh=430;if(bh>w.h-12)bh=w.h-12;
 d.box={w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};
 d.groups_x=d.box.x+14;d.groups_w=150;d.list_x=d.groups_x+d.groups_w+10;d.list_w=d.box.x+bw-14-d.list_x;
 d.list_y=d.box.y+40;d.btn_y=d.box.y+bh-44;d.info_y=d.btn_y-66;d.list_h=d.info_y-10-d.list_y;if(d.list_h<44)d.list_h=44;
 d.rows=d.list_h/tu_line;
 d.group_h=d.list_h/(book::FG_COUNT+1);if(d.group_h>tu_line)d.group_h=tu_line;   // all nine groups always fit
 return d;
}
void bk_fn_reveal(const BkFnBox& d){
 if(bk.fn_sel<bk.fn_top)bk.fn_top=bk.fn_sel;
 if(bk.fn_sel>=bk.fn_top+d.rows)bk.fn_top=bk.fn_sel-d.rows+1;
 if(bk.fn_top<0)bk.fn_top=0;
}
void bk_open_functions(){
 bk.modal=BkModal::Function;bk.menu=-1;bk.palette=0;bk.font_open=bk.size_open=false;bk.fn_click.count=0;
 if(bk.fn_group<0||bk.fn_group>book::FG_COUNT)bk.fn_group=0;
 uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);if(bk.fn_sel>=n)bk.fn_sel=n?n-1:0;
 bk_fn_reveal(bk_fn_geometry(windows[book_window]));dirty=true;
}
int bk_fn_current(){uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);return bk.fn_sel>=0&&bk.fn_sel<n?l[bk.fn_sel]:-1;}
void bk_begin_edit(bool keep,bool caret);
// Puts NAME( at the caret, starting a formula if need be.
void bk_insert_function(int fn){
 bk.modal=BkModal::None;dirty=true;
 if(fn<0)return;
 if(!bk.editing){bk_begin_edit(false,true);}
 bk.caret_mode=true;bk.point_len=0;
 if(!bk.field.len)bk.field.insert('=');
 else if(bk.field.text[0]!='='){bk.field.home();bk.field.insert('=');bk.field.end();}
 for(const char* p=book::functions[fn].name;*p;++p)bk.field.insert(*p);
 bk.field.insert('(');
 if(!book::functions[fn].max_args){bk.field.insert(')');}
 bk_note(book::fn_help[fn].syntax);
}
void bk_paint_functions(const Window& w){
 const BkFnBox d=bk_fn_geometry(w);const TuRect& r=d.box;
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,"Insert Function",0xffffff);
 // groups
 box(d.groups_x,d.list_y,d.groups_w,d.list_h,0x16202a);
 for(int g=0;g<=book::FG_COUNT;++g){
  const int y=d.list_y+g*d.group_h;
  if(g==bk.fn_group)box(d.groups_x,y,d.groups_w,d.group_h,0x426f87);
  tu_label(d.groups_x+8,y+1-(tu_line-d.group_h)/2,bk_fn_group_name(g),g==bk.fn_group?0xffffff:0xb7c7d1,(d.groups_w-12)/10);
 }
 // functions
 box(d.list_x,d.list_y,d.list_w,d.list_h,0x16202a);
 uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);
 for(int k=0;k<d.rows;++k){
  const int i=bk.fn_top+k;if(i>=n)break;const int y=d.list_y+k*tu_line;
  if(i==bk.fn_sel)box(d.list_x,y,d.list_w-8,tu_line,0x426f87);
  tu_label(d.list_x+8,y+1,book::functions[l[i]].name,0xf3d283,12);
  tu_label(d.list_x+8+13*10,y+1,book::fn_help[l[i]].about,0xe9eef2,(d.list_w-8-130-14)/10);
 }
 if(n>d.rows){                                      // a thin scroll indicator
  const int th=d.list_h*d.rows/n<16?16:d.list_h*d.rows/n;const int ty=d.list_y+(d.list_h-th)*bk.fn_top/(n-d.rows);
  box(d.list_x+d.list_w-6,ty,4,th,0x7d8b96);
 }
 // the chosen one
 const int f=bk.fn_sel<n?l[bk.fn_sel]:-1;
 if(f>=0){
  const tuey::Style bold=tuey::with_size(tuey::default_style|tuey::st_bold,2);
  const TuRect saved=tu_clip;tu_clip={r.x+14,d.info_y,r.w-28,60};
  tu_text(r.x+14,d.info_y+18,bold,book::fn_help[f].syntax,0xffffff);
  tu_label(r.x+14,d.info_y+30,book::fn_help[f].about,0xb7c7d1,(r.w-28)/10);
  tu_clip=saved;
 }
 tu_label(r.x+14,d.btn_y+5,"Arrows choose, Enter inserts",0x7d8b96,(r.w-260)/10);
 tu_button(r.x+r.w-14-100-10-100,d.btn_y,100,"Insert",true);
 tu_button(r.x+r.w-14-100,d.btn_y,100,"Cancel",false);
}
void bk_functions_key(char c){
 uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);const BkFnBox d=bk_fn_geometry(windows[book_window]);
 if(c==27){bk.modal=BkModal::None;return;}
 if(c=='\n'){bk_insert_function(bk_fn_current());return;}
 if(c==1||c==2||c==12||c==13||c==5||c==6){
  int s=bk.fn_sel+(c==1?-1:c==2?1:c==12?-d.rows:c==13?d.rows:0);
  if(c==5)s=0;if(c==6)s=n-1;
  if(s<0)s=0;if(s>=n)s=n-1;if(s<0)s=0;bk.fn_sel=s;bk_fn_reveal(d);return;
 }
 if(c==3||c==4||c=='\t'){
  const int dir=c==3||(c=='\t'&&key_shift)?-1:1;bk.fn_group=(bk.fn_group+dir+book::FG_COUNT+1)%(book::FG_COUNT+1);
  bk.fn_sel=0;bk.fn_top=0;return;
 }
 // a letter jumps to the next function starting with it
 const char u=(c>='a'&&c<='z')?char(c-32):c;
 if(u>='A'&&u<='Z'&&n){
  for(int k=1;k<=n;++k){const int i=(bk.fn_sel+k)%n;if(book::functions[l[i]].name[0]==u){bk.fn_sel=i;bk_fn_reveal(d);return;}}
 }
}
void bk_functions_click(const Window& w){
 const BkFnBox d=bk_fn_geometry(w);const TuRect& r=d.box;
 if(hit(r.x+r.w-14-100-10-100,d.btn_y,100,30)){bk_insert_function(bk_fn_current());return;}
 if(hit(r.x+r.w-14-100,d.btn_y,100,30)){bk.modal=BkModal::None;return;}
 if(hit(d.groups_x,d.list_y,d.groups_w,d.list_h)){
  const int g=(pointer_y-d.list_y)/d.group_h;if(g>=0&&g<=book::FG_COUNT&&g!=bk.fn_group){bk.fn_group=g;bk.fn_sel=0;bk.fn_top=0;}
  return;
 }
 if(hit(d.list_x,d.list_y,d.list_w,d.list_h)){
  uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);
  const int i=bk.fn_top+(pointer_y-d.list_y)/tu_line;
  if(i>=0&&i<n){const int clicks=tu_click_count(bk.fn_click,i);bk.fn_sel=i;if(clicks>=2){bk.fn_click.count=0;bk_insert_function(l[i]);}}
 }
}
void bk_functions_wheel(int ticks){
 uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(bk.fn_group,l);const BkFnBox d=bk_fn_geometry(windows[book_window]);
 bk.fn_top-=3*ticks;const int limit=n>d.rows?n-d.rows:0;if(bk.fn_top>limit)bk.fn_top=limit;if(bk.fn_top<0)bk.fn_top=0;
}
// While typing a formula: the syntax of the function the caret is inside, for the status bar.
int bk_formula_hint(){
 if(!bk.editing||!bk.field.len||bk.field.text[0]!='=')return -1;
 int depth=0;bool quoted=false;
 for(int i=int(bk.field.cursor)-1;i>=0;--i){
  const char c=bk.field.text[i];
  if(c=='"'){quoted=!quoted;continue;}
  if(quoted)continue;
  if(c==')')++depth;
  else if(c=='('){
   if(depth){--depth;continue;}
   int s=i;while(s>0&&(book::is_alpha(bk.field.text[s-1])||book::is_digit(bk.field.text[s-1])||bk.field.text[s-1]=='_'||bk.field.text[s-1]=='.'))--s;
   char name[24];int n=0;for(int k=s;k<i&&n<23;++k)name[n++]=tuey::upper(bk.field.text[k]);name[n]=0;
   for(int f=0;f<book::F_COUNT_FN;++f){const char* a=book::functions[f].name;int k=0;while(a[k]&&a[k]==name[k])++k;if(!a[k]&&!name[k])return f;}
   return -1;
  }
 }
 return -1;
}

// ---- pages -----------------------------------------------------------------------------------------------
// Tabs along the bottom, one per page: click to show it, double-click to rename it; + adds a page.
// Each page remembers its own selection and scroll position.
void bk_save_view(int p){if(p<0||p>=int(book::max_pages))return;int* s=bk.page_view[p];s[0]=bk.ar;s[1]=bk.ac;s[2]=bk.er;s[3]=bk.ec;s[4]=bk.top;s[5]=bk.left;}
void bk_load_view(int p){const int* s=bk.page_view[p];bk.ar=s[0];bk.ac=s[1];bk.er=s[2];bk.ec=s[3];bk.top=s[4];bk.left=s[5];}
void bk_tab_reveal();
void bk_show_page(int p){
 if(p<0||p>=int(bsheet.pages.count))return;
 if(p!=int(bsheet.cur)){bk_save_view(bsheet.cur);bsheet.set_page(uint32_t(p));bk_load_view(p);}
 bk.chart_sel=-1;bk.marquee=false;bk_tab_reveal();dirty=true;
}
// After the sheet changed page by itself (undo): keep each page's view.
void bk_follow_page(int was){if(int(bsheet.cur)!=was){const int now=bsheet.cur;bsheet.set_page(uint32_t(was));bk_show_page(now);}}
struct BkTabs{int x,y,h,plus_x,left_x,right_x,first_x,end_x;bool arrows;};
int bk_tab_w(int p){int w=tu_text_width(tuey::with_size(tuey::default_style|tuey::st_bold,2),bsheet.pages.name[p])+26;return w<64?64:w>240?240:w;}
BkTabs bk_tabs_geometry(const Window& w){
 const BkView v=bk_view(w);BkTabs t{};t.x=w.x+5;t.y=v.tabs_y;t.h=bk_tabs;t.plus_x=t.x+2;t.end_x=w.x+w.w-5;
 int total=0;for(int p=0;p<bsheet.pages.count;++p)total+=bk_tab_w(p)+2;
 t.arrows=t.plus_x+28+total>t.end_x;
 t.left_x=t.plus_x+28;t.right_x=t.left_x+24;
 t.first_x=t.arrows?t.right_x+28:t.plus_x+30;
 return t;
}
// The tab under x, or -1.
int bk_tab_at(const BkTabs& t,int x){
 int tx=t.first_x;
 for(int p=bk.tab_first;p<bsheet.pages.count;++p){const int tw=bk_tab_w(p);if(tx>=t.end_x)break;if(x>=tx&&x<tx+tw)return p;tx+=tw+2;}
 return -1;
}
void bk_tab_reveal(){
 const Window& w=windows[book_window];const BkTabs t=bk_tabs_geometry(w);
 if(bk.tab_first>int(bsheet.cur))bk.tab_first=bsheet.cur;
 if(bk.tab_first>=bsheet.pages.count)bk.tab_first=bsheet.pages.count-1;
 if(bk.tab_first<0)bk.tab_first=0;
 for(;;){                                   // move along until the current tab fits
  int tx=t.first_x;for(int p=bk.tab_first;p<int(bsheet.cur);++p)tx+=bk_tab_w(p)+2;
  if(tx+bk_tab_w(bsheet.cur)<=t.end_x||bk.tab_first>=int(bsheet.cur))break;
  ++bk.tab_first;
 }
}
void bk_paint_tabs(const Window& w){
 const BkTabs t=bk_tabs_geometry(w);
 box(t.x,t.y,t.end_x-t.x,t.h,0x23303b);
 const tuey::Style ui=tuey::with_size(tuey::default_style,2),bold=tuey::with_size(tuey::default_style|tuey::st_bold,2);
 // + new page
 const bool can_add=bsheet.pages.count<book::max_pages;
 box(t.plus_x,t.y+2,26,t.h-4,can_add?0x3d718a:0x34424d);
 box(t.plus_x+7,t.y+t.h/2-1,12,2,can_add?0xffffff:0x7d8b96);box(t.plus_x+12,t.y+t.h/2-6,2,12,can_add?0xffffff:0x7d8b96);
 if(t.arrows){
  box(t.left_x,t.y+2,22,t.h-4,0x34424d);box(t.right_x,t.y+2,22,t.h-4,0x34424d);
  for(int k=0;k<5;++k){box(t.left_x+8+k,t.y+t.h/2-k,1,2*k+1,bk.tab_first>0?0xe9eef2:0x5d6d7e);box(t.right_x+14-k,t.y+t.h/2-k,1,2*k+1,0xe9eef2);}
 }
 const TuRect saved=tu_clip;tu_clip={t.first_x,t.y,t.end_x-t.first_x,t.h};
 int tx=t.first_x;
 for(int p=bk.tab_first;p<bsheet.pages.count&&tx<t.end_x;++p){
  const int tw=bk_tab_w(p);const bool on=p==int(bsheet.cur);
  const int vis=tx+tw<=t.end_x?tw:t.end_x-tx;              // the last tab may be cut off
  box(tx,t.y,vis,t.h-2,on?0xffffff:0x3a4a56);
  if(on)box(tx,t.y+t.h-4,vis,2,0x1e8449);                  // a green line under the page shown
  if(bk.editing&&p==bk.edit_page&&!on)box(tx+4,t.y+4,5,5,0xf3d283);   // the page being typed in
  char nm[40];copystr(nm,bsheet.pages.name[p],sizeof nm);
  const tuey::Style st=on?bold:ui;
  tu_text(tx+12,t.y+18,st,nm,on?0x1b1f23:0xd5dde3,tw-18);
  tx+=tw+2;
 }
 tu_clip=saved;
}
// Page commands. Changing pages ends any typing first.
bool bk_page_rename_open(){
 copystr(bk.title,"Rename Page",sizeof bk.title);
 char nm[40];copystr(nm,bsheet.pages.name[bsheet.cur],sizeof nm);bk.dfield.set(nm);bk.fresh_field=true;
 bk.dlg_error[0]=0;bk.modal=BkModal::Rename;bk.menu=-1;dirty=true;return true;
}
void bk_page_rename_apply(){
 const char* why=bsheet.rename_page(bsheet.cur,bk.dfield.text,bk.dfield.len);
 if(why){copystr(bk.dlg_error,why,sizeof bk.dlg_error);dirty=true;return;}
 bk.modal=BkModal::None;bk_note("Page renamed; formulas that use it were updated");bk_tab_reveal();dirty=true;
}
void bk_delete_text(char* m,unsigned cap){
 copystr(m,"Delete \"",cap);tu_cat(m,cap,bsheet.pages.name[bsheet.cur]);
 tu_cat(m,cap,"\" and everything on it?\nThis cannot be undone.\nFormulas that use it will show #REF!.");
}
void bk_page_delete_now(){
 const int p=bsheet.cur;
 if(!bsheet.delete_page(uint32_t(p))){bk.modal=BkModal::None;return;}
 for(int q=p;q+1<int(book::max_pages);++q)for(int k=0;k<6;++k)bk.page_view[q][k]=bk.page_view[q+1][k];
 bk_load_view(bsheet.cur);bk.modal=BkModal::None;bk.chart_sel=-1;bk_tab_reveal();bk_note("Page deleted");dirty=true;
}
void bk_page_command(int cmd){
 const int p=bsheet.cur;
 switch(cmd){
  case BC_PAGE_NEW:{
   bk_save_view(p);
   const int at=bsheet.add_page(uint32_t(p+1));
   if(at<0){bk_note("A workbook can have up to 16 pages");return;}
   for(int q=int(book::max_pages)-1;q>at;--q)for(int k=0;k<6;++k)bk.page_view[q][k]=bk.page_view[q-1][k];
   for(int k=0;k<6;++k)bk.page_view[at][k]=0;
   bk_show_page(at);bk_note("New page: double-click its tab to rename it");return;
  }
  case BC_PAGE_RENAME:bk_page_rename_open();return;
  case BC_PAGE_DELETE:if(bsheet.pages.count>1){bk.modal=BkModal::DeletePage;bk.button=1;}return;
  case BC_PAGE_LEFT:case BC_PAGE_RIGHT:{
   const int dir=cmd==BC_PAGE_LEFT?-1:1;bk_save_view(p);
   if(!bsheet.move_page(uint32_t(p),dir))return;
   for(int k=0;k<6;++k){const int t=bk.page_view[p][k];bk.page_view[p][k]=bk.page_view[p+dir][k];bk.page_view[p+dir][k]=t;}
   bk_tab_reveal();return;
  }
  case BC_PAGE_NEXT:if(p+1<bsheet.pages.count)bk_show_page(p+1);return;
  case BC_PAGE_PREV:if(p>0)bk_show_page(p-1);return;
 }
}
void bk_paint_rename(const Window& w){
 const int bw=440<w.w-24?440:w.w-24,bh=168;const TuRect r{w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,"Rename Page",0xffffff);
 tu_label(r.x+14,r.y+44,"Name:",0xb7c7d1);
 const int fx=r.x+80,fw=r.w-94,fy=r.y+40;box(fx,fy,fw,28,0x101820);
 if(bk.fresh_field)box(fx+3,fy+3,int(bk.dfield.len)*10+6<fw-6?int(bk.dfield.len)*10+6:fw-6,22,0x426f87);
 tu_label(fx+6,fy+4,bk.dfield.text,0xffffff,(fw-12)/10);
 box(fx+6+int(bk.dfield.cursor)*10,fy+4,2,20,0xffffff);
 if(bk.dlg_error[0])tu_label(r.x+14,r.y+78,bk.dlg_error,0xff9d8f,(r.w-28)/10);
 tu_button(r.x+r.w-14-100-10-100,r.y+r.h-44,100,"Rename",true);tu_button(r.x+r.w-14-100,r.y+r.h-44,100,"Cancel",false);
}
bool bk_rename_click(const Window& w){
 const int bw=440<w.w-24?440:w.w-24,bh=168;const TuRect r{w.x+(w.w-bw)/2,w.y+(w.h-bh)/2,bw,bh};
 if(hit(r.x+r.w-14-100-10-100,r.y+r.h-44,100,30))bk_page_rename_apply();
 else if(hit(r.x+r.w-14-100,r.y+r.h-44,100,30))bk.modal=BkModal::None;
 return true;
}
void bk_rename_key(char c){
 if(c==27){bk.modal=BkModal::None;return;}
 if(c=='\n'){bk_page_rename_apply();return;}
 bk.dlg_error[0]=0;
 if(bk.fresh_field){if((c>=32&&c<=126&&!key_ctrl&&!key_alt)||c==8||c==7)bk.dfield.set("");bk.fresh_field=false;}
 if(c==3)bk.dfield.left();else if(c==4)bk.dfield.right();else if(c==5)bk.dfield.home();else if(c==6)bk.dfield.end();
 else if(c==7)bk.dfield.del();else if(c==8)bk.dfield.backspace();
 else if(c>=32&&c<=126&&!key_ctrl&&!key_alt&&bk.dfield.len<book::max_page_name)bk.dfield.insert(c);
}
// A click in the tab strip. Returns true if it was there.
bool bk_wants_reference();
bool bk_tabs_click(const Window& w){
 const BkTabs t=bk_tabs_geometry(w);
 if(!hit(t.x,t.y,t.end_x-t.x,t.h))return false;
 const bool pointing=bk.editing&&bk_wants_reference();
 if(hit(t.plus_x,t.y,26,t.h)){if(bk.editing&&!bk_commit())return true;bk_page_command(BC_PAGE_NEW);return true;}
 if(t.arrows&&hit(t.left_x,t.y,22,t.h)){if(bk.tab_first>0)--bk.tab_first;return true;}
 if(t.arrows&&hit(t.right_x,t.y,22,t.h)){if(bk.tab_first+1<bsheet.pages.count)++bk.tab_first;return true;}
 const int p=bk_tab_at(t,pointer_x);if(p<0)return true;
 const int clicks=tu_click_count(bk.tab_click,p);
 if(pointing){bk.point_len=0;bk_show_page(p);return true;}   // pointing at cells on another page
 if(bk.editing&&!bk_commit())return true;
 bk_show_page(p);
 if(clicks>=2){bk.tab_click.count=0;bk_page_rename_open();}
 return true;
}

// ---- keyboard ----------------------------------------------------------------------------------------
void bk_dlg_key(char c){
 if(bk.replace){
  int choice;tu_confirm_like_key(c,2,bk.button,choice);
  if(c=='y'||c=='Y')choice=0;else if(c=='n'||c=='N')choice=1;
  if(choice==0)bk_dlg_store(bk.target);else if(choice==1)bk.replace=false;
  return;
 }
 const TuDlg d=bk_dlg_geometry(windows[book_window]);
 if(c==27){bk.modal=BkModal::None;bk.then=BkAct::None;return;}
 if(c=='\n'){bk_dlg_accept();return;}
 if(c==1||c==2||c==12||c==13){
  if(!bk.rows)return;
  const int step=c==1?-1:c==2?1:c==12?-d.rows:d.rows;
  int next=(bk.sel<0?(step>0?-1:int(bk.rows)):bk.sel)+step;
  if(next<0)next=0;if(next>=int(bk.rows))next=int(bk.rows)-1;
  bk_dlg_pick(next);bk_dlg_reveal(d);return;
 }
 bk.focus_list=false;bk.dlg_error[0]=0;
 if(bk.fresh_field){if((c>=32&&c<=126&&!key_ctrl&&!key_alt)||c==8||c==7)bk.dfield.set("");bk.fresh_field=false;}
 if(c==3)bk.dfield.left();else if(c==4)bk.dfield.right();else if(c==5)bk.dfield.home();else if(c==6)bk.dfield.end();
 else if(c==7)bk.dfield.del();else if(c==8)bk.dfield.backspace();
 else if(c>=32&&c<=126&&!key_ctrl&&!key_alt)bk.dfield.insert(c);
}
void bk_modal_key(char c){
 if(bk.modal==BkModal::Function){bk_functions_key(c);return;}
 if(bk.modal==BkModal::Rename){bk_rename_key(c);return;}
 if(bk.modal==BkModal::ColWidth){bk_colwidth_key(c);return;}
 if(bk.modal==BkModal::DeletePage){int choice;tu_confirm_like_key(c,2,bk.button,choice);if(choice==0)bk_page_delete_now();else if(choice==1)bk.modal=BkModal::None;return;}
 if(bk.modal==BkModal::Open||bk.modal==BkModal::Save||bk.modal==BkModal::Export){bk_dlg_key(c);return;}
 if(bk.modal==BkModal::Confirm){
  int choice;tu_confirm_like_key(c,3,bk.button,choice);
  if(c=='s'||c=='S'||c=='y'||c=='Y')choice=0;else if(c=='n'||c=='N')choice=1;
  if(choice>=0)bk_confirm_choice(choice);return;
 }
 if(c=='\n'||c==' '||c==27)bk.modal=BkModal::None;
}
void bk_menu_key(char c){
 int n;const BkItem* it=bk_items(bk.menu,n);
 const char l=(c>='A'&&c<='Z')?char(c+32):c;
 if(c==27){bk.menu=-1;return;}
 if(c==3){bk.menu=(bk.menu+bk_menu_count-1)%bk_menu_count;bk.menu_item=0;return;}
 if(c==4){bk.menu=(bk.menu+1)%bk_menu_count;bk.menu_item=0;return;}
 if(key_alt&&!key_ctrl&&bk_menu_for_letter(l)>=0){bk.menu=bk_menu_for_letter(l);bk.menu_item=0;return;}
 if(c==1||c==2){const int dir=c==1?-1:1;int i=bk.menu_item;for(int t=0;t<n;++t){i=(i+dir+n)%n;if(bk_enabled(it[i].cmd)){bk.menu_item=i;break;}}return;}
 if(bk.menu==0&&c>='1'&&c<='3'&&c-'1'<recent_count(recent::BOOKKEEPER)&&!key_ctrl&&!key_alt){bk_command(BC_RECENT0+(c-'1'));return;}
 if(c=='\n'&&bk_enabled(it[bk.menu_item].cmd))bk_command(it[bk.menu_item].cmd);
}
void bk_move(int dr,int dc,bool extend){
 const int r=(extend?bk.er:bk.ar)+dr,c=(extend?bk.ec:bk.ac)+dc;
 bk_select(r,c,extend);
}
// A tab inside the cell being typed (0.28.0). Formulas have no use for one.
void bk_insert_tab(){
 if(bk.field.len&&bk.field.text[0]=='='){bk_note("A formula cannot hold a tab");return;}
 if(bk.field.len<book::max_input){bk.field.insert_tab();bk.point_len=0;}
}
// Keys while typing in a cell.
void bk_edit_key(char c){
 const bool shift=key_shift;
 if(c==27){bk_cancel_edit();return;}
 if(c=='\n'){if(bk_commit())bk_enter(shift);return;}
 // Tab moves to the next cell, except when editing inside one (F2, a double-click or the formula
 // bar): then it is a tab in the text, as Ctrl+Tab always is.
 if(c=='\t'){if(bk.caret_mode&&!shift&&!(bk.field.len&&bk.field.text[0]=='=')){bk_insert_tab();return;}if(bk_commit())bk_tab(shift);return;}
 if(c==8){bk.field.backspace();bk.point_len=0;return;}
 if(c==7){bk.field.del();bk.point_len=0;return;}
 if(bk.caret_mode){
  if(c==3){bk.field.left();return;}if(c==4){bk.field.right();return;}
  if(c==5){bk.field.home();return;}if(c==6){bk.field.end();return;}
  if(c==1||c==2){if(bk_commit())bk_move(c==1?-1:1,0,false);return;}
 }else if(c>=1&&c<=4){                                    // arrows finish typing and move
  if(bk_commit())bk_move(c==1?-1:c==2?1:0,c==3?-1:c==4?1:0,false);return;
 }
 if(c>=32&&c<=126&&!key_ctrl&&!key_alt){bk.field.insert(c);bk.point_len=0;}
}
void bk_font_key(char c){
 const int n=int(tuey::family_count);
 if(c==27)bk.font_open=bk.size_open=false;
 else if(c==1)bk.font_hi=(bk.font_hi+n-1)%n;else if(c==2)bk.font_hi=(bk.font_hi+1)%n;
 else if(c=='\n'){const uint8_t f=uint8_t(bk.font_hi);bk.font_open=bk.size_open=false;bk_format([&](book::Fmt& x){x.family=f;});}
}
void bk_size_key(char c){
 const int n=int(book::font_size_count);
 if(c==27)bk.size_open=false;
 else if(c==1)bk.size_hi=(bk.size_hi+n-1)%n;else if(c==2)bk.size_hi=(bk.size_hi+1)%n;
 else if(c=='\n'){const uint8_t i=uint8_t(bk.size_hi);bk.size_open=false;bk_set_size(i);bk_reveal(bk.ar,bk.ac);}
}
void book_key(char c){
 dirty=true;
 if(bk.modal!=BkModal::None){bk_modal_key(c);return;}
 if(bk.menu>=0){bk_menu_key(c);return;}
 if(bk.font_open){bk_font_key(c);return;}
 if(bk.size_open){bk_size_key(c);return;}
 if(bk.palette){if(c==27)bk.palette=0;return;}
 const bool ctrl=key_ctrl,alt=key_alt,shift=key_shift;
 const char l=(c>='A'&&c<='Z')?char(c+32):c;
 if(alt&&!ctrl){const int m=bk_menu_for_letter(l);if(m>=0){if(bk.editing&&!bk_commit())return;bk.menu=m;bk.menu_item=0;}return;}
 if(alt)return;
 if(c!=27)bk.note[0]=0;
 if(bf.open&&bf.focus&&!ctrl&&!bk.editing){bk_find_key(c);return;}
 if(ctrl){
  if(c==5){if(bk.editing&&!bk_commit())return;bk_select(0,0,shift);return;}
  if(c==6){if(bk.editing&&!bk_commit())return;int lr,lc;bsheet.extent(lr,lc);bk_select(lr<0?0:lr,lc<0?0:lc,shift);return;}
  if(l=='z'){bk_command(shift?BC_REDO:BC_UNDO);return;}
  if(l=='y'){bk_command(BC_REDO);return;}
  if(l=='f'){bk_command(BC_FIND);return;}
  if(l=='h'){bk_command(BC_REPLACE);return;}
  if(l=='g'){bk_command(shift?BC_FINDPREV:BC_FINDNEXT);return;}
  if(c==12||c==13){                                                 // Ctrl+PgUp / PgDn: pages
   const int to=int(bsheet.cur)+(c==12?-1:1);if(to<0||to>=bsheet.pages.count)return;
   if(bk.editing&&bk_wants_reference()){bk.point_len=0;bk_show_page(to);return;}
   if(bk.editing&&!bk_commit())return;
   bk_show_page(to);return;
  }
  if(c=='\t'){if(!bk.editing)bk_begin_edit(false,false);bk_insert_tab();return;}   // Ctrl+Tab: a tab inside the cell
  if(bk.editing&&l=='v'&&clip_has()&&!shift){                                   // paste text into the cell being typed
   for(uint32_t i=0;i<clip_text_len&&clip_text[i]!='\n'&&clip_text[i]!='\r'&&bk.field.len<book::max_input;++i){
    const char ch=clip_text[i]=='\t'?' ':clip_text[i];if(uint8_t(ch)>=32&&uint8_t(ch)<127)bk.field.insert(ch);}
   bk.point_len=0;return;
  }
  if(bk.editing&&l!='s')return;
  switch(l){
   case 'n':bk_command(BC_NEW);break;case 'o':bk_command(BC_OPEN);break;case 's':bk_command(shift?BC_SAVEAS:BC_SAVE);break;
   case 'c':bk_command(shift?BC_COPYFMT:BC_COPY);break;case 'x':bk_command(BC_CUT);break;case 'v':bk_command(shift?BC_PASTEFMT:BC_PASTE);break;
   case 'w':bk_command(BC_COLWIDTH);break;
   case 'a':bk_command(BC_ALL);break;case 'p':bk_command(BC_PRINT);break;case 'd':bk_command(BC_FILLDOWN);break;case 'r':bk_command(BC_FILLRIGHT);break;
   case 'b':bk_command(BC_BOLD);break;case 'i':bk_command(BC_ITALIC);break;case 'u':bk_command(BC_UNDER);break;
   case ']':case '}':case '>':case '.':bk_command(BC_BIGGER);break;
   case '[':case '{':case '<':case ',':bk_command(BC_SMALLER);break;
  }
  return;
 }
 if(bk.editing&&c==19){bk_open_functions();return;}
 if(bk.editing){bk_edit_key(c);return;}
 const BkView v=bk_view(windows[book_window]);
 switch(c){
  case 1:bk_move(-1,0,shift);return;case 2:bk_move(1,0,shift);return;
  case 3:bk_move(0,-1,shift);return;case 4:bk_move(0,1,shift);return;
  case '\t':bk_tab(shift);return;
  case '\n':if(bk.painting){bk_paste_format();return;}bk_enter(shift);return;
  case 5:bk_select(shift?bk.er:bk.ar,0,shift);return;
  case 12:bk_move(-bk_full_rows(v),0,shift);return;case 13:bk_move(bk_full_rows(v),0,shift);return;
  case 7:bk_command(BC_DELETE);return;
  case 8:bsheet.clear_range(uint32_t(bk.ar),uint32_t(bk.ac),uint32_t(bk.ar),uint32_t(bk.ac));bk_begin_edit(false,false);return;
  case 18:bk_begin_edit(true,true);return;                        // F2
  case 19:bk_open_functions();return;                             // F3 / Shift+F3
  case 20:bk_command(BC_PAGE_NEW);return;                         // F11 / Shift+F11
  case 27:bk.marquee=false;bk.chart_sel=-1;bk_cancel_painting();return;
 }
 if(c>=32&&c<=126){bk_begin_edit(false,false);bk.field.insert(c);}
}

// ---- mouse ---------------------------------------------------------------------------------------------
// While typing a formula, a click on a cell adds its reference if the formula is
// waiting for one (after =, an operator, "(" or ",").
bool bk_wants_reference(){
 if(!bk.editing||!bk.field.len||bk.field.text[0]!='=')return false;
 if(bk.point_len)return true;
 const char p=bk.field.cursor?bk.field.text[bk.field.cursor-1]:0;
 return p=='='||p=='+'||p=='-'||p=='*'||p=='/'||p=='^'||p=='&'||p=='('||p==','||p=='<'||p=='>'||p==':';
}
void bk_point_to(int r1,int c1,int r2,int c2){
 for(int k=0;k<bk.point_len;++k)bk.field.backspace();                 // replace what was pointed at before
 char a[16],b[16],t[80];t[0]=0;
 if(bk.edit_page>=0&&bk.edit_page!=int(bsheet.cur)){                  // another page: Page2!A1
  const uint32_t n=book::write_page_prefix(bsheet.pages.name[bsheet.cur],bsheet.pages.len[bsheet.cur],t);t[n]=0;}
 book::cell_name(uint32_t(r1<r2?r1:r2),uint32_t(c1<c2?c1:c2),a);tu_cat(t,sizeof t,a);
 if(r1!=r2||c1!=c2){book::cell_name(uint32_t(r1<r2?r2:r1),uint32_t(c1<c2?c2:c1),b);tu_cat(t,sizeof t,":");tu_cat(t,sizeof t,b);}
 const uint32_t before=bk.field.len;for(const char* p=t;*p;++p)bk.field.insert(*p);
 bk.point_len=int(bk.field.len-before);
}
int bk_chart_at(const BkView& v){
 for(int i=int(book::max_charts)-1;i>=0;--i){
  if(!bsheet.charts[i].used||bsheet.charts[i].page!=bsheet.cur)continue;
  const TuRect r=bk_chart_rect(v,bsheet.charts[i]);
  if(hit(r.x,r.y,r.w,r.h)&&pointer_x>=v.cx&&pointer_y>=v.cy&&pointer_x<v.cx+v.cw&&pointer_y<v.cy+v.ch)return i;
 }
 return -1;
}
void book_mouse(bool held){
 const auto& w=windows[book_window];const BkView v=bk_view(w);
 if(!held){
  // Copy Format: the cells just selected get the format
  if(bk.painting&&(bk.drag==BD_CELLS||bk.drag==BD_ROWS||bk.drag==BD_COLS)){bk.drag=BD_NONE;bk_paste_format();dirty=true;return;}
  if(bk.drag==BD_WIDTH){
   int nw=bk.drag_w0+pointer_x-bk.drag_x0;if(nw<book::min_width)nw=book::min_width;if(nw>book::max_width)nw=book::max_width;
   for(int k=bk.drag_c1;k<=bk.drag_c2;++k)bsheet.width[k]=bk.drag_ws[k];       // back as they were, so undo can restore them
   bsheet.set_widths(uint32_t(bk.drag_c1),uint32_t(bk.drag_c2),uint16_t(nw));bk_width_note(bk.drag_c1,bk.drag_c2,nw);
  }
  else if(bk.drag==BD_CHART_MOVE||bk.drag==BD_CHART_SIZE){
   const book::Chart now=bsheet.charts[bk.chart_sel];bsheet.charts[bk.chart_sel]=bk.chart_start;bsheet.change_chart(uint32_t(bk.chart_sel),now);
  }
  bk.drag=BD_NONE;dirty=true;return;
 }
 const int c=bk_col_at(v,pointer_x),r=bk_row_at(v,pointer_y);
 switch(bk.drag){
  case BD_CELLS:
   // dragging past the edges scrolls
   if(pointer_y>=v.cy+v.ch&&bk.top+bk_full_rows(v)<int(book::max_rows))++bk.top;
   if(pointer_y<v.cy&&bk.top>0)--bk.top;
   if(pointer_x>=v.cx+v.cw&&bk.left<int(book::max_cols)-1)++bk.left;
   if(pointer_x<v.cx&&bk.left>0)--bk.left;
   bk.er=r;bk.ec=c;break;
  case BD_POINT:bk_point_to(bk.point_r,bk.point_c,r,c);break;
  case BD_ROWS:bk.er=r;break;
  case BD_COLS:bk.ec=c;break;
  case BD_WIDTH:{   // every selected column follows the one being dragged (0.28.0)
   int nw=bk.drag_w0+pointer_x-bk.drag_x0;if(nw<book::min_width)nw=book::min_width;if(nw>book::max_width)nw=book::max_width;
   for(int k=bk.drag_c1;k<=bk.drag_c2;++k)bsheet.width[k]=uint16_t(nw);
   bk_width_note(bk.drag_c1,bk.drag_c2,nw);break;}
  case BD_CHART_MOVE:{
   book::Chart& ch=bsheet.charts[bk.chart_sel];
   const int nc=bk_col_at(v,pointer_x-bk.grab_x),nr=bk_row_at(v,pointer_y-bk.grab_y);
   ch.col=uint16_t(nc<0?0:nc);ch.row=uint16_t(nr<0?0:nr);break;}
  case BD_CHART_SIZE:{
   book::Chart& ch=bsheet.charts[bk.chart_sel];const TuRect cr=bk_chart_rect(v,ch);
   int nw=pointer_x+bk.grab_x-cr.x,nh=pointer_y+bk.grab_y-cr.y;if(nw<book::chart_min_w)nw=book::chart_min_w;if(nh<book::chart_min_h)nh=book::chart_min_h;if(nw>2000)nw=2000;if(nh>2000)nh=2000;
   ch.w=uint16_t(nw);ch.h=uint16_t(nh);break;}
  case BD_VTHUMB:{
   const int total=bk_scroll_rows(v),rows=bk_full_rows(v);
   int th=v.gh*rows/(total>0?total:1);if(th<20)th=20;
   const int range=v.gh-th;int pos=pointer_y-bk.thumb_grab-v.gy;if(pos<0)pos=0;if(pos>range)pos=range;
   bk.top=range>0?pos*(total-rows)/range:0;if(bk.top<0)bk.top=0;break;}
  case BD_HTHUMB:{
   int tw=v.gw*6/int(book::max_cols);if(tw<24)tw=24;
   const int range=v.gw-tw;int pos=pointer_x-bk.thumb_grab-v.gx;if(pos<0)pos=0;if(pos>range)pos=range;
   bk.left=range>0?pos*int(book::max_cols-1)/range:0;break;}
 }
 dirty=true;
}
bool book_mouse_active(){return bk.drag!=BD_NONE;}
bool bk_dlg_click(const Window& w){
 const TuDlg d=bk_dlg_geometry(w);const TuRect& r=d.box;
 if(bk.replace){
  char m[1100];copystr(m,tuey::leaf(bk.target),sizeof m);tu_cat(m,sizeof m," already exists.\nReplace it?");
  const TuRect br=tu_box_rect(w,m);
  for(int i=0;i<2;++i){const TuRect b=tu_box_button(br,tu_replace_labels,2,i);if(hit(b.x,b.y,b.w,b.h)){if(i==0)bk_dlg_store(bk.target);else bk.replace=false;return true;}}
  return true;
 }
 if(hit(r.x+r.w-14-100-10-100,d.btn_y,100,30)){bk_dlg_accept();return true;}
 if(hit(r.x+r.w-14-100,d.btn_y,100,30)){bk.modal=BkModal::None;bk.then=BkAct::None;return true;}
 if(hit(r.x+14,d.list_y,r.w-28,d.list_h)){
  const int i=bk.list_top+(pointer_y-d.list_y)/tu_line;
  if(i>=0&&i<int(bk.rows)){
   const int clicks=tu_click_count(bk.list_click,i);
   bk_dlg_pick(i);
   if(clicks>=2){bk.list_click.count=0;if(bk_rows[i].dir)bk_dlg_enter_row(i);else bk_dlg_accept();}
  }
 }
 return true;
}
bool bk_popup_click(const Window& w){
 if(bk.palette){
  const TuRect r=bk_palette_rect(w);const int kind=bk.palette;bk.palette=0;
  if(hit(r.x,r.y,r.w,r.h)){
   const int i=((pointer_y-r.y-4)/28)*4+(pointer_x-r.x-4)/28;
   if(i>=0&&i<int(book::palette_size)){const uint8_t k=uint8_t(i);bk_format([&](book::Fmt& f){if(kind==1)f.fg=k;else f.bg=k;});}
   return true;
  }
  if(!hit(w.x+4,w.y+30+bk_menubar,w.w-8,bk_toolbar))return true;
 }
 if(bk.size_open){
  const TuRect r=bk_size_list(w);bk.size_open=false;
  if(hit(r.x,r.y,r.w,r.h)){const int i=(pointer_y-r.y-4)/bk_size_item;if(i>=0&&i<int(book::font_size_count)){bk_set_size(uint8_t(i));bk_reveal(bk.ar,bk.ac);}return true;}
  const TuRect b=bk_tool_rect(w,BT_SIZE);if(hit(b.x,b.y,b.w,b.h))return true;   // the size box closes its own list
  if(!hit(w.x+4,w.y+30+bk_menubar,w.w-8,bk_toolbar))return true;
 }
 if(bk.font_open){
  const TuRect r=bk_font_list(w);bk.font_open=bk.size_open=false;
  if(hit(r.x,r.y,r.w,r.h)){const int i=(pointer_y-r.y-4)/24;if(i>=0&&i<int(tuey::family_count)){const uint8_t f=uint8_t(i);bk_format([&](book::Fmt& x){x.family=f;});}return true;}
  if(!hit(w.x+4,w.y+30+bk_menubar,w.w-8,bk_toolbar))return true;
 }
 return false;
}
bool bk_toolbar_click(const Window& w){
 const bool in_bar=hit(w.x+4,w.y+30+bk_menubar,w.w-8,bk_toolbar);bool on_tool=false;
 const bool palette_was=bk.palette!=0,font_was=bk.font_open;
 for(int i=0;i<BT_COUNT;++i){
  if(!bk_tool_visible(w,i))continue;const TuRect r=bk_tool_rect(w,i);if(!hit(r.x,r.y,r.w,r.h))continue;on_tool=true;
  static const int cmds[BT_COUNT]={BC_FONT,BC_SIZE,BC_SMALLER,BC_BIGGER,BC_BOLD,BC_ITALIC,BC_UNDER,BC_LEFT,BC_CENTER,BC_RIGHT,BC_CURRENCY,BC_PERCENT,BC_COMMA,BC_MOREDEC,BC_LESSDEC,BC_TEXTCOLOR,BC_FILLCOLOR,BC_COPYFMT,BC_SUM,BC_BAR,BC_LINE,BC_UNDO,BC_REDO,BC_FIND,BC_REPLACE,BC_SORTUP,BC_SORTDOWN};
  if(i==BT_FONT&&font_was)break;                                   // the font box closes its own list
  if((i==BT_TEXTCOLOR||i==BT_FILLCOLOR)&&palette_was)break;
  if(i==BT_PAINT&&bk.painting){bk.painting=false;bk_note("Copy Format cancelled");break;}
  bk_command(cmds[i]);break;
 }
 return in_bar||on_tool;
}
void book_click(const Window& w){
 dirty=true;bk.tab_start=-1;
 if(bk.modal==BkModal::Open||bk.modal==BkModal::Save||bk.modal==BkModal::Export){bk_dlg_click(w);return;}
 if(bk.modal==BkModal::Function){bk_functions_click(w);return;}
 if(bk.modal==BkModal::Rename){bk_rename_click(w);return;}
 if(bk.modal==BkModal::ColWidth){bk_colwidth_click(w);return;}
 if(bk.modal==BkModal::DeletePage){char m[300];bk_delete_text(m,sizeof m);const TuRect br=tu_box_rect(w,m);
  for(int i=0;i<2;++i){const TuRect b=tu_box_button(br,bk_delete_labels,2,i);if(hit(b.x,b.y,b.w,b.h)){if(i==0)bk_page_delete_now();else bk.modal=BkModal::None;return;}}
  return;}
 if(bk.modal!=BkModal::None){
  const char* const* labels=bk.modal==BkModal::Confirm?tu_confirm_labels:bk.modal==BkModal::Help?tu_close_labels:tu_ok_labels;
  const int count=bk.modal==BkModal::Confirm?3:1;char m[700];const char* text=bk.message;
  if(bk.modal==BkModal::Confirm){bk_confirm_text(m,sizeof m);text=m;}
  const TuRect r=tu_box_rect(w,text);
  for(int i=0;i<count;++i){const TuRect b=tu_box_button(r,labels,count,i);if(hit(b.x,b.y,b.w,b.h)){if(bk.modal==BkModal::Confirm)bk_confirm_choice(i);else bk.modal=BkModal::None;return;}}
  return;
 }
 int hit_title=-1;
 for(int i=0;i<bk_menu_count;++i)if(hit(bk_title_x(w,i),w.y+30,bk_title_w(i),bk_menubar))hit_title=i;
 if(bk.menu>=0){
  int n;const BkItem* it=bk_items(bk.menu,n);const int x=bk_title_x(w,bk.menu),y=w.y+30+bk_menubar;
  if(hit(x,y,bk_drop_w,n*bk_item_h+8)){const int i=(pointer_y-y-4)/bk_item_h;if(i>=0&&i<n&&bk_enabled(it[i].cmd))bk_command(it[i].cmd);return;}
  if(hit_title>=0&&hit_title!=bk.menu){bk.menu=hit_title;bk.menu_item=0;}else bk.menu=-1;
  return;
 }
 if(hit_title>=0){if(bk.editing&&!bk_commit())return;bk.menu=hit_title;bk.menu_item=0;bk.palette=0;bk.font_open=bk.size_open=false;return;}
 if(bk_popup_click(w))return;
 if(bk_toolbar_click(w))return;
 if(bk_find_click(w))return;
 if(bk_tabs_click(w))return;
 const BkView v=bk_view(w);
 // the fx button: Insert Function
 if(hit(w.x+106,v.fbar_y+3,30,bk_fbar-6)){bk_open_functions();return;}
 // formula bar: edit the active cell there
 const TuRect in=bk_fbar_input(w);
 if(hit(in.x,in.y,in.w,in.h)){if(!bk.editing)bk_begin_edit(true,true);else bk.caret_mode=true;return;}
 // scroll bars
 if(hit(v.vsb_x,v.gy,bk_sb,v.gh)){
  const int total=bk_scroll_rows(v),rows=bk_full_rows(v);int th=v.gh*rows/(total>0?total:1);if(th<20)th=20;
  const int ty=v.gy+(total>rows?(v.gh-th)*bk.top/(total-rows):0);
  if(pointer_y>=ty&&pointer_y<ty+th){bk.drag=BD_VTHUMB;bk.thumb_grab=pointer_y-ty;}
  else if(pointer_y<ty)bk.top-=rows;else bk.top+=rows;
  if(bk.top<0)bk.top=0;if(bk.top>int(book::max_rows)-rows)bk.top=int(book::max_rows)-rows;
  return;
 }
 if(hit(v.gx,v.hsb_y,v.gw,bk_sb)){
  int tw=v.gw*6/int(book::max_cols);if(tw<24)tw=24;const int tx=v.gx+(v.gw-tw)*bk.left/int(book::max_cols-1);
  if(pointer_x>=tx&&pointer_x<tx+tw){bk.drag=BD_HTHUMB;bk.thumb_grab=pointer_x-tx;}
  else if(pointer_x<tx&&bk.left>0)bk.left-=bk.left>=4?4:bk.left;else if(bk.left<int(book::max_cols)-1)bk.left+=4;
  if(bk.left>int(book::max_cols)-1)bk.left=int(book::max_cols)-1;
  return;
 }
 if(!hit(v.gx,v.gy,v.gw,v.gh))return;
 // charts sit on top of the cells
 const int ci=bk_chart_at(v);
 if(ci>=0&&!bk_wants_reference()){
  if(bk.editing&&!bk_commit())return;
  bk.chart_sel=ci;bk.chart_start=bsheet.charts[ci];
  const TuRect cr=bk_chart_rect(v,bsheet.charts[ci]);
  if(pointer_x>=cr.x+cr.w-12&&pointer_y>=cr.y+cr.h-12){bk.drag=BD_CHART_SIZE;bk.grab_x=cr.x+cr.w-pointer_x;bk.grab_y=cr.y+cr.h-pointer_y;}
  else{bk.drag=BD_CHART_MOVE;bk.grab_x=pointer_x-cr.x;bk.grab_y=pointer_y-cr.y;}
  return;
 }
 // the corner selects everything
 if(pointer_x<v.cx&&pointer_y<v.cy){if(bk.editing&&!bk_commit())return;bk_command(BC_ALL);return;}
 // column headers: select columns, or drag a border to change a width (double-click fits it)
 if(pointer_y<v.cy){
  if(bk.editing&&!bk_commit())return;
  for(int c=bk.left,x=v.cx;c<int(book::max_cols)&&x<v.cx+v.cw;x+=bsheet.width[c],++c){
   const int edge=x+bsheet.width[c];
   if(pointer_x>=edge-4&&pointer_x<=edge+3){
    int a,b;bk_width_cols(c,a,b);                                      // the selected columns go together
    if(tu_click_count(bk.header_click,1000+c)>=2){bk_autofit(a,b);bk.header_click.count=0;return;}   // fit the widest entry
    bk.drag=BD_WIDTH;bk.drag_col=c;bk.drag_c1=a;bk.drag_c2=b;bk.drag_x0=pointer_x;bk.drag_w0=bsheet.width[c];
    for(int k=a;k<=b;++k)bk.drag_ws[k]=bsheet.width[k];
    return;
   }
  }
  const int c=bk_col_at(v,pointer_x);
  if(key_shift){bk.er=int(book::max_rows)-1;bk.ec=c;}else{bk.ar=0;bk.ac=c;bk.er=int(book::max_rows)-1;bk.ec=c;}
  bk.chart_sel=-1;bk.drag=BD_COLS;return;
 }
 // row headers
 if(pointer_x<v.cx){
  if(bk.editing&&!bk_commit())return;
  const int r=bk_row_at(v,pointer_y);
  if(key_shift){bk.er=r;bk.ec=int(book::max_cols)-1;}else{bk.ar=r;bk.ac=0;bk.er=r;bk.ec=int(book::max_cols)-1;}
  bk.chart_sel=-1;bk.drag=BD_ROWS;return;
 }
 // cells
 const int r=bk_row_at(v,pointer_y),c=bk_col_at(v,pointer_x);
 if(bk_wants_reference()&&!(r==bk.ar&&c==bk.ac&&bk.edit_page==int(bsheet.cur))){
  bk.point_r=r;bk.point_c=c;bk_point_to(r,c,r,c);bk.drag=BD_POINT;return;
 }
 if(bk.editing){
  if(bk.edit_page!=int(bsheet.cur)){bk_commit();return;}           // finish the formula on its own page
  if(r==bk.ar&&c==bk.ac){bk.caret_mode=true;bk.field.end();return;}
  if(!bk_commit())return;
 }
 bk.chart_sel=-1;
 const int clicks=key_shift?1:tu_click_count(bk.grid_click,r*int(book::max_cols)+c);
 if(clicks>=2&&r==bk.ar&&c==bk.ac){bk_begin_edit(true,true);return;}  // double click: edit the cell
 if(key_shift){bk.er=r;bk.ec=c;}else{bk.ar=bk.er=r;bk.ac=bk.ec=c;}
 bk.drag=BD_CELLS;
}
bool book_hover(){
 const int now=tu_control_under_pointer(book_window);
 if(now!=bk.hover_control){bk.hover_control=now;return true;}
 if(bk.menu<0||bk.modal!=BkModal::None)return false;
 const auto& w=windows[book_window];
 for(int i=0;i<bk_menu_count;++i)if(i!=bk.menu&&hit(bk_title_x(w,i),w.y+30,bk_title_w(i),bk_menubar)){bk.menu=i;bk.menu_item=0;return true;}
 int n;const BkItem* it=bk_items(bk.menu,n);const int x=bk_title_x(w,bk.menu),y=w.y+30+bk_menubar;
 if(!hit(x,y,bk_drop_w,n*bk_item_h+8))return false;
 const int i=(pointer_y-y-4)/bk_item_h;
 if(i>=0&&i<n&&i!=bk.menu_item&&bk_enabled(it[i].cmd)){bk.menu_item=i;return true;}
 return false;
}
void book_wheel(int ticks){
 auto& w=windows[book_window];
 if(focus!=book_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=book_window)return;
 if(bk.modal==BkModal::Open||bk.modal==BkModal::Save||bk.modal==BkModal::Export){
  bk.list_top-=3*ticks;if(bk.list_top<0)bk.list_top=0;const TuDlg d=bk_dlg_geometry(w);const int limit=int(bk.rows)>d.rows?int(bk.rows)-d.rows:0;if(bk.list_top>limit)bk.list_top=limit;dirty=true;return;
 }
 if(bk.modal==BkModal::Function){bk_functions_wheel(ticks);dirty=true;return;}
 if(bk.modal!=BkModal::None||bk.menu>=0)return;
 bk.top-=3*ticks;if(bk.top<0)bk.top=0;if(bk.top>int(book::max_rows)-1)bk.top=int(book::max_rows)-1;dirty=true;
}
void book_blur(){if(bk.menu>=0||bk.palette||bk.font_open||bk.size_open){bk.menu=-1;bk.palette=0;bk.font_open=bk.size_open=false;dirty=true;}if(bk.drag!=BD_NONE){book_mouse(false);}}

#ifdef PRINTDOC_AVAILABLE
// Bookkeeper: the current page of the workbook, as it looks on screen.
struct BkPrintSource{
 uint32_t nr=0,nc=0;
 uint32_t rows(){return nr;}
 uint32_t cols(){return nc;}
 uint32_t width(uint32_t c){return bsheet.width[c];}
 uint32_t height(uint32_t r){return uint32_t(bk_rh(int(r)));}
 bool has_text(uint32_t r,uint32_t c){return bk_has_input(int(r),int(c));}
 bool cell(uint32_t r,uint32_t c,printdoc::SheetCell& x){
  const book::Fmt f=bsheet.fmt_at(r,c);
  x.fill=f.bg?bk_fill_colors[f.bg]:0xffffff;x.ink=bk_text_colors[f.fg];x.style=bk_style(f);
  x.align=0;x.number=false;x.len=0;x.text[0]=0;
  const book::Cell* cell=bsheet.at(r,c);
  if(!cell||!cell->in_len)return false;
  char* s=x.text;uint32_t n=bsheet.display(r,c,s);if(n>=sizeof x.text)n=sizeof x.text-1;s[n]=0;
  const tuey::Style st=x.style;const int wcol=bsheet.width[c];
  bk_expand_tabs(st,s,sizeof x.text);   // 0.28.0: tabs inside a cell
  int tw=tu_text_width(st,s);
  // as on screen: a General number that does not fit drops decimals, then shows as ####
  if(cell->val.k==book::VK::Num&&tw>wcol-6&&cell->fmt.num==book::NF_GENERAL){
   for(int dec=9;dec>=0&&tw>wcol-6;--dec){
    uint32_t m=book::format_fixed(cell->val.n,uint8_t(dec),false,s);
    bool point=false;for(uint32_t j=0;j<m;++j)if(s[j]=='.')point=true;
    if(point){while(m&&s[m-1]=='0')--m;if(m&&s[m-1]=='.')--m;s[m]=0;}
    if(m==2&&s[0]=='-'&&s[1]=='0'){s[0]='0';s[1]=0;}
    tw=tu_text_width(st,s);
   }
  }
  if(cell->val.k==book::VK::Num&&tw>wcol-6){
   const int hw=tu_text_width(st,"#");int k=hw>0?(wcol-6)/hw:0;if(k<1)k=1;if(k>40)k=40;
   for(int j=0;j<k;++j)s[j]='#';s[k]=0;
  }
  const uint8_t a=bk_align_of(*cell);
  x.align=a==book::AL_RIGHT?2:a==book::AL_CENTER?1:0;
  x.number=cell->val.k==book::VK::Num;
  x.len=uint32_t(jfs::length(s));
  return true;
 }
};
BkPrintSource bk_print_source;
#endif
#endif
#ifndef BK_PROGRAM   // 0.66.19: the rest is for the kernel (desktop icon, Ruth); the Bookkeeper program leaves it out
// ---- the desktop icon and launching ------------------------------------------------------------------------
void bookkeeper_open(const char* path);   // below: the Bookkeeper program, else this one
bool bk_icon_selected=false;
TuClick bk_icon_click{};
TuRect book_desktop_icon_rect(){return {width-104,112,88,88};}
void book_paint_desktop_icon(){
 const TuRect r=book_desktop_icon_rect(),saved=tu_clip;tu_clip={0,0,width,height-panel};
 if(bk_icon_selected){
  for(int yy=r.y;yy<r.y+r.h;++yy)for(int xx=r.x;xx<r.x+r.w;++xx)tu_mix(xx,yy,0x3d8fd1,52);
  box(r.x+1,r.y,r.w-2,1,0x7fb0d3);box(r.x+1,r.y+r.h-1,r.w-2,1,0x7fb0d3);box(r.x,r.y+1,1,r.h-2,0x7fb0d3);box(r.x+r.w-1,r.y+1,1,r.h-2,0x7fb0d3);
 }
 tu_rgba(r.x+(r.w-48)/2,r.y+8,book_icon_48,48);
 const tuey::Style st=tuey::with_size(tuey::default_style|tuey::st_bold,2);
 tu_text(r.x+(r.w-tu_text_width(st,"Bookkeeper"))/2,r.y+74,st,"Bookkeeper",bk_icon_selected?0x0f3f5c:0x1b2733);
 tu_clip=saved;
}
#ifdef MOKI_USERLAND
void bookkeeper_open(const char* path);
void book_launch(){bookkeeper_open(nullptr);}
#else
void book_launch(){
 menu=false;auto& w=windows[book_window];
 if(!w.open){bk_reset();w.open=true;log("BOOK: opened\n");}
 focus_window(book_window);dirty=true;
}
#endif
#ifndef MOKI_USERLAND   // 0.66.65: the old built-in Bookkeeper is not in the kernel any more (the program and host tests still build it)
// ---- Ruth's hands in Bookkeeper (0.28.7) -----------------------------------------------------
// "Is Bookkeeper the one she should work in?" Yes when it is open and the command only makes sense in a
// sheet, or when Wordsmith isn't open, or when Bookkeeper is the nearer to the front of the two.
bool book_ruth_wanted(bool sheet_only){
 if(!windows[book_window].open)return false;
 if(sheet_only||!windows[tuey_window].open)return true;
 int zb=-1,zt=-1;for(int i=0;i<window_count;++i){if(order[i]==book_window)zb=i;if(order[i]==tuey_window)zt=i;}
 return zb>zt;
}
void bk_cell_name(int r,int c,char* out){
 unsigned n=0;if(c>=26)out[n++]=char('A'+c/26-1);out[n++]=char('A'+c%26);
 char d[16];decimal(uint64_t(r+1),d);for(unsigned i=0;d[i];++i)out[n++]=d[i];out[n]=0;
}
// Does what Ruth heard (a ruth::EditCmd) to the sheet. n: how many; a: what to find; b: what to put instead.
// Writes what she should say into reply. Returns false when the command isn't one for a sheet.
// Words for where something happened: "B7", "B2 to C5", "column B", "row 3", "columns A to C".
void bk_ruth_where(int r1,int c1,int r2,int c2,char* out,unsigned cap){
 const int maxr=int(book::max_rows),maxc=int(book::max_cols);
 if(r1==0&&r2==maxr-1&&!(c1==0&&c2==maxc-1)){bk_col_name(c1,c2,out,cap);return;}
 if(c1==0&&c2==maxc-1&&!(r1==0&&r2==maxr-1)){
  char d[16];copystr(out,r1==r2?"row ":"rows ",cap);decimal(uint64_t(r1+1),d);tu_cat(out,cap,d);
  if(r1!=r2){tu_cat(out,cap," to ");decimal(uint64_t(r2+1),d);tu_cat(out,cap,d);}return;}
 char a[16],b[16];book::cell_name(uint32_t(r1),uint32_t(c1),a);
 if(r1==r2&&c1==c2){copystr(out,a,cap);return;}
 book::cell_name(uint32_t(r2),uint32_t(c2),b);copystr(out,a,cap);tu_cat(out,cap," to ");tu_cat(out,cap,b);
}
void bk_ruth_select(const ruth::Intent& in){
 if(!in.has_range)return;
 bk.ar=in.r1;bk.ac=in.c1;bk.er=in.r2;bk.ec=in.c2;bk.chart_sel=-1;bk.marquee=false;bk_reveal(bk.ar,bk.ac);dirty=true;
}
// A number to add up: a total already added up (=SUM(...)) is not counted again.
bool bk_is_num(int r,int c){
 const book::Cell* x=bsheet.at(uint32_t(r),uint32_t(c));
 if(!x||x->val.k!=book::VK::Num)return false;
 return !(x->in_len>=5&&x->in[0]=='='&&(x->in[1]=='S'||x->in[1]=='s')&&(x->in[2]=='U'||x->in[2]=='u')&&(x->in[3]=='M'||x->in[3]=='m')&&x->in[4]=='(');
}
// Add up the numbers: puts =SUM(...) in an empty cell under (or beside) them and says what it came to.
void bk_ruth_total(const ruth::Intent& in,char* reply,unsigned cap){
 const int maxr=int(book::max_rows),maxc=int(book::max_cols);
 bsheet.recalc();
 struct Job{int r1,c1,r2,c2,tr,tc;};Job jobs[book::max_cols];unsigned nj=0;
 int r1,c1,r2,c2;
 if(in.has_range){r1=in.r1;c1=in.c1;r2=in.r2;c2=in.c2;}
 else if(bk_multi()){r1=bk_r1();c1=bk_c1();r2=bk_r2();c2=bk_c2();}
 else{r1=r2=bk.ar;c1=c2=bk.ac;}
 const bool single=r1==r2&&c1==c2;
 if(single){
  // the number you are on, or the numbers just above or to the left of an empty cell
  if(bk_is_num(r1,c1)){
   int a=r1,b=r1;while(a>0&&bk_is_num(a-1,c1))--a;while(b+1<maxr&&bk_is_num(b+1,c1))++b;
   jobs[nj++]={a,c1,b,c1,b+1,c1};
  }else if(r1>0&&bk_is_num(r1-1,c1)){int a=r1-1;while(a>0&&bk_is_num(a-1,c1))--a;jobs[nj++]={a,c1,r1-1,c1,r1,c1};}
  else if(c1>0&&bk_is_num(r1,c1-1)){int a=c1-1;while(a>0&&bk_is_num(r1,a-1))--a;jobs[nj++]={r1,a,r1,c1-1,r1,c1};}
 }else if(r1==r2){
  jobs[nj++]={r1,c1,r1,c2,r1,c2+1};
 }else{
  const bool whole=r1==0&&r2==maxr-1;
  for(int c=c1;c<=c2;++c){
   int a=r1,b=r2;
   if(whole){a=-1;for(int r=0;r<maxr;++r){if(bk_is_num(r,c)){if(a<0)a=r;b=r;}else if(a>=0)break;}if(a<0)continue;}
   else{int lr,lc;bsheet.extent(lr,lc);if(b>lr)b=lr;bool any=false;for(int r=a;r<=b;++r)if(bk_is_num(r,c))any=true;if(!any)continue;}
   jobs[nj++]={a,c,b,c,b+1,c};
  }
 }
 if(!nj){copystr(reply,single?"I don't see numbers there to add up. Tell me the cells, for example \"total B2 to B5\".":"I don't see any numbers there to add up.",cap);return;}
 bsheet.begin();
 unsigned done=0,blocked=0,off=0;int fr=-1,fc=-1;char first[96]{};char blockedcell[16]{};
 for(unsigned i=0;i<nj;++i){
  const Job& j=jobs[i];
  if(j.tr>=maxr||j.tc>=maxc){++off;continue;}
  const book::Cell* x=bsheet.at(uint32_t(j.tr),uint32_t(j.tc));
  if(x&&x->in_len){if(!blocked)book::cell_name(uint32_t(j.tr),uint32_t(j.tc),blockedcell);++blocked;continue;}
  char f[64],a[16],b[16];book::cell_name(uint32_t(j.r1),uint32_t(j.c1),a);book::cell_name(uint32_t(j.r2),uint32_t(j.c2),b);
  copystr(f,"=SUM(",sizeof f);tu_cat(f,sizeof f,a);tu_cat(f,sizeof f,":");tu_cat(f,sizeof f,b);tu_cat(f,sizeof f,")");
  bsheet.put_typed(uint32_t(j.tr),uint32_t(j.tc),f,uint32_t(jfs::length(f)));
  if(!done){fr=j.tr;fc=j.tc;copystr(first,f,sizeof first);}
  ++done;
 }
 bsheet.end();bsheet.recalc();
 if(!done){
  char m[200];copystr(m,blocked?blockedcell:"That spot",sizeof m);
  tu_cat(m,sizeof m,off&&!blocked?" is off the end of the sheet.":" already has something in it, so I left it alone. Clear it or tell me another place.");copystr(reply,m,cap);return;
 }
 bk.ar=bk.er=fr;bk.ac=bk.ec=fc;bk.chart_sel=-1;bk_reveal(fr,fc);dirty=true;
 char m[300],nm[16],v[64];book::cell_name(uint32_t(fr),uint32_t(fc),nm);
 if(done==1){
  const uint32_t l=bsheet.display(uint32_t(fr),uint32_t(fc),v);v[l<63?l:63]=0;
  copystr(m,"Put ",sizeof m);tu_cat(m,sizeof m,first);tu_cat(m,sizeof m," in ");tu_cat(m,sizeof m,nm);tu_cat(m,sizeof m,". It comes to ");tu_cat(m,sizeof m,v);tu_cat(m,sizeof m,".");
 }else{char d[16];decimal(done,d);copystr(m,"Added up ",sizeof m);tu_cat(m,sizeof m,d);tu_cat(m,sizeof m," columns; the first total is in ");tu_cat(m,sizeof m,nm);tu_cat(m,sizeof m,".");}
 if(blocked||off)tu_cat(m,sizeof m," Some spots were taken or off the sheet, so I skipped them.");
 copystr(reply,m,cap);
}
bool book_ruth(const ruth::Intent& in,char* reply,unsigned cap){
 using namespace ruth;
 const int cmd=in.edit,n=int(in.number);const char* a=in.text;const char* b=in.name;
 reply[0]=0;
 if(!windows[book_window].open){copystr(reply,"Bookkeeper isn't open.",cap);return true;}
 if(bk.modal!=BkModal::None){copystr(reply,"Bookkeeper has a box open. Finish with it first.",cap);return true;}
 const unsigned count=n>0&&n<1000?unsigned(n):1;
 const int maxr=int(book::max_rows),maxc=int(book::max_cols);
 auto say=[&](const char* t){copystr(reply,t,cap);};
 auto note=[&]{copystr(reply,bk.note[0]?bk.note:"Done.",cap);};
 if(bk.editing&&!bk_commit()){say("There's a problem with the cell you're typing in. Fix it or press Escape first.");return true;}
 switch(cmd){
  case E_UNDO:case E_REDO:{
   unsigned done=0;
   for(unsigned i=0;i<count;++i){
    const bool ok=cmd==E_UNDO?bsheet.can_undo():bsheet.can_redo();if(!ok)break;
    bk_command(cmd==E_UNDO?BC_UNDO:BC_REDO);++done;}
   char m[100],d[16];
   if(!done)say(cmd==E_UNDO?"There's nothing to undo.":"There's nothing to redo.");
   else if(done==1)say(cmd==E_UNDO?"Undone.":"Done again.");
   else{copystr(m,cmd==E_UNDO?"Undid ":"Redid ",sizeof m);decimal(done,d);tu_cat(m,sizeof m,d);tu_cat(m,sizeof m," changes.");say(m);}
   return true;}
  case E_FIND:{
   bf.find.set(a);bf.open=true;bf.focus=0;bk_reveal(bk.ar,bk.ac);
   char m[300];
   if(bk_find_step(true)){char nm[16];bk_cell_name(bk.ar,bk.ac,nm);copystr(m,"Found \"",sizeof m);tu_cat(m,sizeof m,a);tu_cat(m,sizeof m,"\" in ");tu_cat(m,sizeof m,nm);tu_cat(m,sizeof m,". Say \"find next\" for the next one.");}
   else{copystr(m,"I couldn't find \"",sizeof m);tu_cat(m,sizeof m,a);tu_cat(m,sizeof m,"\" in the sheet.");}
   say(m);return true;}
  case E_FIND_NEXT:case E_FIND_PREV:{
   if(!bf.find.len){say("Tell me what to look for first, for example: \"find Smith in the sheet\".");return true;}
   if(bk_find_step(cmd==E_FIND_NEXT)){char nm[16],m[100];bk_cell_name(bk.ar,bk.ac,nm);copystr(m,"Here, in ",sizeof m);tu_cat(m,sizeof m,nm);tu_cat(m,sizeof m,".");say(m);}
   else say("I couldn't find any more.");
   return true;}
  case E_REPLACE:case E_REPLACE_ALL:{
   bf.find.set(a);bf.repl.set(b);bf.open=true;bf.replace_row=true;bf.focus=0;bk_reveal(bk.ar,bk.ac);
   bk.note[0]=0;
   if(cmd==E_REPLACE_ALL)bk_replace_all();else bk_replace_one();
   char m[300];copystr(m,bk.note[0]?bk.note:"Done.",sizeof m);
   if(cmd==E_REPLACE&&bk.note[0]&&m[0]=='N')   // "Not found"
    {copystr(m,"I couldn't find \"",sizeof m);tu_cat(m,sizeof m,a);tu_cat(m,sizeof m,"\" in the sheet.");}
   else if(cmd==E_REPLACE_ALL&&bk.note[0]&&m[0]=='N'&&m[1]=='o'&&m[2]=='t'&&m[3]==' '&&m[4]=='f')
    {copystr(m,"I couldn't find \"",sizeof m);tu_cat(m,sizeof m,a);tu_cat(m,sizeof m,"\".");}
   else if(cmd==E_REPLACE&&m[0]=='R'){tu_cat(m,sizeof m,". Say \"replace all\" with the same words to do the rest, or \"undo\".");}
   say(m);return true;}
  case E_SORT_UP:case E_SORT_DOWN:bk_command(cmd==E_SORT_UP?BC_SORTUP:BC_SORTDOWN);note();return true;
  case E_INS_ROW:case E_DEL_ROW:case E_INS_COL:case E_DEL_COL:{
   const bool rows=cmd==E_INS_ROW||cmd==E_DEL_ROW,ins=cmd==E_INS_ROW||cmd==E_INS_COL;
   const bool whole=rows?(bk.ac==0&&bk.ec==maxc-1&&bk.ar!=bk.er):(bk.ar==0&&bk.er==maxr-1&&bk.ac!=bk.ec);
   if(!(whole&&count==1)){
    if(rows){const int r=bk_r1();int e=r+int(count)-1;if(e>=maxr)e=maxr-1;bk.ar=r;bk.er=e;bk.ac=0;bk.ec=maxc-1;}
    else{const int c=bk_c1();int e=c+int(count)-1;if(e>=maxc)e=maxc-1;bk.ac=c;bk.ec=e;bk.ar=0;bk.er=maxr-1;}
   }
   bk.chart_sel=-1;bk.note[0]=0;
   bk_command(cmd==E_INS_ROW?BC_INSROW:cmd==E_DEL_ROW?BC_DELROW:cmd==E_INS_COL?BC_INSCOL:BC_DELCOL);
   char m[200];copystr(m,bk.note[0]?bk.note:"Done.",sizeof m);
   if(!ins&&m[0]=='D'&&m[1]=='e')tu_cat(m,sizeof m,". Say \"undo\" to put it back.");
   else if(ins&&m[0]=='I')tu_cat(m,sizeof m,".");
   say(m);return true;}
  case E_GOTO:{
   bk_ruth_select(in);char w[64],m[100];bk_ruth_where(bk_r1(),bk_c1(),bk_r2(),bk_c2(),w,sizeof w);
   copystr(m,bk_multi()?"Selected ":"Now at ",sizeof m);tu_cat(m,sizeof m,w);tu_cat(m,sizeof m,".");say(m);return true;}
  case E_PUT:{
   if(!in.has_range)return false;
   const uint32_t l=uint32_t(jfs::length(a));
   if(l>book::max_input){say("That's too long for one cell (255 characters).");return true;}
   if(!bsheet.set_input(uint32_t(in.r1),uint32_t(in.c1),a,l)){say("The sheet is full (16,384 cells).");return true;}
   bsheet.recalc();
   bk.ar=bk.er=in.r1;bk.ac=bk.ec=in.c1;bk.chart_sel=-1;bk_reveal(bk.ar,bk.ac);dirty=true;
   char w[16],m[300],v[300];book::cell_name(uint32_t(in.r1),uint32_t(in.c1),w);
   const uint32_t dl=bsheet.display(uint32_t(in.r1),uint32_t(in.c1),v);v[dl<299?dl:299]=0;
   copystr(m,"Put ",sizeof m);
   if(a[0]=='='){tu_cat(m,sizeof m,a);tu_cat(m,sizeof m," in ");tu_cat(m,sizeof m,w);tu_cat(m,sizeof m,". It comes to ");tu_cat(m,sizeof m,v);tu_cat(m,sizeof m,".");}
   else{tu_cat(m,sizeof m,"\"");tu_cat(m,sizeof m,a);tu_cat(m,sizeof m,"\" in ");tu_cat(m,sizeof m,w);tu_cat(m,sizeof m,".");}
   say(m);return true;}
  case E_CLEAR_CELLS:{
   bk_ruth_select(in);char w[64],m[100];bk_ruth_where(bk_r1(),bk_c1(),bk_r2(),bk_c2(),w,sizeof w);
   bk_command(BC_DELETE);
   copystr(m,"Cleared ",sizeof m);tu_cat(m,sizeof m,bk_multi()||in.has_range?w:"this cell");tu_cat(m,sizeof m,". Say \"undo\" to put it back.");say(m);return true;}
  case E_TOTAL:bk_ruth_total(in,reply,cap);return true;
  case E_READ_CELL:{
   if(!in.has_range)return false;
   bsheet.recalc();bk_ruth_select(in);
   char w[16],v[300],m[500];book::cell_name(uint32_t(in.r1),uint32_t(in.c1),w);
   const book::Cell* x=bsheet.at(uint32_t(in.r1),uint32_t(in.c1));
   copystr(m,w,sizeof m);
   if(!x||!x->in_len){tu_cat(m,sizeof m," is empty.");say(m);return true;}
   const uint32_t dl=bsheet.display(uint32_t(in.r1),uint32_t(in.c1),v);v[dl<299?dl:299]=0;
   if(x->in[0]=='='){tu_cat(m,sizeof m," shows ");tu_cat(m,sizeof m,v);tu_cat(m,sizeof m,"; it is the formula ");char f[260];uint32_t i=0;for(;i<x->in_len&&i<255;++i)f[i]=x->in[i];f[i]=0;tu_cat(m,sizeof m,f);tu_cat(m,sizeof m,".");}
   else{tu_cat(m,sizeof m," holds ");tu_cat(m,sizeof m,v);tu_cat(m,sizeof m,".");}
   say(m);return true;}
  case E_FORMAT:{
   bk_ruth_select(in);
   char w[64],m[160];bk_ruth_where(bk_r1(),bk_c1(),bk_r2(),bk_c2(),w,sizeof w);
   const char* what=in.has_range||bk_multi()?w:"this cell";
   const char* verb="Done.";char tail[48]{};
   switch(in.sub){
    case SF_CURRENCY:bk_command(BC_CURRENCY);verb="currency";break;
    case SF_PERCENT:bk_command(BC_PERCENT);verb="a percentage";break;
    case SF_COMMA:bk_command(BC_COMMA);verb="numbers with commas";break;
    case SF_NUMBER:bk_command(BC_NUMBER);verb="a number";break;
    case SF_GENERAL:bk_command(BC_GENERAL);verb="general";break;
    case SF_MORE_DEC:bk_command(BC_MOREDEC);{copystr(m,"One more decimal for ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);}return true;
    case SF_LESS_DEC:bk_command(BC_LESSDEC);{copystr(m,"One fewer decimal for ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);}return true;
    case SF_LEFT:case SF_CENTER:case SF_RIGHT:{
     const uint8_t al=in.sub==SF_LEFT?book::AL_LEFT:in.sub==SF_CENTER?book::AL_CENTER:book::AL_RIGHT;
     bk_format([&](book::Fmt& f){f.align=al;});
     copystr(m,in.sub==SF_LEFT?"Left-aligned ":in.sub==SF_CENTER?"Centred ":"Right-aligned ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);return true;}
    case SF_WIDER:case SF_NARROWER:case SF_FIT:{
     int c1,c2;bk_width_cols(-1,c1,c2);
     if(in.sub==SF_FIT)bk_autofit(c1,c2);
     else{
      bsheet.begin();
      for(int c=c1;c<=c2;++c){int wd=bsheet.width[c];wd=in.sub==SF_WIDER?wd+(wd/4>16?wd/4:16):wd-(wd/5>12?wd/5:12);if(wd<int(book::min_width))wd=int(book::min_width);if(wd>int(book::max_width))wd=int(book::max_width);bsheet.set_width(uint32_t(c),uint16_t(wd));}
      bsheet.end();
     }
     char cn[40];bk_col_name(c1,c2,cn,sizeof cn);
     copystr(m,in.sub==SF_WIDER?"Made ":in.sub==SF_NARROWER?"Made ":"Fitted ",sizeof m);tu_cat(m,sizeof m,cn);
     tu_cat(m,sizeof m,in.sub==SF_WIDER?" wider.":in.sub==SF_NARROWER?" narrower.":" to its contents.");say(m);dirty=true;return true;}
    case SF_TEXT_COLOR:{const uint8_t c=in.arg;bk_format([&](book::Fmt& f){f.fg=c;});verb="that colour";copystr(tail," (text)",sizeof tail);
     copystr(m,"Changed the text colour of ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);return true;}
    case SF_FILL_COLOR:{const uint8_t c=in.arg;bk_format([&](book::Fmt& f){f.bg=c;});
     copystr(m,c?"Filled ":"Removed the fill from ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);return true;}
    case SF_CLEAR_FMT:bk_command(BC_CLEARFMT);copystr(m,"Cleared the formatting of ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m,".");say(m);return true;
    default:return false;
   }
   (void)tail;
   copystr(m,"Made ",sizeof m);tu_cat(m,sizeof m,what);tu_cat(m,sizeof m," ");tu_cat(m,sizeof m,verb);tu_cat(m,sizeof m,".");say(m);return true;}
  case E_SELECT_ALL:bk_command(BC_ALL);say("Everything is selected.");return true;
  case E_COPY:bk_command(BC_COPY);say("Copied.");return true;
  case E_CUT:bk_command(BC_CUT);say("Cut.");return true;
  case E_PASTE:bk_command(BC_PASTE);say("Pasted.");return true;
  case E_BOLD:bk_command(BC_BOLD);say("Done.");return true;
  case E_ITALIC:bk_command(BC_ITALIC);say("Done.");return true;
  case E_UNDERLINE:bk_command(BC_UNDER);say("Done.");return true;
  case E_BIGGER:bk_command(BC_BIGGER);say("Bigger.");return true;
  case E_SMALLER:bk_command(BC_SMALLER);say("Smaller.");return true;
  case E_TOP:bk.ar=bk.er=bk.ac=bk.ec=0;bk_reveal(0,0);dirty=true;say("At the top.");return true;
  case E_END:{int lr,lc;bsheet.extent(lr,lc);if(lr<0){lr=0;lc=0;}bk.ar=bk.er=lr;bk.ac=bk.ec=lc;bk_reveal(lr,lc);dirty=true;say("At the end of the sheet.");return true;}
  default:break;
 }
 return false;
}
#else
bool book_ruth_wanted(bool){return false;}
[[maybe_unused]] bool book_ruth(const ruth::Intent&,char*,unsigned){return false;}
#endif
bool book_desktop_press(){
 const TuRect r=book_desktop_icon_rect();
 if(hit(r.x,r.y,r.w,r.h)){
  const int clicks=tu_click_count(bk_icon_click,2);bk_icon_selected=true;
  if(clicks>=2){bk_icon_click.count=0;log("BOOK: desktop icon\n");bookkeeper_open(nullptr);}
  return true;
 }
 bk_icon_click.count=0;
 if(bk_icon_selected){bk_icon_selected=false;return true;}
 return false;
}
#ifdef MOKI_USERLAND
void book_request_close(){auto& w=windows[book_window];w.open=false;w.hidden=false;focus_visible_window();dirty=true;}
void book_open_file(const char* full_path){bookkeeper_open(full_path);}
#else
void book_request_close(){if(bk.editing)bk_commit();bk_guard(BkAct::Close);}
void book_open_file(const char* full_path){book_launch();bk_guard(BkAct::OpenPath,full_path);}
#endif
// 0.66.21: what people click (icon, Start menu, taskbar, a sheet in Files) opens the Bookkeeper PROGRAM; if it cannot start, this built-in one opens.
// Ruth still works in the built-in one (book_launch, book_open_file) until she is moved over.
#ifdef MOKI_USERLAND
bool bkp_launch(const char* path);
void bookkeeper_open(const char* path){
 if(bkp_launch(path))return;
 show_dialog("Bookkeeper","The Bookkeeper program did not load. In the Console type APP INSTALL, then restart.");
}
#else
void bookkeeper_open(const char* path){if(path&&path[0])book_open_file(path);else book_launch();}   // the tests have no Bookkeeper program
#endif
#ifdef MOKI_USERLAND
// The window ids of the old built-in Bookkeeper are never opened; the desktop still calls these.
const char* bk_title_text(){return "Bookkeeper";}
void paint_book_frame(const Window&){}
void paint_book(const Window&){}
void book_click(const Window&){}
void book_key(char){}
bool book_hover(){return false;}
void book_wheel(int){}
void book_blur(){}
void book_mouse(bool){}
bool book_mouse_active(){return false;}
bool bk_is_sheet_name(const char* n){
 const uint32_t l=uint32_t(jfs::length(n));
 auto ext=[&](const char* e){return l>4&&n[l-4]=='.'&&tuey::upper(n[l-3])==e[0]&&tuey::upper(n[l-2])==e[1]&&tuey::upper(n[l-1])==e[2];};
 return ext("BKS")||ext("CSV");
}
#endif
#endif
