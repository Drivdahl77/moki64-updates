// TUEY 64 editing core. Pure logic: no allocation, no libc, no kernel calls.
// The same header is compiled into the kernel and into the host unit tests
// (tests/tuey.cpp), so every rule here is exercised without booting MOKI64.
//
// Phase 2 (rich text): every character carries a 16-bit style (font family,
// point size, bold, italic, underline) in `attr`, kept in step with `text` by
// every edit, undo step and copy. Layout measures text through a `Metrics`
// object, so the same wrapping code serves real proportional fonts in the
// kernel and the one-unit-per-character model the older tests use.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace tuey {

constexpr uint32_t max_doc=262144;          // 256 KiB of document text
constexpr uint32_t max_lines=max_doc+2;     // worst case: every byte is a newline
constexpr uint32_t undo_slots=1024;         // undo groups kept
constexpr uint32_t undo_bytes=max_doc;      // saved text; one edit always fits
constexpr uint32_t max_clip=131072;         // clipboard size (128 KiB)
constexpr uint32_t tab_width=4;
constexpr uint32_t lines_per_page=40;       // page estimate in the one-unit model
constexpr uint32_t none=0xffffffffu;

// ---- character styles ---------------------------------------------------------
// bits 0-2 size index, bits 3-4 family (low part), bit 5 bold, bit 6 italic,
// bit 7 underline, bits 8-9 family (high part). The low byte has exactly the
// meaning it had in 0.14.0, so 0.14.0 styles are valid unchanged.
using Style=uint16_t;
constexpr Style st_size=0x07,st_family=0x0318,st_bold=0x20,st_italic=0x40,st_underline=0x80,st_all=0x03ff;
constexpr uint32_t size_count=8,family_count=11;
constexpr uint8_t point_sizes[size_count]={8,10,11,12,14,18,24,36};
constexpr Style default_style=3;            // DejaVu Sans, 12 pt, no emphasis
constexpr uint8_t family_sans=0,family_serif=1,family_mono=2;
// Family numbers are stored in documents: only ever add names to the end.
constexpr const char* family_names[family_count]={"DejaVu Sans","DejaVu Serif","DejaVu Mono",
 "Liberation Sans","Liberation Serif","Carlito","Caladea","Inter","Fira Sans","Crimson Text","Pagella"};
inline uint8_t size_index(Style st){return uint8_t(st&st_size);}
inline uint8_t family_of(Style st){const uint32_t f=((st>>3)&3u)|((st>>6)&12u);return f<family_count?uint8_t(f):0;}
inline Style with_family(Style st,uint8_t f){f=uint8_t(f%family_count);return Style((st&~st_family)|((f&3u)<<3)|((f&12u)<<6));}
inline Style with_size(Style st,uint8_t s){return Style((st&~st_size)|(s<size_count?s:size_count-1));}
// Unknown family numbers read as DejaVu Sans; bits above bit 9 are dropped.
inline Style normal_style(Style st){return with_family(Style(st&st_all),family_of(st));}
inline const char* family_name(uint8_t f){return f<family_count?family_names[f]:family_names[0];}

// How wide characters are and how tall lines are. The default (no functions)
// is the Phase 1 model: every character one unit wide, every line one unit tall.
struct Metrics{
 const void* ctx=nullptr;
 uint32_t (*advance)(const void*,Style style,uint8_t c)=nullptr;
 uint32_t (*ascent)(const void*,Style style)=nullptr;
 uint32_t (*descent)(const void*,Style style)=nullptr;
 uint32_t tab=tab_width;                    // distance between tab stops (x units)
 uint32_t page=lines_per_page;              // page height (y units), for the status bar
 uint32_t adv(Style st,uint8_t c)const{return advance?advance(ctx,st,c):1;}
 uint32_t asc(Style st)const{return ascent?ascent(ctx,st):1;}
 uint32_t desc(Style st)const{return descent?descent(ctx,st):0;}
 // Width of character c starting at x (measured from the start of its line).
 uint32_t step(uint32_t x,Style st,uint8_t c)const{
  if(c=='\t'){const uint32_t t=tab?tab:1;return t-x%t;}
  return adv(st,c);
 }
};

template<class T> inline void move_items(T* to,const T* from,uint32_t n){
 if(to==from||!n)return;
 if(to<from){for(uint32_t i=0;i<n;++i)to[i]=from[i];}
 else{for(uint32_t i=n;i>0;--i)to[i-1]=from[i-1];}
}
inline void move_bytes(uint8_t* to,const uint8_t* from,uint32_t n){move_items(to,from,n);}
inline uint32_t cell_width(uint32_t col,uint8_t c){return c=='\t'?tab_width-col%tab_width:1;}
inline bool is_word(uint8_t c){return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||c>=128;}

enum class Kind:uint8_t{Other,Type,Backspace,Delete};
// One undo step: at `pos`, `ins` bytes now stand where `del` saved bytes were.
// A formatting change is a step with ins==del over the same text. A tab step
// changes only the tab stops; the previous ones are kept in undo_tabset.
struct Undo{uint32_t pos,ins,del,off;bool format,tabs;};

// ---- tab stops ------------------------------------------------------------------
// One set of tab stops for the whole document (per-paragraph tabs come with
// paragraph formatting). Positions are in the x units of the layout (1/64
// pixel in the kernel), measured from the left edge of the text. A tab moves
// to the first stop to its right: a left stop starts the following text there,
// a right stop ends it there, a center stop centres it there. "The following
// text" runs to the next tab or the end of the paragraph. Past the last stop
// the default stops (every Metrics::tab) apply, as left stops.
enum : uint8_t {tab_left=0,tab_center=1,tab_right=2,tab_kinds=3};
constexpr uint32_t max_tabs=32;
struct TabStop{uint32_t pos;uint8_t kind;};
struct TabSet{
 uint32_t count;TabStop stop[max_tabs];
 bool same(const TabSet& o)const{
  if(count!=o.count)return false;
  for(uint32_t i=0;i<count;++i)if(stop[i].pos!=o.stop[i].pos||stop[i].kind!=o.stop[i].kind)return false;
  return true;
 }
 // Index of the stop exactly at pos, or -1.
 int find(uint32_t pos)const{for(uint32_t i=0;i<count;++i)if(stop[i].pos==pos)return int(i);return -1;}
 // Add (or retype) a stop, keeping them in order. False when full.
 bool add(uint32_t pos,uint8_t kind){
  if(kind>=tab_kinds)kind=tab_left;
  const int at=find(pos);
  if(at>=0){stop[at].kind=kind;return true;}
  if(count>=max_tabs)return false;
  uint32_t i=count;
  while(i>0&&stop[i-1].pos>pos){stop[i]=stop[i-1];--i;}
  stop[i]={pos,kind};++count;return true;
 }
 void remove(uint32_t i){if(i>=count)return;for(;i+1<count;++i)stop[i]=stop[i+1];--count;}
 // True when the stops are in strictly increasing order with known kinds.
 bool valid()const{
  if(count>max_tabs)return false;
  for(uint32_t i=0;i<count;++i){if(stop[i].kind>=tab_kinds)return false;if(i&&stop[i].pos<=stop[i-1].pos)return false;}
  return true;
 }
};

struct Doc{
 uint8_t text[max_doc];Style attr[max_doc];uint32_t len;
 uint32_t cursor,anchor,goal;               // selection = [min,max) of cursor/anchor
 Style typing;                              // style given to the next typed character
 bool modified;uint32_t version;            // version changes on every text change
 uint8_t undo_text[undo_bytes];Style undo_attr[undo_bytes];Undo undo[undo_slots];TabSet undo_tabset[undo_slots];
 TabSet tabs;                               // the document's tab stops
 uint32_t undo_count,undo_used;Kind last;bool fresh;
 // Redo: steps taken back by undo_step, newest on top. Same record layout as Undo, but
 // `off` points into redo_text, which holds the `ins` bytes the original edit put there.
 uint8_t redo_text[undo_bytes];Style redo_attr[undo_bytes];Undo redo[undo_slots];TabSet redo_tabset[undo_slots];
 uint32_t redo_count,redo_used;
 Metrics metrics;
 uint32_t line_start[max_lines];uint32_t line_y[max_lines];uint16_t line_asc[max_lines],line_desc[max_lines];
 uint32_t lines,layout_cols,height;bool layout_valid;

 // ---- lifecycle ---------------------------------------------------------
 void clear(){
  len=0;cursor=anchor=0;goal=none;modified=false;++version;typing=default_style;
  undo_count=undo_used=0;redo_count=redo_used=0;last=Kind::Other;fresh=true;layout_valid=false;tabs.count=0;
 }
 // Replace the whole document with plain text `src` (CRLF and lone CR become LF).
 bool adopt(const uint8_t* src,uint32_t n){
  if(n>max_doc)return false;
  uint32_t o=0;
  for(uint32_t i=0;i<n;++i){
   uint8_t c=src[i];
   if(c=='\r'){text[o++]='\n';if(i+1<n&&src[i+1]=='\n')++i;}
   else text[o++]=c;
  }
  clear();len=o;for(uint32_t i=0;i<len;++i)attr[i]=default_style;
  sync_typing();return true;
 }
 // Replace the whole document with styled text (no line-ending conversion).
 bool adopt_rich(const uint8_t* src,const Style* styles,uint32_t n,const TabSet* stops=nullptr){
  if(n>max_doc||(stops&&!stops->valid()))return false;
  clear();len=n;if(stops)tabs=*stops;
  for(uint32_t i=0;i<n;++i){text[i]=src[i];attr[i]=normal_style(styles[i]);}
  sync_typing();return true;
 }
 void set_metrics(const Metrics& m){metrics=m;layout_valid=false;}
 // True when every character has the default style and there are no tab stops
 // (saved as plain text).
 bool plain()const{if(tabs.count)return false;for(uint32_t i=0;i<len;++i)if(attr[i]!=default_style)return false;return true;}

 // ---- selection ---------------------------------------------------------
 bool has_selection()const{return cursor!=anchor;}
 uint32_t lo()const{return cursor<anchor?cursor:anchor;}
 uint32_t hi()const{return cursor<anchor?anchor:cursor;}
 void select_all(){anchor=0;cursor=len;goal=none;fresh=true;sync_typing();}
 // Returns the number of bytes copied, or `none` if it does not fit in cap.
 uint32_t copy_selection(uint8_t* out,uint32_t cap,Style* out_attr=nullptr)const{
  uint32_t n=hi()-lo();if(n>cap)return none;
  for(uint32_t i=0;i<n;++i){out[i]=text[lo()+i];if(out_attr)out_attr[i]=attr[lo()+i];}
  return n;
 }
 // Style a caret at p picks up: the character before it on the same line,
 // otherwise the character after it (start of a line or of the document).
 Style style_near(uint32_t p)const{
  if(p>len)p=len;
  if(p>0&&text[p-1]!='\n')return attr[p-1];
  if(p<len)return attr[p];
  if(p>0)return attr[p-1];
  return typing;
 }
 // The style the toolbar shows and the next keystroke uses.
 void sync_typing(){typing=has_selection()?attr[lo()]:style_near(cursor);}

 // ---- low-level edit with undo -------------------------------------------
 // ins_attr may be null: the inserted text then takes style `fill`.
 void raw_replace(uint32_t pos,uint32_t del,const uint8_t* src,const Style* src_attr,uint32_t n,Style fill){
  move_bytes(text+pos+n,text+pos+del,len-pos-del);
  move_items(attr+pos+n,attr+pos+del,len-pos-del);
  for(uint32_t i=0;i<n;++i){text[pos+i]=src[i];attr[pos+i]=src_attr?src_attr[i]:fill;}
  len=len-del+n;++version;layout_valid=false;modified=true;
 }
 // Make room for one more undo record needing `need` saved bytes.
 void make_room(uint32_t need){
  if(undo_count<undo_slots&&undo_used+need<=undo_bytes)return;
  uint32_t k=0;
  for(;k<undo_count;++k){
   const uint32_t base=undo[k].off;
   if(undo_count-k<undo_slots&&undo_used-base+need<=undo_bytes)break;
  }
  const uint32_t base=k<undo_count?undo[k].off:undo_used;
  move_bytes(undo_text,undo_text+base,undo_used-base);
  move_items(undo_attr,undo_attr+base,undo_used-base);
  for(uint32_t i=k;i<undo_count;++i){undo[i-k]=undo[i];undo[i-k].off-=base;undo_tabset[i-k]=undo_tabset[i];}
  undo_count-=k;undo_used-=base;
 }
 void save_undo(uint32_t at,uint32_t pos,uint32_t n){
  for(uint32_t i=0;i<n;++i){undo_text[at+i]=text[pos+i];undo_attr[at+i]=attr[pos+i];}
 }
 // Replace text[pos,pos+del) with ins[0,n). Records undo; merges runs of
 // typing, Backspace and Delete into one step. Inserted text takes the styles
 // in ins_attr, or the typing style when ins_attr is null.
 bool edit(uint32_t pos,uint32_t del,const uint8_t* ins,uint32_t n,Kind kind,const Style* ins_attr=nullptr){
  if(pos>len||del>len-pos||n>max_doc-(len-del))return false;
  if(!del&&!n)return true;
  if(del==n){                                  // identical text and styles change nothing
   bool same=true;
   for(uint32_t i=0;same&&i<n;++i)same=text[pos+i]==ins[i]&&attr[pos+i]==(ins_attr?ins_attr[i]:typing);
   if(same)return true;
  }
  redo_count=redo_used=0;                      // a new edit ends the redo history
  bool merged=false;
  if(!fresh&&undo_count&&kind!=Kind::Other&&kind==last){
   Undo& r=undo[undo_count-1];
   if(kind==Kind::Type&&!del&&pos==r.pos+r.ins){r.ins+=n;merged=true;}
   else if(kind==Kind::Backspace&&!r.ins&&!n&&pos+del==r.pos&&undo_used+del<=undo_bytes){
    move_bytes(undo_text+r.off+del,undo_text+r.off,r.del);
    move_items(undo_attr+r.off+del,undo_attr+r.off,r.del);
    save_undo(r.off,pos,del);
    r.pos=pos;r.del+=del;undo_used+=del;merged=true;
   }else if(kind==Kind::Delete&&!r.ins&&!n&&pos==r.pos&&undo_used+del<=undo_bytes){
    save_undo(r.off+r.del,pos,del);
    r.del+=del;undo_used+=del;merged=true;
   }
  }
  if(!merged){
   make_room(del);
   undo[undo_count++]={pos,n,del,undo_used,false,false};
   save_undo(undo_used,pos,del);
   undo_used+=del;
  }
  raw_replace(pos,del,ins,ins_attr,n,typing);
  last=kind;fresh=false;return true;
 }
 bool can_undo()const{return undo_count>0;}
 bool can_redo()const{return redo_count>0;}
 // Room for one more redo record holding n bytes. If the redo stack is full it is
 // emptied (older redo steps could not be applied without the newest one).
 void redo_room(uint32_t n){
  if(redo_count<undo_slots&&redo_used+n<=undo_bytes)return;
  redo_count=redo_used=0;
 }
 bool undo_step(){
  if(!undo_count)return false;
  const Undo r=undo[undo_count-1];
  if(r.tabs){                                // a tab step: put the old stops back
   redo_room(0);
   redo_tabset[redo_count]=tabs;redo[redo_count++]={0,0,0,redo_used,false,true};
   --undo_count;tabs=undo_tabset[undo_count];
   ++version;layout_valid=false;modified=true;fresh=true;last=Kind::Other;
   return true;
  }
  if(len-r.ins+r.del>max_doc)return false;
  redo_room(r.ins);                          // keep what is about to be removed, for redo
  for(uint32_t i=0;i<r.ins;++i){redo_text[redo_used+i]=text[r.pos+i];redo_attr[redo_used+i]=attr[r.pos+i];}
  redo[redo_count++]={r.pos,r.ins,r.del,redo_used,r.format,false};redo_used+=r.ins;
  --undo_count;
  raw_replace(r.pos,r.ins,undo_text+r.off,undo_attr+r.off,r.del,default_style);
  undo_used=r.off;goal=none;fresh=true;last=Kind::Other;
  // A formatting step gives back its selection; a text step leaves the caret after it.
  if(r.format){anchor=r.pos;cursor=r.pos+r.del;}else cursor=anchor=r.pos+r.del;
  sync_typing();
  return true;
 }
 // Apply again the step most recently taken back by undo_step.
 bool redo_step(){
  if(!redo_count)return false;
  const Undo r=redo[redo_count-1];
  if(r.tabs){
   make_room(0);
   undo_tabset[undo_count]=tabs;undo[undo_count++]={0,0,0,undo_used,false,true};
   tabs=redo_tabset[redo_count-1];--redo_count;
   ++version;layout_valid=false;modified=true;fresh=true;last=Kind::Other;
   return true;
  }
  if(len-r.del+r.ins>max_doc)return false;
  make_room(r.del);
  undo[undo_count++]={r.pos,r.ins,r.del,undo_used,r.format,false};
  save_undo(undo_used,r.pos,r.del);undo_used+=r.del;
  raw_replace(r.pos,r.del,redo_text+r.off,redo_attr+r.off,r.ins,default_style);
  redo_used=r.off;--redo_count;
  goal=none;fresh=true;last=Kind::Other;
  if(r.format){anchor=r.pos;cursor=r.pos+r.ins;}else cursor=anchor=r.pos+r.ins;
  sync_typing();
  return true;
 }

 // ---- editing commands (act on the selection and cursor) -----------------
 bool insert(const uint8_t* s,uint32_t n,Kind kind,const Style* styles=nullptr){
  const uint32_t pos=has_selection()?lo():cursor,del=has_selection()?hi()-lo():0;
  if(!edit(pos,del,s,n,kind,styles))return false;
  cursor=anchor=pos+n;goal=none;return true;
 }
 bool type(uint8_t c){return insert(&c,1,Kind::Type);}
 bool delete_selection(){
  if(!has_selection())return false;
  const uint32_t pos=lo(),del=hi()-lo();
  if(!edit(pos,del,nullptr,0,Kind::Other))return false;
  cursor=anchor=pos;goal=none;return true;
 }
 bool backspace(){
  if(has_selection())return delete_selection();
  if(!cursor)return false;
  if(!edit(cursor-1,1,nullptr,0,Kind::Backspace))return false;
  --cursor;anchor=cursor;goal=none;return true;
 }
 bool delete_forward(){
  if(has_selection())return delete_selection();
  if(cursor>=len)return false;
  return edit(cursor,1,nullptr,0,Kind::Delete);
 }

 // ---- find and replace (0.28.2) ----------------------------------------------------
 // Plain-text search, left to right. Letters match without regard to case unless
 // match_case is set (ASCII only). A match never includes more than the document holds.
 static uint8_t fold(uint8_t c){return (c>='A'&&c<='Z')?uint8_t(c+32):c;}
 bool match_at(uint32_t pos,const uint8_t* pat,uint32_t n,bool match_case)const{
  if(!n||pos>len||n>len-pos)return false;
  for(uint32_t i=0;i<n;++i){
   const uint8_t a=text[pos+i],b=pat[i];
   if(match_case?a!=b:fold(a)!=fold(b))return false;
  }
  return true;
 }
 // First match starting at or after `from`, wrapping past the end back to the start.
 // Returns `none` if there is no match; *wrapped says whether the search wrapped.
 uint32_t find_next(const uint8_t* pat,uint32_t n,uint32_t from,bool match_case,bool* wrapped=nullptr)const{
  if(wrapped)*wrapped=false;
  if(!n||n>len)return none;
  if(from>len)from=len;
  for(uint32_t p=from;p+n<=len;++p)if(match_at(p,pat,n,match_case))return p;
  for(uint32_t p=0;p<from&&p+n<=len;++p)if(match_at(p,pat,n,match_case)){if(wrapped)*wrapped=true;return p;}
  return none;
 }
 // Last match that starts before `before`, wrapping past the start back to the end.
 uint32_t find_prev(const uint8_t* pat,uint32_t n,uint32_t before,bool match_case,bool* wrapped=nullptr)const{
  if(wrapped)*wrapped=false;
  if(!n||n>len)return none;
  if(before>len)before=len;
  for(uint32_t p=before;p>0;--p)if(match_at(p-1,pat,n,match_case))return p-1;
  for(uint32_t p=len-n+1;p>before&&p>0;--p)if(match_at(p-1,pat,n,match_case)){if(wrapped)*wrapped=true;return p-1;}
  return none;
 }
 // Count matches (no overlap), up to a limit of 1,000,000.
 uint32_t count_matches(const uint8_t* pat,uint32_t n,bool match_case)const{
  if(!n)return 0;
  uint32_t c=0;
  for(uint32_t p=0;p+n<=len&&c<1000000;){if(match_at(p,pat,n,match_case)){++c;p+=n;}else ++p;}
  return c;
 }
 // Select the next match after the selection (or caret). Returns false if none.
 bool find_and_select(const uint8_t* pat,uint32_t n,bool forward,bool match_case,bool* wrapped=nullptr){
  const uint32_t at=forward?find_next(pat,n,has_selection()?hi():cursor,match_case,wrapped)
                            :find_prev(pat,n,has_selection()?lo():cursor,match_case,wrapped);
  if(at==none)return false;
  anchor=at;cursor=at+n;goal=none;fresh=true;sync_typing();return true;
 }
 // True when the selection is exactly a match for the pattern.
 bool selection_matches(const uint8_t* pat,uint32_t n,bool match_case)const{
  return n&&has_selection()&&hi()-lo()==n&&match_at(lo(),pat,n,match_case);
 }
 // Replace the selected match (one undo step). The new text takes the style of the
 // first replaced character. Leaves the new text selected; false if not a match.
 bool replace_selected(const uint8_t* pat,uint32_t n,const uint8_t* rep,uint32_t rn,bool match_case){
  if(!selection_matches(pat,n,match_case)||rn>255)return false;
  const uint32_t a=lo();const Style st=attr[a];Style sa[256];
  for(uint32_t i=0;i<rn;++i)sa[i]=st;
  if(!edit(a,n,rep,rn,Kind::Other,sa))return false;
  anchor=a;cursor=a+rn;goal=none;fresh=true;sync_typing();return true;
 }
 // Replace every match, as ONE undo step. Each replacement takes the style of the
 // first character it replaces; other text keeps its styles. tmp/tmp_attr are
 // scratch space of at least max_doc items. Returns the number replaced, 0 if
 // none, or `none` if the result would not fit in the document.
 uint32_t replace_all(const uint8_t* pat,uint32_t n,const uint8_t* rep,uint32_t rn,bool match_case,
                      uint8_t* tmp,Style* tmp_attr){
  if(!n||rn>255)return 0;
  uint32_t first=none,last_end=0,count=0;
  for(uint32_t p=0;p+n<=len;){
   if(match_at(p,pat,n,match_case)){if(first==none)first=p;last_end=p+n;++count;p+=n;}else ++p;
  }
  if(!count)return 0;
  // New length of the span [first,last_end).
  const uint64_t span=last_end-first;
  const uint64_t grown=span-uint64_t(count)*n+uint64_t(count)*rn;
  if(uint64_t(len)-span+grown>max_doc||grown>max_doc)return none;
  uint32_t o=0;
  for(uint32_t p=first;p<last_end;){
   if(match_at(p,pat,n,match_case)){
    const Style st=attr[p];
    for(uint32_t i=0;i<rn;++i){tmp[o]=rep[i];tmp_attr[o]=st;++o;}
    p+=n;
   }else{tmp[o]=text[p];tmp_attr[o]=attr[p];++o;++p;}
  }
  if(!edit(first,last_end-first,tmp,o,Kind::Other,tmp_attr))return none;
  anchor=cursor=first+o;goal=none;fresh=true;sync_typing();
  return count;
 }

 // ---- double and triple click --------------------------------------------------
 // Select the run of characters around index i that are all word characters, all
 // spaces/tabs, or all other symbols (never crossing a line break). Used by
 // double-click; i is the character under the pointer. Past the end of a line
 // the last character of that line is used.
 static uint32_t char_class(uint8_t c){return is_word(c)?0:(c==' '||c=='\t')?1:2;}
 void select_word(uint32_t i){
  if(i>len)i=len;
  if((i==len||text[i]=='\n')&&i>0&&text[i-1]!='\n')--i;
  if(i>=len||text[i]=='\n'){set_cursor(i,false);return;}
  const uint32_t k=char_class(text[i]);
  uint32_t a=i,b=i+1;
  while(a>0&&text[a-1]!='\n'&&char_class(text[a-1])==k)--a;
  while(b<len&&text[b]!='\n'&&char_class(text[b])==k)++b;
  anchor=a;cursor=b;goal=none;fresh=true;sync_typing();
 }
 // Select the paragraph holding index i (up to, not including, its line break).
 void select_paragraph(uint32_t i){
  if(i>len)i=len;
  uint32_t a=i,b=i;
  while(a>0&&text[a-1]!='\n')--a;
  while(b<len&&text[b]!='\n')++b;
  anchor=a;cursor=b;goal=none;fresh=true;sync_typing();
 }

 // ---- spoken editing helpers (0.28.4) ----------------------------------------------
 // Each erase_* removes one stretch as a single undo step and puts the caret where it was.
 // They work on the caret, not the layout, so they behave the same with or without a window.
 bool erase_span(uint32_t a,uint32_t b){
  if(a>len)a=len;
  if(b>len)b=len;
  if(a>=b)return false;
  if(!edit(a,b-a,nullptr,0,Kind::Other))return false;
  cursor=anchor=a;goal=none;fresh=true;sync_typing();return true;
 }
 // The last n words before the caret (a selection is removed first if there is one).
 uint32_t erase_words_back(uint32_t n){
  if(has_selection()){delete_selection();return 1;}
  uint32_t p=cursor,done=0;
  while(done<n){
   while(p&&!is_word(text[p-1]))--p;
   if(!p)break;
   while(p&&is_word(text[p-1]))--p;
   ++done;
  }
  if(!done)return 0;
  // take spaces before the words too, but never a line break
  while(p&&(text[p-1]==' '||text[p-1]=='\t')&&cursor==len)--p;
  return erase_span(p,cursor)?done:0;
 }
 // The next n words after the caret.
 uint32_t erase_words_forward(uint32_t n){
  if(has_selection()){delete_selection();return 1;}
  uint32_t p=cursor,done=0;
  while(done<n){
   while(p<len&&!is_word(text[p]))++p;
   if(p>=len)break;
   while(p<len&&is_word(text[p]))++p;
   ++done;
  }
  if(!done)return 0;
  while(p<len&&(text[p]==' '||text[p]=='\t'))++p;
  return erase_span(cursor,p)?done:0;
 }
 // The line with the caret, line break included. A caret on an empty last line takes
 // the line above it, so "erase that line" after dictating a paragraph does what is meant.
 bool line_span(uint32_t at,uint32_t& a,uint32_t& b)const{
  if(!len)return false;
  if(at>len)at=len;
  if(at==len&&text[len-1]=='\n'){ // empty last line: use the one before
   if(len==1){a=0;b=1;return true;}
   at=len-2;
  }
  a=at;while(a&&text[a-1]!='\n')--a;
  b=at;while(b<len&&text[b]!='\n')++b;
  if(b<len)++b;                       // take its line break
  else if(a)--a;                      // last line without a break: take the break before it
  return true;
 }
 bool erase_line(){
  uint32_t a,b;if(!line_span(cursor,a,b))return false;
  return erase_span(a,b);
 }
 // The sentence just before the caret (back to the previous . ! ? or line break).
 bool erase_sentence_back(){
  uint32_t e=cursor;
  while(e&&(text[e-1]==' '||text[e-1]=='\t'))--e;
  if(e&&(text[e-1]=='.'||text[e-1]=='!'||text[e-1]=='?'))--e;     // its own full stop
  uint32_t a=e;
  while(a&&text[a-1]!='.'&&text[a-1]!='!'&&text[a-1]!='?'&&text[a-1]!='\n')--a;
  while(a<e&&(text[a]==' '||text[a]=='\t'))++a;
  if(a>=cursor)return false;
  return erase_span(a,cursor);
 }
 // The paragraph with the caret and the blank line after it.
 bool erase_paragraph(){
  if(!len)return false;
  uint32_t at=cursor>=len?len-1:cursor;
  if(at&&text[at]=='\n'&&text[at-1]!='\n')--at;
  uint32_t a=at,b=at;
  while(a&&text[a-1]!='\n')--a;
  while(b<len&&text[b]!='\n')++b;
  while(b<len&&text[b]=='\n')++b;
  if(a==b)return false;
  if(b==len&&a&&text[a-1]=='\n'){while(a&&text[a-1]=='\n')--a;}
  return erase_span(a,b);
 }

 // ---- formatting -------------------------------------------------------------
 // True when every selected character (or the typing style, with no
 // selection) has (style & mask) == value.
 bool all_styled(Style mask,Style value)const{
  if(!has_selection())return (typing&mask)==value;
  for(uint32_t i=lo();i<hi();++i)if((attr[i]&mask)!=value)return false;
  return true;
 }
 // Set (style & mask) to value on the selection, as one undo step. With no
 // selection only the typing style changes. Returns true if text changed.
 bool restyle(Style mask,Style value){
  value&=mask;
  if(!has_selection()){typing=normal_style(Style((typing&~mask)|value));return false;}
  const uint32_t a=lo(),n=hi()-lo();
  bool any=false;
  for(uint32_t i=a;i<a+n&&!any;++i)any=normal_style(Style((attr[i]&~mask)|value))!=attr[i];
  if(!any){sync_typing();return false;}
  redo_count=redo_used=0;
  make_room(n);
  undo[undo_count++]={a,n,n,undo_used,true,false};
  save_undo(undo_used,a,n);undo_used+=n;
  for(uint32_t i=a;i<a+n;++i)attr[i]=normal_style(Style((attr[i]&~mask)|value));
  ++version;layout_valid=false;modified=true;last=Kind::Other;fresh=true;
  sync_typing();return true;
 }
 // Bold, italic and underline toggle the way word processors do: if the whole
 // selection already has the flag it is removed, otherwise it is applied.
 bool toggle(Style flag){return restyle(flag,all_styled(flag,flag)?0:flag);}
 // Step every selected character's size up (+1) or down (-1) by one size,
 // keeping their relative sizes, as one undo step.
 bool step_size(int dir){
  if(!has_selection()){
   const int s=int(size_index(typing))+dir;
   if(s>=0&&s<int(size_count))typing=with_size(typing,uint8_t(s));
   return false;
  }
  const uint32_t a=lo(),n=hi()-lo();
  bool any=false;
  for(uint32_t i=a;i<a+n&&!any;++i){const int s=int(size_index(attr[i]))+dir;any=s>=0&&s<int(size_count);}
  if(!any)return false;
  redo_count=redo_used=0;
  make_room(n);
  undo[undo_count++]={a,n,n,undo_used,true,false};
  save_undo(undo_used,a,n);undo_used+=n;
  for(uint32_t i=a;i<a+n;++i){const int s=int(size_index(attr[i]))+dir;if(s>=0&&s<int(size_count))attr[i]=with_size(attr[i],uint8_t(s));}
  ++version;layout_valid=false;modified=true;last=Kind::Other;fresh=true;
  sync_typing();return true;
 }

 // ---- tab stops -----------------------------------------------------------------
 // Replace the tab stops as one undo step. Returns false if nothing changed.
 bool set_tabs(const TabSet& t){
  if(!t.valid()||t.same(tabs))return false;
  redo_count=redo_used=0;
  make_room(0);
  undo_tabset[undo_count]=tabs;
  undo[undo_count++]={0,0,0,undo_used,false,true};
  tabs=t;++version;layout_valid=false;modified=true;last=Kind::Other;fresh=true;
  return true;
 }
 // The stop a tab starting at x moves to: its position and kind.
 TabStop next_stop(uint32_t x)const{
  for(uint32_t k=0;k<tabs.count;++k)if(tabs.stop[k].pos>x)return tabs.stop[k];
  const uint32_t t=metrics.tab?metrics.tab:1;
  return {(x/t+1)*t,tab_left};
 }
 // Width of character i when it starts at x (measured from the start of its line).
 uint32_t advance_at(uint32_t i,uint32_t x)const{
  const uint8_t c=text[i];
  if(c!='\t')return metrics.adv(attr[i],c);
  const TabStop s=next_stop(x);
  if(s.kind==tab_left)return s.pos-x;
  uint32_t seg=0;                            // the text the tab lines up
  for(uint32_t j=i+1;j<len&&text[j]!='\t'&&text[j]!='\n';++j)seg+=metrics.adv(attr[j],text[j]);
  const uint32_t lead=s.kind==tab_right?seg:seg/2;
  // If the text does not fit before the stop, the tab shrinks to almost nothing.
  return s.pos>x+lead?s.pos-x-lead:1;
 }

 // ---- layout: greedy word wrap ---------------------------------------------
 // End of the visual line that starts at s. `next` is where the following line
 // starts; `newline` says the line ended at a paragraph break. `width` is in
 // the x units of `metrics`.
 uint32_t line_extent(uint32_t s,uint32_t width,uint32_t& next,bool& newline)const{
  uint32_t x=0,brk=0,i=s;newline=false;
  while(i<len){
   const uint8_t c=text[i];
   if(c=='\n'){newline=true;next=i+1;return i;}
   const uint32_t w=advance_at(i,x);
   if(x+w>width){
    if(brk>s){next=brk;return brk;}
    if(i==s){next=i+1;return i+1;}
    next=i;return i;
   }
   x+=w;++i;
   if(c==' '||c=='\t')brk=i;
  }
  next=len;return len;
 }
 // Line heights: the tallest character on the line, including its paragraph
 // mark. An empty last line takes the style a caret there would type with.
 void measure_line(uint32_t k){
  const uint32_t a=line_start[k],b=k+1<lines?line_start[k+1]:len;
  uint32_t up=0,down=0;
  if(a==b){const Style st=a>0?attr[a-1]:typing;up=metrics.asc(st);down=metrics.desc(st);}
  for(uint32_t i=a;i<b;++i){
   const uint32_t u=metrics.asc(attr[i]),d=metrics.desc(attr[i]);
   if(u>up)up=u;
   if(d>down)down=d;
  }
  line_asc[k]=uint16_t(up);line_desc[k]=uint16_t(down);
 }
 void layout(uint32_t width){
  if(width<1)width=1;
  if(layout_valid&&width==layout_cols)return;
  layout_cols=width;layout_valid=true;lines=0;
  uint32_t s=0;
  for(;;){
   line_start[lines++]=s;
   uint32_t next;bool nl;line_extent(s,width,next,nl);
   if(next>=len){if(nl&&next==len)line_start[lines++]=len;break;}
   s=next;
  }
  uint32_t y=0;
  for(uint32_t k=0;k<lines;++k){measure_line(k);line_y[k]=y;y+=line_height(k);}
  height=y;
 }
 uint32_t line_height(uint32_t line)const{return uint32_t(line_asc[line])+line_desc[line];}
 // Visual line holding pos (the cursor at a soft wrap sits on the later line).
 uint32_t line_of(uint32_t pos)const{
  uint32_t a=0,b=lines;
  while(b-a>1){const uint32_t m=(a+b)/2;if(line_start[m]<=pos)a=m;else b=m;}
  return a;
 }
 // Visual line covering document height y (clamped to the first and last lines).
 uint32_t line_at_y(uint32_t y)const{
  uint32_t a=0,b=lines;
  while(b-a>1){const uint32_t m=(a+b)/2;if(line_y[m]<=y)a=m;else b=m;}
  return a;
 }
 uint32_t line_end_pos(uint32_t line)const{return line+1<lines?line_start[line+1]-1:len;}
 // x offset of pos within its line (columns in the one-unit model).
 uint32_t col_in_line(uint32_t line,uint32_t pos)const{
  uint32_t x=0;
  for(uint32_t i=line_start[line];i<pos&&i<len;++i)x+=advance_at(i,x);
  return x;
 }
 // Largest position in `line` whose x does not pass `x`.
 uint32_t pos_at(uint32_t line,uint32_t x)const{
  uint32_t i=line_start[line];const uint32_t stop=line_end_pos(line);uint32_t c=0;
  while(i<stop){const uint32_t w=advance_at(i,c);if(c+w>x)break;c+=w;++i;}
  return i;
 }
 // Position in `line` closest to x: a click on the right half of a character
 // lands after it.
 uint32_t pos_nearest(uint32_t line,uint32_t x)const{
  uint32_t i=line_start[line];const uint32_t stop=line_end_pos(line);uint32_t c=0;
  while(i<stop){const uint32_t w=advance_at(i,c);if(x<c+(w+1)/2)break;c+=w;++i;}
  return i;
 }
 uint32_t page_of_line(uint32_t line)const{const uint32_t p=metrics.page?metrics.page:1;return line<lines?line_y[line]/p:0;}
 uint32_t pages()const{const uint32_t p=metrics.page?metrics.page:1;return height?(height-1)/p+1:1;}

 // ---- cursor movement (layout must be current) -------------------------------
 void set_cursor(uint32_t p,bool extend,bool keep_goal=false){
  cursor=p>len?len:p;if(!extend)anchor=cursor;if(!keep_goal)goal=none;fresh=true;
  sync_typing();
 }
 void left(bool extend){
  if(!extend&&has_selection())set_cursor(lo(),false);
  else if(cursor)set_cursor(cursor-1,extend);
  else set_cursor(0,extend);
 }
 void right(bool extend){
  if(!extend&&has_selection())set_cursor(hi(),false);
  else if(cursor<len)set_cursor(cursor+1,extend);
  else set_cursor(len,extend);
 }
 void word_left(bool extend){
  uint32_t p=cursor;
  while(p&&!is_word(text[p-1]))--p;
  while(p&&is_word(text[p-1]))--p;
  set_cursor(p,extend);
 }
 void word_right(bool extend){
  uint32_t p=cursor;
  while(p<len&&is_word(text[p]))++p;
  while(p<len&&!is_word(text[p]))++p;
  set_cursor(p,extend);
 }
 void home(bool extend){set_cursor(line_start[line_of(cursor)],extend);}
 void end(bool extend){set_cursor(line_end_pos(line_of(cursor)),extend);}
 void doc_start(bool extend){set_cursor(0,extend);}
 void doc_end(bool extend){set_cursor(len,extend);}
 // Move `count` visual lines (negative = up), keeping the preferred x.
 void vertical(int count,bool extend){
  const uint32_t line=line_of(cursor);
  if(goal==none)goal=col_in_line(line,cursor);
  int target=int(line)+count;
  if(target<0){set_cursor(0,extend,true);return;}
  if(target>=int(lines)){set_cursor(len,extend,true);return;}
  set_cursor(pos_nearest(uint32_t(target),goal),extend,true);
 }
 void up(bool extend){vertical(-1,extend);}
 void down(bool extend){vertical(1,extend);}
};

// ---- fonts: reader for assets/fonts/tuey-fonts.bin (see scripts/make_tuey_fonts.py) ----
// bits: h rows of (w+1)/2 bytes, two 4-bit coverage values per byte, left pixel
// in the high nibble. coverage(x,y) is 0..15.
struct Glyph{
 uint32_t advance;int x,y,w,h;const uint8_t* bits;
 int stride()const{return (w+1)/2;}
 uint32_t coverage(int px,int py)const{const uint8_t v=bits[py*stride()+px/2];return (px&1)?v&15u:v>>4;}
};
struct Fonts{
 const uint8_t* blob=nullptr;
 static uint32_t u16(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8;}
 static int i16(const uint8_t* p){return int(int16_t(uint16_t(u16(p))));}
 static uint32_t u32(const uint8_t* p){return u16(p)|u16(p+2)<<16;}
 bool valid()const{
  return blob&&blob[0]=='T'&&blob[1]=='U'&&blob[2]=='F'&&blob[3]=='N'&&u16(blob+4)==2&&
         u16(blob+6)==family_count*4&&u16(blob+8)==size_count&&u16(blob+10)==32&&u16(blob+12)==95;
 }
 const uint8_t* table(Style st)const{
  const uint32_t face=family_of(st)*4u+((st&st_bold)?1u:0u)+((st&st_italic)?2u:0u);
  return blob+u32(blob+32+4*(face*size_count+size_index(st)));
 }
 uint32_t pixels(Style st)const{return u16(blob+16+2*size_index(st));}
 int ascent(Style st)const{return i16(table(st));}
 int descent(Style st)const{return i16(table(st)+2);}
 int underline_offset(Style st)const{return i16(table(st)+4);}
 int underline_thickness(Style st)const{return i16(table(st)+6);}
 // Characters outside printable ASCII are drawn as '?'.
 Glyph glyph(Style st,uint8_t c)const{
  if(c<32||c>126)c='?';
  const uint8_t* g=table(st)+8+12*(c-32);
  const uint32_t off=u32(g+8);
  return {u16(g),i16(g+2),i16(g+4),int(g[6]),int(g[7]),off?blob+off:nullptr};
 }
};
// Metrics for real fonts: x in 1/64 pixel, y in pixels. Lines get 15% extra
// leading (shared above and below), like a word processor's default spacing.
constexpr uint32_t px64=64;
inline uint32_t leading(const Fonts& f,Style st){return uint32_t(f.ascent(st)+f.descent(st))*15/100;}
inline Metrics font_metrics(const Fonts& f){
 Metrics m;
 m.ctx=&f;
 m.advance=[](const void* c,Style st,uint8_t ch)->uint32_t{return static_cast<const Fonts*>(c)->glyph(st,ch).advance;};
 m.ascent=[](const void* c,Style st)->uint32_t{const auto& f=*static_cast<const Fonts*>(c);return uint32_t(f.ascent(st))+leading(f,st)/2;};
 m.descent=[](const void* c,Style st)->uint32_t{const auto& f=*static_cast<const Fonts*>(c);const uint32_t l=leading(f,st);return uint32_t(f.descent(st))+(l-l/2);};
 m.tab=48*px64;                             // half an inch at 96 dots per inch
 m.page=9*96;                               // 11 inch page less 1 inch margins
 return m;
}

// ---- rich-text file format -----------------------------------------------------
// A document whose characters all have the default style is saved as plain
// text, exactly as Phase 1 did. Anything else is saved as:
//   8-byte magic, u32 text length, u8 encoding, u32 run count, the text, then
//   either runs (style, u32 count) or one style per character, whichever is
//   smaller. All numbers little-endian.
// Version 1 ("\0TUEYRT1", 0.14.0): styles are one byte. Written whenever every
//   style fits in a byte (only the first four families), so 0.14.0 can read it.
// Version 2 ("\0TUEYRT2", 0.15.0): styles are two bytes, for the newer fonts.
// Version 3 ("\0TUEYRT3", 0.16.0): as version 2, followed by the tab stops:
//   u8 count, then count times (u32 position in 1/64 pixel at 96 per inch, u8 kind:
//   0 left, 1 center, 2 right), in increasing order. Written only when the
//   document has tab stops, so documents without them stay readable by 0.15.0.
constexpr uint8_t rich_magic[8]={0,'T','U','E','Y','R','T','1'};
constexpr uint8_t rich_magic2[8]={0,'T','U','E','Y','R','T','2'};
constexpr uint8_t rich_magic3[8]={0,'T','U','E','Y','R','T','3'};
constexpr uint32_t rich_header=8+4+1+4;
constexpr uint32_t max_file=rich_header+3*max_doc+1+5*max_tabs;
inline void put32(uint8_t* p,uint32_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);p[2]=uint8_t(v>>16);p[3]=uint8_t(v>>24);}
inline uint32_t get32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
// 0 = not rich, otherwise the format version.
inline uint32_t rich_version(const uint8_t* src,uint32_t n){
 if(n<rich_header)return 0;
 for(uint32_t i=0;i<7;++i)if(src[i]!=rich_magic[i])return 0;
 return src[7]=='1'?1:src[7]=='2'?2:src[7]=='3'?3:0;
}
inline bool is_rich(const uint8_t* src,uint32_t n){return rich_version(src,n)!=0;}
// Writes the rich form of d into out (max_file bytes); returns its length.
inline uint32_t encode_rich(const Doc& d,uint8_t* out){
 const bool tabbed=d.tabs.count>0;
 bool narrow=!tabbed;
 for(uint32_t i=0;i<d.len&&narrow;++i)narrow=d.attr[i]<=0xff;
 const uint32_t sw=narrow?1:2;               // bytes per style
 uint32_t runs=0;
 for(uint32_t i=0;i<d.len;++i)if(!i||d.attr[i]!=d.attr[i-1])++runs;
 const bool use_runs=uint64_t(runs)*(sw+4)<uint64_t(d.len)*sw;
 const uint8_t* magic=tabbed?rich_magic3:narrow?rich_magic:rich_magic2;
 for(uint32_t i=0;i<8;++i)out[i]=magic[i];
 put32(out+8,d.len);out[12]=use_runs?1:0;put32(out+13,use_runs?runs:0);
 uint32_t o=rich_header;
 for(uint32_t i=0;i<d.len;++i)out[o++]=d.text[i];
 auto put_style=[&](Style st){out[o++]=uint8_t(st);if(sw==2)out[o++]=uint8_t(st>>8);};
 if(use_runs){
  for(uint32_t i=0;i<d.len;){
   uint32_t j=i;while(j<d.len&&d.attr[j]==d.attr[i])++j;
   put_style(d.attr[i]);put32(out+o,j-i);o+=4;i=j;
  }
 }else for(uint32_t i=0;i<d.len;++i)put_style(d.attr[i]);
 if(tabbed){
  out[o++]=uint8_t(d.tabs.count);
  for(uint32_t k=0;k<d.tabs.count;++k){put32(out+o,d.tabs.stop[k].pos);out[o+4]=d.tabs.stop[k].kind;o+=5;}
 }
 return o;
}
// Reads any form into d. `styles` is max_doc styles of scratch. On failure
// returns a message and leaves d untouched.
inline const char* decode(const uint8_t* src,uint32_t n,Doc& d,Style* styles){
 const uint32_t version=rich_version(src,n);
 if(!version){
  if(!d.adopt(src,n))return "FILE IS TOO LARGE FOR WORDSMITH (256 KB LIMIT).";
  return nullptr;
 }
 const uint32_t sw=version==1?1:2;          // bytes per style
 const uint32_t len=get32(src+8),mode=src[12],runs=get32(src+13);
 if(len>max_doc)return "FILE IS TOO LARGE FOR WORDSMITH (256 KB LIMIT).";
 if(mode>1||n-rich_header<len)return "THE DOCUMENT IS DAMAGED (BAD HEADER).";
 const uint8_t* body=src+rich_header;const uint8_t* p=body+len;uint32_t rest=n-rich_header-len;
 // Version 3: the tab stops follow the styles. Work out where the styles end first.
 TabSet stops;stops.count=0;
 if(version==3){
  const uint64_t style_bytes=mode==0?uint64_t(len)*sw:uint64_t(runs)*(sw+4);
  if(style_bytes>=rest)return "THE DOCUMENT IS DAMAGED (TAB STOPS).";
  const uint8_t* t=p+style_bytes;const uint32_t count=t[0];
  if(count==0||count>max_tabs||rest-style_bytes!=1+5*uint64_t(count))return "THE DOCUMENT IS DAMAGED (TAB STOPS).";
  for(uint32_t k=0;k<count;++k)stops.stop[k]={get32(t+1+5*k),t[1+5*k+4]};
  stops.count=count;
  if(!stops.valid())return "THE DOCUMENT IS DAMAGED (TAB STOPS).";
  rest=uint32_t(style_bytes);
 }
 auto get_style=[&](const uint8_t* q){return Style(sw==2?uint32_t(q[0])|uint32_t(q[1])<<8:q[0]);};
 if(mode==0){
  if(runs||uint64_t(rest)!=uint64_t(len)*sw)return "THE DOCUMENT IS DAMAGED (STYLE LENGTH).";
  for(uint32_t i=0;i<len;++i)styles[i]=get_style(p+i*sw);
 }else{
  if(uint64_t(runs)*(sw+4)!=rest)return "THE DOCUMENT IS DAMAGED (STYLE RUNS).";
  uint32_t o=0;
  for(uint32_t r=0;r<runs;++r){
   const uint8_t* q=p+r*(sw+4);
   const Style st=get_style(q);const uint32_t count=get32(q+sw);
   if(!count||count>len-o)return "THE DOCUMENT IS DAMAGED (STYLE RUNS).";
   for(uint32_t k=0;k<count;++k)styles[o++]=st;
  }
  if(o!=len)return "THE DOCUMENT IS DAMAGED (STYLE RUNS).";
 }
 d.adopt_rich(body,styles,len,version==3?&stops:nullptr);
 return nullptr;
}

// ---- single-line text field (file names) -------------------------------------
struct Field{
 char text[256];uint32_t len,cursor;
 void set(const char* s){len=0;while(s[len]&&len<255){text[len]=s[len];++len;}text[len]=0;cursor=len;}
 void insert(char c){
  if(len>=255||uint8_t(c)<32||uint8_t(c)>126)return;
  for(uint32_t i=len;i>cursor;--i)text[i]=text[i-1];
  text[cursor++]=c;text[++len]=0;
 }
 // A tab as well (0.28.0: Bookkeeper cells can hold tabs; file names never can).
 void insert_tab(){
  if(len>=255)return;
  for(uint32_t i=len;i>cursor;--i)text[i]=text[i-1];
  text[cursor++]='\t';text[++len]=0;
 }
 void backspace(){
  if(!cursor)return;
  for(uint32_t i=cursor;i<=len;++i)text[i-1]=text[i];
  --cursor;--len;
 }
 void del(){
  if(cursor>=len)return;
  for(uint32_t i=cursor+1;i<=len;++i)text[i-1]=text[i];
  --len;
 }
 void left(){if(cursor)--cursor;}
 void right(){if(cursor<len)++cursor;}
 void home(){cursor=0;}
 void end(){cursor=len;}
};

// ---- names and paths ------------------------------------------------------------
inline char upper(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline uint32_t str_len(const char* s){uint32_t n=0;while(s[n])++n;return n;}
inline bool is_separator(char c){return c=='\\'||c=='/'||c==':';}
// The part of a path after its last separator.
inline const char* leaf(const char* path){
 const char* p=path;for(const char* q=path;*q;++q)if(is_separator(*q))p=q+1;
 return p;
}
inline bool is_absolute(const char* s){return s[0]=='\\'||s[0]=='/'||(s[0]&&s[1]==':');}
inline bool has_extension(const char* name){
 const char* l=leaf(name);
 for(uint32_t i=1;l[i];++i)if(l[i]=='.'&&l[i+1])return true;
 return false;
}
inline bool is_tui(const char* name){
 const uint32_t n=str_len(name);
 return n>4&&name[n-4]=='.'&&upper(name[n-3])=='T'&&upper(name[n-2])=='U'&&upper(name[n-1])=='I';
}
// Anything Wordsmith can open from the Navigator: .TXT, .TEXT or .TUI (any letter case).
inline bool has_ext_ci(const char* name,const char* ext){
 const uint32_t n=str_len(name),e=str_len(ext);
 if(n<=e+1||name[n-e-1]!='.')return false;
 for(uint32_t i=0;i<e;++i)if(upper(name[n-e+i])!=ext[i])return false;
 return true;
}
inline bool is_text_name(const char* name){return has_ext_ci(name,"TXT")||has_ext_ci(name,"TEXT")||has_ext_ci(name,"TUI");}
// folder + "\" + name, without doubling a trailing separator. False if too long.
inline bool join(char* out,uint32_t cap,const char* folder,const char* name){
 uint32_t o=0;
 for(const char* p=folder;*p;++p){if(o+1>=cap)return false;out[o++]=*p;}
 if(o&&out[o-1]!='\\'&&out[o-1]!='/'){if(o+1>=cap)return false;out[o++]='\\';}
 for(const char* p=name;*p;++p){if(o+1>=cap)return false;out[o++]=*p;}
 out[o]=0;return true;
}
// "C:\A\B" -> "C:\A", "C:\A" -> "C:\". The root stays the root.
inline void parent_folder(char* path){
 uint32_t n=str_len(path);
 while(n>3&&(path[n-1]=='\\'||path[n-1]=='/'))path[--n]=0;
 while(n>3&&path[n-1]!='\\'&&path[n-1]!='/')--n;
 if(n>3)--n;
 if(n<3)n=3;
 path[n]=0;
 if(n==3){path[2]='\\';}
}
// Append the native .TUI extension when the name has none.
inline bool ensure_extension(char* path,uint32_t cap){
 if(has_extension(path))return true;
 const uint32_t n=str_len(path);
 if(n+4>=cap)return false;
 path[n]='.';path[n+1]='T';path[n+2]='U';path[n+3]='I';path[n+4]=0;return true;
}

// ---- file helpers (templated so host tests can use any JoeFS volume) -------------
// Both return nullptr on success, otherwise a message for the person.
// `buffer` must hold max_file bytes; it is only used for formatted documents.
template<class FS> const char* save_file(FS& fs,const char* path,const Doc& d,uint8_t* buffer=nullptr){
 const uint8_t* bytes=d.text;uint32_t n=d.len;
 if(!d.plain()){
  if(!buffer)return "COULD NOT SAVE THE DOCUMENT (NO BUFFER).";
  n=encode_rich(d,buffer);bytes=buffer;
 }
 if(!fs.store_text(path,bytes,n))return fs.error?fs.error:"COULD NOT SAVE THE DOCUMENT.";
 return nullptr;
}
// `scratch` must hold `cap` bytes (max_doc for plain text, max_file for any
// document) and `styles` max_doc styles; the current document is untouched on failure.
template<class FS> const char* load_file(FS& fs,const char* path,Doc& d,uint8_t* scratch,uint32_t cap=max_doc,Style* styles=nullptr){
 const int id=fs.resolve(path);
 if(id<0)return fs.error?fs.error:"FILE NOT FOUND.";
 if(fs.entries()[id].kind!=1)return "THAT IS A FOLDER, NOT A DOCUMENT.";
 const uint64_t size=fs.entries()[id].size;
 if(size>cap)return "FILE IS TOO LARGE FOR WORDSMITH (256 KB LIMIT).";
 if(size&&!fs.read_at(unsigned(id),0,scratch,size_t(size)))return fs.error?fs.error:"COULD NOT READ THE FILE.";
 if(is_rich(scratch,uint32_t(size))&&!styles)return "THIS FORMATTED DOCUMENT NEEDS A NEWER WORDSMITH.";
 return decode(scratch,uint32_t(size),d,styles);
}

}
