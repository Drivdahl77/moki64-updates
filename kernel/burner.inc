// Writing CDs in MOKI (0.85.0): include/burn.hpp knows how; this file gives it the disc drive (kernel/optical.inc), the files, and the Console's BURN.
// The buttons are in kernel/file_manager.inc (burn_ask and friends). Included by main.cpp after optical.inc.
namespace burner{
burn::Media in_drive;burn::Job job;hdax::Src from;bool from_open=false,was_blank=false;
bool f_open(const char* p,uint64_t& n){
 if(from_open||is_d_path(p))return false;
 const bool q=hdax::quiet;hdax::quiet=true;hdax::msg_len=0;from=hdax::Src{};from_open=job.music?hdax::src_open(p,from):hdax::raw_open(p,from);hdax::quiet=q;n=from.size;return from_open;}
bool is_song(const char* p){const size_t n=jfs::length(p);return n>4&&(jfs::same(p+n-4,".WAV")||jfs::same(p+n-4,".MP3"));}
bool f_read(uint64_t at,uint8_t* to,unsigned n){return from_open&&hdax::src_read(from,at,to,n)==int(n);}
void f_close(){if(from_open)hdax::src_close(from);from_open=false;}
bool busy(){return job.busy();}
// Before anything else: the drive is ours, and D: is closed for the time being.
bool take(){
 if(optical::wire==optical::Nothing||job.busy())return false;
 was_blank=optical::drive.kind==disc::Kind::Blank;optical::gone();optical::news=2;optical::forget_disc(true);in_drive=burn::Media{};job.d=&optical::drive;job.out=&optical::packet_out;job.files={f_open,f_read,f_close};job.clear();return true;}
char trouble[400]={};
void say_trouble(const char* a,const char* b=""){unsigned n=0;const char* const both[2]={a,b};for(const char* s:both)for(;*s&&n+1<sizeof trouble;++s)trouble[n++]=*s;trouble[n]=0;}
const char* leaf(const char* p){const char* l=p;for(const char* q=p;*q;++q)if(*q=='\\'&&q[1])l=q+1;return l;}
bool add_song(const char* p){if(const char* e=job.add_song(p)){if(!from_open&&hdax::mp3_why)e=hdax::mp3_why;char t[300]="\n";unsigned n=1;for(const char* s=leaf(p);*s&&n<200;++s)t[n++]=*s;t[n++]=' ';for(const char* s=e;*s&&n+1<sizeof t;++s)t[n++]=*s;t[n]=0;say_trouble("This cannot go on a music CD:",t);return false;}return true;}
bool listing_ok=true;
bool add_one(int parent,const char* name,bool dir,uint64_t size,int root){
 if(jfs::length(name)>64&&root<0){say_trouble("This name is too long for a disc (at most 64 letters):\n",name);return listing_ok=false;}
 if(job.tree.add(parent,name,dir,size,root)<0){say_trouble("That is too much at once: a disc made here holds at most 3999 files and folders.");return listing_ok=false;}
 return true;}
bool add_root(const char* p,bool dir){
 auto& t=job.tree;if(t.roots>=burn::max_roots){say_trouble("That is too much at once. Select at most 64 things, or put them in a folder and burn the folder.");return false;}
 uint64_t n=0;if(!dir){if(is_b_path(p)){if(is_z_path(p))n=hook_up(p)&&hooks(p).size?hooks(p).size(p):0;else{fat32::Entry e{};if(!exchange.mounted||!exchange.resolve(p,e)){say_trouble("This is not there any more:\n",p);return false;}n=e.size;}}
  else{const int id=filesystem.resolve(p);if(id<0){say_trouble("This is not there any more:\n",p);return false;}n=filesystem.entries()[id].size;}}
 burn::copy(t.root[t.roots],p,sizeof t.root[0]);listing_ok=true;return add_one(0,leaf(p),dir,n,int(t.roots++));}
// Everything inside the folders, folder by folder; then every place on the disc.
bool fill(){
 auto& t=job.tree;
 for(unsigned i=1;i<t.items;++i){
  if(!t.item[i].dir)continue;
  char p[1024];if(!t.source(i,p,sizeof p)){say_trouble("The folders are too deep for a disc.");return false;}
  listing_ok=true;bool ok;
  if(is_b_path(p))ok=b_list(p,[&](const char* name,bool dir,uint32_t size){return add_one(int(i),name,dir,size,-1);});
  else{const int id=filesystem.resolve(p);ok=id>=0;const auto* e=filesystem.entries();if(ok)for(unsigned k=1;k<jfs::capacity&&listing_ok;++k)if(e[k].kind&&e[k].parent==unsigned(id)&&!(jfs::attrs(e[k])&jfs::attr_system))add_one(int(i),e[k].name,e[k].kind==2,e[k].size,-1);}
  if(!listing_ok)return false;
  if(!ok){say_trouble("This folder could not be read:\n",p);return false;}
 }
 {unsigned f=0;for(unsigned i=1;i<t.items;++i)f+=!t.item[i].dir;if(!f){say_trouble("There are no files in there to burn.");return false;}}
 const uint32_t s=fat_stamp();t.when[0]=uint8_t((s>>25)+80);t.when[1]=uint8_t((s>>21)&15);t.when[2]=uint8_t((s>>16)&31);t.when[3]=uint8_t((s>>11)&31);t.when[4]=uint8_t((s>>5)&63);t.when[5]=uint8_t((s&31)*2);t.when[6]=0;
 if(const char* e=t.layout()){say_trouble(e);return false;}
 return true;}
void name_disc(const char* n){unsigned k=0;auto& l=job.tree.label;for(;*n&&k<16;++n){const char c=char(jfs::fold(*n));if((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c==' '||c=='-')l[k++]=c;}if(!k){for(const char* d="MOKI";*d;++d)l[k++]=*d;}l[k]=0;}
void let_go(){optical::forget_disc((in_drive.blank||was_blank)&&job.state!=burn::State::Failed);}                  // nothing was burned: a blank disc is not announced again
// Is there a disc that can take it? false: `trouble` says why not.
bool look(){
 if(!job.media(in_drive)){say_trouble(job.d->no_disc()?"There is no disc in the drive. Put in a blank CD-R or CD-RW, wait until the drive is quiet, and try again.":"The drive is not ready. Wait until it is quiet and try again.");return false;}
 if(!in_drive.cd){say_trouble("That is a DVD. MOKI can only burn CDs: use a blank CD-R or CD-RW.");return false;}
 if(!in_drive.blank&&!in_drive.rewritable){say_trouble("That disc is already used and cannot be written again. Put in a blank CD-R or CD-RW.");return false;}
 if(in_drive.blank&&in_drive.room&&in_drive.room<job.need()){say_trouble(job.music?"The songs are too long for this disc. Take some off and try again.":"That is too much for this disc. Take some off and try again.");return false;}
 if(!in_drive.blank&&job.need()>359000){say_trouble("That is too much for one CD. Take some off and try again.");return false;}
 job.erase_first=!in_drive.blank;return true;}
void put(char* o,unsigned cap,const char* s){unsigned n=unsigned(jfs::length(o));for(;*s&&n+1<cap;++s)o[n++]=*s;o[n]=0;}
void put(char* o,unsigned cap,uint64_t v){char t[24];unsigned k=0;do{t[k++]=char('0'+v%10);v/=10;}while(v);char r[24];unsigned n=0;while(k)r[n++]=t[--k];r[n]=0;put(o,cap,r);}
void describe(char* o,unsigned cap){
 o[0]=0;
 if(job.music){uint64_t s=0;for(unsigned i=0;i<job.tracks;++i)s+=job.track[i].sectors;s=(s+74)/75;put(o,cap,"Music CD: ");put(o,cap,job.tracks);put(o,cap,job.tracks==1?" song, ":" songs, ");put(o,cap,s/60);put(o,cap,s%60<10?":0":":");put(o,cap,s%60);put(o,cap," minutes.");}
 else{unsigned f=0;for(unsigned i=1;i<job.tree.items;++i)f+=!job.tree.item[i].dir;put(o,cap,"File disc: ");put(o,cap,f);put(o,cap,f==1?" file, ":" files, ");const uint64_t mb=(uint64_t(job.tree.total)*2048+999999)/1000000;put(o,cap,mb);put(o,cap," MB.");}
 if(in_drive.blank&&in_drive.room){put(o,cap,"\nThis disc has room for ");if(job.music){put(o,cap,in_drive.room/75/60);put(o,cap," minutes.");}else{put(o,cap,uint64_t(in_drive.room)*2048/1000000);put(o,cap," MB.");}}
}
void put_time(char* o,unsigned cap,uint64_t ms){const uint64_t s=(ms+500)/1000;put(o,cap,s/60);put(o,cap,s%60<10?":0":":");put(o,cap,s%60);}
void put_times(char* o,unsigned cap){
 const uint64_t all=job.took_write+job.took_end+job.took_check+job.took_erase;
 put(o,cap,"\nTime: ");put_time(o,cap,all);put(o,cap," minutes. Writing ");put_time(o,cap,job.took_write);put(o,cap," at ");put(o,cap,job.speed_was());put(o,cap," speed, finishing ");put_time(o,cap,job.took_end);
 if(job.took_erase){put(o,cap,", erasing ");put_time(o,cap,job.took_erase);}
 if(job.took_check>=500){put(o,cap,", checking ");put_time(o,cap,job.took_check);}
 put(o,cap,".\n(For Claude: waited ");put(o,cap,job.waits);put(o,cap," times");if(job.titled()){put(o,cap,", titles way ");put(o,cap,uint64_t(job.way));}put(o,cap,")");}
void result(char* o,unsigned cap){
 o[0]=0;
 if(job.state==burn::State::Done){
  if(job.only_erase)put(o,cap,"The disc is empty again.");
  else if(job.practice)put(o,cap,job.partly?"The practice run went well as far as this drive can practice. Nothing was written: the disc is still blank.":"The practice run went well. Nothing was written: the disc is still blank.");
  else if(job.checked){put(o,cap,job.music?"The music CD is done, and all the songs are on it.":"The disc is done. MOKI read it back, and everything on it is right.");
   if(job.titled())put(o,cap,job.shown>0?" MOKI read the titles back, and they are right.":job.shown<0?" But the titles do not read back right.":" The titles were written, but this drive does not read them back. A CD player that shows titles will tell.");}
  else put(o,cap,"The disc is done, but this drive cannot check it right away. Take it out, put it back in, and see if it opens.");
  if(!job.only_erase)put_times(o,cap);
 }else{
  put(o,cap,job.error);
  if(job.why.key){const char* h="0123456789ABCDEF";const uint8_t v[3]={job.why.key,job.why.asc,job.why.ascq};put(o,cap,"\n(For Claude: ");for(unsigned i=0;i<3;++i){const char t[4]={h[v[i]>>4],h[v[i]&15],i<2?'-':char(0),0};put(o,cap,t);}put(o,cap,")");}
 }
}
void start(bool practice){job.practice=practice;hdax::pl_stop();optical::gone();optical::forget_disc(true);log(practice?"BURN: practice\n":job.only_erase?"BURN: erasing\n":"BURN: starting\n");job.begin();}
// Some work, about a thirtieth of a second. True while there is more.
bool work(){
 const uint64_t t=optical::now_ms();bool more;
 do more=job.step(optical::now_ms());while(more&&(job.state==burn::State::Write||job.state==burn::State::Check)&&optical::now_ms()-t<30);
 if(!more){char r[500];result(r,sizeof r);log("BURN: ");log(r);log("\n");optical::forget_disc(job.practice||job.only_erase||job.state==burn::State::Failed);}
 return more;}
// ---- the Console: BURN MUSIC FOLDER, BURN FILES FOLDER, BURN PRACTICE MUSIC FOLDER, BURN ERASE ----
void command(int argc,char** a){
 int k=1;bool practice=false;if(argc>1&&jfs::same(a[1],"PRACTICE")){practice=true;k=2;}
 const bool erase=argc==2&&jfs::same(a[1],"ERASE"),music=argc==k+2&&jfs::same(a[k],"MUSIC"),files=argc==k+2&&jfs::same(a[k],"FILES");
 if(!erase&&!music&&!files){say("BURN MUSIC FOLDER   - A MUSIC CD FROM THE .WAV AND .MP3 SONGS IN A FOLDER\nBURN FILES FOLDER   - A DISC WITH THE FILES IN A FOLDER\nBURN PRACTICE MUSIC FOLDER (OR FILES) - THE SAME WITHOUT WRITING\nBURN ERASE          - EMPTIES A REWRITABLE CD\nEASIER, AND WITH TITLES ON A MUSIC CD: SELECT THINGS IN FILES, RIGHT-CLICK, BURN TO DISC.\n");return;}
 if(optical::wire==optical::Nothing){say("THERE IS NO DISC DRIVE.\n");return;}
 if(!take()){say("THE DRIVE IS BUSY.\n");return;}
 const auto over=[&]{let_go();};
 if(erase){
  if(!job.media(in_drive)||!in_drive.cd||!in_drive.rewritable){say("THERE IS NO REWRITABLE CD (CD-RW) IN THE DRIVE.\n");over();return;}
  if(!confirm("THIS ERASES EVERYTHING ON THE DISC. GO ON?")){over();return;}
  job.only_erase=true;
 }else{
  char p[1024];if(a[k+1][0]&&a[k+1][1]==':'){burn::copy(p,a[k+1],sizeof p);}else{const int id=filesystem.resolve(a[k+1]);if(id<0){say("THAT FOLDER IS NOT THERE.\n");over();return;}filesystem.path(unsigned(id),p,sizeof p);}
  if(!any_folder(p)||is_d_path(p)){say("THAT IS NOT A FOLDER ON C:, B: OR Z:.\n");over();return;}
  job.music=music;bool ok=true;
  // both ways the folder is listed the same, in the order of the names
  if(!add_root(p,true)||!fill())ok=false;
  auto& t=job.tree;
  if(ok&&music)for(unsigned i=0;i<t.item[1].count&&ok;++i){const unsigned x=t.order[1][t.item[1].first+i];const char* n=t.item[x].name;char s[1024];if(!t.item[x].dir&&is_song(n))ok=t.source(x,s,sizeof s)&&add_song(s);}
  if(ok&&music&&!job.tracks){say_trouble("There are no .wav or .mp3 songs in that folder.");ok=false;}
  if(ok&&files)name_disc(leaf(p));
  if(!ok||!look()){say(trouble);say("\n");over();return;}
  char d[300];describe(d,sizeof d);say(d);say("\n");
  if(job.erase_first)say("THE DISC IN THE DRIVE HAS SOMETHING ON IT. IT WILL BE ERASED FIRST.\n");
  if(practice&&job.erase_first){say("PRACTICING NEEDS A BLANK DISC. USE BURN ERASE FIRST.\n");over();return;}
  if(!confirm(practice?"PRACTICE NOW?":"BURN IT NOW?")){over();return;}
 }
 start(practice);const char* was="";unsigned shown=0;
 for(;;){const bool more=work();const char* now=job.doing();if(!jfs::same(now,was)){say(now);say("\n");was=now;shown=0;}const unsigned c=job.percent();if(c/10>shown&&more){shown=c/10;char t[24]="";put(t,sizeof t,c);say(t);say("%\n");}if(!more)break;net_delay_us(200);}
 char r[500];result(r,sizeof r);say(r);say("\n");
}
}
