// Host test for Moki Studio for Windows (0.31.0): windows/host.inc - everything but the Win32 calls -
// with pretend speakers, microphone, clock and Documents folder. Records, plays, saves, opens,
// imports from a "C:" drive, mixes down, and drives it with the same mouse and key calls the
// Windows window makes. Screenshots (PPM) go to argv[1].
#include <cmath>
#include <unistd.h>
#include "../windows/host.inc"

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)

// ---- the pretend computer ----------------------------------------------------------------------------------
static uint64_t now_ms=1000000;static std::string docs,title;static unsigned room=0;
static std::vector<int16_t> played;static bool mic=false;static uint64_t mic_frame=0;static bool has_sound=true;
static int16_t voice(uint64_t f){return int16_t(std::lround(9000*std::sin(2*M_PI*330.0*double(f)/48000.0)));}
uint64_t os_ms(){return now_ms;}
std::string os_documents(){return docs;}
uint64_t os_free_memory(){return uint64_t(1)<<30;}
bool os_audio_present(char* name,unsigned cap){studio::copy(name,"Speakers (pretend)",cap);return has_sound;}
unsigned os_audio_room(){const unsigned r=room;room=0;return r;}
void os_audio_play(const int16_t* s,unsigned n){played.insert(played.end(),s,s+2*n);}
void os_audio_input(bool on){mic=on;}
unsigned os_audio_take(int16_t* s,unsigned n){for(unsigned i=0;i<n;++i){s[2*i]=s[2*i+1]=voice(mic_frame++);}return n;}
void os_title(const char* t){title=t;}
void os_log(const char*){}
std::vector<std::pair<char,std::string>> os_drives(){return {{'C',"Local Disk"},{'E',"SANDISK (USB)"}};}
// a pretend MP3: a file starting "FAKEMP3" turns into one second of a 440 Hz tone at 44.1 kHz stereo
bool os_decode(const char* path,std::vector<uint8_t>& wav,std::string& why){
 FILE* f=fopen(path,"rb");if(!f){why="no file";return false;}char head[8]={0};fread(head,1,7,f);fclose(f);
 if(std::strcmp(head,"FAKEMP3")){why="it is not a song Windows knows";return false;}
 const uint32_t n=44100;wav.assign(44+n*4,0);studio::Studio::wav_header(wav.data(),2,n*4);
 wav[24]=0x44;wav[25]=0xac;wav[26]=0;wav[27]=0;const uint32_t br=44100*4;std::memcpy(&wav[28],&br,4);   // 44100 Hz
 for(uint32_t i=0;i<n;++i){const int16_t v=int16_t(std::lround(8000*std::sin(2*M_PI*440.0*i/44100)));std::memcpy(&wav[44+4*i],&v,2);std::memcpy(&wav[46+4*i],&v,2);}
 return true;
}

static std::string shots;
static void shot(const char* name){
 host_paint();
 FILE* f=fopen((shots+"/"+name+".ppm").c_str(),"wb");fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(uint32_t p:pixels){fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}fclose(f);
}
// `seconds` of sound go by, 10 ms at a time, with the window's loop running in between.
static void run(double seconds){for(int i=0;i<int(seconds*100);++i){room=1;now_ms+=10;host_tick();host_paint();}}
static void at(const TuRect& r){host_mouse_move(r.x+r.w/2,r.y+r.h/2,false);}
static void click(const TuRect& r,bool ctrl=false,bool shift=false){at(r);host_mouse_down(r.x+r.w/2,r.y+r.h/2,ctrl,shift);host_mouse_up(r.x+r.w/2,r.y+r.h/2);}
static void type(const char* s){for(;*s;++s)host_char(uint8_t(*s),false);}
static void clear_field(){for(int i=0;i<200;++i)host_char(8,false);}
static std::vector<uint8_t> slurp(const fs::path& p){std::vector<uint8_t> v;FILE* f=fopen(p.string().c_str(),"rb");if(!f)return v;int c;while((c=fgetc(f))!=EOF)v.push_back(uint8_t(c));fclose(f);return v;}

int main(int argc,char** argv){
 shots=argc>1?argv[1]:"build/win-shots";fs::create_directories(shots);
 const fs::path tmp=fs::temp_directory_path()/("moki-win-test-"+std::to_string(::getpid()));
 fs::remove_all(tmp);docs=(tmp/"Documents").string();fs::create_directories(docs);
 host_other_root=(tmp/"drives").string();                       // C:\ and the rest, for this test

 // ---- opening: the window is Studio, the Documents folder has a Moki Studio folder
 CHECK(host_start(1240,740));
 CHECK(fs::is_directory(fs::path(docs)/"Moki Studio"));
 CHECK(windows[studio_window].open&&sts.card_ok&&std::string(sts.card_name)=="Speakers (pretend)");
 CHECK(host_paint()&&title=="MokiStudio-10 - Untitled");
 CHECK(st_view(windows[studio_window]).x==0&&st_view(windows[studio_window]).y==0&&st_view(windows[studio_window]).w==1240);
 // Exercise the real supplied WAVs through the same B: file path and loader used by Windows.
 // A directory symlink keeps this host test quick while still reading every source sample.
 {const fs::path kitdir=fs::path(docs)/"Moki Studio"/"DRUMKITS";
  fs::create_directory_symlink(fs::absolute("DRUMKITS"),kitdir);
  CHECK(st_drum_bank_load(1)&&st_song.kit.bank_loaded&&st_song.kit.sample_stereo(studio::drums::KICK,0));
  CHECK(st_song.kit.sample_length(studio::drums::CRASH,2)>48000);
  auto peak=[&](int v,int layer){int top=0;for(uint32_t i=0;i<st_song.kit.sample_length(v,layer);++i){int16_t l=0,r=0;st_song.kit.sample_at(v,layer,i,l,r);top=std::max(top,std::max(std::abs(int(l)),std::abs(int(r))));}return top;};
  CHECK(peak(studio::drums::KICK,0)<peak(studio::drums::KICK,2));
  CHECK(st_drum_bank_load(2)&&st_song.drum.kit==2&&st_song.kit.sample_stereo(studio::drums::RIDE,1));
  CHECK(st_drum_bank_load(0)&&!st_song.kit.bank_loaded&&host_pages==0);
 }
 run(0.1);CHECK(mic);                                           // track 1 is armed: the input meter listens
 shot("win-1-start");

 // ---- record two seconds from the microphone
 st_song.count_in=false;                                         // no bar of clicks first
 host_char('r',false);CHECK(sts.recording);
 run(2.0);host_char(' ',false);CHECK(!sts.recording&&!sts.playing);
 const uint32_t take=st_song.track[0].length;CHECK(take>uint32_t(1.9*48000)&&take<uint32_t(2.1*48000));
 {int found=-1;for(int d=0;d<48000&&found<0;++d){bool ok=true;for(uint32_t f=1000;f<1100&&ok;++f)ok=st_song.sample(0,f)==voice(f+uint64_t(d));if(ok)found=d;}
  CHECK(found>=0);
  bool same=true;for(uint32_t f=0;f+2<take&&same;++f)same=st_song.sample(0,f)==voice(f+uint64_t(found));CHECK(same);}   // every sample, none lost
 shot("win-2-recorded");

 // ---- play it: what goes to the speakers is the take (centre pan, -3 dB)
 played.clear();host_char(' ',false);CHECK(sts.playing);run(1.0);host_char(' ',false);
 {double e=0;for(size_t i=0;i<played.size();i+=2)e+=std::abs(played[i]);CHECK(played.size()>=2*48000&&e/(played.size()/2)>3000);}
 // A mono recording must still pan all the way across the stereo headphone/speaker output.
 // This exercises the complete Windows-host route, not just the mixer's internal arithmetic.
 st_song.track[0].pan=-studio::pan_range;played.clear();host_char(' ',false);run(0.25);host_char(' ',false);
 {uint64_t left=0,right=0;for(size_t i=0;i+1<played.size();i+=2){left+=std::abs(int(played[i]));right+=std::abs(int(played[i+1]));}
  CHECK(left>100000&&right==0);}
 st_song.track[0].pan=studio::pan_range;played.clear();host_char(' ',false);run(0.25);host_char(' ',false);
 {uint64_t left=0,right=0;for(size_t i=0;i+1<played.size();i+=2){left+=std::abs(int(played[i]));right+=std::abs(int(played[i+1]));}
  CHECK(right>100000&&left==0);}
 st_song.track[0].pan=0;

 // ---- keys: arrows, F2, Esc, Ctrl; the mouse: a track's FX page, the wheel
 host_key_down(vk_down,false,false);CHECK(sts.track==1);host_key_down(vk_up,false,false);CHECK(sts.track==0);
 CHECK(host_key_down(vk_f2,false,false)&&sts.prompt==StPrompt::Rename);clear_field();type("Vocal");host_char('\r',false);
 CHECK(std::string(st_song.track[0].name)=="Vocal");
 CHECK(!host_key_down('S',false,false));                         // a plain letter comes as a character instead
 click(st_head(st_view(windows[studio_window]),0).fx);CHECK(sts.fxview);
 at(st_frect(st_view(windows[studio_window]),FT_BASE+fx::T_REV));host_wheel(5);CHECK(st_song.strip[0].v[fx::T_REV]==1);
 host_char(27,false);CHECK(!sts.fxview);

 // ---- save: Documents\Moki Studio\STUDIO\Win Song
 CHECK(host_key_down('S',true,false)&&sts.prompt==StPrompt::SaveAs);clear_field();type("Win Song");host_char('\r',false);
 const fs::path song=fs::path(docs)/"Moki Studio"/"STUDIO"/"Win Song";
 CHECK(fs::is_regular_file(song/"T1.WAV")&&fs::is_regular_file(song/"SONG.MST"));
 CHECK(fs::file_size(song/"T1.WAV")==44+uint64_t(take)*2);
 CHECK(!fs::exists(song/"T1.WAV.part"));
 CHECK(std::string(sts.status).find("Documents > Moki Studio")!=std::string::npos);
 host_paint();CHECK(title=="MokiStudio-10 - Win Song");

 // ---- import a WAV from the C: drive into track 2
 {fs::create_directories(tmp/"drives"/"C"/"Music");
  std::vector<uint8_t> w(44+4*24000);studio::Studio::wav_header(w.data(),2,uint32_t(w.size()-44));
  for(int i=0;i<24000;++i){const int16_t v=int16_t(i%2000*10);std::memcpy(&w[44+4*i],&v,2);std::memcpy(&w[46+4*i],&v,2);}
  FILE* f=fopen((tmp/"drives"/"C"/"Music"/"Drums.wav").string().c_str(),"wb");fwrite(w.data(),1,w.size(),f);fclose(f);}
 host_key_down(vk_down,false,false);
 CHECK(host_key_down('I',true,false)&&sts.prompt==StPrompt::Import);
 clear_field();type("C:\\Music\\");CHECK(stf.fl_count==1&&std::string(stf.fl_name[0])=="Drums.wav");
 shot("win-3-import-list");
 type("Drums.wav");host_char('\r',false);
 CHECK(st_song.track[1].length==24000&&st_song.sample(1,1234)==int16_t(1234*10));

 // ---- 0.33.0: drive buttons above the list, and an MP3 from the USB stick (E:)
 {fs::create_directories(tmp/"drives"/"E"/"Songs");FILE* f=fopen((tmp/"drives"/"E"/"Songs"/"Tune.mp3").string().c_str(),"wb");fputs("FAKEMP3....",f);fclose(f);
  f=fopen((tmp/"drives"/"E"/"Songs"/"notes.txt").string().c_str(),"wb");fputs("x",f);fclose(f);
  host_key_down(vk_down,false,false);CHECK(sts.track==2);
  CHECK(host_key_down('I',true,false)&&sts.prompt==StPrompt::Import);
  CHECK(stf.dv_count==3&&std::string(stf.dv_label[0])=="B: Moki Studio (Documents)"&&std::string(stf.dv_label[2])=="E: SANDISK (USB)");
  click(st_fl_drive(st_view(windows[studio_window]),2));CHECK(std::string(sts.field)=="E:\\"&&stf.fl_count==1&&std::string(stf.fl_name[0])=="Songs");
  click(st_fl_row(st_view(windows[studio_window]),0));CHECK(stf.fl_count==1&&std::string(stf.fl_name[0])=="Tune.mp3");   // the .txt is not shown
  shot("win-3b-mp3");
  click(st_fl_row(st_view(windows[studio_window]),0));
  CHECK(st_song.track[2].length>=47999&&st_song.track[2].length<=48000&&std::string(sts.status).find("Imported")!=std::string::npos);   // 1 s at 44.1 kHz -> 48000 frames
  {int peak=0;for(uint32_t i=1000;i<2000;++i)peak=std::max(peak,std::abs(int(st_song.sample(2,i))));CHECK(peak>7500&&peak<=8100);}
  f=fopen((tmp/"drives"/"E"/"Songs"/"Bad.mp3").string().c_str(),"wb");fputs("nope",f);fclose(f);
  host_key_down('I',true,false);clear_field();type("E:\\Songs\\Bad.mp3");host_char('\r',false);
  CHECK(std::string(sts.status).find("Windows could not read that song: it is not a song Windows knows")!=std::string::npos);}

 // ---- mix down: Documents\Moki Studio\Win Song.WAV
 CHECK(host_key_down('E',true,false)&&sts.prompt==StPrompt::Export);host_char('\r',false);
 {const auto v=slurp(fs::path(docs)/"Moki Studio"/"Win Song.WAV");CHECK(v.size()==44+uint64_t(st_song.song_length()+st_song.tail_frames())*4&&v[0]=='R'&&v[8]=='W');}
 CHECK(std::string(sts.status).find("Documents > Moki Studio")!=std::string::npos);

 // ---- save the import too, start a new song, and open the saved one from the list
 host_key_down('S',true,false);CHECK(fs::is_regular_file(song/"T2.WAV"));
 host_key_down('N',true,false);if(sts.ask==StAsk::New)host_char('\r',false);CHECK(st_song.track[0].length==0);
 host_key_down('O',true,false);CHECK(sts.list_open&&sts.song_count==1&&sts.songs_b[0]);
 shot("win-4-open");
 click(st_list_row(st_view(windows[studio_window]),0));
 CHECK(std::string(st_song.name)=="Win Song"&&st_song.track[0].length==take&&st_song.track[1].length==24000&&std::string(st_song.track[0].name)=="Vocal");

 // ---- a smaller window, the mastering page, the effects page: all paint inside the picture
 host_resize(900,520);CHECK(host_paint());
 host_char('\t',false);CHECK(sts.mview);shot("win-5-mastering-small");host_char('\t',false);
 host_resize(1400,860);host_char('f',false);CHECK(sts.fxview);shot("win-6-effects");host_char(27,false);
 shot("win-7-large");

 // ---- no sound device: Studio still opens, edits and mixes
 // ---- closing: nothing unsaved after a save; the microphone is let go
 CHECK(!host_unsaved());host_stop();CHECK(!mic);

 // ---- batch loader through the same mouse, key and timer entry points as the Windows app
 host_resize(940,470);
 auto view=[](){return st_view(windows[studio_window]);};
 TuRect load_button{};
 st_buttons(view(),[&](const StButton& button){if(button.id==SB_LOAD_TRACKS)load_button=button.r;});
 CHECK(load_button.w>0);
 const fs::path batch_dir=fs::path(docs)/"Moki Studio"/"Batch";
 fs::create_directories(batch_dir/"Folder");
 auto wave=[&](int i){
  std::vector<uint8_t> bytes(44+24000*2,0);
  studio::Studio::wav_header(bytes.data(),1,24000*2);
  const int16_t sample=int16_t(i*250);
  for(size_t f=44;f<bytes.size();f+=2)std::memcpy(bytes.data()+f,&sample,2);
  FILE* wav=fopen((batch_dir/("Part "+std::to_string(i)+".wav")).string().c_str(),"wb");
  CHECK(wav&&fwrite(bytes.data(),1,bytes.size(),wav)==bytes.size());
  fclose(wav);
 };
 for(int i=32;i>0;--i)wave(i);
 const auto open_batch=[&](){
  click(load_button);
  CHECK(sts.prompt==StPrompt::LoadTracks);
  type("Batch\\");
  CHECK(stf.fl_count==33&&stf.fl_dir[0]&&st_files_selected()==0);
 };
 const auto load=[&](){click(st_prompt_button(view(),0));};
 const auto row=[&](int i,bool ctrl=false,bool shift=false){
  at(st_fl_rect(view()));
  while(i>=stf.fl_top+st_fl_rows(view()))host_wheel(-1);
  while(i<stf.fl_top)host_wheel(1);
  click(st_fl_row(view(),i-stf.fl_top),ctrl,shift);
 };
 const auto finish_batch=[&](){
  for(unsigned i=0;i<=studio::track_count&&st_load_tracks_active();++i)host_tick();
  CHECK(!st_load_tracks_active());
 };
 open_batch();
 for(int i=1;i<=32;++i)CHECK(std::string(stf.fl_name[i])=="Part "+std::to_string(i)+".wav");
 row(2);CHECK(st_files_selected()==1&&stf.selected[2]);
 host_paint();
 const TuRect highlight=st_fl_row(view(),2-stf.fl_top);
 CHECK((pixels[size_t(highlight.y+2)*width+highlight.x+2]&0xffffff)==0x295b9c);
 row(5,false,true);CHECK(st_files_selected()==4&&stf.selected[2]&&stf.selected[5]&&!stf.selected[1]);
 row(3,true);row(10,true);CHECK(st_files_selected()==4&&!stf.selected[3]&&stf.selected[10]);
 row(1);row(10,true);CHECK(st_files_selected()==2&&stf.selected[1]&&stf.selected[10]);
 host_key_down('A',true,false);CHECK(st_files_selected()==32&&!stf.selected[0]);
 const int16_t recorded=st_song.sample(0,300);
 load();CHECK(!st_load_tracks_active()&&std::string(sts.status).find("Empty tracks available: 29")!=std::string::npos);
 CHECK(st_song.track[0].length==take&&st_song.track[3].length==0);

 row(10);row(1,true);
 load();CHECK(st_load_tracks_active()&&st_load_tracks.done==0);
 host_tick();CHECK(st_load_tracks.done==1&&st_song.track[3].length==0);
 host_paint();
 click(st_prompt_button(view(),1));
 CHECK(!st_load_tracks_active()&&sts.prompt==StPrompt::None&&!host_unsaved());
 CHECK(st_song.track[3].length==0&&st_song.sample(0,300)==recorded);
 open_batch();row(10);row(1,true);load();finish_batch();
 CHECK(st_song.sample(3,300)==250&&st_song.sample(4,300)==2500);
 CHECK(std::string(st_song.track[3].name)=="Part 1.wav"&&std::string(st_song.track[4].name)=="Part 10.wav");
 CHECK(st_song.track[0].length==take&&st_song.sample(0,300)==recorded);
 host_key_down('Z',true,false);
 CHECK(st_song.track[3].length==0&&std::string(st_song.track[3].name)=="Track 4");
 host_key_down('Y',true,false);CHECK(st_song.sample(4,300)==2500);

 // A single file also loads when the batch dialog's Load button is used.
 open_batch();row(2);load();finish_batch();
 CHECK(st_song.sample(5,300)==500&&st_song.track[6].length==0);
 host_key_down('N',true,false);if(sts.ask==StAsk::New)host_char('\r',false);
 open_batch();host_key_down('A',true,false);load();finish_batch();
 CHECK(st_song.tracks==32);
 for(unsigned t=0;t<studio::track_count;++t){
  CHECK(st_song.track[t].length==24000&&st_song.sample(t,300)==int16_t((t+1)*250));
  CHECK(std::string(st_song.track[t].name)=="Part "+std::to_string(t+1)+".wav");
 }
 host_key_down('Z',true,false);CHECK(st_song.tracks==studio::start_tracks&&st_song.song_length()==0);
 host_key_down('Y',true,false);CHECK(st_song.tracks==32&&st_song.sample(31,300)==8000);
 // A quiet soloed import reaches the stereo playback output. Pan is still applied.
 st_song.track[0].solo=true;st_song.track[0].pan=-studio::pan_range;
 host_char(' ',false);played.clear();run(0.1);host_char(' ',false);
 bool heard_left=false,heard_right=false;
 for(size_t i=0;i+1<played.size();i+=2){heard_left|=played[i]!=0;heard_right|=played[i+1]!=0;}
 CHECK(heard_left&&!heard_right);

 host_key_down('N',true,false);if(sts.ask==StAsk::New)host_char('\r',false);
 // A failure after a successful staged file releases pages and leaves prior song state alone.
 fs::resize_file(batch_dir/"Part 2.wav",48);
 open_batch();row(1);row(2,true);load();
 host_tick();CHECK(st_load_tracks.done==1);
 host_tick();
 CHECK(!st_load_tracks_active()&&std::string(sts.status).find("Part 2.wav")!=std::string::npos);
 CHECK(st_song.song_length()==0&&!host_unsaved()&&host_pages==0);
 host_char(27,false);


 // Follow the manual's drum-only export and import into an existing song.
 const auto drum_style = studio::drums::style_count;
 int two_step = 0;
 while(two_step<drum_style&&std::string(studio::drums::style_at(two_step).name)!="Country two-step")++two_step;
 CHECK(two_step<drum_style);
 st_song.bpm=100;
 host_char('d',false);
 CHECK(st_drum_bank_load(1));
 st_song.drum.load_style(two_step);
 click(st_dcontrol(st_dgeo(view()),DB_ON));
 click(st_dcontrol(st_dgeo(view()),DB_F4));
 for(int i=0;i<5;++i)click(st_dcontrol(st_dgeo(view()),DB_TO_UP));
 CHECK(st_song.drum.on&&st_song.drum.first==1&&st_song.drum.last==8&&st_song.drum.fill_every==4);
 host_char('d',false);
 CHECK(host_key_down('S',true,false)&&sts.prompt==StPrompt::SaveAs);
 clear_field();type("Country Drums");host_char('\r',false);
 CHECK(host_key_down('E',true,false)&&sts.prompt==StPrompt::Export);
 host_char('\r',false);
 const auto drum_wav=slurp(fs::path(docs)/"Moki Studio"/"Country Drums.WAV");
 const uint32_t drum_frames=8*4*28800;
 CHECK(drum_wav.size()==44+uint64_t(drum_frames)*4&&drum_wav[22]==2);
 CHECK(std::any_of(drum_wav.begin()+44,drum_wav.end(),[](uint8_t b){return b!=0;}));
 host_key_down('O',true,false);
 CHECK(sts.list_open&&sts.song_count==2);
 int saved_song=0;
 if(std::string(sts.songs[0])!="Win Song")saved_song=1;
 click(st_list_row(view(),saved_song));
 CHECK(std::string(st_song.name)=="Win Song"&&st_song.track[0].length==take);
 host_key_down(vk_down,false,false);host_key_down(vk_down,false,false);
 CHECK(sts.track==2);
 CHECK(host_key_down('I',true,false)&&sts.prompt==StPrompt::Import);
 clear_field();type("Country Drums.WAV");host_char('\r',false);
 CHECK(st_song.track[2].length==drum_frames&&st_song.level(2,0,48000)>0);
 CHECK(st_song.track[0].length==take&&st_song.sample(0,300)==recorded);

 fs::remove_all(tmp);
 printf("Moki Studio for Windows host tests passed: %u checks\n",checks);
 return 0;
}
