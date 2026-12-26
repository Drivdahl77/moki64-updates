// DIR with the MS-DOS switches. Included by patterns.inc, before pattern_command.
//
//   DIR [drive:][path][filename] [/P] [/W] [/D] [/S] [/B] [/L] [/X] [/C] [/N] [/4]
//       [/A[[:]attributes]] [/O[[:]sortorder]] [/T[[:]timefield]]
//
// Switches can be written together (DIR /S/W) or straight after the command (DIR/W), and a
// switch can be turned off with a minus (DIR /-C). With no switches the listing is the one
// MOKI64 has always shown, except that sizes now have thousands separators (/-C removes them).
//
// C: (JoeFS) keeps no short names or attribute bits, so on C: /X is left out and only the D
// (directory) attribute can match. Since 0.27.0 C: keeps created and written dates; files from
// before 0.27.0 show a blank date.
// B: (FAT32) has all of them.
void console_size(unsigned& columns,unsigned& lines);   // the console, or the Console window

namespace dirx {
constexpr unsigned max_items=8192,max_pending=512,max_line=2048;
constexpr uint8_t at_readonly=0x01,at_hidden=0x02,at_system=0x04,at_dir=0x10,at_archive=0x20;
struct Item {char name[256];char alias[13];uint64_t size;uint32_t cluster;unsigned id;bool dir,match;uint8_t attr;uint16_t date,time;};
#include "console_tint.hpp"
struct Options {
 bool color=false,longfmt=false,plain=false;   // 0.49.0: LS is DIR with colours
 bool pause=false,wide=false,down=false,sub=false,bare=false,lower=false,commas=true,alias=false,help=false;
 uint8_t need=0,refuse=at_hidden|at_system;      // DOS hides hidden and system files unless /A says otherwise
 char order[8]={'G','N'};bool reverse[8]{};unsigned keys=2;
 char time='W';
};
struct Pending {char path[1024];unsigned id;uint32_t cluster;};
static Item items[max_items];static unsigned count=0,order[max_items];static bool truncated=false;
static Pending pending[max_pending];static unsigned pending_count=0;static bool pending_full=false;
static Options opt;static bool on_b=false,stopped=false,dated=false;   // dated: a C: item has a date (0.27.0)
static uint8_t line_tint[max_line];static uint8_t cur_tint=0;
static char line[max_line];static unsigned line_len=0,lines_shown=0,screen_cols=80,screen_rows=25;
static uint64_t total_files=0,total_dirs=0,total_bytes=0;static unsigned dirs_listed=0;

static bool pattern_given=false;
void copy_name(char* d,const char* s,size_t cap){size_t i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}

// ---- output: whole lines, counted for /P --------------------------------------------------------
void put(const char* s){while(*s&&line_len+1<max_line){line_tint[line_len]=cur_tint;line[line_len++]=*s++;}}
void put_char(char c){if(line_len+1<max_line){line_tint[line_len]=cur_tint;line[line_len++]=c;}}
void pad(unsigned to){while(line_len<to&&line_len+1<max_line){line_tint[line_len]=0;line[line_len++]=' ';}}
void put_name(const char* p){
 const char* hex="0123456789ABCDEF";
 for(;*p;++p){unsigned c=uint8_t(*p);
  if(c>=32&&c<127){char x=char(c);if(opt.lower&&x>='A'&&x<='Z')x=char(x+32);put_char(x);}
  else{put_char('[');put_char(hex[c>>4]);put_char(hex[c&15]);put_char(']');}}
}
unsigned name_width(const char* p){unsigned n=0;for(;*p;++p)n+=(uint8_t(*p)>=32&&uint8_t(*p)<127)?1:4;return n;}
void wait_page(){
 say("PRESS ANY KEY TO CONTINUE . . .");
 char c;for(;;){c=key();if(c)break;asm volatile("pause");}
 if(c==27){say("\nCANCELLED.\n");stopped=true;}else say("\n");
 lines_shown=0;
}
void end_line(){
 if(stopped){line_len=0;return;}
 line[line_len]=0;
 if(opt.color){   // say each run of one colour on its own, then back to normal
  for(unsigned i=0;i<line_len;){unsigned j=i;const uint8_t t=line_tint[i];char piece[max_line];unsigned n=0;
   while(j<line_len&&line_tint[j]==t)piece[n++]=line[j++];
   piece[n]=0;console_tint=t;say(piece);i=j;}
  console_tint=0;
 }else say(line);
 say("\n");
 lines_shown+=line_len/(screen_cols?screen_cols:80)+1;line_len=0;
 if(opt.pause&&lines_shown+1>=screen_rows)wait_page();
}
void text_line(const char* s){put(s);end_line();}
void put_number(uint64_t v,bool commas){
 char digits[32];unsigned n=0;do{digits[n++]=char('0'+v%10);v/=10;}while(v);
 for(unsigned i=n;i>0;--i){put_char(digits[i-1]);if(commas&&i>1&&(i-1)%3==0)put_char(',');}
}
unsigned number_width(uint64_t v,bool commas){unsigned n=0;do{++n;v/=10;}while(v);return commas?n+(n-1)/3:n;}
void put_right(uint64_t v,unsigned width){for(unsigned w=number_width(v,opt.commas);w<width;++w)put_char(' ');put_number(v,opt.commas);}
void put_two(unsigned v){put_char(char('0'+v/10%10));put_char(char('0'+v%10));}
void put_date(uint16_t date,uint16_t time){
 if(!date){pad(line_len+17);return;}
 put_number(1980u+(date>>9),false);put_char('-');put_two((date>>5)&15);put_char('-');put_two(date&31);
 put("  ");put_two(time>>11);put_char(':');put_two((time>>5)&63);
}

// ---- switches -------------------------------------------------------------------------------------
// The colour of a name in LS: folders blue, system magenta, hidden grey, read-only yellow, programs green.
uint8_t tint_of(const Item& it){
 if(!opt.color)return 0;
 if(it.dir)return 1;
 if(it.attr&at_system)return 3;
 if(it.attr&at_hidden)return 2;
 if(it.attr&at_readonly)return 4;
 unsigned dot=0,n=0;for(;it.name[n];++n)if(it.name[n]=='.')dot=n+1;
 if(dot){const char* e=it.name+dot;
  const char* programs[]={"EXE","COM","BAT","MOK","SH"};
  for(const char* pr:programs){const char* a=e;const char* b=pr;while(*a&&jfs::fold(*a)==*b){++a;++b;}if(!*a&&!*b)return 5;}}
 return 0;
}
void put_attr(uint8_t a){put_char(a&at_dir?'D':'-');put_char(a&at_readonly?'R':'-');put_char(a&at_hidden?'H':'-');put_char(a&at_system?'S':'-');put_char(a&at_archive?'A':'-');}
bool switch_letter(char c){c=jfs::fold(c);return c=='P'||c=='W'||c=='D'||c=='S'||c=='B'||c=='L'||c=='A'||c=='O'||c=='T'||c=='C'||c=='X'||c=='N'||c=='4'||c=='Q'||c=='R'||c=='?';}
uint8_t attribute_bit(char c){switch(jfs::fold(c)){case 'D':return at_dir;case 'R':return at_readonly;case 'H':return at_hidden;case 'S':return at_system;case 'A':return at_archive;}return 0;}
// One switch, without its leading '/'. Returns false if it is not a valid switch.
bool parse_one(const char* s,const char*& unsupported){
 bool off=false;if(*s=='-'){off=true;++s;}
 const char c=jfs::fold(*s);if(!c)return false;const char* rest=s+1;
 auto flag=[&](bool& f){if(*rest)return false;f=!off;return true;};
 switch(c){
  case '?':if(off||*rest)return false;opt.help=true;return true;
  case 'P':return flag(opt.pause);case 'W':return flag(opt.wide);case 'D':return flag(opt.down);
  case 'S':return flag(opt.sub);case 'B':return flag(opt.bare);case 'L':return flag(opt.lower);
  case 'C':return flag(opt.commas);case 'X':return flag(opt.alias);
  case 'N':case '4':return !*rest;                                   // always on in MOKI64
  case 'Q':case 'R':if(*rest)return false;unsupported=c=='Q'?"DIR /Q IS NOT AVAILABLE: MOKI 64 FILES HAVE NO OWNERS.":"DIR /R IS NOT AVAILABLE: MOKI 64 FILES HAVE NO ALTERNATE STREAMS.";return true;
  case 'A':{
   if(off)return false;if(*rest==':')++rest;
   opt.need=0;opt.refuse=0;                                          // /A alone: everything
   for(bool neg=false;*rest;++rest){
    if(*rest=='-'){if(neg)return false;neg=true;continue;}
    const uint8_t bit=attribute_bit(*rest);if(!bit)return false;
    if(neg)opt.refuse|=bit;else opt.need|=bit;neg=false;
   }
   return true;}
  case 'O':{
   if(off)return false;if(*rest==':')++rest;
   if(!*rest){opt.keys=2;opt.order[0]='G';opt.order[1]='N';opt.reverse[0]=opt.reverse[1]=false;return true;}
   unsigned k=0;
   for(bool neg=false;*rest;++rest){
    if(*rest=='-'){if(neg)return false;neg=true;continue;}
    const char o=jfs::fold(*rest);if(o!='N'&&o!='E'&&o!='S'&&o!='D'&&o!='G')return false;
    if(k==8)return false;opt.order[k]=o;opt.reverse[k]=neg;++k;neg=false;
   }
   if(!k)return false;opt.keys=k;return true;}
  case 'T':{
   if(off)return false;if(*rest==':')++rest;
   const char t=jfs::fold(*rest);if((t!='C'&&t!='A'&&t!='W')||rest[1])return false;opt.time=t;return true;}
 }
 return false;
}
// A token such as "/S/W" or "/O:-S". Paths in MOKI64 may also start with '/', so a token that
// does not read as switches is a path ("/Sort" is a folder, "/S" is a switch).
bool parse_switches(const char* token,const char*& unsupported){
 if(token[0]!='/')return false;
 Options saved=opt;const char* saved_unsupported=unsupported;
 char piece[64];const char* p=token;
 while(*p=='/'){
  ++p;unsigned n=0;while(*p&&*p!='/'){if(n+1>=sizeof piece){opt=saved;unsupported=saved_unsupported;return false;}piece[n++]=*p++;}piece[n]=0;
  if(!parse_one(piece,unsupported)){opt=saved;unsupported=saved_unsupported;return false;}
 }
 if(*p){opt=saved;unsupported=saved_unsupported;return false;}
 return true;
}
void help(){
 const char* text[]={
  "DIR [DRIVE:][PATH][PATTERN] [SWITCHES]",
  "  /P  PAUSE AFTER EACH SCREEN (ESC STOPS)   /W  WIDE LIST",
  "  /D  WIDE, SORTED DOWN THE COLUMNS        /S  INCLUDE ALL SUBFOLDERS",
  "  /B  BARE NAMES ONLY (FULL PATHS WITH /S) /L  LOWERCASE NAMES",
  "  /X  SHOW B: SHORT 8.3 NAMES              /-C NO THOUSANDS SEPARATORS",
  "  /A[:]ATTRIBUTES  D FOLDERS  H HIDDEN  S SYSTEM  R READ-ONLY  A ARCHIVE",
  "                   - BEFORE A LETTER MEANS NOT. /A ALONE SHOWS EVERYTHING.",
  "  /O[:]ORDER  N NAME  E EXTENSION  S SIZE  D DATE  G FOLDERS FIRST",
  "              - BEFORE A LETTER REVERSES IT. DEFAULT /O:GN.",
  "  /T[:]C|A|W  DATE SHOWN: CREATED, ACCESSED (AS WRITTEN), WRITTEN",
  "SWITCHES CAN BE JOINED (DIR /S/W) AND TURNED OFF WITH - (DIR /-P).",
  "C: KEEPS DATES AND H/S/R/A ATTRIBUTES (SEE ATTRIB) BUT NO SHORT NAMES; B: HAS THEM ALL.",
  "Example: DIR C:\\DOCS\\*.TXT /S /O:-S"};
 for(const char* t:text)text_line(t);
}

void ls_help(){
 const char* text[]={
  "LS [PATH OR PATTERN] [-L] [-A] [-1]  -  NAMES IN COLOUR, LIKE UNIX LS",
  "  -L  LONG: ATTRIBUTES (D R H S A), DATE, SIZE, NAME     -1  ONE NAME PER LINE",
  "  -A  ALSO HIDDEN AND SYSTEM FILES     DIR'S SWITCHES WORK TOO (LS /S /O:-S)",
  "COLOURS: BLUE FOLDER, GREEN PROGRAM (EXE COM BAT MOK SH), GREY HIDDEN,",
  "         MAGENTA SYSTEM, YELLOW READ-ONLY, WHITE-GREY ORDINARY FILE.",
  "Example: LS -LA C:\\DOCS"};
 for(const char* t:text)text_line(t);
}

// ---- reading a folder ---------------------------------------------------------------------------------
bool add(const Item& it){if(count==max_items){truncated=true;return false;}items[count++]=it;return true;}
bool read_c(unsigned folder,const char* pattern){
 auto& fs=filesystem;count=0;truncated=false;dated=false;
 // 0.66.34: the listing follows the same rules as opening a file: a regular user sees only what they may read
 char base[1100];size_t base_len=0;const bool checked=fs.policy&&!fs.bypass&&fs.path(folder,base,sizeof base-130);
 if(checked){
  if(!fs.policy(base,false)){fs.fail("ACCESS DENIED. THAT BELONGS TO ANOTHER ACCOUNT OR NEEDS A HIGHER LEVEL.");return false;}
  base_len=jfs::length(base);if(base_len&&base[base_len-1]!='\\')base[base_len++]='\\';
 }
 for(unsigned i=1;i<jfs::capacity;++i){
  const auto& e=fs.entries()[i];if(!e.kind||e.parent!=folder)continue;
  if(checked){size_t n=base_len;for(unsigned k=0;e.name[k]&&n+1<sizeof base;++k)base[n++]=e.name[k];base[n]=0;if(!fs.policy(base,false))continue;}
  Item it{};copy_name(it.name,e.name,sizeof it.name);it.size=e.kind==2?0:e.size;it.id=i;it.dir=e.kind==2;
  it.attr=uint8_t((it.dir?at_dir:0)|jfs::attrs(e));it.match=mokie::filename_match(pattern,e.name);
  {const uint32_t d=fat_from_utc(opt.time=='C'?jfs::created(e):jfs::modified(e));it.date=uint16_t(d>>16);it.time=uint16_t(d);if(d)dated=true;}   // 0.27.0
  if(!add(it))break;
 }
 return true;
}
bool read_b(uint32_t cluster,const char* pattern){
 count=0;truncated=false;
 return exchange.list(cluster,[&](const fat32::Entry& e){
  Item it{};copy_name(it.name,e.name,sizeof it.name);copy_name(it.alias,e.alias,sizeof it.alias);
  it.size=e.directory?0:e.size;it.cluster=e.cluster;it.dir=e.directory;it.attr=uint8_t(e.attributes|(e.directory?at_dir:0));
  it.date=opt.time=='C'?e.created_date:e.modified_date;it.time=opt.time=='C'?e.created_time:e.modified_time;
  it.match=mokie::filename_match(pattern,e.name)||(e.alias[0]&&mokie::filename_match(pattern,e.alias));
  return add(it);
 });
}
bool shown(const Item& it){return it.match&&(it.attr&opt.need)==opt.need&&!(it.attr&opt.refuse);}

// ---- sorting --------------------------------------------------------------------------------------------
const char* extension(const char* n){const char* dot=nullptr;for(const char* p=n;*p;++p)if(*p=='.')dot=p;return dot&&dot!=n?dot+1:"";}
int fold_compare(const char* a,const char* b){while(*a&&jfs::fold(*a)==jfs::fold(*b)){++a;++b;}return int(uint8_t(jfs::fold(*a)))-int(uint8_t(jfs::fold(*b)));}
int compare(const Item& x,const Item& y){
 for(unsigned k=0;k<opt.keys;++k){
  int r=0;
  switch(opt.order[k]){
   case 'G':r=x.dir==y.dir?0:x.dir?-1:1;break;
   case 'N':r=fold_compare(x.name,y.name);break;
   case 'E':r=fold_compare(extension(x.name),extension(y.name));break;
   case 'S':r=x.size<y.size?-1:x.size>y.size?1:0;break;
   case 'D':{const uint32_t a=uint32_t(x.date)<<16|x.time,b=uint32_t(y.date)<<16|y.time;r=a<b?-1:a>b?1:0;break;}
  }
  if(r)return opt.reverse[k]?-r:r;
 }
 // Ties: name, then exact bytes, then disk order, so the listing never changes between runs.
 int r=fold_compare(x.name,y.name);if(r)return r;
 const char* a=x.name;const char* b=y.name;while(*a&&*a==*b){++a;++b;}
 if(*a!=*b)return int(uint8_t(*a))-int(uint8_t(*b));
 return x.id<y.id?-1:x.id>y.id?1:0;
}
void sort(){
 for(unsigned i=0;i<count;++i)order[i]=i;
 for(unsigned gap=3280;gap;gap/=3)for(unsigned i=gap;i<count;++i){const unsigned v=order[i];unsigned j=i;while(j>=gap&&compare(items[v],items[order[j-gap]])<0){order[j]=order[j-gap];j-=gap;}order[j]=v;}
}

// ---- printing one folder ------------------------------------------------------------------------------
void print_wide(unsigned* list,unsigned n){
 unsigned widest=0;for(unsigned i=0;i<n;++i){const Item& it=items[list[i]];const unsigned w=name_width(it.name)+(it.dir?2:0);if(w>widest)widest=w;}
 unsigned colw=widest+2;if(colw<16)colw=16;
 unsigned per=screen_cols/colw;if(!per)per=1;           // a row is at most per*colw-2 characters
 const unsigned rows=(n+per-1)/per;
 for(unsigned r=0;r<rows&&!stopped;++r){
  for(unsigned c=0;c<per;++c){
   const unsigned k=opt.down?r+c*rows:r*per+c;if(k>=n)break;
   const Item& it=items[list[k]];const unsigned start=line_len;
   cur_tint=tint_of(it);if(it.dir&&!opt.color)put_char('[');put_name(it.name);if(it.dir&&!opt.color)put_char(']');cur_tint=0;
   if(c+1<per)pad(start+colw);
  }
  while(line_len&&line[line_len-1]==' ')--line_len;
  end_line();
 }
}
// Lists one folder. path: its full path for the heading and for /B /S.
void print_folder(const char* path){
 static unsigned list[max_items];unsigned n=0;uint64_t files=0,dirs=0,bytes=0;
 for(unsigned i=0;i<count;++i){const unsigned k=order[i];if(shown(items[k])){list[n++]=k;if(items[k].dir)++dirs;else{++files;bytes+=items[k].size;}}}
 total_files+=files;total_dirs+=dirs;total_bytes+=bytes;
 if(!n&&(opt.sub||pattern_given))return;                           // only folders with matches
 ++dirs_listed;
 if(opt.bare){
  for(unsigned i=0;i<n&&!stopped;++i){
   if(opt.sub){put(path);if(path[jfs::length(path)-1]!='\\')put_char('\\');}
   cur_tint=tint_of(items[list[i]]);put_name(items[list[i]].name);cur_tint=0;end_line();
  }
  return;
 }
 if(opt.sub&&dirs_listed>1)end_line();                             // a blank line between folders
 if(!opt.plain||opt.sub){put("DIRECTORY OF ");put(path);end_line();}
 if(opt.wide||opt.down)print_wide(list,n);
 else for(unsigned i=0;i<n&&!stopped;++i){
  const Item& it=items[list[i]];
  if(opt.longfmt){put_attr(it.attr);put("  ");}
  if(on_b||dated){put_date(it.date,it.time);put("  ");}   // 0.27.0: C: shows dates once its files have them
  if(it.dir){pad(line_len+9);put("<DIR>");}else put_right(it.size,14);
  put("  ");
  if(opt.alias&&on_b){const unsigned start=line_len;if(fold_compare(it.alias,it.name))put_name(it.alias);pad(start+12);put("  ");}
  cur_tint=tint_of(it);put_name(it.name);cur_tint=0;end_line();
 }
 if(stopped)return;
 if(opt.plain)return;
 put_number(files,opt.commas);put(" FILES, ");put_number(dirs,opt.commas);put(" DIRECTORIES, ");put_number(bytes,opt.commas);put(" BYTES");end_line();
}
void push_subfolders(const char* path){
 // Pushed in reverse, so they come off the stack in listing order.
 for(unsigned i=count;i-->0;){
  const Item& it=items[order[i]];if(!it.dir)continue;
  if(pending_count==max_pending){pending_full=true;return;}
  Pending& p=pending[pending_count];p.id=it.id;p.cluster=it.cluster;
  if(on_b){if(!join_name(path,it.name,p.path)){pending_full=true;continue;}}
  ++pending_count;
 }
}
}  // namespace dirx

bool dir_command(int argc,char** a){
 using namespace dirx;
 opt=Options{};stopped=false;
 const bool ls=jfs::same(a[0],"LS");
 if(ls){opt.color=true;opt.plain=true;opt.wide=true;opt.down=true;}   // LS: names in columns, coloured; -L long, -A everything
line_len=0;lines_shown=0;pending_count=0;pending_full=false;
 total_files=total_dirs=total_bytes=0;dirs_listed=0;
 console_size(screen_cols,screen_rows);if(screen_cols<20)screen_cols=20;if(screen_rows<4)screen_rows=4;
 const char* target=nullptr;const char* unsupported=nullptr;const char* switchlike=nullptr;
 for(int i=1;i<argc;++i){
  if(ls&&a[i][0]=='-'&&a[i][1]){   // Unix style: -l -a -la -1
   bool ok=true;for(const char* q=a[i]+1;*q;++q)if(*q!='l'&&*q!='L'&&*q!='a'&&*q!='A'&&*q!='1')ok=false;
   if(ok){for(const char* q=a[i]+1;*q;++q){if(*q=='l'||*q=='L'){opt.longfmt=true;opt.wide=false;opt.down=false;}else if(*q=='1'){opt.wide=false;opt.down=false;}else{opt.need=0;opt.refuse=0;}}continue;}
  }
  if(parse_switches(a[i],unsupported))continue;
  // If this turns out not to be a path either, it was most likely a mistyped switch.
  if(a[i][0]=='/'){const char f=jfs::fold(a[i][1]);
   if(!f||f=='-'||f=='/'||f=='?'||((switch_letter(f))&&(f=='A'||f=='O'||f=='T'||!a[i][2]||a[i][2]=='/'||a[i][2]==':')))switchlike=a[i];}
  if(target){say("USE DIR [PATH] [SWITCHES]. TYPE DIR /? FOR THE SWITCHES.\n");return true;}
  target=a[i];
 }
 if(opt.help){if(ls)ls_help();else help();return true;}
 if(unsupported){say(unsupported);say("\n");return true;}
 if(!target)target="";
 // Split into a folder and a pattern, as for the other wildcard commands.
 char prefix[1024],leaf[256];const size_t len=jfs::length(target);size_t split=len;
 if(len>=sizeof prefix){say("PATH TOO LONG.\n");return true;}
 while(split&&target[split-1]!='/'&&target[split-1]!='\\'&&target[split-1]!=':')--split;
 jfs::copy(prefix,target,split);prefix[split]=0;
 if(mokie::has_pattern(prefix)){say("WILDCARD DIRECTORIES ARE UNSUPPORTED; USE AN EXPLICIT DIRECTORY.\n");return true;}
 if(len-split>=sizeof leaf){say("PATTERN TOO LONG.\n");return true;}
 jfs::copy(leaf,target+split,len-split+1);
 on_b=bpath(target);
 char root_path[1024];unsigned root_id=0;uint32_t root_cluster=0;
 auto bad_target=[&](const char* error){
  if(switchlike){say("INVALID SWITCH - ");say(switchlike);say("\n");}else{say(error);say("\n");}
  return true;
 };
 if(on_b){
  if(!exchange.mounted){say(exchange.error);say("\n");return true;}
  fat32::Entry e;char full[1024];
  if(!mokie::has_pattern(target)&&exchange_path(target,full)&&exchange.resolve(full,e)&&e.directory){jfs::copy(root_path,full,jfs::length(full)+1);leaf[0]='*';leaf[1]=0;}
  else{
   if(!exchange_path(prefix,root_path))return true;
   if(!exchange.resolve(root_path,e))return bad_target(exchange.error);
   if(!e.directory)return bad_target("NOT A DIRECTORY.");
  }
  root_cluster=e.cluster;
 }else{
  auto& fs=filesystem;if(!fs.mounted){storage_error();return true;}
  int id=-1;
  if(!mokie::has_pattern(target)){id=fs.resolve(target);if(id>=0&&fs.entries()[id].kind==2){leaf[0]='*';leaf[1]=0;}else id=-1;}
  if(id<0){id=fs.resolve(prefix);if(id<0)return bad_target(fs.error);if(fs.entries()[id].kind!=2)return bad_target("PATTERN PARENT IS NOT A DIRECTORY.");}
  root_id=unsigned(id);if(!fs.path(root_id,root_path,sizeof root_path)){storage_error();return true;}
 }
 if(!leaf[0]){leaf[0]='*';leaf[1]=0;}
 // The listing: the folder itself, then (with /S) every folder below it, depth first.
 bool failed=false;pattern_given=leaf[0]!='*'||leaf[1]||mokie::has_pattern(target);   // a pattern or a file name was given
 pending_count=1;copy_name(pending[0].path,root_path,sizeof pending[0].path);pending[0].id=root_id;pending[0].cluster=root_cluster;
 while(pending_count&&!stopped){
  const Pending p=pending[--pending_count];
  char path[1024];
  if(on_b)copy_name(path,p.path,sizeof path);
  else if(!filesystem.path(p.id,path,sizeof path)){failed=true;break;}
  if(on_b?!read_b(p.cluster,leaf):!read_c(p.id,leaf)){if(!truncated){failed=true;break;}}
  sort();
  print_folder(path);
  if(truncated&&!stopped){put("LISTING STOPPED AT 8192 ENTRIES IN THIS FOLDER.");end_line();}
  if(opt.sub)push_subfolders(path);
 }
 if(failed){say(on_b?exchange.error:filesystem.error);say("\n");return true;}
 if(stopped)return true;
 if(pending_full){put("TOO MANY FOLDERS; SOME WERE NOT LISTED.");end_line();}
 if(!dirs_listed){if(switchlike&&!mokie::has_pattern(target)){say("INVALID SWITCH - ");say(switchlike);say("\n");}else say("No matching files.\n");return true;}
 if(opt.bare)return true;
 if(opt.sub){
  end_line();put("TOTAL FILES LISTED:");end_line();
  put_number(total_files,opt.commas);put(" FILES, ");put_number(total_dirs,opt.commas);put(" DIRECTORIES, ");put_number(total_bytes,opt.commas);put(" BYTES");end_line();
 }
 if(!on_b&&!stopped&&!opt.plain){put_number(filesystem.accounting().available*jfs::block_size,opt.commas);put(" BYTES AVAILABLE");end_line();}
 return true;
}
