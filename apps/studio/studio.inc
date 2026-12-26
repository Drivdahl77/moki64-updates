// Moki Studio (0.29.0): a multitrack recorder for MOKI 64.
//
// 8 to 32 mono tracks (0.29.7: + Track) at 48 kHz, each with record arm, mute, solo, volume and pan; a stereo mix
// with a master fader; play, record (with a one-bar count-in and a metronome), loop; cut, copy,
// paste, erase, fades and normalize with undo and redo; songs saved as WAV files plus a small
// text file in C:\STUDIO\<song>; WAV import from C: or B: and a stereo mixdown to either drive.
//
// The parts:
//   apps/studio/engine.hpp    tracks, mixing, editing, undo, WAV and song files (host-tested)
//   apps/studio/ac97.hpp      the sound card driver (host-tested against a simulated card)
//   apps/studio/platform.inc  ports, PCI, memory pages and files from MOKI 64
//   apps/studio/studio.inc    this file: the window, the transport and the desktop hooks
//
// Included inside namespace gui by kernel/desktop.inc, after platform.inc. The desktop calls:
//   studio_launch, studio_request_close, studio_blur, studio_tick, studio_click, studio_key,
//   studio_hover, studio_wheel, studio_mouse_active, studio_mouse, paint_studio_frame, paint_studio.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#ifndef ST_HAS_STP
// (no Studio program here: the tests, the Windows version and the program itself)
struct StpHost{bool program=false,capture=false;};
inline StpHost sth;
inline bool stp_launch(){return false;}
inline void stp_close(){}
inline void stp_paint(const Window&){}
inline void stp_key(char){}
inline void stp_press(const Window&){}
inline void stp_mouse(bool){}
inline void stp_wheel(int){}
inline void stp_right_click(){}
inline bool stp_hover(){return false;}
inline void stp_tick(){}
inline void stp_suspend(){}
#endif
void paint();

studio::Studio st_song;
// 0.31.0: messages that differ on Windows (windows/host.inc defines its own before including this).
#ifndef ST_NOTE_SAVED
#define ST_NOTE_SAVED " When you quit MOKI 64 it is copied to the MOKI 64 folder in your Home folder on Linux."
#define ST_NOTE_MIX " When you quit MOKI 64 it will be in the MOKI 64 folder in your Home folder on Linux."
#define ST_NOTE_FULL " free. Delete songs you are done with from B:\\USB (in Files), or quit and start MOKI 64 again to make B: bigger."
#define ST_NOTE_BUSY "Recording stopped: MOKI 64 was busy for too long and sound was lost. The take up to there is kept."
#define ST_NOTE_NOCARD "No sound card was found, so nothing can play or record. Editing, WAV import and mixdown still work. See STUDIO.md."
#define ST_NOTE_FOLDER "Type a drive and folder, such as B:\\USB\\"
#define ST_NOTE_NOPLAY "There is no sound card, so Moki Studio cannot play or record. Start MOKI 64 with sound: see STUDIO.md."
#endif
ac97::Card<StudioIo> st_card;

enum StButtonId:int{
 SB_HOME,SB_PLAY,SB_REC,SB_LOOP,SB_BPM_DOWN,SB_BPM_UP,SB_CLICK,SB_COUNTIN,SB_INPUT,SB_SOUND,SB_VOLUME,SB_LAT_DOWN,SB_LAT_UP,
 SB_FILE,SB_IMPORT,SB_EXPORT,SB_BITS,SB_UNDO,SB_REDO,SB_CUT,SB_COPY,SB_PASTE,SB_ERASE,
 SB_FADE_IN,SB_FADE_OUT,SB_NORMALIZE,SB_LOOP_SEL,SB_ZOOM_OUT,SB_ZOOM_IN,
 SB_MASTERING,                              // 0.29.1: the mastering view
 SB_PUNCH,SB_DRUMS,SB_TUNER,                 // 0.34.0
 SB_LOAD_TRACKS,
 SB_TOTAL,
 SB_NEW,SB_OPEN,SB_SAVE,SB_SAVEAS,SB_CLOSE,                 // 0.62.7: now in the File menu, not buttons
 SD_TIME=100,SD_BPM,SD_LAT                  // displays (drawn in the button rows, not clickable)
};
enum class StPrompt:uint8_t{None,SaveAs,Rename,Import,Export,Master,Insert,Drum,LoadTracks};
enum class StAsk:uint8_t{None,New,Open,Master,RemoveTrack};
enum class StDrag:uint8_t{None,Fader,Pan,Master,Select,Scrub,LoopSet,Param,FxParam,TrackScroll,Tune,Drum};
constexpr int st_max_songs=24;
constexpr uint32_t st_zoom_min=8,st_zoom_max=32768;

struct StState {
 bool booted=false,card_ok=false;
 char card_name[40]{};
 bool playing=false,recording=false;
 int64_t start=0,feed=0,rec_from=0,heard=0;   // project frames: card frame 0, next to mix, first kept, heard now
 uint64_t in_frames=0;
 uint32_t cursor=0,play_from=0;
 uint64_t view=0;uint32_t zoom=2048;           // first frame on screen; frames per pixel
 int track=0;uint32_t sel_a=0,sel_b=0;         // the selected track and range
 StDrag drag=StDrag::None;int drag_track=0;uint32_t drag_anchor=0;int press_x=0;
 int hover=-1,hover_control=-1;
 StPrompt prompt=StPrompt::None;char field[160]{};   // 0.29.3: room for long song paths on B:
 StAsk ask=StAsk::None;int ask_arg=0;
 bool list_open=false;char songs[st_max_songs][32]{};int song_count=0;
 bool saved_once=false;
 bool song_z=false;      // 0.63.1: the song was saved to Z:\STUDIO (typed Z:\name in Save As)
 bool song_b=false;bool songs_b[st_max_songs]{};bool songs_z[st_max_songs]{};   // 0.30.0: the song's folder is on B: (B:\STUDIO), and each listed song's
 char status[400]{};bool status_bad=false;
 uint64_t painted_out=0,painted_in=0;
 int lane_top=0;                               // 0.29.7: the first track shown (the lanes scroll)
 bool mix_valid=false;int32_t mix_lufs=-1000;int32_t mix_peak=0;   // 0.66.4: how loud Mix down will be (tenths of LUFS), measured when its window opens
 uint16_t shown[studio::track_count]{};uint16_t shown_l=0,shown_r=0,shown_in=0;
 uint16_t shown_inc[3]{};                    // 0.33.0: the input meter for In 1+2, In 1, In 2
 ac97::Input input=ac97::input_line;
 TuClick name_click{};
 unsigned glitches=0;
 // 0.29.1: mastering
 bool mview=false;int mdrag=-1,mhover=-1;char pending[160]{};
 bool fxview=false;                         // 0.29.9: the selected track's effects page
 int scroll_grab=0;                         // 0.32.0: where on the track scroll bar it was grabbed
 unsigned caret=0;                          // 0.33.0: where typing goes in the text box
 uint32_t insert_at=0;                      // 0.33.0: where Insert time puts the space
 bool tview=false;int tdrag=-1;   // 0.33.2: the auto-tune page (and which slider is held)
 // 0.34.0: the drum page (which pattern it shows, the slider held, the drum and step a menu is for),
 // hearing one drum, the tuner page (input, A4 in Hz, the last reading), punch-in recording
 bool dview=false,hearing=false,drum_sounds_dirty=false;int dkind=0,ddrag=-1,drum_voice=0,drum_step=0,hear_v=0;uint32_t hear_pos=0;
 bool kview=false;int kin=0,kref=440;int32_t kcents=0;uint32_t kread_at=0;
 bool punch=false,punching=false;int64_t rec_to=0;
};
// 0.29.2: the file list under Import and Open WAV to master. All zero at the start (so the kernel
// keeps it out of its image, unlike StState, which has starting values).
struct StFiles{
 static constexpr int fl_max=1000,fl_len=100;
 char fl_name[fl_max][fl_len];bool fl_dir[fl_max];uint32_t fl_kb[fl_max];int fl_count,fl_top;char fl_folder[160];const char* fl_error;
 bool selected[fl_max];int anchor;
 char dv_root[26][4];char dv_label[26][48];int dv_count;     // 0.33.0: the drives, as buttons above the list
};
StFiles stf;
StState sts{};

// ---- small things ----------------------------------------------------------------------------------
const tuey::Style st_small=tuey::with_size(tuey::default_style,1);
const tuey::Style st_bold=tuey::with_size(tuey::default_style|tuey::st_bold,1);
constexpr uint32_t st_palette[8]={0x4fc3f7,0x81c784,0xffb74d,0xe57373,0xba68c8,0x4db6ac,0xf06292,0xaed581};
inline uint32_t st_colour(unsigned t){return st_palette[t%8];}   // 0.29.7: tracks 9-32 reuse the 8 colours
void st_say(const char* s,bool bad=false){studio::copy(sts.status,s,sizeof sts.status);sts.status_bad=bad;dirty=true;if(bad){log("STUDIO: ");log(s);log("\n");}}
// Show a message before something slow (saving, mixing) so the screen does not look stuck.
bool st_busy_painting=false;                 // 0.33.2: painting from st_busy (the page must not start new work then)
void st_busy(const char* s){st_say(s);
#ifdef ST_HAS_WORKER
 if(st_in_worker)return;   // the worker must not paint: the window paints itself from its tick
#endif
 if(windows[studio_window].open&&!windows[studio_window].hidden){st_busy_painting=true;paint();st_busy_painting=false;}}
bool st_unsaved(){if(st_song.settings_dirty)return true;for(const auto& t:st_song.track)if(t.dirty)return true;return false;}
bool st_has_sel(){return sts.sel_b>sts.sel_a;}
uint32_t st_frame_at(const TuRect& tl,int x){
 if(x<tl.x)x=tl.x;const uint64_t f=sts.view+uint64_t(x-tl.x)*sts.zoom;
 return f>=studio::max_frames?studio::max_frames-1:uint32_t(f);
}
int st_x_of(const TuRect& tl,int64_t f){return tl.x+int((f-int64_t(sts.view))/int64_t(sts.zoom));}
// A meter value (peak sample) as 0..1000 over -60..0 dB.
int st_meter_scale(uint16_t m){
 if(!m)return 0;
 int p=14;while(p>0&&!(m&(1u<<p)))--p;
 const int32_t mant=int32_t((uint32_t(m)<<(14-p))&0x3fff);
 const int32_t log2x16k=p*16384+mant-15*16384;               // log2(m/32768) in 1/16384 steps
 const int32_t db10=int32_t(int64_t(log2x16k)*602/16384/10);  // tenths of a dB (6.02 dB per doubling)
 const int v=1000+db10*1000/600;
 return v<0?0:v>1000?1000:v;
}
void st_db_text(char* out,unsigned cap,int fader){
 out[0]=0;if(fader<=0){studio::cat(out,cap,"-inf dB");return;}
 const int half=(fader-studio::fader_unity);                  // half-dB steps from 0 dB
 if(half>0)studio::cat(out,cap,"+");else if(half<0)studio::cat(out,cap,"-");
 const int a=half<0?-half:half;
 studio::cat_num(out,cap,a/2);if(a%2)studio::cat(out,cap,".5");studio::cat(out,cap," dB");
}
void st_name_for(char* out,unsigned cap,const char* text){
 // Song names become folder names: letters, digits, spaces, - and _.
 unsigned n=0;for(const char* p=text;*p&&n+1<cap&&n<24;++p){const char c=*p;
  if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||(c==' '&&n))out[n++]=c;}
 while(n&&out[n-1]==' ')--n;out[n]=0;
}
// 0.30.0: songs live in B:\STUDIO (15 GB, and copied to Linux when MOKI 64 stops); C:\STUDIO
// (128 MB) is used only when B: is not there, and older songs there still open.
#ifdef ST_PROGRAM
const char* st_c_root(){static char r[160];r[0]=0;sys3(83,(u64)r,sizeof r,1);return r[0]?r:"C:\\STUDIO";}   // 0.77.0: a person's own folder when C:\STUDIO is not theirs to write
#else
const char* st_c_root(){return "C:\\STUDIO";}
#endif
const char* st_song_root(bool b){return b?"B:\\STUDIO":st_c_root();}
const char* st_cur_root(){return sts.song_z?"Z:\\STUDIO":st_song_root(sts.song_b);}
void st_folder_of(char* out,unsigned cap){studio::copy(out,st_cur_root(),cap);studio::cat(out,cap,"\\");studio::cat(out,cap,st_song.name);}

// ---- the sound card ---------------------------------------------------------------------------------
bool st_setup_ring(ac97::Ring& r){
 static_assert(2*ac97::buffer_bytes==4096);
 void* v;uint32_t p;
 if(!st_dma_page(v,p))return false;
 r.list=static_cast<ac97::Descriptor*>(v);r.list_phys=p;
 for(unsigned i=0;i<ac97::ring;i+=2){
  if(!st_dma_page(v,p))return false;
  r.buffer[i]=static_cast<int16_t*>(v);r.buffer_phys[i]=p;
  r.buffer[i+1]=reinterpret_cast<int16_t*>(static_cast<uint8_t*>(v)+ac97::buffer_bytes);r.buffer_phys[i+1]=p+ac97::buffer_bytes;
 }
 return true;
}
void st_boot(){
 if(sts.booted)return;
 sts.booted=true;
 st_song.mem={nullptr,st_page_alloc,st_page_free};
 st_song.reset();
 uint16_t nam=0,nabm=0;
 if(!st_find_card(nam,nabm,sts.card_name,sizeof sts.card_name)){
  studio::copy(sts.card_name,"No sound card",sizeof sts.card_name);
  st_say(ST_NOTE_NOCARD,true);
  return;
 }
 if(!st_setup_ring(st_card.out)||!st_setup_ring(st_card.in)){st_say("There is no memory for the sound card.",true);return;}
 if(!st_card.init(nam,nabm,sts.input)){st_say(st_card.error,true);return;}
 sts.card_ok=true;
 st_say("Ready. Arm a track with its R button, then press Record (or the R key). Space plays and stops.");
}
// 0.34.0: in drums.inc and tuner.inc, below
void st_hear_tick();void st_tuner_feed(const int16_t* s,unsigned n);void st_tuner_tick();
void st_drums_open();void st_drums_close();void st_tuner_open();void st_tuner_close();void st_drum_load(const char* path);bool st_drum_bank_load(int id);
void st_fill(int16_t* s,unsigned n){
 const bool counting=sts.recording&&sts.feed<sts.rec_from&&!sts.punching;   // 0.34.0: punch-in plays the song before, without clicks
 st_song.mix(s,n,sts.feed,st_song.click||counting,!sts.recording,true,!sts.recording);   // no mastering while recording
}
void st_take(const int16_t* s,unsigned n){
 const int64_t lateness=int64_t(st_song.latency_ms)*int64_t(studio::rate)/1000;
 st_song.record(s,n,sts.start+int64_t(sts.in_frames)-lateness,sts.rec_from,sts.punching?sts.rec_to:INT64_MAX);
 sts.in_frames+=n;
}
int64_t st_heard(){
 if(!sts.playing)return sts.cursor;
 int64_t h=sts.start+int64_t(st_card.out_position());
 const auto& g=st_song;
 if(!sts.recording&&g.loop&&g.loop_out>g.loop_in&&sts.start<int64_t(g.loop_out)&&h>=int64_t(g.loop_out))
  h=g.loop_in+(h-g.loop_out)%int64_t(g.loop_out-g.loop_in);
 return h;
}
// While stopped, a track armed and the window showing: run the input so its meter moves.
void st_input_monitor(){
 if(!sts.card_ok||sts.playing||st_input_missing)return;
 const auto& w=windows[studio_window];
 const bool want=(st_song.any_armed()||sts.kview)&&w.open&&!w.hidden;   // 0.34.0: the tuner listens too
 if(want&&!st_card.in_running){st_card.start_in();sts.painted_in=0;}
 else if(!want&&st_card.in_running)st_card.stop_in();
}
void st_follow(int64_t f);
void st_stop(bool stay=false){
 if(!sts.playing)return;
 const int64_t here=st_heard();
 st_card.stop();
 const bool was_recording=sts.recording;
 sts.playing=sts.recording=false;st_song.quiet_from=st_song.quiet_to=0;
 if(was_recording){
  st_song.end_edit();
  const int64_t got=(sts.punching&&here>sts.rec_to?sts.rec_to:here)-sts.rec_from;
  char m[200]="Recorded ";if(sts.punching)studio::copy(m,"Punched in ",sizeof m);char t[24];studio::time_text(t,sizeof t,got>0?got:0);studio::cat(m,sizeof m,t);
  studio::cat(m,sizeof m," on ");int n=0;
  for(unsigned i=0;i<studio::track_count;++i)if(st_song.track[i].arm){if(n++)studio::cat(m,sizeof m,", ");studio::cat(m,sizeof m,st_song.track[i].name);}
  studio::cat(m,sizeof m,". Ctrl+Z takes it back.");
  if(st_song.error){st_say(st_song.error,true);st_song.error=nullptr;}else st_say(m);
  log("STUDIO: recorded\n");sts.punching=false;
 }
 sts.cursor=stay&&here>=0?uint32_t(here<int64_t(studio::max_frames)?here:studio::max_frames-1):sts.play_from;
 sts.heard=sts.cursor;st_follow(sts.cursor);
 dirty=true;st_input_monitor();
}
bool st_need_card(){
 if(sts.card_ok)return true;
 st_say(ST_NOTE_NOPLAY,true);return false;
}
void st_play(){
 if(!st_need_card())return;
 if(sts.playing){st_stop();return;}
 sts.hearing=false;st_card.stop_in();
 uint32_t from=sts.cursor;const auto& g=st_song;
 if(g.loop&&g.loop_out>g.loop_in&&(from<g.loop_in||from>=g.loop_out))from=g.loop_in;
 sts.play_from=sts.cursor;sts.start=sts.feed=from;sts.heard=from;sts.playing=true;sts.recording=false;
 st_song.mst.reset();st_song.mst.reset_meters();      // the chain starts clean; loudness counts from here
 st_song.fx_clear();                                  // 0.29.9: and so do the track effects, reverb and delay
 st_card.start_out([](int16_t* s,unsigned n){st_fill(s,n);});
 sts.painted_out=0;dirty=true;log("STUDIO: play\n");
}
void st_record(){
 if(!st_need_card())return;
 if(st_input_missing){st_say("No microphone was found on this computer's sound chip, so it cannot record. Playing, editing, mastering and Mix down work.",true);return;}
 if(sts.recording){st_stop();return;}
 if(sts.playing)st_stop();
 if(!st_song.any_armed()){st_say("Arm a track first: click the R button on the track you want to record on.",true);return;}
 if(st_free_bytes()<uint64_t(4)*1024*1024){st_say("There is not enough free memory to record. Erase or save and close something first.",true);return;}
 // 0.34.0: punch-in: only the highlight is recorded, after a bar of the song to play along to
 if(sts.punch&&!st_has_sel()){st_say("Punch is on: highlight the part to re-record first (drag across it on the track), then press Record.",true);return;}
 sts.hearing=false;st_card.stop_in();
 st_song.error=nullptr;st_song.begin_edit(sts.punch?"Punch-in":"Record");
 st_song.mst.reset_meters();
 sts.punching=sts.punch;
 if(sts.punching){
  sts.rec_from=sts.sel_a;sts.rec_to=sts.sel_b;sts.play_from=sts.sel_a;
  sts.start=sts.feed=int64_t(sts.sel_a)-int64_t(st_song.bar_frames());
 }else{
  sts.rec_from=sts.cursor;sts.play_from=sts.cursor;sts.rec_to=0;
  sts.start=sts.feed=st_song.count_in?int64_t(sts.cursor)-int64_t(st_song.bar_frames()):int64_t(sts.cursor);
 }
 st_song.quiet_from=sts.rec_from;st_song.quiet_to=sts.punching?sts.rec_to:INT64_MAX;   // 0.34.1: the old take is not heard while the new one goes down
 sts.heard=sts.start;sts.in_frames=0;sts.playing=sts.recording=true;
 st_card.start_both([](int16_t* s,unsigned n){st_fill(s,n);});
 sts.painted_out=0;
 st_say(sts.punching?"Punch-in: a bar of the song, then it records only inside the highlight, and stops a bar after it.":
  st_song.count_in?"Recording after a one-bar count-in. Space or R stops.":"Recording. Space or R stops.");
 log("STUDIO: record\n");
}
void st_seek(uint32_t f){
 if(f>=studio::max_frames)f=studio::max_frames-1;
 if(sts.playing&&!sts.recording){sts.cursor=f;st_stop();sts.cursor=f;st_play();sts.play_from=f;return;}
 if(!sts.playing){sts.cursor=f;sts.heard=f;}
 dirty=true;
}
// The desktop calls this every time round its loop.
bool st_load_tracks_active();
void st_load_tracks_tick();
void studio_tick(){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_tick();return;}
 if(st_load_tracks_active()){st_load_tracks_tick();return;}
 if(!sts.card_ok)return;
 if(sts.playing){
  if(!st_card.pump_out([](int16_t* s,unsigned n){st_fill(s,n);})){
   ++sts.glitches;
   if(sts.recording){st_stop();st_say(ST_NOTE_BUSY,true);return;}
   const int64_t at=sts.start+int64_t(st_card.out_done*ac97::buffer_frames);   // carry on from about where it was
   sts.start=sts.feed=at;st_card.start_out([](int16_t* s,unsigned n){st_fill(s,n);});
  }
  if(sts.recording&&!st_card.pump_in([](const int16_t* s,unsigned n){st_take(s,n);})){
   st_stop();st_say(ST_NOTE_BUSY,true);return;
  }
  sts.heard=st_heard();
  if(sts.recording&&st_song.error){st_stop();return;}
  if(!sts.recording&&!st_song.loop&&!(st_song.drum.on&&!st_song.drum.last)&&sts.heard>int64_t(st_song.song_length())+int64_t(studio::rate)+int64_t(st_song.tail_frames())){st_stop();return;}   // 0.34.0: drums with no last bar play on
  if(sts.recording&&sts.punching&&sts.heard>=sts.rec_to+int64_t(st_song.bar_frames())){st_stop();return;}   // 0.34.0: a bar after the punch-out
  if(sts.recording&&sts.heard>=int64_t(studio::max_frames)-int64_t(studio::rate)){st_stop();st_say("Recording stopped at the ten-minute limit.",true);return;}
  const uint64_t out=st_card.out_position();
  if(out-sts.painted_out>=1600){sts.painted_out=out;dirty=true;}   // about 30 frames a second
 }else{
  st_hear_tick();                                            // 0.34.0: one drum, on its own
  st_input_monitor();
  if(st_card.in_running){
   if(!st_card.pump_in([](const int16_t* s,unsigned n){st_song.meter_only(s,n);if(sts.kview)st_tuner_feed(s,n);})){st_card.start_in();sts.painted_in=0;}
   st_tuner_tick();
   if(st_card.in_done-sts.painted_in>=8){sts.painted_in=st_card.in_done;if(st_song.meter_input>64||sts.shown_in>0)dirty=true;}
  }
 }
}

// ---- the layout ----------------------------------------------------------------------------------
struct StView{int x,y,w,h,row1,row2,ruler,lanes,lane_h,status,head_x,head_w,first,rows;TuRect tl;};
constexpr int st_head_w=270,st_min_w=1020,st_min_h=470;   // 940 (0.34.0, was 840): both button rows fit with short labels, Punch, Drums and Tuner too (MOKI 64 runs at 1024x768)
StView st_view(const Window& w){
 StView v{};v.x=w.x+1;v.y=w.y+31;v.w=w.w-2;v.h=w.h-32;
 v.row1=v.y+6;v.row2=v.row1+38;v.ruler=v.row2+34;v.lanes=v.ruler+22;
 v.status=w.y+w.h-30;
 // 0.32.0: tracks are as tall as when 8 share the window, and stay so: more than fit scroll
 // (scroll bar on the right, the wheel over the track names, Up/Down). Fewer than 8 share it all.
 const int n=studio::clamp(int(st_song.tracks),1,int(studio::track_count)),room=v.status-4-v.lanes;
 const int fit=n<int(studio::start_tracks)?n:int(studio::start_tracks);
 v.lane_h=room/fit;if(v.lane_h<30)v.lane_h=30;
 v.rows=room/v.lane_h;if(v.rows<1)v.rows=1;if(v.rows>n)v.rows=n;
 v.first=studio::clamp(sts.lane_top,0,n-v.rows);
 v.head_x=v.x+6;v.head_w=st_head_w;
 const int tx=v.head_x+v.head_w+4;int tw=v.x+v.w-6-tx-(v.rows<n?14:0);if(tw<40)tw=40;   // room for the scroll bar
 v.tl={tx,v.lanes,tw,v.lane_h*v.rows};
 return v;
}
struct StButton{int id;TuRect r;const char* text;bool compact;};
// Every button and display in the two rows at the top, left to right. When the window is too
// narrow for the full labels, the rows use short ones (and keyboard shortcuts do the rest).
template<class F> void st_lay(const StView& v,bool c,int s1,int s2,F f){   // s1, s2: how much wider (percent) the buttons of row 1 and row 2 are made
 int x=v.x+8;
 const int pad=c?10:18,gap=c?4:8;
 auto add=[&](int id,int w,int y,int h,const char* t){w=w*(y==v.row1?s1:s2)/100;f(StButton{id,{x,y,w,h},t,c});x+=w+4;};
 auto text=[&](int id,int y,int h,const char* full,const char* brief){const char* t=c?brief:full;add(id,tu_text_width(st_small,t)+pad,y,h,t);};
 const int y1=v.row1,h1=32;
 add(SB_HOME,c?32:38,y1,h1,"");add(SB_PLAY,c?32:38,y1,h1,"");add(SB_REC,c?32:38,y1,h1,"");add(SB_LOOP,c?32:38,y1,h1,"");
 x+=gap/2;add(SD_TIME,c?140:156,y1,h1,"");x+=gap;
 add(SB_BPM_DOWN,24,y1,h1,"-");add(SD_BPM,c?62:70,y1,h1,"");add(SB_BPM_UP,24,y1,h1,"+");x+=gap;
 text(SB_CLICK,y1,h1,"Click","Click");text(SB_COUNTIN,y1,h1,"Count-in","Count");text(SB_PUNCH,y1,h1,"Punch","Punch");x+=gap;
 text(SB_INPUT,y1,h1,"Input: Line","Line");x+=gap;
 add(SB_LAT_DOWN,24,y1,h1,"-");add(SD_LAT,(c?0:tu_text_width(st_small,"Offset "))+tu_text_width(st_small,"-500 ms")+12,y1,h1,"");add(SB_LAT_UP,24,y1,h1,"+");
 x+=gap;text(SB_MASTERING,y1,h1,"Mastering","Master");text(SB_DRUMS,y1,h1,"Drums","Drums");text(SB_TUNER,y1,h1,"Tuner","Tuner");
 x=v.x+8;const int y2=v.row2,h2=28;
 text(SB_FILE,y2,h2,"File","File");x+=gap;
 text(SB_IMPORT,y2,h2,"Import","Import");text(SB_EXPORT,y2,h2,"Mix down","Mix");text(SB_BITS,y2,h2,"Mix: 32-bit","32-bit");x+=gap;
 text(SB_UNDO,y2,h2,"Undo","Undo");text(SB_REDO,y2,h2,"Redo","Redo");x+=gap;
 text(SB_CUT,y2,h2,"Cut","Cut");text(SB_COPY,y2,h2,"Copy","Copy");text(SB_PASTE,y2,h2,"Paste","Paste");text(SB_ERASE,y2,h2,"Erase","Erase");x+=gap;
 text(SB_FADE_IN,y2,h2,"Fade in","Fade in");text(SB_FADE_OUT,y2,h2,"Fade out","Fade out");text(SB_NORMALIZE,y2,h2,"Normalize","Norm");x+=gap;
 text(SB_LOOP_SEL,y2,h2,"Loop it","Loop");x+=gap;
 add(SB_ZOOM_OUT,26,y2,h2,"-");add(SB_ZOOM_IN,26,y2,h2,"+");
 if(st_hda_mode){x+=gap;text(SB_SOUND,y2,h2,"Sound: Speaker","Snd");text(SB_VOLUME,y2,h2,"Vol 100%","100%");}   // 0.62.5: this computer's own sound chip: where the sound goes
 x+=gap;text(SB_LOAD_TRACKS,y2,h2,"Load Individual Tracks","Load Tracks");
}
template<class F> void st_lay(const StView& v,bool c,F f){st_lay(v,c,100,100,f);}
// 0.62.7: when the window is wider than the buttons need, the buttons grow to fill the row (up to 1.5 times).
template<class F> void st_buttons(const StView& v,F f){
 const int right=v.x+v.w-6;int end=0;
 st_lay(v,false,100,100,[&](const StButton& b){if(b.r.x+b.r.w>end)end=b.r.x+b.r.w;});
 const bool compact=end>right;
 int s1=100,s2=100;
 for(int row=0;row<2;++row){                                   // each row grows by itself, as far as it fits
  int sc=150;
  for(;sc>100;sc-=2){int e2=0;st_lay(v,compact,row==0?sc:100,row==1?sc:100,[&](const StButton& b){if((b.r.y==v.row1)==(row==0)&&b.r.x+b.r.w>e2)e2=b.r.x+b.r.w;});if(e2<=right)break;}
  (row==0?s1:s2)=sc;
 }
 st_lay(v,compact,s1,s2,[&](const StButton& b){if(b.r.x+b.r.w<=right)f(b);});
}
struct StHead{TuRect name,arm,mute,solo,fx,vol,pan,input,meter;int top,h;bool tall;};
StHead st_head(const StView& v,int t){
 StHead r{};r.top=v.lanes+(t-v.first)*v.lane_h;r.h=v.lane_h-2;r.tall=r.h>=44;
 const int row=r.tall?r.top+5:r.top+(r.h-18)/2;
 r.name={v.head_x+8,row,92,18};
 r.arm={v.head_x+104,row,22,18};r.mute={v.head_x+128,row,22,18};r.solo={v.head_x+152,row,22,18};
 r.fx={v.head_x+176,row,26,18};                     // 0.29.9: the track's effects
 r.vol={v.head_x+208,row+3,v.head_w-216,12};
 r.pan=r.tall?TuRect{v.head_x+40,r.top+27,90,12}:TuRect{0,0,0,0};
 r.input=r.tall?TuRect{v.head_x+200,r.top+24,62,18}:TuRect{0,0,0,0};   // 0.33.0: In 1+2 / In 1 / In 2
 r.meter={v.head_x+8,r.top+r.h-5,v.head_w-16,3};
 return r;
}
bool st_shown(const StView& v,int t){return t>=v.first&&t<v.first+v.rows;}
// 0.32.0: the track scroll bar, right of the lanes (width 0 when every track fits)
bool st_scrolls(const StView& v){return v.rows<int(st_song.tracks);}
TuRect st_tscroll_rect(const StView& v){return st_scrolls(v)?TuRect{v.tl.x+v.tl.w+3,v.lanes,11,v.tl.h}:TuRect{0,0,0,0};}
TuRect st_tscroll_thumb(const StView& v){
 const TuRect r=st_tscroll_rect(v);if(!r.w)return r;const int n=int(st_song.tracks);
 int h=r.h*v.rows/n;if(h<20)h=20;const int span=n-v.rows;
 return {r.x,r.y+(span?(r.h-h)*v.first/span:0),r.w,h};
}
TuRect st_add_rect(const StView& v){return {v.head_x+v.head_w-76,v.ruler+1,74,18};}   // 0.29.7: "+ Track"
TuRect st_master_rect(const StView& v){return {v.x+v.w-6-250,v.status+9,100,12};}
TuRect st_prompt_rect(const StView& v){return {v.x+40,v.status-60,v.w-80,52};}
TuRect st_fl_rect(const StView& v){const TuRect p=st_prompt_rect(v);const int top=v.lanes-30;return {p.x,top,p.w,p.y-8-top};}
constexpr int st_fl_row_h=26;
int st_ex_off(){return sts.prompt==StPrompt::Export?58:0;}           // 0.66.4: Mix down has a loudness strip above the list
int st_fl_rows(const StView& v){const int n=(st_fl_rect(v).h-70-st_ex_off())/st_fl_row_h;return n<1?1:n;}
// Row i of the list (i counts from the top of what is shown); the "Up" button is above the rows.
TuRect st_fl_row(const StView& v,int i){const TuRect r=st_fl_rect(v);return {r.x+10,r.y+66+st_ex_off()+i*st_fl_row_h,r.w-20,st_fl_row_h-2};}
TuRect st_ex_strip(const StView& v){const TuRect r=st_fl_rect(v);return {r.x+10,r.y+62,r.w-20,54};}
TuRect st_ex_measure(const StView& v){const TuRect s2=st_ex_strip(v);return {s2.x+s2.w-246,s2.y+4,118,22};}
TuRect st_ex_match(const StView& v){const TuRect s2=st_ex_strip(v);return {s2.x+s2.w-124,s2.y+4,118,22};}
TuRect st_ex_target(const StView& v){const TuRect s2=st_ex_strip(v);return {s2.x+s2.w-246,s2.y+29,240,21};}
// 0.33.0: drive i's button, in a row under the title (width 0 when it does not fit)
TuRect st_fl_drive(const StView& v,int i){
 const TuRect r=st_fl_rect(v);int x=r.x+10;
 for(int k=0;k<=i&&k<stf.dv_count;++k){
  const int w=tu_text_width(st_small,stf.dv_label[k])+20;
  if(x+w>r.x+r.w-10)return {0,0,0,0};
  if(k==i)return {x,r.y+34,w,24};
  x+=w+6;
 }
 return {0,0,0,0};
}
TuRect st_fl_up(const StView& v){const TuRect r=st_fl_rect(v);return {r.x+r.w-110,r.y+6,100,24};}
// 0.35.0: Mix down's bit depth button (16, 24 or 32), left of "Up a folder"
TuRect st_fl_bits(const StView& v){const TuRect r=st_fl_rect(v);return {r.x+r.w-250,r.y+6,130,24};}
TuRect st_prompt_button(const StView& v,int i){const TuRect p=st_prompt_rect(v);return {p.x+p.w-12-(2-i)*96,p.y+12,88,28};}
// 0.30.0: as many songs as fit in the window (the newest drive, B:, is listed first).
int st_list_shown(const StView& v){int n=(v.h-60-100)/26;if(n<1)n=1;return sts.song_count<n?sts.song_count:n;}
TuRect st_list_rect(const StView& v){const int n=st_list_shown(v);const int h=60+(n?n:1)*26+40;return {v.x+(v.w-420)/2,v.y+60,420,h};}
TuRect st_list_row(const StView& v,int i){const TuRect r=st_list_rect(v);return {r.x+12,r.y+48+i*26,r.w-24,24};}
TuRect st_list_cancel(const StView& v){const TuRect r=st_list_rect(v);return {r.x+r.w-100,r.y+r.h-38,88,28};}
bool st_in(const TuRect& r){return r.w>0&&hit(r.x,r.y,r.w,r.h);}
bool st_rack(){return sts.mview||sts.fxview||sts.tview||sts.dview||sts.kview;}       // 0.29.9: the lanes are covered (mastering or a track's effects)

// Keep frame f on screen (scrolling by most of a screen when it runs off the right).
void st_follow(int64_t f){
 const StView v=st_view(windows[studio_window]);
 const int64_t span=int64_t(v.tl.w)*sts.zoom;
 if(f<int64_t(sts.view))sts.view=uint64_t(f>span/10?f-span/10:0);
 else if(f>=int64_t(sts.view)+span*19/20)sts.view=uint64_t(f-span/10);
}
void st_zoom(int dir,int around_x=-1){
 const StView v=st_view(windows[studio_window]);
 if(around_x<0)around_x=v.tl.x+v.tl.w/2;
 const uint32_t keep=st_frame_at(v.tl,around_x);
 uint32_t z=sts.zoom;
 if(dir>0&&z>st_zoom_min)z/=2;else if(dir<0&&z<st_zoom_max)z*=2;
 sts.zoom=z;
 const int64_t off=int64_t(around_x-v.tl.x)*z;
 sts.view=keep>off?uint64_t(keep-off):0;
 dirty=true;
}

// ---- editing -----------------------------------------------------------------------------------------
template<class Op> bool st_edit(const char* label,Op op){
 if(sts.playing)st_stop();
 st_song.error=nullptr;st_song.begin_edit(label);
 const bool ok=op();
 st_song.end_edit();
 if(!ok)st_say(st_song.error?st_song.error:"That could not be done.",true);
 else{char m[120];studio::copy(m,label,sizeof m);studio::cat(m,sizeof m," done. Ctrl+Z undoes it.");st_say(m);}
 dirty=true;return ok;
}
bool st_need_sel(){if(st_has_sel())return true;st_say("First drag across a track to select part of it.",true);return false;}
void st_undo(bool redo){
 if(sts.recording)return;
 if(sts.playing)st_stop();
 if(redo?!st_song.can_redo():!st_song.can_undo()){st_say(redo?"There is nothing to redo.":"There is nothing to undo.",true);return;}
 st_song.swap_undo();
 if(sts.track>=int(st_song.tracks)){sts.track=int(st_song.tracks)-1;sts.sel_a=sts.sel_b=0;}
 char m[120];studio::copy(m,redo?"Redid ":"Undid ",sizeof m);studio::cat(m,sizeof m,st_song.undo_label);
 studio::cat(m,sizeof m,redo?".":". Ctrl+Y redoes it.");st_say(m);
}
void st_select_track(int t){
 sts.track=studio::clamp(t,0,int(st_song.tracks)-1);
 // 0.29.7: keep the selected track on screen
 const StView v=st_view(windows[studio_window]);
 if(sts.track<v.first)sts.lane_top=sts.track;else if(sts.track>=v.first+v.rows)sts.lane_top=sts.track-v.rows+1;
 dirty=true;
}
void st_scroll_tracks(int by){
 const StView v=st_view(windows[studio_window]);
 sts.lane_top=studio::clamp(v.first+by,0,int(st_song.tracks)-v.rows);dirty=true;
}
void st_add_track(){
 if(sts.recording){st_say("Stop recording first, then add a track.",true);return;}
 if(!st_song.add_track()){st_say(st_song.error,true);return;}
 st_select_track(int(st_song.tracks)-1);
 char m[120]="Track ";studio::cat_num(m,sizeof m,st_song.tracks);studio::cat(m,sizeof m," added. ");
 studio::cat(m,sizeof m,st_song.tracks<studio::track_count?"Click + Track (or press T) for another; up to 32.":"That is all 32.");
 st_say(m);
}

// ---- songs on disk ---------------------------------------------------------------------------------
void st_path(char* out,unsigned cap,const char* leaf){st_folder_of(out,cap);studio::cat(out,cap,"\\");studio::cat(out,cap,leaf);}
void st_track_file(char* out,unsigned cap,unsigned t){char leaf[12]="T";studio::cat_num(leaf,sizeof leaf,t+1);studio::cat(leaf,sizeof leaf,".WAV");st_path(out,cap,leaf);}
// ---- 0.29.2: the file list ------------------------------------------------------------------------------
// Under Import and Open WAV to master: the folders and WAV files in the folder the path names,
// those starting with what is typed after the last backslash. Click a folder to go in, a file to take it.
bool st_is_track_load(){return sts.prompt==StPrompt::LoadTracks;}
bool st_import_formats(){return sts.prompt==StPrompt::Import||sts.prompt==StPrompt::Drum||st_is_track_load();}
bool st_has_list(){return st_is_track_load()|| sts.prompt==StPrompt::Import||sts.prompt==StPrompt::Master||sts.prompt==StPrompt::Export||sts.prompt==StPrompt::Drum;}   // 0.34.0: a drum's own sound   // 0.33.0: Mix down too
bool st_ends(const char* n,const char* ext){const unsigned k=studio::len(n),e=studio::len(ext);if(k<e)return false;
 for(unsigned i=0;i<e;++i){char x=n[k-e+i];if(x>='A'&&x<='Z')x+=32;if(x!=ext[i])return false;}return true;}
bool st_wav_name(const char* n){return st_ends(n,".wav");}
// 0.33.0: what Import can open: WAV, and where the computer can turn them into WAV (Windows), MP3 and the like
bool st_audio_name(const char* n){
 if(st_wav_name(n))return true;
 if(!st_can_decode())return false;
 return st_ends(n,".mp3")||st_ends(n,".m4a")||st_ends(n,".aac")||st_ends(n,".wma")||st_ends(n,".flac");
}
void st_drives_refresh(){stf.dv_count=0;st_list_drives([&](const char* root,const char* label){if(stf.dv_count<26){studio::copy(stf.dv_root[stf.dv_count],root,4);studio::copy(stf.dv_label[stf.dv_count],label,48);++stf.dv_count;}});}
bool st_name_before(const char* a,bool ad,const char* b,bool bd){
 if(ad!=bd)return ad;
 for(;*a&&*b;++a,++b){char x=*a,y=*b;if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y)return x<y;}
 return *b!=0;
}
bool st_digit(char c){return c>='0'&&c<='9';}
bool st_natural_before(const char* a,bool ad,const char* b,bool bd){
 if(ad!=bd)return ad;
 const char* original_a=a;
 const char* original_b=b;
 while(*a&&*b){
  if(st_digit(*a)&&st_digit(*b)){
   const char* ae=a;while(st_digit(*ae))++ae;
   const char* be=b;while(st_digit(*be))++be;
   const char* az=a;while(az<ae&&*az=='0')++az;
   const char* bz=b;while(bz<be&&*bz=='0')++bz;
   if(ae-az!=be-bz)return ae-az<be-bz;
   for(;az<ae;++az,++bz)if(*az!=*bz)return *az<*bz;
   a=ae;b=be;
  }else{
   const unsigned char x=*a>='a'&&*a<='z'?*a-32:*a;
   const unsigned char y=*b>='a'&&*b<='z'?*b-32:*b;
   if(x!=y)return x<y;
   ++a;++b;
  }
 }
 if(*a||*b)return *b!=0;
 for(;*original_a&&*original_a==*original_b;++original_a,++original_b){}
 return static_cast<unsigned char>(*original_a)<static_cast<unsigned char>(*original_b);
}

void st_fl_refresh(){
 if(st_is_track_load()){
  for(auto& selected:stf.selected)selected=false;
  stf.anchor=-1;
 }
 char folder[160];studio::copy(folder,sts.field,sizeof folder);
 unsigned cut=0;for(unsigned i=0;folder[i];++i)if(folder[i]=='\\')cut=i+1;
 const char* typed=sts.prompt==StPrompt::Export?"":sts.field+cut;folder[cut]=0;   // Mix down: the part after \ is the new file's name
 // 0.63.4: just a drive letter ("Z" or "Z:") shows that drive's top folder, so you can see what is there.
 if(!cut){const char l=sts.field[0];
  if(((l>='A'&&l<='Z')||(l>='a'&&l<='z'))&&(!sts.field[1]||(sts.field[1]==':'&&!sts.field[2]))){folder[0]=l;folder[1]=':';folder[2]='\\';folder[3]=0;cut=3;typed="";}}
 if(!cut){stf.fl_count=0;stf.fl_error=ST_NOTE_FOLDER;studio::copy(stf.fl_folder,"",sizeof stf.fl_folder);return;}
 bool same_folder=true;for(unsigned i=0;;++i){char x=folder[i],y=stf.fl_folder[i];if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y){same_folder=false;break;}if(!x)break;}
 studio::copy(stf.fl_folder,folder,sizeof stf.fl_folder);
 stf.fl_count=0;if(!same_folder)stf.fl_top=0;
 stf.fl_error=st_list_dir(folder,[&](const char* name,bool dir,uint64_t size){
  if(stf.fl_count>=StFiles::fl_max||(!dir&&!(st_import_formats()?st_audio_name(name):st_wav_name(name))))return;
  for(unsigned i=0;typed[i];++i){char x=typed[i],y=name[i];if(!y)return;if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y)return;}
  if(st_is_track_load()&&studio::len(name)>=StFiles::fl_len)return;
  int at=stf.fl_count++;                                                // keep it sorted: folders, then by name
  while(at>0&&(st_is_track_load()?st_natural_before:st_name_before)(name,dir,stf.fl_name[at-1],stf.fl_dir[at-1])){
   studio::copy(stf.fl_name[at],stf.fl_name[at-1],StFiles::fl_len);stf.fl_dir[at]=stf.fl_dir[at-1];stf.fl_kb[at]=stf.fl_kb[at-1];--at;}
  studio::copy(stf.fl_name[at],name,StFiles::fl_len);stf.fl_dir[at]=dir;stf.fl_kb[at]=uint32_t(size/1024);
 });
 if(stf.fl_top>stf.fl_count)stf.fl_top=0;
}
#include "load_tracks.inc"
bool st_load_tracks_active(){return st_load_tracks.total!=0;}

void st_set_field(const char* t){studio::copy(sts.field,t,sizeof sts.field);sts.caret=studio::len(sts.field);}   // 0.33.0: caret at the end
void st_open_prompt(StPrompt p,const char* initial){sts.prompt=p;st_set_field(initial);stf.fl_top=0;stf.fl_folder[0]=0;if(st_has_list()){st_drives_refresh();st_fl_refresh();}dirty=true;}
// 0.33.0: the file name at the end of the text box (for Mix down, kept when the folder changes)
const char* st_field_name(){unsigned cut=0;for(unsigned i=0;sts.field[i];++i)if(sts.field[i]=='\\')cut=i+1;return sts.field+cut;}
void st_go_folder(const char* folder){
 char f[160];studio::copy(f,folder,sizeof f);
 if(sts.prompt==StPrompt::Export){char name[100];studio::copy(name,st_field_name(),sizeof name);studio::cat(f,sizeof f,name);}
 st_set_field(f);st_fl_refresh();dirty=true;
}
bool st_save(){
 if(sts.playing)st_stop();
 if(!sts.saved_once){st_open_prompt(StPrompt::SaveAs,studio::starts(st_song.name,"Untitled")?"":st_song.name);return false;}
#ifdef ST_HAS_WORKER
 if(st_defer(1,nullptr))return true;   // 0.66.41: a song on Z: is saved by the worker, in the background
#endif
 // 0.30.0: on B: whenever it is there. A song opened from C: moves to B: (every track is written;
 // the copy on C: stays until you delete it); with no B:, a song goes on C: as before.
 bool moved=false;
 if(!sts.song_z&&!sts.song_b&&st_b_ready()){
  char old[200];studio::copy(old,st_c_root(),sizeof old);studio::cat(old,sizeof old,"\\");studio::cat(old,sizeof old,st_song.name);
  moved=st_is_folder(old);sts.song_b=true;
 }
 else if(!sts.song_z&&sts.song_b&&!st_b_ready())sts.song_b=false;
 {char probe[96];st_folder_of(probe,sizeof probe);if(!st_is_folder(probe))for(auto& k:st_song.track)k.dirty=true;}   // a new folder needs every track
 st_busy("Saving...");
 const uint64_t save_started=st_seconds();
 const char* e=st_folder(st_cur_root());
 char folder[96];st_folder_of(folder,sizeof folder);
 if(!e)e=st_folder(folder);
 if(e){st_say(e,true);return false;}
 unsigned written=0,to_write=0;
 for(unsigned t=0;t<studio::track_count;++t)if(st_song.track[t].length&&st_song.track[t].dirty)++to_write;
 for(unsigned t=0;t<studio::track_count;++t){
  char path[128];st_track_file(path,sizeof path,t);
  auto& k=st_song.track[t];
  if(!k.length){if(st_exists(path))st_remove(path);k.dirty=false;continue;}
  if(!k.dirty&&st_exists(path))continue;
  {char m[120]="Saving ";studio::cat(m,sizeof m,k.name);studio::cat(m,sizeof m," (");studio::cat_num(m,sizeof m,written+1);studio::cat(m,sizeof m," of ");
   studio::cat_num(m,sizeof m,to_write>written?to_write:written+1);studio::cat(m,sizeof m,")...");st_busy(m);}
  const uint64_t size=st_song.track_wav_size(t);
  uint8_t* buf=st_stage_alloc(size);
  if(!buf){st_say("There is not enough free memory to write a track. Nothing after it was saved.",true);return false;}
  st_song.track_wav(t,buf);
  e=st_write(path,buf,size);
  st_stage_free(buf,size);
  if(e){char m[200]="Could not save ";studio::cat(m,sizeof m,k.name);studio::cat(m,sizeof m,": ");studio::cat(m,sizeof m,e);st_say(m,true);return false;}
  k.dirty=false;++written;
 }
 // 0.34.0: the drums' own sounds, DRUM1.WAV .. DRUM8.WAV (only those that are not built in)
 for(int d=0;d<studio::drums::voices;++d){
  char leaf[12]="DRUM";studio::cat_num(leaf,sizeof leaf,d+1);studio::cat(leaf,sizeof leaf,".WAV");char path[128];st_path(path,sizeof path,leaf);
  const uint32_t n=st_song.kit.own_n[d];
  if(!n){if(st_exists(path))st_remove(path);continue;}
  if(!sts.drum_sounds_dirty&&st_exists(path))continue;
  const uint64_t size=44+uint64_t(n)*2;uint8_t* buf=st_stage_alloc(size);
  if(!buf){st_say("There is not enough free memory to save a drum sound.",true);return false;}
  studio::Studio::wav_header(buf,1,n*2);
  for(uint32_t i=0;i<n;++i){const uint16_t x=uint16_t(st_song.kit.own[d][i]);buf[44+2*i]=uint8_t(x);buf[45+2*i]=uint8_t(x>>8);}
  e=st_write(path,buf,size);st_stage_free(buf,size);
  if(e){char m[200]="Could not save a drum sound: ";studio::cat(m,sizeof m,e);st_say(m,true);return false;}
 }
 sts.drum_sounds_dirty=false;
 static char text[8192];const unsigned n=st_song.save_text(text,sizeof text);
 char path[128];st_path(path,sizeof path,"SONG.MST");
 e=st_write(path,text,n);
 if(e){st_say(e,true);return false;}
 st_song.settings_dirty=false;
 char m[400]="Saved in ";studio::cat(m,sizeof m,folder);studio::cat(m,sizeof m," (");studio::cat_num(m,sizeof m,written);
 studio::cat(m,sizeof m,written==1?" track written).":" tracks written).");
 if(moved)studio::cat(m,sizeof m," It moved there from C:; the old copy on C: is still there until you delete it (Files).");
 else if(sts.song_z)studio::cat(m,sizeof m," It is on Z: (the Dell).");
 else if(sts.song_b)studio::cat(m,sizeof m,ST_NOTE_SAVED);
 else studio::cat(m,sizeof m," B: is not there, so it went on C:, which is small.");
 {const uint64_t took=st_seconds()-save_started;studio::cat(m,sizeof m," Took ");studio::cat_num(m,sizeof m,unsigned(took));studio::cat(m,sizeof m," s.");}
 st_say(m);
 log("STUDIO: saved\n");return true;
}
void st_new(){
 if(sts.playing)st_stop();
 st_song.reset();sts.saved_once=false;sts.song_z=false;sts.song_b=st_b_ready();sts.cursor=0;sts.view=0;sts.sel_a=sts.sel_b=0;sts.track=0;sts.lane_top=0;sts.tview=sts.fxview=sts.dview=false;sts.drum_sounds_dirty=false;
 st_say("New song. Arm a track with its R button and press Record.");
}
// drive: 1 for B:\STUDIO, 0 for C:\STUDIO, -1 for B: when the song is there, else C:.
bool st_load(const char* song,int drive=-1){
 if(sts.playing)st_stop();
#ifdef ST_HAS_WORKER
 if(st_defer(6,song,drive))return true;   // 0.66.45: a song on Z: is opened by the worker, in the background
#endif
 const uint64_t open_started=st_seconds();       // 0.66.6: how long opening took
 sts.tview=sts.dview=false;                      // 0.33.2: another song: back to its tracks
 if(drive<0){char b[96];studio::copy(b,"B:\\STUDIO\\",sizeof b);studio::cat(b,sizeof b,song);drive=st_b_ready()&&st_is_folder(b)?1:0;}
 char folder[96];studio::copy(folder,drive==2?"Z:\\STUDIO":st_song_root(drive==1),sizeof folder);studio::cat(folder,sizeof folder,"\\");studio::cat(folder,sizeof folder,song);
 static char text[16384];unsigned n=0;
 char path[128];studio::copy(path,folder,sizeof path);studio::cat(path,sizeof path,"\\SONG.MST");
 const char* e=st_read(path,[&](const uint8_t* p,unsigned k){for(unsigned i=0;i<k&&n+1<sizeof text;++i)text[n++]=char(p[i]);return n+1<sizeof text;});
 if(e){char m[200]="Could not open ";studio::cat(m,sizeof m,song);studio::cat(m,sizeof m,": ");studio::cat(m,sizeof m,e);st_say(m,true);return false;}
 text[n]=0;
 if(!studio::starts(text,"MOKI STUDIO 1")){st_say("That folder does not hold a Moki Studio song.",true);return false;}
 st_busy("Opening...");
 st_song.reset();
 if(!st_song.load_text(text,n)){st_say(st_song.error,true);return false;}
 studio::copy(st_song.name,song,sizeof st_song.name);
 const char* problem=nullptr;
 if(st_song.drum.kit&&!st_drum_bank_load(st_song.drum.kit))problem="The song's acoustic drum kit could not be loaded. Check B:\\DRUMKITS.";
 for(unsigned t=0;t<studio::track_count;++t){
  char file[128];studio::copy(file,folder,sizeof file);studio::cat(file,sizeof file,"\\T");studio::cat_num(file,sizeof file,t+1);studio::cat(file,sizeof file,".WAV");
  if(!st_exists(file))continue;
  studio::WavReader r;uint32_t f=0;bool full=false;
  e=st_read(file,[&](const uint8_t* p,unsigned k){
   return r.feed(p,k,[&](int16_t s){if(f>=studio::max_frames){full=true;return false;}if(s&&!st_song.put(t,f,s)){full=true;return false;}++f;return true;})&&!full;
  });
  if(f>st_song.track[t].length)st_song.track[t].length=f;
  st_song.repeak(t,0,st_song.track[t].length);
  if(e)problem=e;else if(r.state==studio::WavReader::Bad)problem=r.error;else if(full)problem=st_song.error?st_song.error:"A track was too long.";
 }
 for(int d=0;d<studio::drums::voices;++d){            // 0.34.0: the drums' own sounds
  char file[128];studio::copy(file,folder,sizeof file);studio::cat(file,sizeof file,"\\DRUM");studio::cat_num(file,sizeof file,d+1);studio::cat(file,sizeof file,".WAV");
  if(!st_exists(file))continue;
  studio::WavReader r;uint32_t f=0;
  st_read(file,[&](const uint8_t* p,unsigned k){return r.feed(p,k,[&](int16_t x){if(f>=studio::drums::own_max)return false;st_song.kit.own[d][f++]=x;return true;});});
  st_song.kit.own_n[d]=r.state==studio::WavReader::Bad?0:f;
 }
 sts.drum_sounds_dirty=false;
 st_song.show_used();sts.lane_top=0;                // 0.29.7
 st_song.drop_undo();
 for(auto& k:st_song.track)k.dirty=false;
 st_song.settings_dirty=false;sts.saved_once=true;sts.song_z=drive==2;sts.song_b=drive==1;
 sts.cursor=0;sts.view=0;sts.sel_a=sts.sel_b=0;sts.track=0;
 if(problem){char m[200]="Opened, but: ";studio::cat(m,sizeof m,problem);st_say(m,true);}
 else{char m[200]="Opened ";studio::cat(m,sizeof m,song);studio::cat(m,sizeof m,". Took ");studio::cat_num(m,sizeof m,unsigned(st_seconds()-open_started));studio::cat(m,sizeof m," s.");st_say(m);}
 log("STUDIO: opened\n");
 return true;
}
void st_show_list(){
 sts.song_count=0;
 st_list_songs([&](const char* name,bool on_b){if(sts.song_count<st_max_songs){sts.songs_z[sts.song_count]=false;sts.songs_b[sts.song_count]=on_b;studio::copy(sts.songs[sts.song_count++],name,32);}});
 if(z_mounted())st_list_dir("Z:\\STUDIO",[&](const char* name,bool dir,uint64_t){if(dir&&name[0]!='.'&&sts.song_count<st_max_songs){sts.songs_z[sts.song_count]=true;sts.songs_b[sts.song_count]=false;studio::copy(sts.songs[sts.song_count++],name,32);}});   // 0.63.5: songs on the Dell
 sts.list_open=true;dirty=true;
}
void st_import(const char* path){
 if(sts.playing)st_stop();
#ifdef ST_HAS_WORKER
 if(st_defer(5,path))return;   // 0.66.45: a file on Z: is imported by the worker, in the background
#endif
 st_busy("Importing...");
 const unsigned t=unsigned(sts.track);const uint32_t at=sts.cursor;
 studio::WavReader r;uint32_t f=0;bool full=false;
 st_song.error=nullptr;st_song.begin_edit("Import");
 const char* e=st_read(path,[&](const uint8_t* p,unsigned k){
  return r.feed(p,k,[&](int16_t s){
   const uint32_t pos=at+f;
   if(pos>=studio::max_frames){full=true;return false;}
   if((s||pos<st_song.track[t].length)&&!st_song.put(t,pos,s)){full=true;return false;}
   ++f;return true;
  })&&!full;
 });
 if(f&&at+f>st_song.track[t].length){st_song.track[t].length=at+f;st_song.track[t].dirty=true;}
 st_song.end_edit();st_song.repeak(t,at,at+f);
 if(e){st_say(e,true);return;}
 if(r.state==studio::WavReader::Bad){st_say(r.error,true);return;}
 if(!f){st_say("That file has no sound in it.",true);return;}
 char m[200]="Imported ";char tt[24];studio::time_text(tt,sizeof tt,f);studio::cat(m,sizeof m,tt);
 studio::cat(m,sizeof m," into ");studio::cat(m,sizeof m,st_song.track[t].name);
 studio::cat(m,sizeof m,full?" (cut short: too long or out of memory).":". Ctrl+Z undoes it.");
 st_say(m,full);dirty=true;
}
// 0.29.5: how far a mixdown is, on the screen (the mouse waits until it is done).
void st_mix_progress(uint32_t done,uint32_t total){
 char m[80]="";studio::cat(m,sizeof m,st_song.mst.set.on?"Mastering... ":"Mixing... ");
 studio::cat_num(m,sizeof m,uint64_t(done)*100/total);studio::cat(m,sizeof m,"%");st_busy(m);
}
void st_mb_text(char* m,unsigned cap,uint64_t bytes){studio::cat_num(m,cap,(bytes+(1u<<20)-1)>>20);studio::cat(m,cap," MB");}
// 0.66.4: how loud the mix will be, before it is written: the whole song goes through the chain once (the same sound Mix down writes)
// and the loudness meter listens (integrated LUFS, EBU R128); the highest peak is kept too.
void st_mix_measure(){
 if(sts.playing)st_stop();
 if(!st_song.song_length()||!st_song.mix_frames()){sts.mix_valid=false;return;}
 st_busy("Measuring how loud this mix will be... (a long song takes a little while)");
 sts.mix_lufs=st_song.measure_song();sts.mix_peak=st_song.mst.peak_hold;sts.mix_valid=true;
 st_say("Loudness measured. The gauge shows where this mix lands; Match loudness moves it to the target.");
}
void st_export(const char* path){
 if(sts.playing)st_stop();
 if(!st_song.song_length()||!st_song.mix_frames()){st_say("There is nothing to mix yet.",true);return;}
#ifdef ST_HAS_WORKER
 if(st_defer(2,path))return;   // 0.66.41: a mixdown to Z: is made and written by the worker, in the background
#endif
 const uint32_t frames=st_song.mix_frames()+st_song.tail_frames();   // 0.32.0: start to end marker; 0.29.9: and the reverb tail
 const int bits=int(studio::Studio::wav_bits(st_song.mix_bits));          // 0.35.0
 const uint64_t size=st_song.mix_wav_size(frames,bits);
 // 0.29.5: room on B: first - before minutes of mixing, not after
 if(st_is_b(path)){uint64_t room=0;if(st_b_free(room)&&room<size+(1u<<20)){
  char m[240]="B: is full: the song needs ";st_mb_text(m,sizeof m,size);studio::cat(m,sizeof m," and B: has ");st_mb_text(m,sizeof m,room);
  studio::cat(m,sizeof m,ST_NOTE_FULL);st_say(m,true);return;}}
 // 0.62.4: make the folder the file goes in when it is not there yet (it used to just fail)
 { char dir[300];studio::copy(dir,path,sizeof dir);unsigned cut=0;for(unsigned i=0;dir[i];++i)if(dir[i]=='\\')cut=i;
   if(cut>2){dir[cut]=0;if(const char* fe=st_folder(dir)){st_say(fe,true);return;}} }
 uint8_t* buf=st_stage_alloc(size);
 if(!buf){st_say("There is not enough free memory to mix the whole song at once.",true);return;}
 st_busy(st_song.mst.set.on?"Mastering... 0%":"Mixing... 0%");
 const uint64_t t0=st_seconds();
 st_song.mix_wav(buf,frames,st_mix_progress,bits);
 const uint64_t t1=st_seconds();
 char saving[200]="Saving to ";studio::cat(saving,sizeof saving,path);studio::cat(saving,sizeof saving,st_is_b(path)&&!is_z_path(path)?"... 0%":"... please wait (no percentage here; a whole song takes about half a minute)");st_busy(saving);
 const char* e=st_write_progress(path,buf,size,[&](uint64_t done,uint64_t total){
  char m[160]="Saving to ";studio::cat(m,sizeof m,path);studio::cat(m,sizeof m,"... ");studio::cat_num(m,sizeof m,done*100/total);studio::cat(m,sizeof m,"%");st_busy(m);});
 st_stage_free(buf,size);
 const uint64_t t2=st_seconds();
 if(e){st_say(e,true);return;}
 const bool mastered=st_song.mst.set.on;
 char m[360]="";studio::cat(m,sizeof m,mastered?"Mastered ":"Mixed ");char tt[24];studio::time_text(tt,sizeof tt,frames);studio::cat(m,sizeof m,tt);
 studio::cat(m,sizeof m,bits==16?" of stereo to ":bits==24?" of 24-bit stereo to ":" of 32-bit stereo to ");studio::cat(m,sizeof m,path);
 if(mastered){const int32_t i=st_song.mst.loud.integrated();if(i>-700){studio::cat(m,sizeof m,", ");if(i<0&&i>-10)studio::cat(m,sizeof m,"-");studio::cat_num(m,sizeof m,i/10);studio::cat(m,sizeof m,".");studio::cat_num(m,sizeof m,(i<0?-i:i)%10);studio::cat(m,sizeof m," LUFS");}}
 studio::cat(m,sizeof m,".");
 if(st_is_b(path))studio::cat(m,sizeof m,ST_NOTE_MIX);
 // 0.29.6: how long each part took (so a slow disk shows up as a number)
 studio::cat(m,sizeof m,mastered?" (mastering ":" (mixing ");studio::cat_num(m,sizeof m,t1-t0);studio::cat(m,sizeof m," s, saving ");studio::cat_num(m,sizeof m,t2-t1);studio::cat(m,sizeof m," s)");
 st_say(m);
 log("STUDIO: mixed down\n");
}
void st_ask(StAsk a,int arg=0){sts.ask=a;sts.ask_arg=arg;dirty=true;}
void st_do_remove_track(int t);           // 0.32.0, below
bool st_insert_amount(const char* t,uint32_t& out);void st_insert_time(uint32_t at,uint32_t n);   // 0.33.0, below
void st_master_file(const char* path);   // apps/studio/mastering.inc
void st_finish_prompt(){
 if(st_is_track_load()){st_load_tracks_start();return;}
 const StPrompt p=sts.prompt;sts.prompt=StPrompt::None;dirty=true;
 if(p==StPrompt::Master){
  if(!sts.field[0])return;
  if(st_unsaved()){studio::copy(sts.pending,sts.field,sizeof sts.pending);st_ask(StAsk::Master);return;}
  st_master_file(sts.field);return;
 }
 if(p==StPrompt::SaveAs){
  // 0.63.1: Z:\name or C:\name picks the drive (a bare name goes where it always did).
  bool want_z=false,want_c=false;const char* typed=sts.field;
  if(typed[0]&&typed[1]==':'&&(typed[2]=='\\'||typed[2]==0)){
   const char d=jfs::fold(typed[0]);
   if(d=='Z'){if(!z_mounted()){st_say("Z: is not connected yet. Connect it first (Console, or open Z: in Files).",true);sts.prompt=p;return;}want_z=true;}
   else if(d=='C')want_c=true;
   else if(d=='B'){if(!st_b_ready()){st_say("There is no drive B: on this computer. Use Z: or C:.",true);sts.prompt=p;return;}}
   else{st_say("There is no drive with that letter. Use C: or Z:.",true);sts.prompt=p;return;}
   typed+=typed[2]?3:2;
  }
  char name[32];st_name_for(name,sizeof name,typed);
  if(!name[0]){st_say("Give the song a name (letters, digits, spaces, - and _).",true);sts.prompt=p;return;}
  char there[96];studio::copy(there,want_z?"Z:\\STUDIO":want_c?st_c_root():(sts.song_z&&!want_c)?"Z:\\STUDIO":st_song_root(st_b_ready()||sts.song_b),sizeof there);studio::cat(there,sizeof there,"\\");studio::cat(there,sizeof there,name);
  if(st_is_folder(there)&&!(sts.saved_once&&jfs::same(name,st_song.name))){
   char m[160]="There is already a song called ";studio::cat(m,sizeof m,name);studio::cat(m,sizeof m,". Choose another name.");
   st_say(m,true);sts.prompt=p;return;
  }
  studio::copy(st_song.name,name,sizeof st_song.name);
  if(want_z){sts.song_z=true;}else if(want_c){sts.song_z=false;sts.song_b=false;}
  for(auto& k:st_song.track)k.dirty=true;                    // a new folder needs every track
  sts.saved_once=true;st_song.settings_dirty=true;st_save();
 }else if(p==StPrompt::Rename){
  if(sts.field[0]){studio::copy(st_song.track[sts.track].name,sts.field,sizeof st_song.track[0].name);st_song.settings_dirty=true;}
 }else if(p==StPrompt::Import){
  if(sts.field[0])st_import(sts.field);
 }else if(p==StPrompt::Drum){
  if(sts.field[0])st_drum_load(sts.field);
 }else if(p==StPrompt::Export){
  if(sts.field[0])st_export(sts.field);
 }else if(p==StPrompt::Insert){
  uint32_t n=0;
  if(!st_insert_amount(sts.field,n)){st_say("Type how much space, such as 2 bars, 3 beats or 1.5 s.",true);sts.prompt=p;return;}
  st_insert_time(sts.insert_at,n);
 }
}
void st_answer(bool yes){
 const StAsk a=sts.ask;sts.ask=StAsk::None;dirty=true;
 if(!yes)return;
 if(a==StAsk::New)st_new();
 else if(a==StAsk::Master)st_master_file(sts.pending);
 else if(a==StAsk::Open&&sts.ask_arg>=0&&sts.ask_arg<sts.song_count)st_load(sts.songs[sts.ask_arg],sts.songs_z[sts.ask_arg]?2:sts.songs_b[sts.ask_arg]?1:0);
 else if(a==StAsk::RemoveTrack)st_do_remove_track(sts.ask_arg);
}

// 0.33.0: what a track records from (an audio interface's input 1 and 2, or the line-in's left and right)
void st_input_say(int t){
 static const char* how[3]={" records In 1 and In 2 mixed together (one source in either: about 6 dB quieter).",
  " records In 1 only (the left channel).", " records In 2 only (the right channel)."};
 char m[200]="";studio::cat(m,sizeof m,st_song.track[t].name);studio::cat(m,sizeof m,how[st_song.track[t].input<3?st_song.track[t].input:0]);st_say(m);dirty=true;
}
// ---- 0.32.0: commands for the right-click menus (and keys) ------------------------------------------
void st_time_text(char* out,unsigned cap,uint32_t f){                 // 1:02.345
 const uint32_t ms=uint32_t(uint64_t(f)*1000/studio::rate);out[0]=0;
 studio::cat_num(out,cap,ms/60000);studio::cat(out,cap,":");const uint32_t sec=ms/1000%60;if(sec<10)studio::cat(out,cap,"0");studio::cat_num(out,cap,sec);
 studio::cat(out,cap,".");const uint32_t r=ms%1000;if(r<100)studio::cat(out,cap,"0");if(r<10)studio::cat(out,cap,"0");studio::cat_num(out,cap,r);
}
// 0.33.0: "2 bars", "3 beats", "1.5 s" (a plain number is bars) -> frames at the song's tempo.
bool st_insert_amount(const char* t,uint32_t& out){
 while(*t==' ')++t;
 uint64_t whole=0,frac=0,scale=1;bool any=false;
 while(*t>='0'&&*t<='9'){whole=whole*10+uint64_t(*t++-'0');any=true;if(whole>100000)return false;}
 if(*t=='.'||*t==','){++t;while(*t>='0'&&*t<='9'){if(scale<1000){frac=frac*10+uint64_t(*t-'0');scale*=10;}++t;any=true;}}
 if(!any)return false;
 while(*t==' ')++t;
 const char u=char(*t|0x20);
 uint64_t unit=st_song.bar_frames();
 if(u=='b'&&(t[1]|0x20)=='e')unit=st_song.beat_frames();               // beat(s)
 else if(u=='s')unit=studio::rate;                                      // s, sec, seconds
 else if(u=='m'&&(t[1]|0x20)=='s')unit=studio::rate/1000;               // ms
 else if(u&&u!='b')return false;
 const uint64_t f=whole*unit+frac*unit/scale;
 if(!f||f>studio::max_frames)return false;
 out=uint32_t(f);return true;
}
void st_insert_time(uint32_t at,uint32_t n){
 if(sts.recording)return;
 if(sts.playing)st_stop();
 if(at>st_song.song_length()){st_say("There is nothing after that point to move along.",true);return;}
 auto& g=st_song;
 if(!st_edit("Insert time",[&]{return g.insert_time(at,n);}))return;
 sts.sel_a=at;sts.sel_b=at+n;sts.cursor=at;sts.heard=at;
 char m[160]="Put ";char t[24];st_time_text(t,sizeof t,n);studio::cat(m,sizeof m,t);
 studio::cat(m,sizeof m," of space into every track (highlighted); what came after moved later. Ctrl+Z takes it out.");st_say(m);
}
// Take the highlighted stretch out of every track; what follows moves back, all in line.
void st_remove_time(){
 if(sts.recording)return;
 if(!st_has_sel()){st_say("Highlight the stretch to take out first (drag along a track), then Remove time.",true);return;}
 if(sts.playing)st_stop();
 const uint32_t a=sts.sel_a,b=sts.sel_b;
 st_edit("Remove time",[&]{return st_song.remove_time(a,b);});
 sts.sel_a=sts.sel_b=0;sts.cursor=a;sts.heard=a;
 char m[160]="Took ";char t[24];st_time_text(t,sizeof t,b-a);studio::cat(m,sizeof m,t);
 studio::cat(m,sizeof m," out of every track; what came after moved back. Ctrl+Z puts it back.");st_say(m);
}
// Take out the silence before the first sound, on every track.
void st_trim_start(){
 if(sts.recording)return;
 if(sts.playing)st_stop();
 const uint32_t f=st_song.first_sound();
 if(!st_song.song_length()){st_say("There is nothing recorded yet.",true);return;}
 if(!f){st_say("The song already starts right at the beginning.");return;}
 st_edit("Trim start",[&]{return st_song.remove_time(0,f);});
 sts.sel_a=sts.sel_b=0;sts.cursor=0;sts.heard=0;sts.view=0;
 char m[160]="Took out ";char t[24];st_time_text(t,sizeof t,f);studio::cat(m,sizeof m,t);
 studio::cat(m,sizeof m," of silence at the start of every track. Ctrl+Z puts it back.");st_say(m);
}
void st_do_remove_track(int t){
 if(sts.playing)st_stop();
 char m[160]="Removed ";studio::cat(m,sizeof m,st_song.track[t].name);
 if(!st_song.remove_track(unsigned(t))){st_say(st_song.error,true);return;}
 sts.fxview=sts.tview=false;st_select_track(studio::clamp(t,0,int(st_song.tracks)-1));
 studio::cat(m,sizeof m,"; the tracks below moved up.");st_say(m);st_input_monitor();dirty=true;
}
void st_remove_track(int t){
 if(t<0||t>=int(st_song.tracks))return;
 if(sts.recording)return;
 if(st_song.tracks<=1){st_say("A song needs at least one track.",true);return;}
 if(st_song.track[t].length){st_ask(StAsk::RemoveTrack,t);return;}  // it has sound: ask first
 st_do_remove_track(t);
}
void st_mark(bool end,uint32_t f){
 auto& g=st_song;
 if(end){
  if(f<=g.mark_start){st_say("The end has to be after the start.",true);return;}
  g.mark_end=f;
 }else{g.mark_start=f;if(g.mark_end&&g.mark_end<=f)g.mark_end=0;}
 g.settings_dirty=true;
 char m[200]="";char t[24];st_time_text(t,sizeof t,f);
 studio::cat(m,sizeof m,end?"The song ends at ":"The song starts at ");studio::cat(m,sizeof m,t);
 studio::cat(m,sizeof m,end?". Mix down stops there.":". Home goes there, and Mix down starts there.");st_say(m);dirty=true;
}

// ---- 0.32.0: right-click menus -----------------------------------------------------------------------
enum StMCmd:int{SM_RENAME,SM_FX,SM_ERASE_TRACK,SM_REMOVE_TRACK,SM_ADD_TRACK,SM_CUT,SM_COPY,SM_PASTE,SM_ERASE,
 SM_REMOVE_TIME,SM_TRIM,SM_LOOP,SM_START,SM_END,SM_CLEAR_MARKS,SM_F_NEW,SM_F_OPEN,SM_F_SAVE,SM_F_SAVEAS,SM_F_CLOSE,
 SM_SEL_END,SM_INSERT,SM_COPY_TRACK,SM_CUT_TRACK,SM_PASTE_TRACK,SM_IN_BOTH,SM_IN_1,SM_IN_2,SM_TUNE};   // 0.33.0
struct StMenuItem{const char* label;const char* keys;int cmd;bool on;};
struct StMenu{bool open;int x,y,w,count,hot,track;uint32_t frame;StMenuItem item[20];};
StMenu stm{};
constexpr int st_menu_row=24,st_menu_gap=9;
void st_menu_add(const char* label,const char* keys,int cmd,bool on=true){if(stm.count<20)stm.item[stm.count++]={label,keys,cmd,on};}
void st_menu_sep(){st_menu_add("","",-1,false);}
int st_menu_h(int i){return stm.item[i].label[0]?st_menu_row:st_menu_gap;}
TuRect st_menu_rect(){int h=8;for(int i=0;i<stm.count;++i)h+=st_menu_h(i);return {stm.x,stm.y,stm.w,h};}
int st_menu_at(){
 if(!stm.open)return -1;int y=stm.y+4;
 for(int i=0;i<stm.count;++i){const int h=st_menu_h(i);if(stm.item[i].label[0]&&hit(stm.x,y,stm.w,h))return i;y+=h;}
 return -1;
}
void st_menu_show(const Window& w){
 stm.open=true;stm.hot=-1;stm.w=280;stm.x=pointer_x;stm.y=pointer_y;
 const TuRect r=st_menu_rect();
 if(r.x+r.w>w.x+w.w-4)stm.x=w.x+w.w-4-r.w;if(r.y+r.h>w.y+w.h-4)stm.y=w.y+w.h-4-r.h;
 if(stm.x<w.x+2)stm.x=w.x+2;if(stm.y<w.y+32)stm.y=w.y+32;
 dirty=true;
}
void st_menu_close(){if(stm.open){stm.open=false;dirty=true;}}
void st_menu_run(int cmd);
void paint_st_menu(){
 if(!stm.open)return;
 const TuRect r=st_menu_rect();
 tu_shade(r.x+4,r.y+4,r.w,r.h,90);tu_clip_box(r.x,r.y,r.w,r.h,0x2d3d49);tu_clip_box(r.x,r.y,r.w,1,0x4f6a7a);
 int y=r.y+4;
 for(int i=0;i<stm.count;++i){
  const StMenuItem& it=stm.item[i];const int h=st_menu_h(i);
  if(!it.label[0]){tu_clip_box(r.x+8,y+4,r.w-16,1,0x45596a);y+=h;continue;}
  const bool hot=i==stm.hot&&it.on;
  if(hot)tu_clip_box(r.x+2,y,r.w-4,h,0x426f87);
  tu_text(r.x+12,y+16,st_small,it.label,it.on?0xffffff:0x6f8290,r.w-110);
  if(it.keys[0])tu_text(r.x+r.w-10-tu_text_width(st_small,it.keys),y+16,st_small,it.keys,it.on?0x9fb1bd:0x56687a);
  y+=h;
 }
}

// ---- the buttons ---------------------------------------------------------------------------------
void studio_request_close();
void st_press(int id){
 auto& g=st_song;
 switch(id){
 case SB_HOME:{                                                // 0.32.0: to the song's start marker (again: to 0)
  const uint32_t to=g.mark_start&&(sts.playing?st_heard():int64_t(sts.cursor))!=int64_t(g.mark_start)?g.mark_start:0;
  if(sts.playing&&!sts.recording)st_seek(to);else if(!sts.playing){sts.cursor=to;sts.heard=to;if(!to)sts.view=0;else st_follow(to);}break;}
 case SB_FILE:{                                                 // 0.62.7: New, Open, Save, Save As, Close
  const auto& w=windows[studio_window];const StView v=st_view(w);TuRect r{0,0,0,0};
  st_buttons(v,[&](const StButton& b){if(b.id==SB_FILE)r=b.r;});
  stm.count=0;stm.track=-1;
  st_menu_add("New","N",SM_F_NEW);st_menu_add("Open...","O",SM_F_OPEN);st_menu_add("Save","S",SM_F_SAVE);
  st_menu_add("Save As...","",SM_F_SAVEAS);st_menu_sep();st_menu_add("Close Moki Studio","",SM_F_CLOSE);
  stm.open=true;stm.hot=-1;stm.w=200;stm.x=r.x;stm.y=r.y+r.h+2;dirty=true;break;}
 case SB_BITS:{const int b=studio::Studio::wav_bits(g.mix_bits);g.mix_bits=b==16?24:b==24?32:16;g.settings_dirty=true;
  st_say("The saved mix will be 16, 24 or 32 bit. Click again to change it. (32-bit is the most exact; 16-bit is the smallest.)");dirty=true;break;}
 case SB_SAVEAS:st_open_prompt(StPrompt::SaveAs,studio::starts(g.name,"Untitled")?"":g.name);break;
 case SB_CLOSE:studio_request_close();break;
 case SB_PLAY:st_play();break;
 case SB_REC:st_record();break;
 case SB_LOOP:
  if(!g.loop&&g.loop_out<=g.loop_in){st_say("Select part of a track and press Loop it, or Shift+drag along the ruler, to set the loop.",true);break;}
  g.loop=!g.loop;g.settings_dirty=true;break;
 case SB_BPM_DOWN:case SB_BPM_UP:
  g.bpm=studio::clamp(g.bpm+(id==SB_BPM_UP?1:-1)*(key_shift?10:1),studio::min_bpm,studio::max_bpm);g.settings_dirty=true;break;
 case SB_CLICK:g.click=!g.click;g.settings_dirty=true;break;
 case SB_COUNTIN:g.count_in=!g.count_in;g.settings_dirty=true;break;
 case SB_INPUT:
  sts.input=sts.input==ac97::input_line?ac97::input_mic:ac97::input_line;
  if(sts.card_ok)st_card.select_input(sts.input);
  if(st_hda_mode)st_say(sts.input==ac97::input_line?"Recording from the computer's own microphone. Wear headphones, or it hears the song too.":"Recording from the microphone in the headphone jack.");break;
 case SB_SOUND:
  st_sound=(st_sound+1)%3;
  if(sts.playing&&!sts.recording){const int64_t at=st_heard();st_seek(uint32_t(at>0?at:0));}
  st_say(st_sound==1?"Sound goes to the speakers.":st_sound==2?"Sound goes to the headphones.":"Sound goes where the computer finds the headphones (it often misses them: pick Headphones).");break;
 case SB_VOLUME:
  st_vol=st_vol>=100?20:st_vol+20;st_apply_volume();
  st_say("Listening volume. It only changes what you hear, not the saved files. Click again to step it up; after 100% it goes back to 20%.");break;
 case SB_LAT_DOWN:case SB_LAT_UP:
  g.latency_ms=studio::clamp(g.latency_ms+(id==SB_LAT_UP?5:-5),-500,500);g.settings_dirty=true;
  st_say("Recording offset: new takes are moved this much earlier, to line up with what you heard. Raise it if overdubs land late.");break;
 case SB_NEW:if(st_unsaved())st_ask(StAsk::New);else st_new();break;
 case SB_OPEN:if(sts.playing)st_stop();st_show_list();break;
 case SB_SAVE:st_save();break;
 case SB_IMPORT:st_open_prompt(StPrompt::Import,st_b_ready()?"B:\\":"C:\\");break;
 case SB_LOAD_TRACKS:
  if(sts.recording){st_say("Stop recording before loading tracks.",true);break;}
  st_say("");
  st_open_prompt(StPrompt::LoadTracks,st_b_ready()?"B:\\":"C:\\");break;
 case SB_EXPORT:{
  char p[200];studio::copy(p,st_b_ready()?"B:":st_c_root(),sizeof p);studio::cat(p,sizeof p,"\\");studio::cat(p,sizeof p,g.name);studio::cat(p,sizeof p,".WAV");
  st_open_prompt(StPrompt::Export,p);sts.mix_valid=false;st_mix_measure();break;}
 case SB_UNDO:st_undo(false);break;
 case SB_REDO:st_undo(true);break;
 case SB_COPY:
  if(!st_need_sel())break;
  if(g.copy_range(unsigned(sts.track),sts.sel_a,sts.sel_b))st_say("Copied. Click where it should go and press Paste.");else st_say(g.error,true);break;
 case SB_CUT:
  if(!st_need_sel())break;
  if(!g.copy_range(unsigned(sts.track),sts.sel_a,sts.sel_b)){st_say(g.error,true);break;}
  st_edit("Cut",[&]{return g.silence(unsigned(sts.track),sts.sel_a,sts.sel_b);});break;
 case SB_PASTE:{const uint32_t at=st_has_sel()?sts.sel_a:sts.cursor;st_edit("Paste",[&]{return g.paste(unsigned(sts.track),at);});break;}
 case SB_ERASE:
  if(st_has_sel())st_edit("Erase",[&]{return g.silence(unsigned(sts.track),sts.sel_a,sts.sel_b);});
  else st_edit("Erase track",[&]{return g.clear_track(unsigned(sts.track));});
  break;
 case SB_FADE_IN:if(st_need_sel())st_edit("Fade in",[&]{return g.fade(unsigned(sts.track),sts.sel_a,sts.sel_b,true);});break;
 case SB_FADE_OUT:if(st_need_sel())st_edit("Fade out",[&]{return g.fade(unsigned(sts.track),sts.sel_a,sts.sel_b,false);});break;
 case SB_NORMALIZE:{
  const uint32_t a=st_has_sel()?sts.sel_a:0,b=st_has_sel()?sts.sel_b:g.track[sts.track].length;
  st_edit("Normalize",[&]{return g.normalize(unsigned(sts.track),a,b);});break;}
 case SB_LOOP_SEL:
  if(!st_need_sel())break;
  g.loop_in=sts.sel_a;g.loop_out=sts.sel_b;g.loop=true;g.settings_dirty=true;st_say("Looping the selection. Press Loop to turn it off.");break;
 case SB_MASTERING:
  if(sts.fxview||sts.tview||sts.dview||sts.kview){sts.fxview=sts.tview=sts.dview=false;if(sts.kview)st_tuner_close();sts.mview=false;}       // 0.29.9: from the effects page, Tab goes to mastering
  sts.mview=!sts.mview;
  if(sts.mview)st_say(st_song.mst.set.on?"Mastering: the stereo mix goes through this chain. Tab goes back to the tracks.":"Mastering is off. Click \"Mastering: off\" (or press B) to hear the chain; Tab goes back to the tracks.");
  break;
 case SB_PUNCH:sts.punch=!sts.punch;
  st_say(sts.punch?"Punch is on: highlight the part to re-record, then press Record. It plays a bar before it, records only the highlight, and stops a bar after.":"Punch is off: Record records from the play position as usual.");break;
 case SB_DRUMS:if(sts.dview)st_drums_close();else st_drums_open();break;
 case SB_TUNER:if(sts.kview)st_tuner_close();else st_tuner_open();break;
 case SB_ZOOM_OUT:st_zoom(-1);break;
 case SB_ZOOM_IN:st_zoom(1);break;
 default:break;
 }
 dirty=true;
}

// ---- painting ------------------------------------------------------------------------------------
void paint_studio_frame(const Window& w){
 char title[64]="MokiStudio-10 - ";studio::cat(title,sizeof title,st_song.name);if(st_unsaved())studio::cat(title,sizeof title," *");
 tu_paint_frame(w,studio_window,title,studio::icon_16,sts.hover_control);
}
void st_text_mid(const TuRect& r,const char* s,uint32_t ink,tuey::Style st=st_small){
 const int tw=tu_text_width(st,s);
 tu_text(r.x+(r.w-tw)/2,r.y+(r.h+tfonts.ascent(st)-tfonts.descent(st))/2,st,s,ink,r.w-4);
}
void st_face(const TuRect& r,uint32_t face,bool hot){
 if(press_button(r.x,r.y,r.w,r.h)){press_face(r.x,r.y,r.w,r.h);return;}
 const uint32_t f=hot?tu_lerp(face,0xffffff,1,6):face;
 tu_clip_box(r.x,r.y,r.w,r.h,f);
 tu_clip_box(r.x,r.y,r.w,1,tu_lerp(f,0xffffff,1,5));tu_clip_box(r.x,r.y+r.h-1,r.w,1,tu_lerp(f,0x000000,1,3));
}
void st_triangle(int x,int y,int h,bool left,uint32_t ink){        // h rows, pointing left or right
 for(int i=0;i<h;++i){const int d=i<h/2?i:h-1-i;const int len=d+1;tu_clip_box(left?x+h/2-len:x,y+i,len,1,ink);}
}
void st_disc(int cx,int cy,int r,uint32_t ink){
 for(int y=-r-1;y<=r+1;++y)for(int x=-r-1;x<=r+1;++x){
  const int d2=x*x+y*y,in=r*r,out=(r+1)*(r+1);
  if(d2<=in)tu_mix(cx+x,cy+y,ink,255);else if(d2<out)tu_mix(cx+x,cy+y,ink,unsigned(255*(out-d2)/(out-in)));
 }
}
void st_paint_button(const StButton& b){
 const auto& g=st_song;const TuRect& r=b.r;const bool hot=sts.hover==b.id;
 const int cx=r.x+r.w/2,cy=r.y+r.h/2;
 switch(b.id){
 case SB_HOME:st_face(r,0x354452,hot);tu_clip_box(cx-8,cy-6,2,13,0xffffff);st_triangle(cx-5,cy-6,13,true,0xffffff);st_triangle(cx+1,cy-6,13,true,0xffffff);return;
 case SB_PLAY:
  st_face(r,sts.playing&&!sts.recording?0x2f7f4e:0x354452,hot);
  if(sts.playing)tu_clip_box(cx-6,cy-6,12,12,0xffffff);else st_triangle(cx-5,cy-7,15,false,0xffffff);return;
 case SB_REC:
  st_face(r,sts.recording?0x9a2a2a:0x354452,hot);st_disc(cx,cy,6,sts.recording?0xffffff:0xf04848);return;
 case SB_LOOP:{
  st_face(r,g.loop?0x3d718a:0x354452,hot);const uint32_t ink=g.loop?0xffffff:0xb8c6cf;
  tu_clip_box(cx-9,cy-5,18,2,ink);tu_clip_box(cx-9,cy+4,18,2,ink);tu_clip_box(cx-9,cy-5,2,10,ink);tu_clip_box(cx+7,cy-5,2,10,ink);
  st_triangle(cx+1,cy-9,7,false,ink);return;}
 case SD_TIME:{
  tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);
  char t[24];studio::time_text(t,sizeof t,sts.heard);
  const tuey::Style big=tuey::with_size(tuey::default_style|tuey::st_bold,4);
  tu_text(r.x+8,r.y+22,big,t,sts.recording?0xff8a80:0x9fe3a6,r.w-10);
  // bar and beat
  const int64_t bar=g.bar_frames(),beat=g.beat_frames();
  int64_t h=sts.heard;char b2[24]="";
  if(h<0){studio::copy(b2,"count-in",sizeof b2);}
  else{studio::cat_num(b2,sizeof b2,h/bar+1);studio::cat(b2,sizeof b2,".");studio::cat_num(b2,sizeof b2,(h%bar)/beat+1);}
  tu_text(r.x+r.w-tu_text_width(st_small,b2)-6,r.y+r.h-5,st_small,b2,0x7f9aa8);
  return;}
 case SD_BPM:{tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);char t[16]="";studio::cat_num(t,sizeof t,g.bpm);studio::cat(t,sizeof t," BPM");st_text_mid(r,t,0xe9eef2);return;}
 case SD_LAT:{tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);char t[24]="";if(!b.compact)studio::cat(t,sizeof t,"Offset ");studio::cat_num(t,sizeof t,g.latency_ms);studio::cat(t,sizeof t," ms");st_text_mid(r,t,0xe9eef2);return;}
 default:break;
 }
 bool on=false,enabled=true;
 if(b.id==SB_MASTERING)on=sts.mview;
 if(b.id==SB_CLICK)on=g.click;
 if(b.id==SB_COUNTIN)on=g.count_in;
 if(b.id==SB_PUNCH)on=sts.punch;
 if(b.id==SB_DRUMS)on=g.drum.on||sts.dview;
 if(b.id==SB_TUNER)on=sts.kview;
 if(b.id==SB_UNDO)enabled=g.can_undo();
 if(b.id==SB_REDO)enabled=g.can_redo();
 if(b.id==SB_PASTE)enabled=g.clip_length>0;
 if(b.id==SB_CUT||b.id==SB_COPY||b.id==SB_FADE_IN||b.id==SB_FADE_OUT||b.id==SB_LOOP_SEL)enabled=st_has_sel();
 st_face(r,on?0x3d718a:0x354452,hot&&enabled);
 const char* text=b.text;
 if(b.id==SB_INPUT)text=st_hda_mode?(sts.input==ac97::input_line?(b.compact?"Mic":"Input: Mic"):(b.compact?"Jack":"Input: Jack")):sts.input==ac97::input_line?(b.compact?"Line":"Input: Line"):(b.compact?"Mic":"Input: Mic");
 if(b.id==SB_SOUND)text=b.compact?(st_sound==1?"Spkr":st_sound==2?"Phones":"Auto"):(st_sound==1?"Sound: Speaker":st_sound==2?"Sound: Phones":"Sound: Auto");
 if(b.id==SB_BITS){static char bt2[16];bt2[0]=0;if(!b.compact)studio::copy(bt2,"Mix: ",sizeof bt2);studio::cat_num(bt2,sizeof bt2,unsigned(studio::Studio::wav_bits(g.mix_bits)));studio::cat(bt2,sizeof bt2,"-bit");text=bt2;}
 if(b.id==SB_VOLUME){static char vt[16];vt[0]=0;if(!b.compact)studio::copy(vt,"Vol ",sizeof vt);studio::cat_num(vt,sizeof vt,unsigned(st_vol));studio::cat(vt,sizeof vt,"%");text=vt;}
 st_text_mid(r,text,enabled?0xffffff:0x7f8e98);
}
void st_slider(const TuRect& r,int value,int top,uint32_t fill,bool centred){
 tu_clip_box(r.x,r.y+r.h/2-2,r.w,4,0x0c1418);
 const int kx=r.x+int(int64_t(value)*(r.w-8)/top);
 if(centred){const int mid=r.x+(r.w-8)/2+4;if(kx+4>mid)tu_clip_box(mid,r.y+r.h/2-2,kx+4-mid,4,fill);else tu_clip_box(kx+4,r.y+r.h/2-2,mid-kx-4,4,fill);}
 else tu_clip_box(r.x,r.y+r.h/2-2,kx-r.x+4,4,fill);
 tu_clip_box(kx,r.y,8,r.h,0xdfe6ea);tu_clip_box(kx,r.y+r.h-1,8,1,0x7f8e98);
}
void st_meter(const TuRect& r,uint16_t level){
 tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);
 const int v=st_meter_scale(level),n=r.w*v/1000;
 const int g=r.w*800/1000,y=r.w*950/1000;               // -12 dB and -3 dB
 if(n>0)tu_clip_box(r.x,r.y,n<g?n:g,r.h,0x4caf50);
 if(n>g)tu_clip_box(r.x+g,r.y,(n<y?n:y)-g,r.h,0xffc107);
 if(n>y)tu_clip_box(r.x+y,r.y,n-y,r.h,0xf44336);
}
uint16_t st_hold(uint16_t& shown,uint16_t& fresh){const uint16_t v=fresh>shown?fresh:uint16_t(shown*7/10);shown=v;fresh=0;return v;}
void st_paint_ruler(const StView& v){
 const TuRect tl=v.tl;const int y=v.ruler;const auto& g=st_song;
 tu_clip_box(tl.x,y,tl.w,20,0x2b3a46);
 const int64_t bar=g.bar_frames(),beat=g.beat_frames();
 const int px_bar=int(bar/sts.zoom);
 int every=1;while(every*px_bar<44&&every<4096)every*=2;
 const int64_t first=int64_t(sts.view)/bar;
 const int64_t last=(int64_t(sts.view)+int64_t(tl.w)*sts.zoom)/bar+1;
 // loop band
 if(g.loop_out>g.loop_in){
  int a=st_x_of(tl,g.loop_in),b=st_x_of(tl,g.loop_out);if(a<tl.x)a=tl.x;if(b>tl.x+tl.w)b=tl.x+tl.w;
  if(b>a)tu_clip_box(a,y+13,b-a,7,g.loop?0x4c9a5a:0x3f5560);
 }
 for(int64_t n=first;n<=last;++n){
  const int x=st_x_of(tl,n*bar);
  if(x>=tl.x&&x<tl.x+tl.w){
   tu_clip_box(x,y+(n%every?12:4),1,n%every?8:16,0x8fa4b0);
   if(n%every==0){char t[12]="";studio::cat_num(t,sizeof t,n+1);tu_text(x+3,y+12,st_small,t,0xd5e0e6,60);}
  }
  if(bar/sts.zoom>=32)for(int k=1;k<4;++k){const int bx=st_x_of(tl,n*bar+k*beat);if(bx>=tl.x&&bx<tl.x+tl.w)tu_clip_box(bx,y+16,1,4,0x6a808c);}
 }
}
void st_paint_lane(const StView& v,unsigned t){
 const auto& g=st_song;const auto& k=g.track[t];const StHead hd=st_head(v,int(t));
 const bool sel=int(t)==sts.track;
 // header
 tu_clip_box(v.head_x,hd.top,v.head_w,hd.h,sel?0x2f4554:0x26343f);
 tu_clip_box(v.head_x,hd.top,3,hd.h,st_colour(t));
 tu_text(hd.name.x,hd.name.y+14,st_bold,k.name,0xffffff,hd.name.w);
 auto toggle=[&](const TuRect& r,const char* s,bool on,uint32_t onc){tu_clip_box(r.x,r.y,r.w,r.h,on?onc:0x1d2830);st_text_mid(r,s,on?0xffffff:0x9fb1bd);};
 toggle(hd.arm,"R",k.arm,0xc0392b);toggle(hd.mute,"M",k.mute,0xc79100);toggle(hd.solo,"S",k.solo,0x2e8b57);
 {const auto& x=g.strip[t];toggle(hd.fx,"FX",x.active()||x.sends(),0x6a4fb0);}
 st_slider(hd.vol,k.fader,studio::fader_top,tu_lerp(st_colour(t),0x000000,1,3),false);
 if(hd.tall){
  tu_text(v.head_x+8,hd.top+37,st_small,"Pan",0x9fb1bd);
  st_slider(hd.pan,k.pan+studio::pan_range,2*studio::pan_range,0x5d7a8a,true);
  char d[16];st_db_text(d,sizeof d,k.fader);tu_text(v.head_x+140,hd.top+37,st_small,d,0x9fb1bd);
  static const char* ins[3]={"In 1+2","In 1","In 2"};
  tu_clip_box(hd.input.x,hd.input.y,hd.input.w,hd.input.h,k.input?0x2f5d73:0x1d2830);st_text_mid(hd.input,ins[k.input<3?k.input:0],k.input?0xffffff:0x9fb1bd);
 }
 uint16_t fresh=g.track[t].meter;
 st_meter(hd.meter,st_hold(sts.shown[t],fresh));st_song.track[t].meter=0;
 // the lane
 const TuRect tl=v.tl;
 tu_clip_box(tl.x,hd.top,tl.w,hd.h,t%2?0x151e25:0x131b21);
 // bar lines
 const int64_t bar=g.bar_frames();
 if(bar/sts.zoom>=6)for(int64_t n=int64_t(sts.view)/bar;;++n){const int x=st_x_of(tl,n*bar);if(x>=tl.x+tl.w)break;if(x>=tl.x)tu_clip_box(x,hd.top,1,hd.h,0x1f2b34);}
 // selection
 if(sel&&st_has_sel()){
  int a=st_x_of(tl,sts.sel_a),b=st_x_of(tl,sts.sel_b);if(b==a)++b;if(a<tl.x)a=tl.x;if(b>tl.x+tl.w)b=tl.x+tl.w;
  if(b>a)tu_clip_box(a,hd.top,b-a,hd.h,0x2c4a5e);
 }
 // the waveform
 if(k.length){
  const int mid=hd.top+hd.h/2,half=hd.h/2-3;
  const uint32_t ink=(k.mute&&!k.solo)?tu_lerp(st_colour(t),0x131b21,2,3):st_colour(t);
  for(int x=0;x<tl.w;++x){
   const uint64_t a=sts.view+uint64_t(x)*sts.zoom;if(a>=k.length)break;
   const uint16_t lv=g.level(t,uint32_t(a),uint32_t(a+sts.zoom));
   const int hh=int(int64_t(lv)*half/32767);
   tu_clip_box(tl.x+x,mid-hh,1,2*hh+1,ink);
  }
 }
}
#include "mastering.inc"   // 0.29.1: the mastering view
#include "trackfx.inc"     // 0.29.9: a track's effects page
#include "autotune.inc"    // 0.33.2: auto-tune (0.33.0 had a note editor here)
#include "drums.inc"       // 0.34.0: the drum machine
#include "tuner.inc"       // 0.34.0: the tuner
// 0.32.0: the song's start and end markers: a flag on the ruler, a line down the tracks, and
// what lies outside them shaded (Mix down leaves it out).
void st_paint_marks(const StView& v){
 const auto& g=st_song;const TuRect tl=v.tl;
 auto flag=[&](uint32_t f,uint32_t c,const char* t,bool left){
  const int x=st_x_of(tl,f);if(x<tl.x||x>=tl.x+tl.w)return;
  tu_clip_box(x,v.ruler,2,20+tl.h,c);
  const int w=tu_text_width(st_small,t)+8;const int fx=left?x-w:x+2;
  tu_clip_box(fx,v.ruler,w,13,c);tu_text(fx+4,v.ruler+11,st_small,t,0x0c1418);
 };
 if(g.mark_start){
  const int x=st_x_of(tl,g.mark_start);const int r=x<tl.x+tl.w?x:tl.x+tl.w;
  if(r>tl.x)tu_shade(tl.x,tl.y,r-tl.x,tl.h,110);
  flag(g.mark_start,0x4caf50,"Start",false);
 }
 if(g.mark_end){
  const int x=st_x_of(tl,g.mark_end);const int l=x>tl.x?x:tl.x;
  if(l<tl.x+tl.w)tu_shade(l,tl.y,tl.x+tl.w-l,tl.h,110);
  flag(g.mark_end,0xe57373,"End",true);
 }
}
void paint_studio(const Window& w){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_paint(w);return;}
 if(!sts.booted)st_boot();
 const StView v=st_view(w);auto& g=st_song;
 g.spec.on=false;                                              // 0.32.0: on again below if the analyzer shows
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};
 tu_clip_box(w.x+1,w.y+31,w.w-2,w.h-32,0x1b252d);
 if(sts.playing){sts.heard=st_heard();st_follow(sts.heard);}
 st_buttons(v,[&](const StButton& b){st_paint_button(b);});
 // ruler, lanes (or the mastering rack), play position
 tu_clip_box(v.head_x,v.ruler,v.head_w,20,0x2b3a46);
 if(sts.kview)tu_text(v.head_x+8,v.ruler+15,st_bold,"Tuner (G: tracks)",0x9be7c4,v.head_w-12);
 else if(sts.dview)tu_text(v.head_x+8,v.ruler+15,st_bold,"Drums (D: tracks)",0xffc16b,v.head_w-12);
 else if(sts.tview)tu_text(v.head_x+8,v.ruler+15,st_bold,"Auto-tune (U: tracks)",0x9be7c4,v.head_w-12);
 else if(sts.fxview)tu_text(v.head_x+8,v.ruler+15,st_bold,"Effects (F: tracks)",0xc9b6ff,v.head_w-12);
 else if(sts.mview)tu_text(v.head_x+8,v.ruler+15,st_bold,"Mastering (Tab: tracks)",0xffd54f,v.head_w-12);
 else{
  char t[48]="Track ";studio::cat_num(t,sizeof t,sts.track+1);studio::cat(t,sizeof t," of ");studio::cat_num(t,sizeof t,g.tracks);
  tu_text(v.head_x+8,v.ruler+15,st_small,t,0x9fb1bd,v.head_w-90);
  if(g.tracks<studio::track_count){const TuRect a=st_add_rect(v);st_face(a,0x2e6b4f,st_in(a));st_text_mid(a,"+ Track",0xffffff);}
 }
 st_paint_ruler(v);st_paint_drum_strip(v);
 if(sts.kview)paint_tuner(v);
 else if(sts.dview)paint_drums(v);
 else if(sts.tview)paint_tune(v);
 else if(sts.fxview)paint_trackfx(v);
 else if(sts.mview)paint_mastering(v);
 else{
  for(int t=v.first;t<v.first+v.rows;++t)st_paint_lane(v,unsigned(t));
  if(st_scrolls(v)){                                          // 0.32.0: the scroll bar for the tracks
   const TuRect r=st_tscroll_rect(v),t=st_tscroll_thumb(v);
   tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);tu_clip_box(t.x+1,t.y,t.w-2,t.h,st_in(r)||sts.drag==StDrag::TrackScroll?0xbfd9e6:0x7f9aa8);
  }
  st_paint_marks(v);
 }
 const TuRect tl=v.tl;const int marks_h=st_rack()?0:tl.h;
 {const int x=st_x_of(tl,sts.heard);
  if(x>=tl.x&&x<tl.x+tl.w){const uint32_t c=sts.recording?0xff5252:sts.playing?0xffffff:0xffd54f;tu_clip_box(x,v.ruler,1,20+marks_h,c);st_triangle(x-4,v.ruler,9,false,c);}}
 if(g.loop&&g.loop_out>g.loop_in&&!st_rack()){
  const uint32_t marks[2]={g.loop_in,g.loop_out};
  for(const uint32_t f:marks){const int x=st_x_of(tl,f);if(x>=tl.x&&x<tl.x+tl.w)tu_clip_box(x,v.ruler+13,1,7+tl.h,0x4c9a5a);}
 }
 // the status line
 tu_clip_box(w.x+1,v.status-2,w.w-2,30,0x23303b);
 const TuRect mr=st_master_rect(v);
 const int info_x=mr.x-56-8-170;
 tu_text(v.x+10,v.status+19,st_small,sts.status,sts.status_bad?0xffb4a8:0xd5e0e6,info_x-v.x-24);
 {char t[64];studio::copy(t,sts.card_name,sizeof t);
  if(sts.card_ok&&sts.glitches){studio::cat(t,sizeof t," (");studio::cat_num(t,sizeof t,sts.glitches);studio::cat(t,sizeof t," gaps)");}
  tu_text(info_x,v.status+13,st_small,t,sts.card_ok?0x9fe3a6:0xffb4a8,170);
  char m[48]="";const uint64_t kb=g.pages_used*4;
  if(kb<1024){studio::cat_num(m,sizeof m,int64_t(kb));studio::cat(m,sizeof m," KB of audio");}
  else{studio::cat_num(m,sizeof m,int64_t(kb/1024));studio::cat(m,sizeof m,".");studio::cat_num(m,sizeof m,int64_t(kb%1024*10/1024));studio::cat(m,sizeof m," MB of audio");}
  tu_text(info_x,v.status+26,st_small,m,0x7f9aa8,170);}
 tu_text(mr.x-56,v.status+19,st_small,"Master",0x9fb1bd);
 st_slider(mr,g.master,studio::fader_top,0x5d7a8a,false);
 st_meter({mr.x+mr.w+10,v.status+7,130,5},st_hold(sts.shown_l,g.meter_left));
 st_meter({mr.x+mr.w+10,v.status+15,130,5},st_hold(sts.shown_r,g.meter_right));
 if(st_song.any_armed()&&!st_rack()){
  st_hold(sts.shown_in,g.meter_input);
  uint16_t in[3];for(int c=0;c<3;++c)in[c]=st_hold(sts.shown_inc[c],g.meter_in[c]);   // 0.33.0: each track shows its own input
  // input level, on every armed track's meter line, in red-tinted form when stopped
  if(!sts.playing||sts.recording)for(unsigned t=0;t<g.tracks;++t)if(g.track[t].arm&&st_shown(v,int(t))){const StHead h=st_head(v,int(t));st_meter(h.meter,in[g.track[t].input<3?g.track[t].input:0]);}
 }
 // the open-a-song list, a question, or a line to type in
 if(sts.list_open){
  const TuRect r=st_list_rect(v);
  tu_shade(r.x+4,r.y+4,r.w,r.h,90);tu_clip_box(r.x,r.y,r.w,r.h,0x2d3d49);tu_clip_box(r.x,r.y,r.w,36,0x3d718a);
  tu_text(r.x+12,r.y+24,st_bold,"Open a song",0xffffff,r.w-24);
  if(!sts.song_count)tu_text(r.x+16,r.y+66,st_small,"There are no saved songs yet.",0xd5e0e6,r.w-32);
  if(st_list_shown(v)<sts.song_count){char t[48]="";studio::cat_num(t,sizeof t,sts.song_count-st_list_shown(v));studio::cat(t,sizeof t," more not shown");
   const TuRect c=st_list_cancel(v);tu_text(r.x+12,c.y+18,st_small,t,0x9fb1bd,c.x-r.x-20);}
  for(int i=0;i<st_list_shown(v);++i){const TuRect row=st_list_row(v,i);const bool h=st_in(row);tu_clip_box(row.x,row.y,row.w,row.h,h?0x426f87:0x26343f);tu_text(row.x+10,row.y+17,st_small,sts.songs[i],0xffffff,row.w-60);
   tu_text(row.x+row.w-tu_text_width(st_small,sts.songs_z[i]?"Z:":sts.songs_b[i]?"B:":"C:")-10,row.y+17,st_small,sts.songs_z[i]?"Z:":sts.songs_b[i]?"B:":"C:",sts.songs_z[i]?0x81d4fa:sts.songs_b[i]?0x9fe3a6:0xffd54f);}
  const TuRect c=st_list_cancel(v);st_face(c,0x354452,st_in(c));st_text_mid(c,"Cancel",0xffffff);
 }else if(sts.ask!=StAsk::None){
  const TuRect r=st_prompt_rect(v);
  tu_shade(r.x+4,r.y+4,r.w,r.h,90);tu_clip_box(r.x,r.y,r.w,r.h,0x3b2f2f);
  if(sts.ask==StAsk::RemoveTrack){                              // 0.32.0
   char t[120]="Remove ";studio::cat(t,sizeof t,g.track[studio::clamp(sts.ask_arg,0,int(studio::track_count)-1)].name);
   studio::cat(t,sizeof t," and its recording? This cannot be undone.");
   tu_text(r.x+14,r.y+31,st_bold,t,0xffffff,r.w-230);
  }else tu_text(r.x+14,r.y+31,st_bold,"This song has changes that are not saved. Throw them away?",0xffffff,r.w-230);
  const TuRect a=st_prompt_button(v,0),b=st_prompt_button(v,1);
  st_face(a,0x8a3a32,st_in(a));st_text_mid(a,sts.ask==StAsk::RemoveTrack?"Remove":"Discard",0xffffff);st_face(b,0x354452,st_in(b));st_text_mid(b,"Cancel",0xffffff);
 }else if(sts.prompt!=StPrompt::None){
  if(st_has_list()){                                          // 0.29.2: the file list
   const TuRect l=st_fl_rect(v);
   tu_shade(l.x+4,l.y+4,l.w,l.h,90);tu_clip_box(l.x,l.y,l.w,l.h,0x22303a);
   char t[120]="In ";studio::cat(t,sizeof t,stf.fl_folder[0]?stf.fl_folder:"?");
   studio::cat(t,sizeof t,st_is_track_load()?" - Load Individual Tracks":sts.prompt==StPrompt::Master?" - click a song to master it, or a folder to open it":sts.prompt==StPrompt::Export?" - click a folder to put the mix there":sts.prompt==StPrompt::Drum?" - click a sound (WAV, up to 2 seconds) to use it, or a folder to open it":" - click a song to bring it in, or a folder to open it");
   tu_text(l.x+12,l.y+23,st_bold,t,0xffffff,sts.prompt==StPrompt::Export?l.w-270:l.w-140);
   if(sts.prompt==StPrompt::Export){
    const TuRect bb=st_fl_bits(v);char bt[24]="Save as ";studio::cat_num(bt,sizeof bt,studio::Studio::wav_bits(st_song.mix_bits));studio::cat(bt,sizeof bt,"-bit");
    st_face(bb,0x3d718a,st_in(bb));st_text_mid(bb,bt,0xffffff);
   }
   for(int d=0;d<stf.dv_count;++d){                            // 0.33.0: the drives
    const TuRect c=st_fl_drive(v,d);if(!c.w)break;
    const bool here=stf.fl_folder[0]&&(stf.fl_folder[0]|0x20)==(stf.dv_root[d][0]|0x20);
    st_face(c,here?0x3d718a:0x354452,st_in(c));st_text_mid(c,stf.dv_label[d],0xffffff);
   }
   const bool can_up=studio::len(stf.fl_folder)>3;
   if(can_up){const TuRect u=st_fl_up(v);st_face(u,0x354452,st_in(u));st_text_mid(u,"Up a folder",0xffffff);}
   if(stf.fl_error&&!stf.fl_count)tu_text(l.x+12,l.y+84,st_small,stf.fl_error,0xffb4a8,l.w-24);
   else if(!stf.fl_count)tu_text(l.x+12,l.y+84,st_small,st_import_formats()&&st_can_decode()?"No songs (WAV, MP3) or folders here.":"No WAV files or folders here.",0x9fb1bd,l.w-24);
   if(sts.prompt==StPrompt::Export)st_draw_mix_strip(v);                 // 0.66.4: how loud the mix will be
   const int rows=st_fl_rows(v);
   for(int i=0;i<rows&&stf.fl_top+i<stf.fl_count;++i){
    const int k=stf.fl_top+i;const TuRect row=st_fl_row(v,i);const bool h=st_in(row);
    const bool selected=st_is_track_load()&&stf.selected[k];
    tu_clip_box(row.x,row.y,row.w,row.h,selected?0x295b9c:h?0x426f87:0x2b3d4a);
    if(stf.fl_dir[k]){tu_clip_box(row.x+8,row.y+7,16,11,0xffc857);tu_clip_box(row.x+8,row.y+5,7,3,0xffc857);}
    else{tu_clip_box(row.x+10,row.y+5,12,15,0xdfe8ee);tu_clip_box(row.x+13,row.y+12,6,4,0x3d718a);}
    tu_text(row.x+32,row.y+17,st_small,stf.fl_name[k],0xffffff,row.w-140);
    if(!stf.fl_dir[k]){char sz[24]="";const uint32_t kb=stf.fl_kb[k];if(kb>=1024){studio::cat_num(sz,sizeof sz,kb/1024);studio::cat(sz,sizeof sz,".");studio::cat_num(sz,sizeof sz,(kb%1024)*10/1024);studio::cat(sz,sizeof sz," MB");}else{studio::cat_num(sz,sizeof sz,kb);studio::cat(sz,sizeof sz," KB");}
     tu_text(row.x+row.w-10-tu_text_width(st_small,sz),row.y+17,st_small,sz,0x9fb1bd);}
   }
   if(stf.fl_count>rows){char m[48]="";studio::cat_num(m,sizeof m,stf.fl_top+1);studio::cat(m,sizeof m,"-");studio::cat_num(m,sizeof m,stf.fl_top+rows<stf.fl_count?stf.fl_top+rows:stf.fl_count);
    studio::cat(m,sizeof m," of ");studio::cat_num(m,sizeof m,stf.fl_count);studio::cat(m,sizeof m,"  (mouse wheel for more)");tu_text(l.x+12,l.y+l.h-6,st_small,m,0x9fb1bd,l.w-24);}
  }
  const TuRect r=st_prompt_rect(v);
  tu_shade(r.x+4,r.y+4,r.w,r.h,90);tu_clip_box(r.x,r.y,r.w,r.h,0x2d3d49);
  if(st_load_tracks_active()){
   char progress[220]="Prepared ";
   studio::cat_num(progress,sizeof progress,st_load_tracks.done);
   studio::cat(progress,sizeof progress," of ");
   studio::cat_num(progress,sizeof progress,st_load_tracks.total);
   if(st_load_tracks.done<st_load_tracks.total){
    studio::cat(progress,sizeof progress,"  |  Reading ");
    studio::cat(progress,sizeof progress,stf.fl_name[st_load_tracks.files[st_load_tracks.done].row]);
   }
   tu_text(r.x+14,r.y+31,st_bold,progress,0xffffff,r.w-120);
   const TuRect b=st_prompt_button(v,1);
   st_face(b,0x354452,st_in(b));st_text_mid(b,"Cancel",0xffffff);
   tu_clip=saved;
   return;
  }
  char selection[48]="";
  if(st_is_track_load()){
   studio::cat_num(selection,sizeof selection,st_files_selected());
   studio::cat(selection,sizeof selection," selected");
  }
  const char* q=st_is_track_load()?selection:sts.prompt==StPrompt::SaveAs?"Song name:":sts.prompt==StPrompt::Rename?"Track name:":sts.prompt==StPrompt::Import?"WAV file to import:":sts.prompt==StPrompt::Master?"WAV file to master:":sts.prompt==StPrompt::Insert?"Insert how much (bars, beats or s):":sts.prompt==StPrompt::Drum?"Sound file for the drum:":st_song.mst.set.on?"Master to WAV file:":"Mix to WAV file:";
  tu_text(r.x+14,r.y+31,st_bold,q,0xffffff);
  const int fx=r.x+14+tu_text_width(st_bold,q)+10,fw=r.x+r.w-12-2*96-fx-8;
  tu_clip_box(fx,r.y+12,fw,28,0xf4f7f9);
  {// 0.33.0: the caret where typing goes; a long name slides left to keep it in view
   char before[160];studio::copy(before,sts.field,sizeof before);const unsigned k=sts.caret<studio::len(sts.field)?sts.caret:studio::len(sts.field);before[k]=0;
   const int cx=tu_text_width(st_small,before),room=fw-14,shift=cx>room?cx-room:0;
   const TuRect keep=tu_clip;
   const int cl=fx+3>keep.x?fx+3:keep.x,cr=fx+fw-3<keep.x+keep.w?fx+fw-3:keep.x+keep.w;tu_clip={cl,keep.y,cr-cl,keep.h};
   tu_text(fx+6-shift,r.y+31,st_small,sts.field,0x101820);
   tu_clip=keep;
   tu_clip_box(fx+6+cx-shift,r.y+16,1,20,0x101820);
  }
  const TuRect a=st_prompt_button(v,0),b=st_prompt_button(v,1);
  st_face(a,0x3d718a,st_in(a));st_text_mid(a,st_is_track_load()?"Load":"OK",0xffffff);st_face(b,0x354452,st_in(b));st_text_mid(b,"Cancel",0xffffff);
 }
 paint_st_menu();                                              // 0.32.0: a right-click menu, on top of everything
 tu_clip=saved;
}

// ---- the mouse -------------------------------------------------------------------------------------
int st_button_at(const StView& v){int id=-1;st_buttons(v,[&](const StButton& b){if(b.id<SB_TOTAL&&st_in(b.r))id=b.id;});return id;}
void st_mslide(const StView& v,int p);   // apps/studio/mastering.inc
void st_drag_value(){
 const StView v=st_view(windows[studio_window]);auto& g=st_song;
 auto along=[&](const TuRect& r,int top){const int p=pointer_x-r.x-4;return studio::clamp(int(int64_t(p)*top/(r.w-8>0?r.w-8:1)),0,top);};
 if(sts.drag==StDrag::Fader){g.track[sts.drag_track].fader=key_ctrl?studio::fader_unity:along(st_head(v,sts.drag_track).vol,studio::fader_top);g.settings_dirty=true;}
 else if(sts.drag==StDrag::Pan){g.track[sts.drag_track].pan=key_ctrl?0:along(st_head(v,sts.drag_track).pan,2*studio::pan_range)-studio::pan_range;g.settings_dirty=true;}
 else if(sts.drag==StDrag::Master){g.master=key_ctrl?studio::fader_unity:along(st_master_rect(v),studio::fader_top);g.settings_dirty=true;}
 else if(sts.drag==StDrag::Select){
  const uint32_t f=st_frame_at(v.tl,pointer_x);
  sts.sel_a=f<sts.drag_anchor?f:sts.drag_anchor;sts.sel_b=f<sts.drag_anchor?sts.drag_anchor:f;
 }else if(sts.drag==StDrag::LoopSet){
  const uint32_t f=st_frame_at(v.tl,pointer_x);
  g.loop_in=f<sts.drag_anchor?f:sts.drag_anchor;g.loop_out=f<sts.drag_anchor?sts.drag_anchor:f;g.settings_dirty=true;
 }else if(sts.drag==StDrag::Scrub&&!sts.playing){sts.cursor=st_frame_at(v.tl,pointer_x);sts.heard=sts.cursor;}
 else if(sts.drag==StDrag::Param)st_mslide(v,sts.mdrag);
 else if(sts.drag==StDrag::FxParam)st_fslide(v,sts.mdrag);
 else if(sts.drag==StDrag::Tune)st_tdrag(v);
 else if(sts.drag==StDrag::Drum)st_ddrag(v);
 else if(sts.drag==StDrag::TrackScroll){                         // 0.32.0
  const TuRect r=st_tscroll_rect(v),t=st_tscroll_thumb(v);const int span=int(g.tracks)-v.rows;
  if(r.h>t.h&&span>0){const int y=pointer_y-sts.scroll_grab-r.y;sts.lane_top=studio::clamp((y*span*2+(r.h-t.h))/(2*(r.h-t.h)),0,span);}dirty=true;}
 dirty=true;
}
void studio_click(const Window& w){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_press(w);return;}
 const StView v=st_view(w);auto& g=st_song;
 if(st_load_tracks_active()){
  if(st_in(st_prompt_button(v,1)))st_load_tracks_cancel();
  return;
 }
 if(stm.open){const int i=st_menu_at();if(i>=0&&stm.item[i].on)st_menu_run(stm.item[i].cmd);else st_menu_close();return;}   // 0.32.0
 if(sts.list_open){
  for(int i=0;i<st_list_shown(v);++i)if(st_in(st_list_row(v,i))){sts.list_open=false;if(st_unsaved())st_ask(StAsk::Open,i);else st_load(sts.songs[i],sts.songs_z[i]?2:sts.songs_b[i]?1:0);dirty=true;return;}
  if(st_in(st_list_cancel(v))||!st_in(st_list_rect(v))){sts.list_open=false;dirty=true;}
  return;
 }
 if(sts.ask!=StAsk::None){if(st_in(st_prompt_button(v,0)))st_answer(true);else if(st_in(st_prompt_button(v,1)))st_answer(false);return;}
 if(sts.prompt!=StPrompt::None){
  if(st_has_list()){                                          // 0.29.2: the file list
   if(sts.prompt==StPrompt::Export&&st_mix_strip_click(v))return;     // 0.66.4
   if(sts.prompt==StPrompt::Export&&st_in(st_fl_bits(v))){                       // 0.35.0: 16 -> 24 -> 32 -> 16
    const int b=studio::Studio::wav_bits(st_song.mix_bits);st_song.mix_bits=b==16?24:b==24?32:16;st_song.settings_dirty=true;dirty=true;return;
   }
   for(int d=0;d<stf.dv_count;++d){const TuRect c=st_fl_drive(v,d);if(c.w&&st_in(c)){st_go_folder(stf.dv_root[d]);return;}}   // 0.33.0
   if(studio::len(stf.fl_folder)>3&&st_in(st_fl_up(v))){
    char f[160];studio::copy(f,stf.fl_folder,sizeof f);unsigned n=studio::len(f);if(n)f[--n]=0;
    while(n&&f[n-1]!='\\')f[--n]=0;st_go_folder(f);return;}
   for(int i=0;i<st_fl_rows(v)&&stf.fl_top+i<stf.fl_count;++i)if(st_in(st_fl_row(v,i))){
    const int k=stf.fl_top+i;
    if(st_is_track_load()&&!stf.fl_dir[k]){st_select_file(k);return;}
    char f[160];studio::copy(f,stf.fl_folder,sizeof f);
    if(studio::len(f)+studio::len(stf.fl_name[k])+2>=sizeof sts.field){st_say("That name is too long to open from here.",true);return;}
    studio::cat(f,sizeof f,stf.fl_name[k]);
    if(stf.fl_dir[k]){studio::cat(f,sizeof f,"\\");st_go_folder(f);return;}
    st_set_field(f);
    if(sts.prompt!=StPrompt::Export)st_finish_prompt();               // Mix down: a file clicked is only picked (OK saves over it)
    else{st_say("The mix will replace this file. Click OK, or type another name.");dirty=true;}
    return;}
  }
  if(st_in(st_prompt_button(v,0)))st_finish_prompt();
  else if(st_in(st_prompt_button(v,1))){sts.prompt=StPrompt::None;dirty=true;}
  return;
 }
 const int id=st_button_at(v);
 if(id>=0){st_press(id);return;}
 if(st_in(st_master_rect(v))){sts.drag=StDrag::Master;st_drag_value();return;}
 if(sts.kview&&!hit(v.tl.x,v.ruler,v.tl.w,20)){st_kclick(v);return;}    // 0.34.0: the tuner
 if(sts.dview&&!hit(v.tl.x,v.ruler,v.tl.w,20)){st_dclick(v);return;}    // 0.34.0: the drums
 if(sts.tview&&!hit(v.tl.x,v.ruler,v.tl.w,20)){st_tclick(v);return;}    // 0.33.2: the auto-tune page
 if(sts.fxview&&!hit(v.tl.x,v.ruler,v.tl.w,20)){st_fclick(v);return;}   // 0.29.9: the effects page
 if(sts.mview&&!hit(v.tl.x,v.ruler,v.tl.w,20)){             // 0.29.1: the mastering rack
  const int c=st_mcontrol_at(v);
  if(c>=MP_BASE){sts.drag=StDrag::Param;sts.mdrag=c-MP_BASE;st_mslide(v,sts.mdrag);
   char m[160];studio::copy(m,mx::info(sts.mdrag).name,sizeof m);studio::cat(m,sizeof m,": ");char t[32];st_mvalue(t,sizeof t,sts.mdrag,false);studio::cat(m,sizeof m,t);
   studio::cat(m,sizeof m,". Ctrl+click puts it back; the mouse wheel moves it a step.");st_say(m);return;}
  if(c>=0){st_mpress(c);return;}
  return;
 }
 if(st_song.tracks<studio::track_count&&st_in(st_add_rect(v))){st_add_track();return;}   // 0.29.7
 if(st_scrolls(v)&&st_in(st_tscroll_rect(v))){                  // 0.32.0: grab the scroll bar (or jump to where clicked)
  const TuRect t=st_tscroll_thumb(v);sts.scroll_grab=st_in(t)?pointer_y-t.y:t.h/2;
  sts.drag=StDrag::TrackScroll;st_drag_value();return;}
 for(int ti=v.first;ti<v.first+v.rows;++ti){
  const unsigned t=unsigned(ti);
  const StHead hd=st_head(v,int(t));
  if(!hit(v.head_x,hd.top,v.head_w,hd.h))continue;
  st_select_track(int(t));
  if(st_in(hd.arm)){g.track[t].arm=!g.track[t].arm;g.settings_dirty=true;}
  else if(st_in(hd.mute)){g.track[t].mute=!g.track[t].mute;g.settings_dirty=true;}
  else if(st_in(hd.solo)){g.track[t].solo=!g.track[t].solo;g.settings_dirty=true;}
  else if(st_in(hd.fx)){st_fx_open(int(t));return;}                     // 0.29.9
  else if(st_in(hd.input)){g.track[t].input=uint8_t((g.track[t].input+1)%3);g.settings_dirty=true;st_input_say(int(t));}   // 0.33.0
  else if(st_in(hd.vol)){sts.drag=StDrag::Fader;sts.drag_track=int(t);st_drag_value();}
  else if(st_in(hd.pan)){sts.drag=StDrag::Pan;sts.drag_track=int(t);st_drag_value();}
  else if(st_in(hd.name)&&tu_click_count(sts.name_click,int(t))>=2)st_open_prompt(StPrompt::Rename,g.track[t].name);
  if(sts.drag==StDrag::None&&!sts.playing)st_input_monitor();
  dirty=true;return;
 }
 if(hit(v.tl.x,v.ruler,v.tl.w,20)){
  const uint32_t f=st_frame_at(v.tl,pointer_x);
  if(key_shift){sts.drag=StDrag::LoopSet;sts.drag_anchor=f;st_drag_value();return;}
  sts.drag=StDrag::Scrub;
  if(sts.playing&&!sts.recording)st_seek(f);else if(!sts.playing){sts.cursor=f;sts.heard=f;}
  dirty=true;return;
 }
 if(hit(v.tl.x,v.tl.y,v.tl.w,v.tl.h)){
  const int t=v.first+(pointer_y-v.lanes)/v.lane_h;
  if(t<v.first||t>=v.first+v.rows)return;
  st_select_track(t);
  if(sts.recording)return;
  if(key_shift){                                  // 0.33.0: Shift+click stretches the highlight (or from the play position) to here
   const uint32_t f=st_frame_at(v.tl,pointer_x);
   const uint32_t anchor=st_has_sel()?(f<sts.sel_a?sts.sel_b:sts.sel_a):(sts.playing?uint32_t(st_heard()):sts.cursor);
   sts.drag=StDrag::Select;sts.press_x=-100000;sts.drag_anchor=anchor;
   sts.sel_a=f<anchor?f:anchor;sts.sel_b=f<anchor?anchor:f;dirty=true;return;
  }
  sts.drag=StDrag::Select;sts.press_x=pointer_x;sts.drag_anchor=st_frame_at(v.tl,pointer_x);
  sts.sel_a=sts.sel_b=sts.drag_anchor;dirty=true;return;
 }
}
void st_menu_run(int cmd){
 auto& g=st_song;st_menu_close();
 switch(cmd){
 case SM_RENAME:st_open_prompt(StPrompt::Rename,g.track[sts.track].name);break;
 case SM_FX:sts.tview=false;st_fx_open(sts.track);break;
 case SM_TUNE:st_tune_open(sts.track);break;
 case SM_ERASE_TRACK:st_edit("Erase track",[&]{return g.clear_track(unsigned(sts.track));});break;
 case SM_REMOVE_TRACK:st_remove_track(sts.track);break;
 case SM_ADD_TRACK:st_add_track();break;
 case SM_CUT:st_press(SB_CUT);break;case SM_COPY:st_press(SB_COPY);break;case SM_PASTE:st_press(SB_PASTE);break;
 case SM_ERASE:st_press(SB_ERASE);break;
 case SM_REMOVE_TIME:st_remove_time();break;
 case SM_TRIM:st_trim_start();break;
 case SM_LOOP:st_press(SB_LOOP_SEL);break;
 case SM_F_NEW:st_press(SB_NEW);break;case SM_F_OPEN:st_press(SB_OPEN);break;case SM_F_SAVE:st_press(SB_SAVE);break;
 case SM_F_SAVEAS:st_press(SB_SAVEAS);break;case SM_F_CLOSE:st_press(SB_CLOSE);break;
 case SM_START:st_mark(false,stm.frame);break;
 case SM_END:st_mark(true,stm.frame);break;
 case SM_COPY_TRACK:case SM_CUT_TRACK:{
  if(!g.copy_track(unsigned(sts.track))){st_say(g.error,true);break;}
  if(cmd==SM_CUT_TRACK)st_edit("Cut track",[&]{return g.clear_track(unsigned(sts.track));});
  char m[200];studio::copy(m,cmd==SM_CUT_TRACK?"Cut ":"Copied ",sizeof m);studio::cat(m,sizeof m,g.tclip.name);
  studio::cat(m,sizeof m," (sound, volume, pan and effects). Right-click a track's name, here or in another song, and choose Paste track.");st_say(m);break;}
 case SM_PASTE_TRACK:{
  if(st_edit("Paste track",[&]{return g.paste_track(unsigned(sts.track));})){
   char m[160]="Pasted ";studio::cat(m,sizeof m,g.tclip.name);studio::cat(m,sizeof m," onto this track. Ctrl+Z takes the sound back off.");st_say(m);}
  break;}
 case SM_IN_BOTH:case SM_IN_1:case SM_IN_2:g.track[sts.track].input=uint8_t(cmd-SM_IN_BOTH);g.settings_dirty=true;st_input_say(sts.track);break;
 case SM_SEL_END:{                                             // 0.33.0: from here (or the highlight's start) to the end
  const uint32_t a=st_has_sel()?sts.sel_a:stm.frame;if(g.song_length()>a){sts.sel_a=a;sts.sel_b=g.song_length();}
  char m[120]="Highlighted to the end (";char t[24];st_time_text(t,sizeof t,sts.sel_b-sts.sel_a);studio::cat(m,sizeof m,t);studio::cat(m,sizeof m,").");st_say(m);break;}
 case SM_INSERT:sts.insert_at=st_has_sel()?sts.sel_a:stm.frame;st_open_prompt(StPrompt::Insert,"1 bar");break;
 case SM_CLEAR_MARKS:g.mark_start=g.mark_end=0;g.settings_dirty=true;st_say("The song runs from the very beginning to its last sound again.");break;
 default:if(cmd>=SD_FIRST)st_dmenu_run(cmd);else if(cmd>=SN_FIRST)st_tmenu_run(cmd);break;
 }
 dirty=true;
}
// 0.32.0: the right mouse button. On a slider: back to where a new song has it. On a track's name:
// the track menu. On the lanes or the ruler: the editing menu.
void studio_right_click(){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_right_click();return;}
 const auto& w=windows[studio_window];
 if(!w.open||w.hidden||window_at_pointer()!=studio_window)return;
 st_menu_close();
 if(sts.list_open||sts.ask!=StAsk::None||sts.prompt!=StPrompt::None||sts.recording)return;
 const StView v=st_view(w);auto& g=st_song;
 if(st_in(st_master_rect(v))){g.master=studio::fader_unity;g.settings_dirty=true;st_say("Master back to 0 dB.");dirty=true;return;}
 if(sts.kview)return;                                           // 0.34.0
 if(sts.dview){st_dright(v);return;}
 if(sts.tview){st_tright(v);return;}                           // 0.33.0
 if(sts.fxview){const int c=st_fcontrol_at(v);if(c>=FT_BASE){uint8_t& x=st_fslot(c);x=uint8_t(st_finfo(c).def);st_fchanged(c);st_fsay(c);}return;}
 if(sts.mview){const int c=st_mcontrol_at(v);if(c>=MP_BASE){const int p=c-MP_BASE;g.mst.set.v[p]=uint8_t(mx::info(p).def);st_mchanged();}return;}
 for(int t=v.first;t<v.first+v.rows;++t){
  const StHead hd=st_head(v,t);
  if(!hit(v.head_x,hd.top,v.head_w,hd.h))continue;
  if(st_in(hd.vol)){g.track[t].fader=studio::fader_unity;g.settings_dirty=true;dirty=true;return;}
  if(st_in(hd.pan)){g.track[t].pan=0;g.settings_dirty=true;dirty=true;return;}
  st_select_track(t);
  stm.count=0;stm.track=t;
  st_menu_add("Rename...","F2",SM_RENAME);st_menu_add("Effects...","F",SM_FX);
  st_menu_add("Auto-tune...","U",SM_TUNE,g.track[t].length>0);
  st_menu_sep();                                  // 0.33.0: whole tracks, also from one song to another
  st_menu_add("Copy track","",SM_COPY_TRACK,g.track[t].length>0);st_menu_add("Cut track","",SM_CUT_TRACK,g.track[t].length>0);
  {static char paste[48];studio::copy(paste,"Paste track",sizeof paste);
   if(g.tclip.full){studio::cat(paste,sizeof paste," (");studio::cat(paste,sizeof paste,g.tclip.name);studio::cat(paste,sizeof paste,")");}
   st_menu_add(paste,"",SM_PASTE_TRACK,g.tclip.full);}
  st_menu_sep();st_menu_add("Erase this track","",SM_ERASE_TRACK,g.track[t].length>0);
  st_menu_add("Remove this track","",SM_REMOVE_TRACK,g.tracks>1);
  st_menu_sep();                                  // 0.33.0: which input it records
  st_menu_add("Record from In 1 + In 2",g.track[t].input==0?"(now)":"",SM_IN_BOTH);
  st_menu_add("Record from In 1 only",g.track[t].input==1?"(now)":"",SM_IN_1);
  st_menu_add("Record from In 2 only",g.track[t].input==2?"(now)":"",SM_IN_2);
  st_menu_sep();st_menu_add("Add a track","T",SM_ADD_TRACK,g.tracks<studio::track_count);
  st_menu_show(w);return;
 }
 if(hit(v.tl.x,v.ruler,v.tl.w,20+v.tl.h)){
  const uint32_t f=st_frame_at(v.tl,pointer_x);
  if(pointer_y>=v.lanes){const int t=v.first+(pointer_y-v.lanes)/v.lane_h;if(t>=v.first&&t<v.first+v.rows)st_select_track(t);}
  if(st_has_sel()&&(f<sts.sel_a||f>sts.sel_b))sts.sel_a=sts.sel_b=0;    // outside the highlight: start afresh here
  if(!st_has_sel()&&!sts.playing){sts.cursor=f;sts.heard=f;}
  const bool sel=st_has_sel();
  stm.count=0;stm.frame=f;stm.track=sts.track;
  st_menu_add("Cut","Ctrl+X",SM_CUT,sel);st_menu_add("Copy","Ctrl+C",SM_COPY,sel);st_menu_add("Paste","Ctrl+V",SM_PASTE,g.clip_length>0);
  st_menu_add(sel?"Erase":"Erase this track","Del",SM_ERASE,sel||g.track[sts.track].length>0);
  st_menu_sep();
  st_menu_add("Highlight to the end","",SM_SEL_END,g.song_length()>(sel?sts.sel_a:f));
  st_menu_add("Remove time (all tracks)","Shift+Del",SM_REMOVE_TIME,sel);
  st_menu_add("Insert time here (all tracks)...","",SM_INSERT,f<g.song_length()||sel);
  st_menu_add("Trim start (all tracks)","",SM_TRIM,g.song_length()>0);
  st_menu_add("Loop it","",SM_LOOP,sel);
  st_menu_sep();
  st_menu_add("Song starts here","",SM_START);st_menu_add("Song ends here","",SM_END,f>g.mark_start);
  st_menu_add("Clear start and end","",SM_CLEAR_MARKS,g.mark_start||g.mark_end);
  st_menu_show(w);return;
 }
}
bool studio_mouse_active(){return sth.program?sth.capture:sts.drag!=StDrag::None;}
void studio_mouse(bool held){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_mouse(held);return;}
 if(held){st_drag_value();return;}
 const StView v=st_view(windows[studio_window]);
 if(sts.drag==StDrag::Select){
  const int dx=pointer_x-sts.press_x;
  if(dx>-3&&dx<3){                                  // a click, not a drag: move the play position there
   sts.sel_a=sts.sel_b=0;
   const uint32_t f=st_frame_at(v.tl,sts.press_x);
   if(sts.playing&&!sts.recording)st_seek(f);else if(!sts.playing){sts.cursor=f;sts.heard=f;}
  }
 }
 if(sts.drag==StDrag::LoopSet&&st_song.loop_out>st_song.loop_in)st_song.loop=true;
 if(sts.drag==StDrag::Tune){sts.drag=StDrag::None;st_tdrop();}
 if(sts.drag==StDrag::Drum){sts.drag=StDrag::None;st_ddrop();}
 sts.drag=StDrag::None;dirty=true;
}
bool studio_hover(){
 // 0.66.27: the Studio program, when there is one
 if(sth.program)return stp_hover();
 const auto& w=windows[studio_window];
 const bool over=w.open&&!w.hidden&&window_at_pointer()==studio_window;
 const int now=over&&sts.prompt==StPrompt::None&&sts.ask==StAsk::None&&!sts.list_open?st_button_at(st_view(w)):-1;
 const int control=tu_control_under_pointer(studio_window);
 const int mnow=over&&now<0&&sts.prompt==StPrompt::None&&sts.ask==StAsk::None?(sts.fxview?st_fcontrol_at(st_view(w)):sts.mview?st_mcontrol_at(st_view(w)):-1):-1;
 bool changed=now!=sts.hover||control!=sts.hover_control||mnow!=sts.mhover;
 if(stm.open){const int h=st_menu_at();if(h!=stm.hot){stm.hot=h;changed=true;}}   // 0.32.0
 if(st_scrolls(st_view(w))&&over)changed=changed||st_in(st_tscroll_rect(st_view(w)));
 sts.mhover=mnow;
 sts.hover=now;sts.hover_control=control;
 if(sts.list_open&&over)changed=true;                // the list highlights the row under the pointer
 if(st_has_list()&&over)changed=true;                // 0.29.2: so does the file list
 if((sts.tview||sts.dview||sts.kview)&&over)changed=true;   // 0.33.2: the auto-tune page's buttons light up (0.34.0: drums, tuner)
 return changed;
}
void studio_wheel(int ticks){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_wheel(ticks);return;}
 const auto& w=windows[studio_window];
 if(!ticks||!w.open||w.hidden||window_at_pointer()!=studio_window)return;
 const StView v=st_view(w);
 if(st_has_list()){                                         // 0.29.2: scroll the file list
  if(st_in(st_fl_rect(v))){const int rows=st_fl_rows(v);stf.fl_top=studio::clamp(stf.fl_top-ticks*3,0,stf.fl_count>rows?stf.fl_count-rows:0);dirty=true;}
  return;
 }
 if(stm.open||sts.ask!=StAsk::None||sts.list_open)return;
 // 0.32.0: the wheel moves whatever is under it: the master, BPM, offset and zoom at the top...
 auto& g=st_song;const int dir=studio::clamp(ticks,-10,10);   // one notch is one step
 if(st_in(st_master_rect(v))){g.master=studio::clamp(g.master+dir*(key_shift?10:2),0,studio::fader_top);g.settings_dirty=true;dirty=true;return;}
 if(sts.prompt==StPrompt::None){
  int under=-1;st_buttons(v,[&](const StButton& b){if(st_in(b.r))under=b.id;});
  if(under==SB_BPM_DOWN||under==SB_BPM_UP||under==SD_BPM){g.bpm=studio::clamp(g.bpm+dir*(key_shift?10:1),studio::min_bpm,studio::max_bpm);g.settings_dirty=true;dirty=true;return;}
  if(under==SB_LAT_DOWN||under==SB_LAT_UP||under==SD_LAT){g.latency_ms=studio::clamp(g.latency_ms+dir*(key_shift?25:5),-500,500);g.settings_dirty=true;dirty=true;return;}
  if(under==SB_ZOOM_IN||under==SB_ZOOM_OUT){st_zoom(dir>0?1:-1,v.tl.x+v.tl.w/2);return;}
  if(under>=0)return;
 }
 if(sts.prompt!=StPrompt::None)return;
 if(sts.kview){st_kwheel(v,ticks);return;}                 // 0.34.0
 if(sts.dview&&st_dwheel(v,ticks))return;
 if(sts.tview&&st_twheel(v,ticks))return;                   // 0.33.2: a slider (over the picture: scrolls, as on the tracks)
 if(sts.fxview){                                            // 0.29.9: and an effects slider
  const int c=st_fcontrol_at(v);
  if(c>=FT_BASE){st_fstep(c,(ticks>0?1:-1)*(key_shift?5:1));return;}
  if(!hit(v.tl.x,v.ruler,v.tl.w,22))return;
 }
 if(sts.mview){                                             // 0.29.1: the wheel moves a mastering slider a step
  const int c=st_mcontrol_at(v);
  if(c>=MP_BASE){const int p=c-MP_BASE;auto& x=st_song.mst.set.v[p];const int n=studio::clamp(int(x)+(ticks>0?1:-1)*(key_shift?5:1),0,mx::info(p).count-1);
   if(n!=x){x=uint8_t(n);st_mchanged();}return;}
  if(!hit(v.tl.x,v.ruler,v.tl.w,22))return;
 }
 if(!st_rack()){                                            // 0.32.0: ...a track's volume and pan, the scroll bar
  for(int t=v.first;t<v.first+v.rows;++t){
   const StHead hd=st_head(v,t);
   if(st_in(hd.vol)){g.track[t].fader=studio::clamp(g.track[t].fader+dir*(key_shift?10:2),0,studio::fader_top);g.settings_dirty=true;dirty=true;return;}
   if(st_in(hd.pan)){g.track[t].pan=studio::clamp(g.track[t].pan+dir*(key_shift?8:1),-studio::pan_range,studio::pan_range);g.settings_dirty=true;dirty=true;return;}
  }
  if(st_in(st_tscroll_rect(v))){st_scroll_tracks(-ticks);return;}
 }
 if(!st_rack()&&hit(v.x,v.lanes,v.head_w+10,v.tl.h)){st_scroll_tracks(-ticks);return;}   // 0.29.7: over the track names
 if(!hit(v.tl.x,v.ruler,v.tl.w,v.tl.h+22))return;
 if(key_shift&&!st_rack()){st_scroll_tracks(-ticks);return;}                          // Shift+wheel over the lanes too
 if(key_ctrl){st_zoom(ticks>0?1:-1,pointer_x);return;}
 const int64_t step=int64_t(v.tl.w/8)*sts.zoom*ticks;
 const int64_t to=int64_t(sts.view)+step;
 sts.view=to<0?0:uint64_t(to);dirty=true;
}

// ---- the keyboard ----------------------------------------------------------------------------------
void studio_key(char c){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_key(c);return;}
 auto& g=st_song;
 if(st_load_tracks_active()){if(c==27)st_load_tracks_cancel();return;}
 if(st_is_track_load()&&key_ctrl&&(c=='a'||c=='A')){
  for(int i=0;i<stf.fl_count;++i)stf.selected[i]=!stf.fl_dir[i];
  sts.status[0]=0;
  dirty=true;return;
 }
 if(stm.open){if(c==27)st_menu_close();return;}               // 0.32.0
 if(sts.list_open){if(c==27){sts.list_open=false;dirty=true;}return;}
 if(sts.ask!=StAsk::None){if(c=='\n')st_answer(true);else if(c==27)st_answer(false);return;}
 if(sts.prompt!=StPrompt::None){
  // 0.33.0: a caret: Left and Right move it, Home and End jump, Delete takes the letter after it
  char old_field[sizeof sts.field];
  if(st_is_track_load())studio::copy(old_field,sts.field,sizeof old_field);
  const unsigned n=studio::len(sts.field);unsigned& k=sts.caret;if(k>n)k=n;
  if(c==27){sts.prompt=StPrompt::None;}
  else if(c=='\n')st_finish_prompt();
  else if(c==3){if(k)--k;}
  else if(c==4){if(k<n)++k;}
  else if(c==5||c==1)k=0;
  else if(c==6||c==2)k=n;
  else if(c=='\b'){if(k){for(unsigned i=k-1;i<n;++i)sts.field[i]=sts.field[i+1];--k;}}
  else if(c==7){if(k<n)for(unsigned i=k;i<n;++i)sts.field[i]=sts.field[i+1];}
  else if(c>=32&&c<=126&&n+1<sizeof sts.field){for(unsigned i=n+1;i>k;--i)sts.field[i]=sts.field[i-1];sts.field[k++]=c;}
  if(st_has_list()&&(!st_is_track_load()||!jfs::same(old_field,sts.field)))st_fl_refresh();
  dirty=true;return;
 }
 if(key_ctrl){
  switch(c|0x20){
   case 'z':st_undo(false);break;case 'y':st_undo(true);break;
   case 's':st_save();break;case 'o':st_press(SB_OPEN);break;case 'n':st_press(SB_NEW);break;
   case 'c':st_press(SB_COPY);break;case 'x':st_press(SB_CUT);break;case 'v':st_press(SB_PASTE);break;
   case 'a':sts.sel_a=0;sts.sel_b=g.track[sts.track].length;break;
   case 'e':st_press(SB_EXPORT);break;case 'i':st_press(key_shift?SB_LOAD_TRACKS:SB_IMPORT);break;
   default:return;
  }
  dirty=true;return;
 }
 if(sts.kview&&st_kkey(c)){dirty=true;return;}                 // 0.34.0: the tuner's and the drums' keys
 if(sts.dview&&st_dkey(c)){dirty=true;return;}
 if(sts.tview&&st_tkey(c)){dirty=true;return;}                 // 0.33.2: auto-tune's keys
 const uint32_t beat=g.beat_frames();
 switch(c){
  case ' ':if(sts.playing)st_stop(key_shift);else st_play();break;
  case 'r':case 'R':st_record();break;
  case 27:if(sts.fxview)st_fx_close();else if(sts.playing)st_stop();else{sts.sel_a=sts.sel_b=0;}break;
  case 'f':case 'F':sts.tview=sts.dview=false;if(sts.fxview)st_fx_close();else st_fx_open(sts.track);break;
  case 'd':case 'D':st_drums_open();break;                              // 0.34.0
  case 'g':case 'G':st_tuner_open();break;
  case 'p':case 'P':st_press(SB_PUNCH);break;
  case 'u':case 'U':if(g.track[sts.track].length)st_tune_open(sts.track);else st_say("This track has no sound yet: record or import something, then press U to auto-tune it.",true);break;   // 0.33.2
  case 5:st_press(SB_HOME);break;                                       // Home
  case 6:if(!sts.playing){sts.cursor=g.song_length();sts.heard=sts.cursor;st_follow(sts.cursor);}break;   // End
  case 3:case 4:if(!sts.playing){const uint32_t step=key_shift?beat*4:beat;
   if(c==3)sts.cursor=sts.cursor>step?(sts.cursor-1)/step*step:0;else sts.cursor=(sts.cursor/step+1)*step;
   if(sts.cursor>=studio::max_frames)sts.cursor=studio::max_frames-1;sts.heard=sts.cursor;st_follow(sts.cursor);}break;
  case 1:st_select_track(sts.track-1);break;                            // Up
  case 2:st_select_track(sts.track+1);break;                            // Down
  case 7:if(key_shift)st_remove_time();else st_press(SB_ERASE);break;    // Delete; 0.32.0: Shift+Delete removes time
  case 'l':case 'L':st_press(SB_LOOP);break;
  case 'c':case 'C':st_press(SB_CLICK);break;
  case 'm':case 'M':g.track[sts.track].mute=!g.track[sts.track].mute;g.settings_dirty=true;break;
  case 's':case 'S':g.track[sts.track].solo=!g.track[sts.track].solo;g.settings_dirty=true;break;
  case 'a':case 'A':g.track[sts.track].arm=!g.track[sts.track].arm;g.settings_dirty=true;st_input_monitor();break;
  case '+':case '=':st_zoom(1);break;
  case '-':case '_':st_zoom(-1);break;
  case 18:st_open_prompt(StPrompt::Rename,g.track[sts.track].name);break;   // F2
  case 't':case 'T':st_add_track();break;                                 // 0.29.7: one more track
  case '\t':st_press(SB_MASTERING);break;                                 // 0.29.1: tracks / mastering
  case 'b':case 'B':st_mpress(MB_ON);break;                               // mastering on and off: compare
  default:return;
 }
 dirty=true;
}

// ---- the window ------------------------------------------------------------------------------------
void studio_launch(){
 // 0.66.27: the Studio program, when there is one
 if(stp_launch())return;
 menu=false;auto& w=windows[studio_window];
 if(!sts.booted)st_boot();
 if(!w.open){
  w.open=true;w.hidden=false;log("STUDIO: opened\n");
  // the first time, as big as the screen comfortably allows (full button labels from 1240 up)
  static bool sized=false;
  if(!sized&&!w.max){sized=true;w.w=width-40<1240?width-40:1240;w.h=height-panel-30<740?height-panel-30:740;w.x=(width-w.w)/2;w.y=10;}
 }
 fit(w);focus_window(studio_window);st_input_monitor();dirty=true;
}
// Closing stops the sound but keeps the song: open Moki Studio again and it is all still there.
void studio_request_close(){
 // 0.66.27: the Studio program, when there is one
 if(sth.program){stp_close();return;}
 if(st_load_tracks_active())st_load_tracks_cancel();
 auto& w=windows[studio_window];
 if(sts.playing)st_stop();
 w.open=false;w.hidden=false;st_input_monitor();
 if(sts.card_ok&&st_card.in_running)st_card.stop_in();
 sts.prompt=StPrompt::None;sts.ask=StAsk::None;sts.list_open=false;sts.drag=StDrag::None;
 focus_visible_window();log("STUDIO: closed\n");dirty=true;
}
// Leaving the desktop for the full-screen console: stop the sound (the song stays).
void studio_suspend(){if(sth.program){stp_suspend();return;}if(sts.playing)st_stop();if(sts.card_ok&&st_card.in_running)st_card.stop_in();}
void studio_blur(){if(sts.hover>=0||sts.hover_control>=0){sts.hover=-1;sts.hover_control=-1;dirty=true;}}
#pragma GCC diagnostic pop
