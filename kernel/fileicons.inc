// The icon view of Files (0.97.0): the big pictures, the names under them, and which folder is shown which way. apps/user/files_app.cpp asks for them with
//   115 fm_view(path,op) op 0: ask, 1: as a list, 2: as icons -> 0 list, 1 icons      116 fm_icon(UFmIcon*): a picture with its name below
// Every folder keeps its own way (VIEWS.TXT in the person's folder, "I path" or "L path" a line). Apps, Games and My Programs are icons until told otherwise.
// Included inside namespace gui by kernel/desktop.inc, after start_menu.inc. The pictures: tools/make_file_icons.py.
extern "C" const uint8_t fi_folder[],fi_file[],fi_text[],fi_sheet[],fi_music[],fi_picture[],fi_code[],fi_pdf[],fi_program[],fi_mokicode[],fi_console[],fi_studio[],fi_navigator[],fi_solitaire[],fi_hearts[],fi_blackjack[],fi_bowling[],fi_flight[],fi_saver[];
struct UFmIcon{int32_t x,y,w,dir;char name[128];};
constexpr int fi_text_y=66,fi_line=16;                                   // the first line of the name stands here, below the top
char fv_text[8192];unsigned fv_n=0;char fv_of[64]="";                      // VIEWS.TXT of the person who is logged in
void fv_load(){
 char f[64];accounts::personal_file(session.in?&session:nullptr,"VIEWS.TXT",f,sizeof f);if(jfs::same(f,fv_of))return;
 copystr(fv_of,f,sizeof fv_of);fv_n=0;fv_text[0]=0;if(!filesystem.mounted)return;
 const int id=filesystem.resolve(f);if(id<0||filesystem.entries()[id].kind!=1)return;const uint64_t n=filesystem.entries()[id].size;
 if(n&&n<sizeof fv_text&&filesystem.read_at(unsigned(id),0,fv_text,size_t(n)))fv_n=unsigned(n);
 fv_text[fv_n]=0;}
// The line about this folder, or -1; `end` is behind its line end.
int fv_line(const char* p,unsigned& end){
 const unsigned l=unsigned(jfs::length(p));
 for(unsigned i=0;i<fv_n;){
  unsigned e=i;while(e<fv_n&&fv_text[e]!='\n')++e;
  bool same=e-i==l+2;for(unsigned k=0;k<l&&same;++k)same=jfs::fold(fv_text[i+2+k])==jfs::fold(p[k]);
  end=e<fv_n?e+1:e;if(same)return int(i);
  i=end;}
 return -1;}
bool fv_usual(const char* p){return jfs::same(p,"C:\\APPS")||jfs::same(p,"C:\\GAMES")||jfs::same(p,"C:\\PROGRAMS");}
bool fv_icons(const char* p){fv_load();unsigned e;const int i=fv_line(p,e);return i<0?fv_usual(p):fv_text[i]=='I';}
void fv_set(const char* p,bool icons){
 if(fv_icons(p)==icons)return;
 unsigned e;const int i=fv_line(p,e);if(i>=0){for(unsigned k=e;k<fv_n;++k)fv_text[unsigned(i)+k-e]=fv_text[k];fv_n-=e-unsigned(i);}
 const unsigned l=unsigned(jfs::length(p))+3;
 if(fv_usual(p)!=icons&&l<sizeof fv_text/2){
  while(fv_n+l+1>sizeof fv_text){unsigned k=0;while(k<fv_n&&fv_text[k]!='\n')++k;++k;for(unsigned j=k;j<fv_n;++j)fv_text[j-k]=fv_text[j];fv_n=k<fv_n?fv_n-k:0;}      // full: the oldest goes
  fv_text[fv_n++]=icons?'I':'L';fv_text[fv_n++]=' ';for(const char* q=p;*q;++q)fv_text[fv_n++]=*q;fv_text[fv_n++]='\n';}
 fv_text[fv_n]=0;if(filesystem.mounted&&!filesystem.failed)filesystem.store_text(fv_of,fv_text,fv_n);}
bool fi_ends(const char* n,const char* e){const size_t a=jfs::length(n),b=jfs::length(e);return a>b&&jfs::same(n+a-b,e);}
struct FiKind{const char* end;const uint8_t* p;};struct FiOwn{const char* file;const char* name;const uint8_t* p;};
const FiOwn fi_own[]={{"CALC.APP","Calculator",calc_icon_48},{"PLAYER.APP","Player",player_icon_48},{"BROWSER.APP","Browser",web_icon_48},{"NETWORK.APP","My Network",lan_icon_48},{"SETTINGS.APP","Control Panel",settings_icon_48},{"RUTH.APP","Ruth",ruth_icon_48},
 {"WORDSMITH.APP","Wordsmith",tuey_icon_48},{"BOOKKEEPER.APP","Bookkeeper",book_icon_48},{"STUDIO.APP","Moki Studio",fi_studio},{"FILES.APP","Files",fi_navigator},{"CONSOLE.APP","Console",fi_console},{"SOLITAIRE.APP","Solitaire",fi_solitaire},
 {"HEARTS.APP","Hearts",fi_hearts},{"BLACKJACK.APP","Blackjack",fi_blackjack},{"BOWLING.APP","Bowling",fi_bowling},{"FLIGHT.APP","Moki Flight",fi_flight},{"SAVER.APP","Screen Saver",fi_saver},{"EDIT.APP","Edit",fi_text},{"MOKICODE.APP","Moki Code",fi_mokicode},{"SETLIST.APP","Set List",nullptr}};
// What stands under a program's picture: its own name, or that of its file without .APP ("BALL.APP" -> "Ball"). Everything else has its whole name.
void fi_shown(const char* n,char* out,unsigned cap){
 copystr(out,n,cap);if(!fi_ends(n,".APP"))return;
 for(const auto& o:fi_own)if(jfs::same(n,o.file)){copystr(out,o.name,cap);return;}
 out[jfs::length(out)-4]=0;bool small=false;for(const char* p=out;*p;++p)if(*p>='a'&&*p<='z')small=true;
 if(!small)for(char* p=out+1;*p;++p)if(*p>='A'&&*p<='Z'&&p[-1]!=' '&&p[-1]!='_'&&p[-1]!='-')*p=char(*p+32);}
void fi_picture_of(const char* n,bool dir,int x,int y){
 if(dir){tu_rgba(x,y,fi_folder,48);return;}
 if(fi_ends(n,".APP")){
  for(const auto& o:fi_own)if(o.p&&jfs::same(n,o.file)){tu_rgba(x,y,o.p,48);return;}
  // a program of the person's own: a window with its first letter, in a color that belongs to the name
  tu_rgba(x,y,fi_program,48);unsigned h=0;for(const char* q=n;*q;++q)h=h*31+uint8_t(jfs::fold(*q));
  constexpr uint32_t colors[]={0x2f6f9e,0xb5473a,0x3f8f5b,0x7a52c7,0xb8741a,0x1f8a8a,0xa83f7f,0x5a6b1f};
  const char t[2]={jfs::fold(n[0]),0};const auto st=tuey::with_size(tuey::Style(tuey::default_style|tuey::st_bold),5);tu_text(x+24-tu_text_width(st,t)/2,y+36,st,t,colors[h%8]);return;}
 const FiKind kinds[]={{".TXT",fi_text},{".MD",fi_text},{".DOC",fi_text},{".DOCX",fi_text},{".TUI",fi_text},{".RTF",fi_text},{".LOG",fi_text},{".WAV",fi_music},{".MP3",fi_music},{".MID",fi_music},{".FLAC",fi_music},{".OGG",fi_music},{".M4A",fi_music},{".CDA",fi_music},
  {".JPG",fi_picture},{".JPEG",fi_picture},{".PNG",fi_picture},{".BMP",fi_picture},{".GIF",fi_picture},{".PPM",fi_picture},{".BKP",fi_sheet},{".CSV",fi_sheet},{".XLSX",fi_sheet},{".XLS",fi_sheet},{".PDF",fi_pdf},
  {".C",fi_code},{".H",fi_code},{".CPP",fi_code},{".JS",fi_code},{".BAS",fi_code},{".HTM",fi_code},{".HTML",fi_code},{".CSS",fi_code},{".PY",fi_code},{".EXE",fi_program}};
 for(const auto& k:kinds)if(fi_ends(n,k.end)){tu_rgba(x,y,k.p,48);return;}
 tu_rgba(x,y,fi_file,48);}
// The name in at most two lines, broken after a space or a sign where there is one; what does not fit ends in "..."
void fi_name(const char* n,int x,int y,int w){
 const auto st=tuey::with_size(tuey::default_style,2);char a[132],b[136];
 const auto fits=[&](const char* s,unsigned k){char t[132];for(unsigned i=0;i<k;++i)t[i]=s[i];t[k]=0;return tu_text_width(st,t)<=w;};
 const unsigned len=unsigned(jfs::length(n));unsigned k=len;while(k>1&&!fits(n,k))--k;
 if(k<len){unsigned q=k;while(q>k/2&&!(n[q-1]==' '||n[q-1]=='_'||n[q-1]=='-'||n[q]=='.'||n[q]=='('))--q;if(q>k/2)k=q;}
 for(unsigned i=0;i<k;++i)a[i]=n[i];a[k]=0;tu_text(x+(w-tu_text_width(st,a))/2,y,st,a,0xf4f7f9);
 while(n[k]==' ')++k;if(k>=len)return;
 unsigned m=len-k;copystr(b,n+k,sizeof b);while(m>1&&tu_text_width(st,b)>w){--m;b[m]='.';b[m+1]='.';b[m+2]='.';b[m+3]=0;}
 tu_text(x+(w-tu_text_width(st,b))/2,y+fi_line,st,b,0xf4f7f9);}
