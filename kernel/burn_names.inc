// The titles of a music CD (0.111.0): the box between "Music CD" and "Burn", where the album, the artist and each song get their names. include/cdtext.hpp makes them ready for
// the disc, include/burn.hpp writes them. What was typed is kept in CDTITLES.TXT in the person's folder, so that a second disc, or one that went wrong, needs no typing again.
// Included by kernel/file_manager.inc.
struct BurnNames{int at=0,cur=0,top=0,x=0,w=0;const char* problem=nullptr;bool can=false,typed=false;};BurnNames bn;
char bn_file[72000];                                                    // CDTITLES.TXT: A, P, W, N the disc (album, artist, songwriter, note); for each song S its file, then T, P, W
constexpr int bn_first=136,bn_row=26,bn_kinds=cdtext::Whats;
int bn_songs(){return int(burner::job.tracks);}
int bn_cells(){return 4+bn_kinds*bn_songs();}
char* bn_text(int i){auto& t=burner::job.text;return i<3?t.disc[i]:i==3?t.note:t.song[(i-4)/bn_kinds][(i-4)%bn_kinds];}
int bn_rows(const Window& w){const int n=(w.h-38-34-bn_first)/bn_row;return n<1?1:n;}
// Where cell i stands on the screen; false: it is scrolled away
bool bn_place(const Window& w,int i,int& x,int& y,int& wide){
 const int all=w.w-28;
 if(i<4){const int half=all/2;x=w.x+14+(i&1?half+10:0)+110;wide=half-10-110;y=w.y+44+(i/2)*32;return true;}
 const int row=(i-4)/bn_kinds-bn.top,k=(i-4)%bn_kinds,room=all-34-64,side=room*28/100,title=room-2*side;
 if(row<0||row>=bn_rows(w))return false;
 y=w.y+bn_first+row*bn_row;x=w.x+14+34+(k==0?0:k==1?title:title+side);wide=(k==0?title:side)-6;return true;}
void bn_go(int i){
 if(i<0)i=0;
 if(i>=bn_cells())i=bn_cells()-1;
 bn.at=i;bn.cur=int(jfs::length(bn_text(i)));const int rows=bn_rows(windows[1]);
 if(i>=4){const int r=(i-4)/bn_kinds;if(r<bn.top)bn.top=r;if(r>=bn.top+rows)bn.top=r-rows+1;}
 dirty=true;}
int bn_start(int wide){const int n=(wide-12)/10;return bn.cur>=n?bn.cur-n+1:0;}                                                                   // a long text moves to the left under the cursor
void bn_time(char* out,unsigned cap,uint64_t sectors){out[0]=0;burner::put_time(out,cap,(sectors+74)/75*1000);}
void bn_paint(Window& w){
 static const char* const top[4]={"Album","Artist","Songwriter","Note"};auto& j=burner::job;const int buttons=w.y+w.h-38;
 for(int i=0;i<bn_cells();++i){
  int x,y,wide;if(!bn_place(w,i,x,y,wide))continue;
  const bool on=i==bn.at;if(i<4)label(x-110,y+2,top[i]);
  if(on)box(x-2,y-1,wide+4,26,0x4f8aa8);
  box(x,y,wide,24,0x15232d);
  const char* s=bn_text(i);const int from=on?bn_start(wide):0,room=(wide-12)/10;
  if(!s[0]&&!on&&i>=4&&(i-4)%bn_kinds)label(x+6,y+2,j.text.disc[(i-4)%bn_kinds],0x71838f,room);                                         // nothing of its own: the album's, in grey
  else label(x+6,y+2,s+from,0xffffff,room);
  if(on)box(x+5+(bn.cur-from)*10,y+3,2,18,0xffda7b);}
 int x,y,wide;static const char* const head[bn_kinds]={"Song title","Artist","Songwriter"};const int keep=bn.top;
 for(int k=0;k<bn_kinds;++k)if(bn_place(w,4+bn.top*bn_kinds+k,x,y,wide))label(x+6,w.y+bn_first-24,head[k],0xa8bcc8,wide/10);
 label(w.x+w.w-14-60,w.y+bn_first-24,"Length",0xa8bcc8);
 for(int r=0;r<bn_rows(w)&&keep+r<bn_songs();++r){char t[24]="";const int yy=w.y+bn_first+r*bn_row+2;number_line(t,sizeof t,"",unsigned(keep+r+1),"");label(w.x+14,yy,t,0xa8bcc8);bn_time(t,sizeof t,j.track[keep+r].sectors);label(w.x+w.w-14-int(jfs::length(t))*10,yy,t);}
 if(bn.problem)label(w.x+14,buttons-26,bn.problem,0xffb070,(w.w-28)/10);
 else label(w.x+14,buttons-26,bn_songs()>bn_rows(w)?"MOKI measures the lengths. More songs: arrow keys or the wheel.":"MOKI measures the lengths. Players show them by themselves.",0xa8bcc8,(w.w-28)/10);
 button(w.x+w.w-292,buttons,84,"Cancel");button(w.x+w.w-198,buttons,104,"No titles");button(w.x+w.w-84,buttons,72,"Next");}
// ---- CDTITLES.TXT ----
void bn_where(char* f,unsigned cap){accounts::personal_file(session.in?&session:nullptr,"CDTITLES.TXT",f,cap);}
void bn_keep(){
 auto& j=burner::job;unsigned n=0;const auto line=[&](char k,const char* s){if(n+jfs::length(s)+4>sizeof bn_file)return;bn_file[n++]=k;bn_file[n++]=' ';while(*s)bn_file[n++]=*s++;bn_file[n++]='\n';};
 line('A',j.text.disc[0]);line('P',j.text.disc[1]);line('W',j.text.disc[2]);line('N',j.text.note);
 for(unsigned i=0;i<j.tracks;++i){line('S',j.track[i].path);line('T',j.text.song[i][0]);line('P',j.text.song[i][1]);line('W',j.text.song[i][2]);}
 char f[64];bn_where(f,sizeof f);if(filesystem.mounted&&!filesystem.failed&&!filesystem.store_text(f,bn_file,n))log("BURN: the titles could not be kept\n");}
void bn_fill(){                                                         // names from the files; what was typed for the same songs before comes back
 auto& j=burner::job;auto& t=j.text;t.clear();for(unsigned i=0;i<j.tracks;++i)cdtext::from_name(j.track[i].path,t.song[i][0]);
 char f[64];bn_where(f,sizeof f);if(!filesystem.mounted)return;
 const int id=filesystem.resolve(f);if(id<0||filesystem.entries()[id].kind!=1)return;
 const uint64_t n=filesystem.entries()[id].size;if(!n||n>=sizeof bn_file||!filesystem.read_at(unsigned(id),0,bn_file,size_t(n)))return;
 bn_file[n]=0;bool known=false;
 for(int pass=0;pass<2;++pass){                                         // first: is one of these songs in there? Then the album is most likely the same
  bool of_disc=true;int song=-1;
  for(uint64_t i=0;i<n;){
   uint64_t e=i;while(e<n&&bn_file[e]!='\n')++e;
   const char k=bn_file[i];const char c=bn_file[e];bn_file[e]=0;const char* s=e>i+1?bn_file+i+2:"";
   if(k=='S'){of_disc=false;song=-1;for(unsigned q=0;q<j.tracks&&song<0;++q)if(jfs::same(j.track[q].path,s))song=int(q);known|=song>=0;}
   else if(pass){
    char* to=of_disc?k=='A'&&known?t.disc[0]:k=='P'?t.disc[1]:k=='W'&&known?t.disc[2]:k=='N'&&known?t.note:nullptr:song<0?nullptr:k=='T'?t.song[song][0]:k=='P'?t.song[song][1]:k=='W'?t.song[song][2]:nullptr;
    if(to){unsigned o=0;for(;s[o]&&o+1<cdtext::room;++o)to[o]=s[o]>=32&&s[o]<127?s[o]:'?';to[o]=0;}}
   bn_file[e]=c;i=e+1;}}}
// ---- coming and going ----
void bn_open(){
 show_dialog("Titles for the CD","");file_dialog=FileDialog::BurnNames;auto& w=windows[1];bn.problem=nullptr;bn.top=0;
 if(!w.max){bn.x=w.x;bn.w=w.w;const int rows=bn_songs()<4?4:bn_songs()>14?14:bn_songs();w.w=980;w.h=bn_first+rows*bn_row+34+38;fit(w);w.x=(width-w.w)/2;if(w.y>(height-panel-w.h)/2)w.y=(height-panel-w.h)/2;}
 bn_go(0);}
void bn_leave(){if(bn.typed)bn_keep();bn.typed=false;auto& w=windows[1];if(bn.w&&!w.max){w.w=bn.w;w.x=bn.x;fit(w);}bn.w=0;}
void burn_confirm();
void bn_cancel(){bn_leave();burn_quit();close_file_dialog();}
void bn_next(bool with){
 auto& j=burner::job;if(with&&!j.text.any(j.tracks))with=false;
 if(with&&!j.text.build(j.tracks)){bn.problem="That is more text than fits on a CD. Make some of it shorter.";dirty=true;return;}
 j.titles=with;bn_leave();burn_confirm();}
void bn_click(){
 auto& w=windows[1];const int b=w.y+w.h-38;
 if(hit(w.x+w.w-36,w.y,36,30)||hit(w.x+w.w-292,b,84,30)){bn_cancel();return;}
 if(hit(w.x+w.w-198,b,104,30)){bn_next(false);return;}
 if(hit(w.x+w.w-84,b,72,30)){bn_next(true);return;}
 for(int i=0;i<bn_cells();++i){int x,y,wide;if(!bn_place(w,i,x,y,wide)||!hit(x,y,wide,24))continue;
  const int from=i==bn.at?bn_start(wide):0;bn_go(i);const int c=from+(pointer_x-x-1)/10;if(c<bn.cur)bn.cur=c<0?0:c;return;}}
void bn_wheel(int ticks){const int most=bn_songs()-bn_rows(windows[1]);bn.top-=ticks*2;if(bn.top>most)bn.top=most;if(bn.top<0)bn.top=0;dirty=true;}
void bn_key(char c){
 char* s=bn_text(bn.at);const int n=int(jfs::length(s)),i=bn.at;dirty=true;   // (the keys are those of the New Folder box, and Tab)
 if(c==27){bn_cancel();return;}
 if(c=='\t'){bn_go(key_shift?i-1:i+1<bn_cells()?i+1:0);return;}
 if(c=='\n'){bn_go(i<4?i+1:i+bn_kinds<bn_cells()?i+bn_kinds:i);return;}    // down the list, for typing one title after another
 if(c==1){bn_go(i<2?i:i<4?i-2:i<4+bn_kinds?2:i-bn_kinds);return;}
 if(c==2){bn_go(i<2?i+2:i<4?4:i+bn_kinds<bn_cells()?i+bn_kinds:i);return;}
 if(c==12||c==13){const int step=bn_rows(windows[1])*bn_kinds,k=i<4?0:(i-4)%bn_kinds;const int to=(i<4?4:i)+(c==12?-step:step);bn_go(to<4?4+k:to>=bn_cells()?bn_cells()-bn_kinds+k:to);return;}
 if(c==3){if(bn.cur)--bn.cur;return;}
 if(c==4){if(bn.cur<n)++bn.cur;return;}
 if(c==5){bn.cur=0;return;}
 if(c==6){bn.cur=n;return;}
 if((c==8&&bn.cur>0)||(c==7&&bn.cur<n)){if(c==8)--bn.cur;for(int k=bn.cur;k<n;++k)s[k]=s[k+1];bn.problem=nullptr;bn.typed=true;}
 else if(c>=32&&c<=126){if(n+1>=int(cdtext::room)){bn.problem="A text on a CD here has at most 63 letters.";return;}for(int k=n;k>=bn.cur;--k)s[k+1]=s[k];s[bn.cur++]=c;bn.problem=nullptr;bn.typed=true;}
 if(i>=4){const int r=(i-4)/bn_kinds,rows=bn_rows(windows[1]);if(r<bn.top)bn.top=r;if(r>=bn.top+rows)bn.top=r-rows+1;}}                 // typing brings its line back into sight
