// Mastering several songs from Files (0.88.0): include/song_master.hpp knows how; this file reads each song (any drive, .wav or .mp3) and saves a new one,
// "NAME master.wav" ("NAME master 24-bit.wav"), beside it (in the person's MUSIC folder when the song is on a disc). The songs themselves are never changed. The box with the choices is in
// file_manager.inc (master_ask and friends), the Console's MASTER is at the end. Included by main.cpp after mp3maker.inc.
namespace masterer{
struct Job{char path[512];};Job job[mp3maker::most];unsigned jobs=0,now=0,done=0,quiet_ones=0;bool running=false,open=false;
int style=1,loud=3,bits=16;                                                     // Gentle polish, -14 LUFS: like Studio. The choice is remembered until MOKI stops
album::Master master;burn::Song song;burn::Files files;hdax::Src from;bool from_open=false;uint8_t* room=nullptr;uint64_t room_n=0;
uint8_t* near=nullptr;uint64_t near_n=0,near_got=0;bool fetching=false;mp3maker::Saver saver;                // 0.88.1: a song from another drive is brought into memory first: it is gone through up to six times
char target[600]={},trouble[500]={},trouble_with[512]={},folder[512]={};
bool f_open(const char* p,uint64_t& n){const bool q=hdax::quiet;hdax::quiet=true;hdax::msg_len=0;from=hdax::Src{};from_open=hdax::src_open(p,from);hdax::quiet=q;n=from.size;return from_open;}
bool f_read(uint64_t at,uint8_t* to,unsigned n){if(near&&!fetching){if(at+n>near_n)return false;__builtin_memcpy(to,near+at,n);return true;}return from_open&&hdax::src_read(from,at,to,n)==int(n);}
void f_close(){if(from_open)hdax::src_close(from);from_open=false;}
void clear(){jobs=now=done=quiet_ones=0;trouble[0]=trouble_with[0]=folder[0]=0;}
bool add(const char* p){if(!burner::is_song(p)||jobs>=mp3maker::most)return false;burn::copy(job[jobs++].path,p,sizeof job[0].path);return true;}
void drop_near(){if(near)gui::st_stage_free(near,near_n);near=nullptr;fetching=false;}
void let_go(){saver.drop(target);drop_near();f_close();if(room)gui::st_stage_free(room,room_n);room=nullptr;open=false;}
void stop(){let_go();running=false;}
void problem(const char* why){if(!trouble[0]){burner::put(trouble,sizeof trouble,why);burner::put(trouble_with,sizeof trouble_with,mp3maker::leaf(job[now].path));}let_go();++now;}
bool ready_one();
bool begin_one(){
 if(const char* e=mp3maker::place(job[now].path,bits==24?" master 24-bit":bits==32?" master 32-bit":" master",".wav",target,sizeof target,folder,sizeof folder)){problem(e);return false;}
 uint64_t n=0;files={f_open,f_read,f_close};
 if(!f_open(job[now].path,n)){char t[200]="It ";burner::put(t,sizeof t,hdax::mp3_why?hdax::mp3_why:"could not be opened");burner::put(t,sizeof t,".");problem(t);return false;}
 if(job[now].path[0]!='C'&&job[now].path[0]!='c'&&from.size&&from.size<=0x7fffffff&&(near=gui::st_stage_alloc(from.size))){near_n=from.size;near_got=0;fetching=true;return true;}
 return ready_one();}
bool ready_one(){
 song.want=44100;song.fine=true;const char* e=song.open(files,from.size);
 if(!e&&song.rate==48000){song.want=48000;e=song.open(files,from.size);}
 if(e){char t[200]="It ";burner::put(t,sizeof t,e);burner::put(t,sizeof t,".");problem(t);return false;}
 room_n=album::Master::bytes(song,unsigned(bits));
 if(room_n<=0x7fffffffull&&!(room=gui::st_stage_alloc(room_n))&&near){drop_near();room=gui::st_stage_alloc(room_n);}      // no room for both: read it from where it is, slower
 if(!room){problem("There is not enough free memory for a song this long. Close Moki Studio and other programs and try again.");return false;}
 master.begin(song,room,style,loud,unsigned(bits));open=true;return true;}
void fetch(){
 const uint64_t k=near_n-near_got<131072?near_n-near_got:131072;
 if(hdax::src_read(from,near_got,near+near_got,unsigned(k))!=int(k)){problem("It could not be read all the way.");return;}
 near_got+=k;if(near_got>=near_n){fetching=false;ready_one();}}
void finish_one(){
 if(!saver.on){
  if(song.bad){problem("It could not be read all the way.");return;}
  if(master.silent){problem("There is no sound in it.");return;}
  f_close();drop_near();saver.begin(room,room_n);
 }
 const char* e=saver.step(target);if(!e&&saver.on)return;
 if(e){char t[300]="It could not be saved. ";burner::put(t,sizeof t,e);problem(t);return;}
 if(master.loudness<master.target-3)++quiet_ones;
 ++done;let_go();++now;}
void start(){now=0;running=jobs>0;}
bool work(){                                                            // about a thirtieth of a second. True while there is more
 if(!running)return false;
 const uint64_t t=optical::now_ms();
 do{
  if(now>=jobs){running=false;return false;}
  if(fetching){fetch();return true;}
  if(!open){if(!begin_one())continue;return true;}
  if(saver.on){finish_one();return true;}
  if(song.bad||!master.step()){finish_one();return true;}
 }while(optical::now_ms()-t<30);
 return true;}
unsigned percent(){return fetching?unsigned(near_got*100/near_n):saver.on?saver.percent():open?master.percent():0;}
const char* doing(){return fetching?"% done. Getting the song...":saver.on?"% done. Saving...":open&&master.writing?"% done. Making the new song...":"% done. Listening to how loud it is...";}
void result(char* o,unsigned cap){
 o[0]=0;
 if(done){burner::put(o,cap,uint64_t(done));burner::put(o,cap,done==1?" song is mastered, in\n":" songs are mastered, in\n");burner::put(o,cap,folder);
  burner::put(o,cap,"\nThe new ones have \"master\" in their names. Your own songs were not changed.");
  if(quiet_ones){burner::put(o,cap,"\n");burner::put(o,cap,uint64_t(quiet_ones));burner::put(o,cap," of them could not get as loud as you asked.");}}
 else burner::put(o,cap,"No song was mastered.");
 if(now<jobs)burner::put(o,cap,"\nYou stopped it before the rest were done.");
 if(trouble[0]){burner::put(o,cap,"\nThe first problem was with ");burner::put(o,cap,trouble_with);burner::put(o,cap,":\n");burner::put(o,cap,trouble);}
}
void choice(char* o,unsigned cap){
 o[0]=0;burner::put(o,cap,uint64_t(jobs));burner::put(o,cap,jobs==1?" song. ":" songs, all done the same way. ");burner::put(o,cap,"\nStyle: ");burner::put(o,cap,studio::mfx::presets()[style].name);
 burner::put(o,cap,"\n");burner::put(o,cap,studio::mfx::presets()[style].about);burner::put(o,cap,"\nLoudness: ");burner::put(o,cap,studio::mfx::target_names[loud]);
 burner::put(o,cap,"\nBits: ");burner::put(o,cap,bits==24?"24, finer than a CD (half as big again)":bits==32?"32, for programs that want it (twice as big)":"16, like a CD");}
void command(int argc,char** a){                                          // MASTER SONG.WAV or FOLDER [1-7] [16|24|32]
 int n=0,b=0;bool wrong=argc<2||argc>4;
 for(int i=2;i<argc&&!wrong;++i){if(!b&&jfs::same(a[i],"16"))b=16;else if(!b&&jfs::same(a[i],"24"))b=24;else if(!b&&jfs::same(a[i],"32"))b=32;else if(!n&&a[i][0]>='1'&&a[i][0]<='7'&&!a[i][1])n=a[i][0]-'0';else wrong=true;}
 if(wrong){say("MASTER SONG.WAV [STYLE] [BITS] OR MASTER FOLDER [STYLE] [BITS] - MAKES A MASTERED COPY, AS LOUD AS STREAMING (-14 LUFS). BITS: 16, 24 OR 32\n");for(int i=0;i<studio::mfx::preset_count;++i){char t[8]={' ',char('1'+i),' ',0};say(t);say(studio::mfx::presets()[i].name);say("\n");}say("EASIER: SELECT SONGS IN FILES, RIGHT-CLICK, MASTER.\n");return;}
 if(running||mp3maker::running||burner::busy()){say("MOKI IS STILL BUSY WITH OTHER SONGS.\n");return;}
 clear();if(!mp3maker::gather(a[1],[](const char* p){return add(p);}))return;
 if(!jobs){say("THERE IS NO SONG THERE.\n");return;}
 const int s0=style,l0=loud,b0=bits;style=n?n-1:1;loud=3;bits=b?b:16;
 start();unsigned told=~0u;while(work()){if(told!=now&&open){told=now;say(mp3maker::leaf(job[now].path));say("\n");}const char c=key();if(c==27){stop();say("STOPPED.\n");break;}}
 style=s0;loud=l0;bits=b0;char r[1200];result(r,sizeof r);say(r);say("\n");
}
}
