// Making MP3s from songs (0.87.0): include/mp3_make.hpp knows how; this file reads the song (from any drive, music CDs too), and saves the MP3 beside it,
// or in the person's MUSIC folder when the song is on a disc. Nothing is ever written over, and the song itself stays. The buttons are in file_manager.inc
// (mp3_ask and friends), the Console's MP3 is at the end. Included by main.cpp after burner.inc.
namespace gui{uint8_t* st_stage_alloc(uint64_t bytes);void st_stage_free(uint8_t* v,uint64_t bytes);}
namespace mp3maker{
constexpr unsigned most=256,speed=256;
struct Job{char path[512];};Job job[most];unsigned jobs=0,now=0,done=0;bool running=false,open=false;
mp3::Maker maker;burn::Song song;burn::Files files;hdax::Src from;bool from_open=false;
uint8_t* room=nullptr;uint64_t room_n=0;uint32_t frame=0,frames=0;uint64_t before=0,after=0,size_was=0;
char target[600]={},trouble[500]={},trouble_with[512]={},folder[512]={};
bool f_open(const char* p,uint64_t& n){const bool q=hdax::quiet;hdax::quiet=true;hdax::msg_len=0;from=hdax::Src{};from_open=hdax::src_open(p,from);hdax::quiet=q;n=from.size;return from_open;}
bool f_read(uint64_t at,uint8_t* to,unsigned n){return from_open&&hdax::src_read(from,at,to,n)==int(n);}
void f_close(){if(from_open)hdax::src_close(from);from_open=false;}
bool is_wav(const char* p){const size_t n=jfs::length(p);return n>4&&jfs::same(p+n-4,".WAV");}
const char* leaf(const char* p){const char* l=p;for(const char* q=p;*q;++q)if(*q=='\\'&&q[1])l=q+1;return l;}
void put(char* o,unsigned cap,const char* s){burner::put(o,cap,s);}
bool there(const char* p){return is_b_path(p)?b_kind(p)!=0:filesystem.mounted&&filesystem.resolve(p)>=0;}
// 0.88.1: saving in pieces when the file goes to the Dell (Z:), so that the desktop lives on; the other drives take it at once.
struct Saver{
 bool on=false,far=false;const uint8_t* b=nullptr;uint32_t n=0,at=0;
 void begin(const uint8_t* from,uint64_t size){on=true;far=false;b=from;n=uint32_t(size);at=0;}
 // nullptr and on: more to do; nullptr and not on: saved; else what went wrong
 const char* step(const char* path){
  if(!is_z_path(path)||is_d_path(path)){on=false;const char* e=is_b_path(path)?b_write_all(path,b,n):filesystem.store_text(path,b,size_t(n))?nullptr:(filesystem.error?filesystem.error:"It did not work.");return e;}
  const char* e=nullptr;
  if(!far){e=hook_up(path)&&zhooks.wbegin?zhooks.wbegin(path):"Z: is not connected.";far=!e;if(e)on=false;return e;}
  const uint32_t k=n-at<131072?n-at:131072;e=zhooks.wchunk(b+at,k);if(e){on=false;return e;}
  at+=k;if(at>=n){on=false;far=false;e=zhooks.wend();}
  return e;}
 void drop(const char* path){if(on&&far){zhooks.wend();if(zhooks.remove)zhooks.remove(path,false);}on=far=false;}       // stopped half way: no half a song stays there
 unsigned percent()const{return n?unsigned(uint64_t(at)*100/n):0;}
};
Saver saver;
void clear(){jobs=now=done=0;before=after=0;trouble[0]=trouble_with[0]=folder[0]=0;}
bool add(const char* p){if(!is_wav(p)||jobs>=most)return false;burn::copy(job[jobs++].path,p,sizeof job[0].path);return true;}
void let_go(){saver.drop(target);f_close();if(room)gui::st_stage_free(room,room_n);room=nullptr;open=false;}
void stop(){let_go();running=false;}
void problem(const char* why){if(!trouble[0]){put(trouble,sizeof trouble,why);put(trouble_with,sizeof trouble_with,leaf(job[now].path));}let_go();++now;}
// Where the new file goes: beside the song, NAME + tail + ext; NAME (2) if that is taken; from a disc: the MUSIC folder. nullptr, or what is wrong.
const char* place(const char* p,const char* tail,const char* ext,char* to,unsigned cap,char* dir,unsigned dir_cap){
 char stem[520];
 if(is_d_path(p)){
  if(session.in){accounts::home_path(session.name,stem,sizeof stem);put(stem,sizeof stem,"\\MUSIC");}else burn::copy(stem,"C:\\MUSIC",sizeof stem);
  if(!there(stem)&&!filesystem.create(stem,true))return "The MUSIC folder could not be made.";
  put(stem,sizeof stem,"\\");put(stem,sizeof stem,leaf(p));
 }else burn::copy(stem,p,sizeof stem);
 stem[jfs::length(stem)-4]=0;put(stem,sizeof stem,tail);
 for(unsigned k=1;k<100;++k){to[0]=0;put(to,cap,stem);if(k>1){put(to,cap," (");burner::put(to,cap,uint64_t(k));put(to,cap,")");}put(to,cap,ext);
  if(!there(to)){burn::copy(dir,to,dir_cap);char* l=const_cast<char*>(leaf(dir));if(l>dir+3)l[-1]=0;else *l=0;return nullptr;}}
 return "There are too many with that name already.";}
bool begin_one(){
 if(const char* e=place(job[now].path,"",".mp3",target,sizeof target,folder,sizeof folder)){problem(e);return false;}
 uint64_t n=0;files={f_open,f_read,f_close};
 if(!f_open(job[now].path,n)){problem("It could not be opened.");return false;}
 if(const char* e=song.open(files,n)){char t[200]="It ";put(t,sizeof t,e);put(t,sizeof t,".");problem(t);return false;}
 room_n=mp3::Maker::room(song.out,speed);
 if(room_n>0x7fffffffull||!(room=gui::st_stage_alloc(room_n))){room=nullptr;problem("There is not enough free memory for a song this long.");return false;}
 maker.begin(room,room_n,speed);frame=0;frames=mp3::Maker::frames_for(song.out);open=true;return true;}
void finish_one(){
 if(!saver.on){
  maker.end(song.out);size_was=from.size;
  if(song.bad){problem("It could not be read all the way.");return;}
  if(maker.full){problem("The MP3 did not fit in memory.");return;}
  f_close();saver.begin(room,maker.size);
 }
 const char* e=saver.step(target);if(!e&&saver.on)return;
 if(e){char t[300]="It could not be saved. ";put(t,sizeof t,e);problem(t);return;}
 before+=size_was;after+=maker.size;++done;let_go();++now;}
void start(){now=0;running=jobs>0;}
// About a thirtieth of a second of work. True while there is more.
bool work(){
 if(!running)return false;
 const uint64_t t=optical::now_ms();static int16_t pcm[2304];
 do{
  if(now>=jobs){running=false;return false;}
  if(!open){if(!begin_one())continue;return true;}
  if(saver.on){finish_one();return true;}
  if(frame<frames){song.make(uint64_t(frame)*1152,1152,reinterpret_cast<uint8_t*>(pcm));maker.frame(pcm);++frame;}
  else{finish_one();return true;}
 }while(optical::now_ms()-t<30);
 return true;}
unsigned percent(){return frames?unsigned(uint64_t(frame)*100/frames):0;}
void result(char* o,unsigned cap){
 o[0]=0;
 if(done){burner::put(o,cap,uint64_t(done));put(o,cap,done==1?" MP3 is made, in\n":" MP3s are made, in\n");put(o,cap,folder);put(o,cap,"\nSize: ");burner::put(o,cap,(after+99999)/100000/10);put(o,cap,".");burner::put(o,cap,(after+99999)/100000%10);put(o,cap," MB instead of ");burner::put(o,cap,(before+99999)/100000/10);put(o,cap,".");burner::put(o,cap,(before+99999)/100000%10);put(o,cap," MB. The .wav songs are still there.");}
 else put(o,cap,"No MP3 was made.");
 if(now<jobs)put(o,cap,"\nYou stopped it before the rest were done.");
 if(trouble[0]){put(o,cap,"\nThe first problem was with ");put(o,cap,trouble_with);put(o,cap,":\n");put(o,cap,trouble);}
}
// For the Console: a song, or all the songs of a folder. add(path) says whether it took one.
template<class F> bool gather(const char* given,F take){
 char p[1024];if(given[0]&&given[1]==':')burn::copy(p,given,sizeof p);else{const int id=filesystem.resolve(given);if(id<0){say("THAT IS NOT THERE.\n");return false;}filesystem.path(unsigned(id),p,sizeof p);}
 if(any_folder(p)){
  const auto one=[&](const char* name,bool dir){char f[1200];burn::copy(f,p,sizeof f);if(f[0]&&f[jfs::length(f)-1]!='\\')put(f,sizeof f,"\\");put(f,sizeof f,name);if(!dir&&jfs::length(f)<sizeof job[0].path)take(f);return true;};
  if(is_b_path(p))b_list(p,[&](const char* name,bool dir,uint32_t){return one(name,dir);});
  else{const int id=filesystem.resolve(p);const auto* e=filesystem.entries();for(unsigned k=1;id>=0&&k<jfs::capacity;++k)if(e[k].kind&&e[k].parent==unsigned(id))one(e[k].name,e[k].kind==2);}
 }else if(jfs::length(p)<sizeof job[0].path)take(p);
 return true;}
void command(int argc,char** a){                                          // MP3 SONG.WAV, or MP3 FOLDER
 if(argc!=2){say("MP3 SONG.WAV - MAKES AN MP3 BESIDE A SONG\nMP3 FOLDER   - THE SAME FOR ALL .WAV SONGS IN A FOLDER\nEASIER: SELECT SONGS IN FILES, RIGHT-CLICK, MAKE MP3.\n");return;}
 if(running||burner::busy()){say("MOKI IS STILL BUSY WITH OTHER SONGS.\n");return;}
 clear();if(!gather(a[1],[](const char* p){return add(p);}))return;
 if(!jobs){say("THERE IS NO .WAV SONG THERE.\n");return;}
 start();unsigned told=~0u;while(work()){if(told!=now&&open){told=now;say(leaf(job[now].path));say("\n");}const char c=key();if(c==27){stop();say("STOPPED.\n");break;}}
 char r[1200];result(r,sizeof r);say(r);say("\n");
}
}
