// MOKI 64 0.66.22: spell check and autocorrect for the Wordsmith PROGRAM (not the built-in copy in the kernel).
// The word logic is include/spell.hpp; this file is the window side: the red underline, the Spelling window (F7),
// the person's own word list (C:\APPS\WORDSMITH.DIC), and fixing typing slips as a word is finished.
// Included by kernel/tuey.inc (WS_PROGRAM only), after the dialog drawing helpers.
spell::Dict sp_dict;
static uint8_t sp_blob[1900000];static uint32_t sp_mi[200000],sp_ni[2048];
const char sp_file[]="C:\\APPS\\WORDSMITH.DIC";
// Reads the word list the kernel holds and the person's own words.
void sp_start(){
 sp.live=true;sp.fix=true;                         // set here, not by an initialiser: a program's start-up code does not run initialisers (0.66.24)
 sp.loaded=false;
 const u64 n=sys3(SYS_DICT_COPY,(u64)sp_blob,sizeof sp_blob,0);
 if(n==~0ull||!sp_dict.load(sp_blob,uint32_t(n),sp_mi,200000,sp_ni,2048)){sys_log("WORDSMITH: no word list; spell check is off\n");return;}
 sp.loaded=true;
 static uint8_t buf[4096];uint64_t size=0;
 if(b_kind(sp_file)==1&&!b_read_all(sp_file,buf,sizeof buf-1,size)){
  uint32_t i=0;
  while(i<size){
   uint32_t j=i;while(j<size&&buf[j]!='\n'&&buf[j]!='\r')++j;
   if(j>i&&j-i<spell::max_word)sp_dict.add_mine(reinterpret_cast<const char*>(buf+i),j-i);
   i=j+1;
  }
 }
}
bool sp_save_words(){
 static uint8_t buf[4200];uint32_t n=0;
 for(uint32_t i=0;i<sp_dict.mine_len&&n+2<sizeof buf;){
  uint32_t j=i;while(j<sp_dict.mine_len&&sp_dict.mine[j])++j;
  for(uint32_t k=i;k<j&&n+2<sizeof buf;++k)buf[n++]=uint8_t(sp_dict.mine[k]);
  buf[n++]='\n';i=j+1;
 }
 return !b_write_all(sp_file,buf,n);
}
// ---- the red underline -----------------------------------------------------------------------------------------
// The misspelled words that touch the visual line [a,b). The word being typed (the caret is in or at the end of it) is not marked yet.
uint32_t sp_line_bad(uint32_t a,uint32_t b,spell::Span* out,uint32_t cap){
 if(!sp.live||!sp.loaded||tu.modal==TuModal::Spell)return 0;
 uint32_t n=sp_dict.bad_words(tdoc.text,tdoc.len,a,b,out,cap),m=0;
 for(uint32_t i=0;i<n;++i){
  if(!tdoc.has_selection()&&sp.typing&&tdoc.cursor>=out[i].s&&tdoc.cursor<=out[i].e&&tu_caret_active())continue;
  out[m++]=out[i];
 }
 return m;
}
void sp_squiggle(int x0,int x1,int y){
 for(int x=x0;x<x1;x+=2)tu_clip_box(x,y+(((x-x0)>>1)&1),2,1,0xd93025);
}
// ---- fixing slips as a word is finished -------------------------------------------------------------------------
bool sp_terminator(char c){return c==' '||c=='\n'||c=='\t'||c==','||c=='.'||c==';'||c==':'||c=='!'||c=='?'||c==')'||c=='"';}
bool sp_abbreviation(const uint8_t* t,uint32_t s,uint32_t e){
 static const char* const ab[]={"etc","vs","mr","mrs","ms","dr","st","no","fig","inc","ltd","jr","sr","approx","dept","est"};
 char w[8];if(e-s>=sizeof w)return false;for(uint32_t i=0;i<e-s;++i)w[i]=spell::lower(char(t[s+i]));w[e-s]=0;
 for(const char* a:ab){uint32_t k=0;while(a[k]&&a[k]==w[k])++k;if(!a[k]&&!w[k])return true;}
 return false;
}
// Is the word text[s,e) the first word of a sentence? (after . ? ! , or at the start of a paragraph)
bool sp_sentence_start(const uint8_t* t,uint32_t s){
 uint32_t i=s;
 while(i>0&&(t[i-1]==' '||t[i-1]=='\t'))--i;
 if(i==0||t[i-1]=='\n')return true;
 if(i==s)return false;                                                   // glued to the text before it
 const uint8_t p=t[i-1];
 if(p!='.'&&p!='?'&&p!='!')return false;
 if(p=='.'){                                                             // not after 1. or an abbreviation (e.g. Mr.)
  uint32_t e=i-1,b=e;while(b>0&&!spell::is_space(t[b-1]))--b;
  if(e<=b)return false;
  if(e-b<=2)return false;
  for(uint32_t k=b;k<e;++k)if(!spell::is_letter(t[k]))return false;
  if(sp_abbreviation(t,b,e))return false;
 }
 return true;
}
// Called before the typed character c goes in. Fixes the word just finished, if a fix is known.
void sp_before_type(char c){
 if(!sp.fix||!sp.loaded||!sp_terminator(c)||tdoc.has_selection()||tdoc.cursor==0)return;
 const uint8_t* t=tdoc.text;const uint32_t e=tdoc.cursor;
 uint32_t s=e;while(s>0&&(spell::is_letter(t[s-1])||(t[s-1]=='\''&&s>1&&spell::is_letter(t[s-2])&&e>s)))--s;
 if(s==e||e-s>=spell::max_word-2)return;
 if(t[s]=='\'')return;
 uint32_t cs=s;while(cs>0&&!spell::is_space(t[cs-1]))--cs;                // the chunk this word is in
 if(cs!=s){const uint8_t p=t[s-1];if(!(p=='('||p=='"'||p=='['||p=='{'||p=='*'))return;}   // inside a code, a name with a hyphen ...
 {uint32_t ce=e;if(spell::chunk_skipped(t,cs,ce))return;}
 char w[spell::max_word],out[spell::max_word+8];const uint32_t n=e-s;
 for(uint32_t i=0;i<n;++i)w[i]=char(t[s+i]);w[n]=0;
 bool fixed=spell::autocorrect(w,n,out,sizeof out);
 if(!fixed&&n>=1&&w[0]>='a'&&w[0]<='z'&&sp_sentence_start(t,s)){    // a sentence starts with a capital
  for(uint32_t i=0;i<n&&i+1<sizeof out;++i)out[i]=w[i];out[n]=0;out[0]=spell::upper(out[0]);fixed=true;
 }
 if(!fixed)return;
 if(out[0]>='a'&&out[0]<='z'&&sp_sentence_start(t,s))out[0]=spell::upper(out[0]);    // a fix at the start of a sentence gets its capital too
 uint32_t on=0;while(out[on])++on;
 if(!tdoc.edit(s,n,reinterpret_cast<const uint8_t*>(out),on,tuey::Kind::Other))return;
 tdoc.cursor=tdoc.anchor=s+on;tdoc.goal=tuey::none;
}
// ---- the Spelling window (F7) -------------------------------------------------------------------------------------
TuRect sp_rect(const Window& w){
 int bw=560;if(bw>w.w-24)bw=w.w-24;
 int bh=352;if(bh>w.h-12)bh=w.h-12;
 return {w.x+(w.w-bw)/2,w.y+w.h-bh-34,bw,bh};   // low in the window, so the word stays in view above it
}
const char* const sp_labels[5]={"Change","Ignore","Ignore All","Add","Close"};
TuRect sp_button(const TuRect& r,int i){
 int x=r.x+16;for(int k=0;k<i;++k)x+=int(jfs::length(sp_labels[k]))*10+36+10;
 return {x,r.y+r.h-46,int(jfs::length(sp_labels[i]))*10+36,30};
}
TuRect sp_row(const TuRect& r,int i){return {r.x+16,r.y+132+i*28,r.w-32,26};}
// Looks for the next misspelled word from sp.from; shows it. false when the whole text has been checked.
bool sp_find(){
 spell::Span s;uint32_t from=sp.from;
 for(;;){
  while(spell::next_word(tdoc.text,tdoc.len,from,s)){
   if(sp.wrapped&&s.s>=sp.begun)break;
   ++sp.checked;
   if(!sp_dict.known_text(tdoc.text,s)){
    sp.ws=s.s;sp.we=s.e;
    const uint32_t n=s.e-s.s;for(uint32_t i=0;i<n;++i)sp.word[i]=char(tdoc.text[s.s+i]);sp.word[n]=0;
    sp.nsug=sp_dict.suggest(sp.word,n,sp.sug,5);
    for(uint32_t i=0;i<sp.nsug;++i)spell::match_case(sp.word,n,sp.sug[i]);
    sp.sel=0;
    tdoc.anchor=s.s;tdoc.cursor=s.e;tdoc.goal=tuey::none;tdoc.sync_typing();tu.follow=true;
    return true;
   }
   from=s.e;
  }
  if(sp.wrapped||sp.begun==0)return false;
  sp.wrapped=true;from=0;
 }
}
void sp_finish(){
 tu.modal=TuModal::None;
 char m[80];copystr(m,"Spelling checked",sizeof m);
 if(sp.changed){tu_cat(m,sizeof m," - ");tu_cat_num(m,sizeof m,sp.changed);tu_cat(m,sizeof m," changed");}
 tu_note(m);
}
void sp_begin(){
 if(!sp.loaded){tu_message("Spelling","The word list could not be loaded.");return;}
 sp.begun=tdoc.has_selection()?tdoc.lo():tdoc.cursor;sp.from=sp.begun;sp.wrapped=false;sp.checked=0;sp.changed=0;
 if(sp.begun>0){const uint32_t keep=sp.begun;while(sp.begun>0&&!spell::is_space(tdoc.text[sp.begun-1]))--sp.begun;sp.from=sp.begun;(void)keep;}
 if(sp_find()){tu.modal=TuModal::Spell;tu.menu=-1;}
 else tu_message("Spelling","No misspelled words found.");
}
void sp_next(uint32_t after){sp.from=after;if(!sp_find())sp_finish();}
void sp_change(){
 if(sp.nsug==0||sp.sel<0||uint32_t(sp.sel)>=sp.nsug)return;
 const char* r=sp.sug[sp.sel];uint32_t n=0;while(r[n])++n;
 if(!tdoc.edit(sp.ws,sp.we-sp.ws,reinterpret_cast<const uint8_t*>(r),n,tuey::Kind::Other)){tu_note("Document is full (256 KB limit)");return;}
 ++sp.changed;sp_next(sp.ws+n);
}
void sp_action(int i){
 if(i==0)sp_change();
 else if(i==1)sp_next(sp.we);
 else if(i==2){sp_dict.ignore(sp.word,sp.we-sp.ws);sp_next(sp.we);}
 else if(i==3){
  sp_dict.add_mine(sp.word,sp.we-sp.ws);
  if(!sp_save_words())tu_note("Could not save your word list");
  sp_next(sp.we);
 }
 else sp_finish();
}
void sp_paint(const Window& w){
 const TuRect r=sp_rect(w);
 box(r.x-2,r.y-2,r.w+4,r.h+4,0x101820);box(r.x,r.y,r.w,r.h,0x23303b);box(r.x,r.y,r.w,28,0x3d718a);
 tu_label(r.x+10,r.y+4,"Spelling",0xffffff,(r.w-20)/10);
 tu_label(r.x+16,r.y+42,"Not in the dictionary:",0xb7c7d1,(r.w-32)/10);
 tu_label(r.x+16,r.y+68,sp.word,0xffd27f,(r.w-32)/10);
 tu_label(r.x+16,r.y+104,sp.nsug?"Change it to:":"No suggestions.",0xb7c7d1,(r.w-32)/10);
 for(uint32_t i=0;i<sp.nsug;++i){
  const TuRect b=sp_row(r,int(i));
  if(int(i)==sp.sel)box(b.x,b.y,b.w,b.h,0x426f87);
  tu_label(b.x+10,b.y+2,sp.sug[i],0xffffff,(b.w-20)/10);
 }
 tu_label(r.x+16,r.y+r.h-76,"Enter Change  I Ignore  G Ignore all  A Add  Esc Close",0x8fa3b0,(r.w-32)/10);
 for(int i=0;i<5;++i){const TuRect b=sp_button(r,i);tu_button(b.x,b.y,b.w,sp_labels[i],i==0&&sp.nsug>0);}
}
void sp_key(char c){
 if(c==27){sp_finish();return;}
 if(c==1&&sp.sel>0)--sp.sel;
 else if(c==2&&sp.sel+1<int(sp.nsug))++sp.sel;
 else if(c=='\n')sp_change();
 else if(c=='i'||c=='I')sp_action(1);
 else if(c=='g'||c=='G')sp_action(2);
 else if(c=='a'||c=='A')sp_action(3);
 else if(c>='1'&&c<='5'&&uint32_t(c-'1')<sp.nsug){sp.sel=c-'1';sp_change();}
}
void sp_click(const Window& w){
 const TuRect r=sp_rect(w);
 for(uint32_t i=0;i<sp.nsug;++i){const TuRect b=sp_row(r,int(i));if(hit(b.x,b.y,b.w,b.h)){sp.sel=int(i);return;}}
 for(int i=0;i<5;++i){const TuRect b=sp_button(r,i);if(hit(b.x,b.y,b.w,b.h)){sp_action(i);return;}}
}
// ---- the right-click menu on a misspelled word (items are made in kernel/ctx_tuey.inc) ---------------------------------
static char sp_ctx_label[5][spell::max_word+8];
// Adds the suggestions for the misspelled word at the caret to the menu being built.
void sp_context_items(){
 sp.typing=false;sp.nsug=0;
 if(!sp.live||!sp.loaded||tdoc.has_selection())return;
 spell::Span s;const uint32_t at=tdoc.cursor;
 if(!spell::next_word(tdoc.text,tdoc.len,at>0?at-1:0,s)||s.s>at||at>s.e)return;
 if(sp_dict.known_text(tdoc.text,s))return;
 sp.ws=s.s;sp.we=s.e;const uint32_t n=s.e-s.s;
 for(uint32_t i=0;i<n;++i)sp.word[i]=char(tdoc.text[s.s+i]);sp.word[n]=0;
 sp.nsug=sp_dict.suggest(sp.word,n,sp.sug,5);
 for(uint32_t i=0;i<sp.nsug;++i){spell::match_case(sp.word,n,sp.sug[i]);copystr(sp_ctx_label[i],sp.sug[i],sizeof sp_ctx_label[i]);ctx_add(sp_ctx_label[i],"",TC_SPELL_PICK0+int(i));}
 if(sp.nsug==0)ctx_add("(No suggestions)","",-1,false);
 ctx_sep();ctx_add("Ignore All","",TC_SPELL_IGNORE);ctx_add("Add to Dictionary","",TC_SPELL_ADD);ctx_sep();
}
// 0.66.37: true when the pointer is over a misspelled word (the paw pointer; the same test as the right-click menu above).
uint32_t tu_pos_at_pointer(const TuView& v,bool clamp_scroll);
bool sp_over_misspelled(const Window& w){
 if(!sp.live||!sp.loaded||tu.modal!=TuModal::None||tu.menu>=0)return false;
 const TuView v=tu_view_of(w);
 if(!hit(v.paper_x,v.paper_y,v.paper_w-tu_sbw,v.paper_h))return false;
 const uint32_t at=tu_pos_at_pointer(v,false);
 spell::Span s;
 if(!spell::next_word(tdoc.text,tdoc.len,at>0?at-1:0,s)||s.s>at||at>s.e)return false;
 return !sp_dict.known_text(tdoc.text,s);
}
void sp_ctx_pick(int i){
 if(i<0||uint32_t(i)>=sp.nsug)return;
 const char* r=sp.sug[i];uint32_t n=0;while(r[n])++n;
 if(sp.we>tdoc.len||!tdoc.edit(sp.ws,sp.we-sp.ws,reinterpret_cast<const uint8_t*>(r),n,tuey::Kind::Other))return;
 tdoc.cursor=tdoc.anchor=sp.ws+n;tdoc.goal=tuey::none;tu.follow=true;
}
void sp_ctx_ignore(){sp_dict.ignore(sp.word,sp.we-sp.ws);}
void sp_ctx_add(){sp_dict.add_mine(sp.word,sp.we-sp.ws);if(!sp_save_words())tu_note("Could not save your word list");}
