// Moki Studio: the multitrack engine. No hardware, no drawing, no floating point, no heap:
// the kernel hands it 4 KB pages through Memory, and the same code is tested on the host
// (tests/studio.cpp). Everything here is integer and fixed point, because the kernel is
// compiled with -mgeneral-regs-only.
//
// Audio is 48 kHz, 16-bit. Tracks are mono; the mix is stereo. A track's audio lives in
// pages of 2048 samples; a page that was never written is silence and costs nothing.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "master.hpp"      // 0.29.1: the mastering chain on the stereo mix
#include "trackfx.hpp"     // 0.29.9: effects on each track, and the shared reverb and delay
#include "spectrum.hpp"    // 0.32.0: the spectrum analyzer
#include "pitch.hpp"       // 0.33.0: the note editor (0.33.2: auto-tune)
#include "drums.hpp"       // 0.34.0: the drum machine
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

namespace studio {

constexpr uint32_t rate=48000;
constexpr unsigned track_count=32;                         // 0.29.7: room for 32 tracks
constexpr unsigned start_tracks=8;                         // 0.29.7: a new song shows 8; "+ Track" adds more
constexpr uint32_t page_frames=2048;                       // one 4 KB page of mono 16-bit samples
constexpr uint32_t max_seconds=600;                        // ten minutes per track
constexpr uint32_t max_frames=rate*max_seconds;
constexpr uint32_t max_pages=(max_frames+page_frames-1)/page_frames;
constexpr uint32_t peak_frames=128;                        // one waveform overview value per 128 samples
constexpr uint32_t peaks_per_page=page_frames/peak_frames;
constexpr int fader_top=133,fader_unity=121;               // 0 = off, 1..133 = -60 dB .. +6 dB in 0.5 dB steps
constexpr int pan_range=32;                                // -32 hard left .. +32 hard right
constexpr int min_bpm=40,max_bpm=240;

// Gain for each fader step, 16.16 fixed point (65536 = 0 dB).
inline constexpr int32_t fader_gain[fader_top+1]={0,66,69,74,78,83,87,93,98,104,110,117,123,131,139,147,155,165,174,185,196,207,220,233,246,261,276,293,310,328,348,369,390,414,438,464,491,521,551,584,619,655,694,735,779,825,874,926,981,1039,1100,1165,1234,1308,1385,1467,1554,1646,1744,1847,1957,2072,2195,2325,2463,2609,2764,2927,3101,3285,3479,3685,3904,4135,4380,4640,4915,5206,5514,5841,6187,6554,6942,7353,7789,8250,8739,9257,9806,10387,11002,11654,12345,13076,13851,14672,15541,16462,17437,18471,19565,20724,21952,23253,24631,26090,27636,29274,31008,32846,34792,36854,39037,41350,43801,46396,49145,52057,55142,58409,61870,65536,69419,73533,77890,82505,87394,92572,98057,103868,110022,116541,123447,130762};
// Constant-power pan law, 1.15 fixed point: left = pan_law[p+32], right = pan_law[32-p].
inline constexpr int32_t pan_law[2*pan_range+1]={32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,0};
// One cycle of a sine wave (for the metronome), 1.15 fixed point.
inline constexpr int16_t sine256[256]={0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,0,-804,-1608,-2410,-3212,-4011,-4808,-5602,-6393,-7179,-7962,-8739,-9512,-10278,-11039,-11793,-12539,-13279,-14010,-14732,-15446,-16151,-16846,-17530,-18204,-18868,-19519,-20159,-20787,-21403,-22005,-22594,-23170,-23731,-24279,-24811,-25329,-25832,-26319,-26790,-27245,-27683,-28105,-28510,-28898,-29268,-29621,-29956,-30273,-30571,-30852,-31113,-31356,-31580,-31785,-31971,-32137,-32285,-32412,-32521,-32609,-32678,-32728,-32757,-32767,-32757,-32728,-32678,-32609,-32521,-32412,-32285,-32137,-31971,-31785,-31580,-31356,-31113,-30852,-30571,-30273,-29956,-29621,-29268,-28898,-28510,-28105,-27683,-27245,-26790,-26319,-25832,-25329,-24811,-24279,-23731,-23170,-22594,-22005,-21403,-20787,-20159,-19519,-18868,-18204,-17530,-16846,-16151,-15446,-14732,-14010,-13279,-12539,-11793,-11039,-10278,-9512,-8739,-7962,-7179,-6393,-5602,-4808,-4011,-3212,-2410,-1608,-804};

// ---- small text helpers (no C library in the kernel) ------------------------------------------
inline unsigned len(const char* s){unsigned n=0;while(s[n])++n;return n;}
inline void copy(char* d,const char* s,unsigned cap){unsigned i=0;if(!cap)return;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
inline void cat(char* d,unsigned cap,const char* s){unsigned n=len(d);if(n<cap)copy(d+n,s,cap-n);}
inline void cat_num(char* d,unsigned cap,int64_t v,unsigned width=0){
 char b[24];unsigned n=0;const bool neg=v<0;uint64_t u=neg?uint64_t(-v):uint64_t(v);
 do{b[n++]=char('0'+u%10);u/=10;}while(u);while(n<width)b[n++]='0';if(neg)b[n++]='-';
 char o[24];unsigned k=0;while(n)o[k++]=b[--n];o[k]=0;cat(d,cap,o);
}
inline bool starts(const char* s,const char* p){while(*p)if(*s++!=*p++)return false;return true;}
inline int clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
inline int16_t sat16(int64_t v){return int16_t(v>32767?32767:v<-32768?-32768:v);}
inline uint16_t mag(int32_t s){return uint16_t(s<0?(s==-32768?32767:-s):s);}
// "1:23.456" for a frame count.
inline void time_text(char* out,unsigned cap,int64_t frames){
 out[0]=0;if(frames<0){cat(out,cap,"-");frames=-frames;}
 const int64_t ms=frames*1000/rate;
 cat_num(out,cap,ms/60000);cat(out,cap,":");cat_num(out,cap,(ms/1000)%60,2);cat(out,cap,".");cat_num(out,cap,ms%1000,3);
}

// ---- pages ----------------------------------------------------------------------------------------
struct Memory {
 void* ctx=nullptr;
 int16_t* (*alloc)(void*)=nullptr;         // one 4 KB page (contents need not be zero), or nullptr
 void (*release)(void*,int16_t*)=nullptr;
};

struct Track {
 int16_t* page[max_pages]{};
 uint8_t peak[max_pages*peaks_per_page]{};  // waveform overview: loudest |sample|/128 per 128 samples
 uint64_t touched[(max_pages+63)/64]{};    // pages already copied for the current undo step
 uint32_t length=0;                        // frames, up to the last one ever written
 char name[24]{};
 int fader=0,pan=0;
 bool mute=false,solo=false,arm=false,dirty=false;
 uint8_t input=0;                            // 0.33.0: what it records: 0 In 1+2 mixed, 1 In 1, 2 In 2
 uint16_t meter=0;                         // loudest output since the display last took it
};

struct UndoEntry {uint8_t track;uint32_t page;int16_t* other;};
constexpr uint32_t undo_capacity=max_pages*track_count;

// What the mixer needs per track, worked out once per block.
struct Lane {bool on,fx;int32_t left,right,gain,rev,dly;};   // 0.29.9: fx, gain (post-fader send level) and the send amounts

struct Studio {
 Memory mem{};
 Track track[track_count]{};
 // clipboard
 int16_t* clip[max_pages]{};uint32_t clip_length=0;
 // one step of undo; undoing and redoing are the same swap
 UndoEntry undo[undo_capacity]{};uint32_t undo_count=0;uint32_t undo_length[track_count]{};
 uint32_t undo_names_mask=0;unsigned undo_tracks=0;char undo_names[track_count][sizeof(Track::name)]{};
 bool undo_open=false,undone=false;char undo_label[24]{};
 uint32_t undo_marks[4]{};bool undo_loop=false,undo_moves=false;   // 0.32.0: the loop and song markers, when Remove time moved them
 // song settings
 int bpm=0,master=0;bool click=false,count_in=false,loop=false;uint32_t loop_in=0,loop_out=0;
 int latency_ms=0;                          // recorded audio is moved this much earlier
 int mix_bits=16;                           // 0.35.0: what Mix down writes: 16, 24 or 32 bits (saved with the song)
 int32_t* wide=nullptr;                     // 0.35.0: when set, mix() also stores each frame at full precision here (Q8, 24 bits)
 uint32_t mark_start=0,mark_end=0;          // 0.32.0: where the song really starts and ends (end 0: at its last sound)
 char name[32]{};
 bool settings_dirty=false;
 unsigned tracks=0;                         // 0.29.7: how many tracks the song shows (start_tracks..track_count)
 // 0.29.1: mastering, on the way out (all zero until reset)
 mfx::Mastering mst;
 // 0.29.9: each track's effects, and the reverb and delay they share (all zero until reset)
 tfx::Strip strip[track_count];
 tfx::Shared bus;
 Spectrum spec;                             // 0.32.0 (all zero until reset)
 drums::Kit kit;drums::Part drum;           // 0.34.0: the drum machine's sounds and the song's drums
 uint16_t drum_meter=0;
 // 0.34.1: while recording, the armed tracks are not heard from here to there (the old take would
 // play under the new one): from the start of the take, or the punch-in to the punch-out
 int64_t quiet_from=0,quiet_to=0;
 // 0.33.0: a whole copied track - its sound, name, volume, pan and effects. Kept when another song
 // is opened (reset() leaves it alone), so a track can go from one song to another.
 struct TrackClip{bool full;uint32_t length;int fader,pan;char name[32];tfx::Strip fx;int16_t* page[max_pages];};
 TrackClip tclip;
 // 0.33.2: auto-tune: which track, that track's sound as it was when the page opened (tuning reads
 // from this copy while it writes the track), and what it heard. `edits` counts every change of
 // sound, so the page knows when it must listen again. tune_*: the song's settings (TUNE=).
 struct NoteSession{bool open;unsigned track;uint32_t length,edits;int16_t* page[max_pages];};
 NoteSession ns;
 pitch::Editor ned;
 uint32_t edits;
 int tune_key=0,tune_scale=0,tune_speed=50,tune_strength=100;   // C major, 100 ms, all the way
 // state
 uint64_t pages_used=0;
 uint16_t meter_left=0,meter_right=0,meter_input=0;
 uint16_t meter_in[3]{};                    // 0.33.0: the input as each track can take it: 1+2 mixed, In 1, In 2
 const char* error=nullptr;

 // ---- life cycle ------------------------------------------------------------------------------
 // Big members start as zero (so the kernel keeps them in .bss); this sets the real defaults.
 void reset(){
  close_undo();drop_undo();clear_clip();notes_close();
  for(unsigned t=0;t<track_count;++t){
   Track& k=track[t];
   for(uint32_t p=0;p<max_pages;++p)if(k.page[p]){put_page(k.page[p]);k.page[p]=nullptr;}
   for(auto& b:k.peak)b=0;
   k.length=0;k.fader=fader_unity;k.pan=0;k.mute=k.solo=k.arm=false;k.dirty=false;k.meter=0;k.input=0;
   k.name[0]=0;cat(k.name,sizeof k.name,"Track ");cat_num(k.name,sizeof k.name,t+1);
  }
  track[0].arm=true;tracks=start_tracks;
  bpm=120;master=fader_unity;click=false;count_in=true;loop=false;loop_in=loop_out=0;latency_ms=0;mark_start=mark_end=0;
  tune_key=0;tune_scale=0;tune_speed=50;tune_strength=100;
  kit.allocator(mem.ctx,mem.alloc,mem.release);kit.clear_bank();kit.make();for(auto& n:kit.own_n)n=0;drum.reset(fader_unity);drum_meter=0;   // 0.34.0
  quiet_from=quiet_to=0;
  copy(name,"Untitled",sizeof name);settings_dirty=false;error=nullptr;
  mst.init();
  for(auto& x:strip)x.defaults();bus.defaults();spec.on=false;spec.clear();
  meter_left=meter_right=meter_input=0;meter_in[0]=meter_in[1]=meter_in[2]=0;
 }
 int16_t* get_page(){
  if(!mem.alloc){error="No memory for audio.";return nullptr;}
  int16_t* p=mem.alloc(mem.ctx);
  if(!p){error="Out of memory for audio.";return nullptr;}
  ++pages_used;return p;
 }
 void put_page(int16_t* p){if(p&&mem.release){mem.release(mem.ctx,p);--pages_used;}}

 // ---- reading ---------------------------------------------------------------------------------
 int16_t sample(unsigned t,uint32_t f)const{
  const Track& k=track[t];if(f>=k.length)return 0;
  const int16_t* p=k.page[f/page_frames];return p?p[f%page_frames]:0;
 }
 uint32_t song_length()const{uint32_t n=drum.end_frame(bar_frames());for(const auto& k:track)if(k.length>n)n=k.length;return n;}   // 0.34.0: drums with a last bar count
 bool any_armed()const{for(const auto& k:track)if(k.arm)return true;return false;}
 bool has_audio(unsigned t)const{return track[t].length>0;}
 uint32_t beat_frames()const{return uint32_t(uint64_t(rate)*60/uint32_t(clamp(bpm,min_bpm,max_bpm)));}
 uint32_t bar_frames()const{return beat_frames()*4;}
 // 0.29.7: one more track at the bottom, or false when all 32 are showing.
 bool add_track(){if(tracks>=track_count){error="A song has room for 32 tracks.";return false;}++tracks;settings_dirty=true;return true;}
 // The song shows at least every track that has audio (older songs and hand-edited files included).
 void show_used(){if(!tracks)tracks=1;for(unsigned t=tracks;t<track_count;++t)if(track[t].length)tracks=t+1;if(tracks>track_count)tracks=track_count;}
 // 0.32.0: the stretch Mix down covers: from the start marker to the end marker (or the last sound).
 uint32_t mix_start()const{return mark_start;}
 uint32_t mix_end()const{const uint32_t n=song_length();return mark_end&&mark_end>mark_start?mark_end:(n>mark_start?n:mark_start);}
 uint32_t mix_frames()const{return mix_end()-mix_start();}

 // ---- 0.32.0: editing time and tracks -----------------------------------------------------------
 // Take frames a..b-1 out of every track at once; everything after moves back by b-a, so the
 // tracks stay in line. Undo puts it all back. Loop and song markers move with the music.
 bool remove_time(uint32_t a,uint32_t b){
  if(b<=a)return true;const uint32_t d=b-a;
  for(unsigned t=0;t<track_count;++t){
   Track& k=track[t];if(k.length<=a)continue;
   const uint32_t old=k.length,now=old>b?old-d:a;
   uint32_t f=a;
   while(f<now){
    const uint32_t pg=f/page_frames,off=f%page_frames;
    uint32_t n=page_frames-off;if(n>now-f)n=now-f;
    const bool src_empty=!k.page[(f+d)/page_frames]&&!k.page[(f+d+n-1)/page_frames];
    if(src_empty&&!off&&n==page_frames){drop_page(t,pg);f+=n;continue;}   // silence moves as nothing
    if(src_empty&&!k.page[pg]){f+=n;continue;}
    int16_t* dst=writable(t,pg);if(!dst)return false;
    for(uint32_t i=0;i<n;++i)dst[off+i]=sample(t,f+d+i);                  // forwards: the source is always ahead
    f+=n;
   }
   if(!silence(t,now,old))return false;
   k.length=now;k.dirty=true;repeak(t,a,old);
  }
  if(undo_open)undo_moves=true;                                   // Undo puts the markers back too
  auto move=[&](uint32_t& x){if(x>=b)x-=d;else if(x>a)x=a;};
  move(loop_in);move(loop_out);move(mark_start);move(mark_end);
  if(loop_out<=loop_in)loop=false;
  if(mark_end&&mark_end<=mark_start)mark_end=0;
  settings_dirty=true;return true;
 }
 // 0.33.0: put n frames of silence into every track at frame `at`; what was there and after moves
 // later by n, so the tracks stay in line. The loop and song markers move with the music. Undo too.
 bool insert_time(uint32_t at,uint32_t n){
  if(!n)return true;
  for(unsigned t=0;t<track_count;++t){
   Track& k=track[t];if(k.length<=at)continue;
   const uint64_t want=uint64_t(k.length)+n;
   if(want>max_frames){error="That would make the song longer than 10 minutes.";return false;}
  }
  if(undo_open)undo_moves=true;
  for(unsigned t=0;t<track_count;++t){
   Track& k=track[t];if(k.length<=at)continue;
   const uint32_t old=k.length,now=old+n;
   k.length=now;
   // backwards, page by page: the source is always behind, so nothing is overwritten before it is read
   uint32_t f=now;                                  // one past the next frame to fill
   while(f>at+n){
    const uint32_t pg=(f-1)/page_frames,lo=pg*page_frames>at+n?pg*page_frames:at+n;
    const bool src_empty=!k.page[(lo-n)/page_frames]&&!k.page[(f-1-n)/page_frames];
    if(src_empty&&!k.page[pg]){f=lo;continue;}
    if(src_empty&&lo==pg*page_frames&&f==(pg+1)*page_frames){drop_page(t,pg);f=lo;continue;}
    int16_t* dst=writable(t,pg);if(!dst)return false;
    for(uint32_t i=f;i>lo;--i)dst[(i-1)%page_frames]=sample(t,i-1-n);
    f=lo;
   }
   if(!silence(t,at,at+n))return false;
   k.dirty=true;repeak(t,at,now);
  }
  auto move=[&](uint32_t& x){if(x>=at&&x){const uint64_t y=uint64_t(x)+n;x=y>max_frames?max_frames:uint32_t(y);}};
  move(loop_in);move(loop_out);if(mark_start>at)move(mark_start);move(mark_end);
  settings_dirty=true;return true;
 }
 // Where the first sound is (any track), or song_length() when there is none.
 uint32_t first_sound(int16_t floor=16)const{
  uint32_t best=song_length();
  for(unsigned t=0;t<track_count;++t){
   const Track& k=track[t];
   for(uint32_t pg=0;pg*page_frames<k.length&&pg*page_frames<best;++pg){
    const int16_t* p=k.page[pg];if(!p)continue;
    for(uint32_t i=0;i<page_frames&&pg*page_frames+i<best;++i)if(p[i]>floor||p[i]<-floor){best=pg*page_frames+i;break;}
   }
  }
  return best;
 }
 // Take a track out of the song: the ones below move up one (sound, settings and effects), and the
 // last becomes a new empty track. Not undoable (Studio asks first when it has sound on it).
 bool remove_track(unsigned t){
  if(t>=tracks||tracks<=1){error="A song needs at least one track.";return false;}
  close_undo();drop_undo();notes_close();
  for(uint32_t p=0;p<max_pages;++p)if(track[t].page[p]){put_page(track[t].page[p]);track[t].page[p]=nullptr;}
  track[t].length=0;
  for(unsigned i=t;i+1<tracks;++i){swap_bytes(&track[i],&track[i+1],sizeof(Track));swap_bytes(&strip[i],&strip[i+1],sizeof(tfx::Strip));}
  // the last one shown is now the empty one: give it a new track's settings
  Track& k=track[tracks-1];
  for(auto& b:k.peak)b=0;for(auto& w:k.touched)w=0;
  k.length=0;k.fader=fader_unity;k.pan=0;k.mute=k.solo=k.arm=false;k.meter=0;k.input=0;
  k.name[0]=0;cat(k.name,sizeof k.name,"Track ");cat_num(k.name,sizeof k.name,tracks);
  strip[tracks-1].defaults();
  for(unsigned i=t;i<tracks;++i){track[i].dirty=true;strip[i].changed=true;strip[i].clear();}
  --tracks;settings_dirty=true;
  for(unsigned i=0;i<track_count;++i)undo_length[i]=track[i].length;
  return true;
 }
 static void swap_bytes(void* x,void* y,uint64_t n){
  uint8_t* a=static_cast<uint8_t*>(x);uint8_t* b=static_cast<uint8_t*>(y);
  for(uint64_t i=0;i<n;++i){const uint8_t c=a[i];a[i]=b[i];b[i]=c;}
 }

 // ---- undo ------------------------------------------------------------------------------------
 // Every change to audio happens between begin_edit and end_edit. The first time a page is
 // changed it is copied; the copy is changed and the original kept, so undo is one swap.
 void begin_edit(const char* label){
  close_undo();drop_undo();
  undo_open=true;undone=false;copy(undo_label,label,sizeof undo_label);
  for(unsigned t=0;t<track_count;++t)undo_length[t]=track[t].length;
  undo_marks[0]=loop_in;undo_marks[1]=loop_out;undo_marks[2]=mark_start;undo_marks[3]=mark_end;undo_loop=loop;undo_moves=false;
  ++edits;
 }
 void end_edit(){close_undo();}
 bool can_undo()const{return (undo_count||lengths_differ())&&!undone&&!undo_open;}
 bool can_redo()const{return (undo_count||lengths_differ())&&undone&&!undo_open;}
 bool lengths_differ()const{for(unsigned t=0;t<track_count;++t)if(undo_length[t]!=track[t].length)return true;return undo_moves;}
 void swap_undo(){
  if(undo_open)return;
  for(uint32_t i=0;i<undo_count;++i){
   UndoEntry& e=undo[i];Track& k=track[e.track];
   int16_t* keep=k.page[e.page];k.page[e.page]=e.other;e.other=keep;
   repeak_page(e.track,e.page);k.dirty=true;
  }
  for(unsigned t=0;t<track_count;++t){const uint32_t n=track[t].length;if(n!=undo_length[t]){track[t].length=undo_length[t];undo_length[t]=n;track[t].dirty=true;}}
  if(undo_moves){uint32_t* now[4]={&loop_in,&loop_out,&mark_start,&mark_end};
   for(int i=0;i<4;++i)if(*now[i]!=undo_marks[i]){const uint32_t x=*now[i];*now[i]=undo_marks[i];undo_marks[i]=x;settings_dirty=true;}
   if(loop!=undo_loop){const bool x=loop;loop=undo_loop;undo_loop=x;settings_dirty=true;}}
  if(undo_names_mask){
   for(unsigned t=0;t<track_count;++t)if(undo_names_mask&(uint32_t(1)<<t))
    swap_bytes(track[t].name,undo_names[t],sizeof track[t].name);
   const unsigned count=tracks;tracks=undo_tracks;undo_tracks=count;
   show_used();
   settings_dirty=true;
  }
  undone=!undone;++edits;
 }
 void close_undo(){
  if(!undo_open)return;
  for(uint32_t i=0;i<undo_count;++i){const UndoEntry& e=undo[i];track[e.track].touched[e.page>>6]&=~(1ull<<(e.page&63));}
  undo_open=false;
 }
 void drop_undo(){
  for(uint32_t i=0;i<undo_count;++i){put_page(undo[i].other);undo[i].other=nullptr;}
  undo_count=0;undo_names_mask=0;undone=false;undo_label[0]=0;
  for(unsigned t=0;t<track_count;++t)undo_length[t]=track[t].length;
  undo_moves=false;
 }
 // A page of track t that may be changed now (copied for undo first), or nullptr.
 int16_t* writable(unsigned t,uint32_t pg){
  if(t>=track_count||pg>=max_pages)return nullptr;
  Track& k=track[t];
  const bool seen=k.touched[pg>>6]&(1ull<<(pg&63));
  if(undo_open&&!seen){
   if(undo_count>=undo_capacity){error="The edit is too large to undo.";return nullptr;}
   int16_t* fresh=get_page();if(!fresh)return nullptr;
   const int16_t* old=k.page[pg];
   for(uint32_t i=0;i<page_frames;++i)fresh[i]=old?old[i]:0;
   undo[undo_count++]={uint8_t(t),pg,k.page[pg]};
   k.page[pg]=fresh;k.touched[pg>>6]|=1ull<<(pg&63);
  }else if(!k.page[pg]){
   int16_t* fresh=get_page();if(!fresh)return nullptr;
   for(uint32_t i=0;i<page_frames;++i)fresh[i]=0;
   k.page[pg]=fresh;
  }
  k.dirty=true;return k.page[pg];
 }
 // Make page pg of track t silent and free (keeping the original for undo).
 void drop_page(unsigned t,uint32_t pg){
  Track& k=track[t];
  if(k.touched[pg>>6]&(1ull<<(pg&63))){put_page(k.page[pg]);k.page[pg]=nullptr;}
  else if(k.page[pg]){
   if(undo_open){
    if(undo_count>=undo_capacity){error="The edit is too large to undo.";return;}
    undo[undo_count++]={uint8_t(t),pg,k.page[pg]};k.touched[pg>>6]|=1ull<<(pg&63);
   }else put_page(k.page[pg]);
   k.page[pg]=nullptr;
  }
  for(uint32_t i=0;i<peaks_per_page;++i)k.peak[pg*peaks_per_page+i]=0;
  k.dirty=true;
 }

 // ---- writing ---------------------------------------------------------------------------------
 bool put(unsigned t,uint32_t f,int16_t s){
  if(f>=max_frames)return false;
  int16_t* p=writable(t,f/page_frames);if(!p)return false;
  p[f%page_frames]=s;
  if(f>=track[t].length)track[t].length=f+1;
  return true;
 }
 void repeak_block(unsigned t,uint32_t block){
  Track& k=track[t];const uint32_t pg=block/peaks_per_page;
  const int16_t* p=k.page[pg];uint16_t top=0;
  if(p){const uint32_t first=(block%peaks_per_page)*peak_frames;for(uint32_t i=0;i<peak_frames;++i){const uint16_t m=mag(p[first+i]);if(m>top)top=m;}}
  k.peak[block]=uint8_t(top>>7);
 }
 void repeak_page(unsigned t,uint32_t pg){for(uint32_t i=0;i<peaks_per_page;++i)repeak_block(t,pg*peaks_per_page+i);}
 // Refresh the overview for frames a..b-1.
 void repeak(unsigned t,uint32_t a,uint32_t b){
  if(b>max_frames)b=max_frames;if(a>=b)return;
  for(uint32_t blk=a/peak_frames;blk<=(b-1)/peak_frames;++blk)repeak_block(t,blk);
 }
 // Loudest |sample| in frames a..b-1, from the overview when the span is wide.
 uint16_t level(unsigned t,uint32_t a,uint32_t b)const{
  const Track& k=track[t];if(b>k.length)b=k.length;if(a>=b)return 0;
  uint16_t top=0;
  if(b-a>=peak_frames){
   for(uint32_t blk=a/peak_frames;blk<=(b-1)/peak_frames;++blk){const uint16_t v=uint16_t(k.peak[blk])<<7;if(v>top)top=v;}
   return top;
  }
  for(uint32_t f=a;f<b;++f){const uint16_t m=mag(sample(t,f));if(m>top)top=m;}
  return top;
 }

 // ---- recording ---------------------------------------------------------------------------------
 // Interleaved stereo input; frame i lands at project frame at+i (frames before `from` and
 // past the end are dropped). 0.33.0: every armed track takes its own input: 1 and 2 mixed (the
 // mono sum, as before), In 1 alone (left) or In 2 alone (right).
 // 0.34.0: and frames from `to` on are dropped too (punch-in).
 void record(const int16_t* stereo,uint32_t frames,int64_t at,int64_t from,int64_t to=INT64_MAX){
  bool wrote[track_count]{};int64_t lo=-1,hi=-1;
  for(uint32_t i=0;i<frames;++i){
   int16_t in[3];in[0]=sat16((int32_t(stereo[2*i])+int32_t(stereo[2*i+1]))/2);in[1]=stereo[2*i];in[2]=stereo[2*i+1];
   for(int c=0;c<3;++c){const uint16_t m=mag(in[c]);if(m>meter_in[c])meter_in[c]=m;}
   if(meter_in[0]>meter_input)meter_input=meter_in[0];
   const int64_t f=at+int64_t(i);
   if(f<from||f>=to||f<0||f>=int64_t(max_frames))continue;
   for(unsigned t=0;t<track_count;++t)if(track[t].arm&&put(t,uint32_t(f),in[track[t].input<3?track[t].input:0]))wrote[t]=true;
   if(lo<0)lo=f;hi=f+1;
  }
  if(lo>=0)for(unsigned t=0;t<track_count;++t)if(wrote[t])repeak(t,uint32_t(lo),uint32_t(hi));
 }
 void meter_only(const int16_t* stereo,uint32_t frames){
  for(uint32_t i=0;i<frames;++i){
   const uint16_t m=mag(sat16((int32_t(stereo[2*i])+int32_t(stereo[2*i+1]))/2));if(m>meter_input)meter_input=m;
   if(m>meter_in[0])meter_in[0]=m;const uint16_t a=mag(stereo[2*i]),b=mag(stereo[2*i+1]);if(a>meter_in[1])meter_in[1]=a;if(b>meter_in[2])meter_in[2]=b;}
 }

 // ---- mixing ------------------------------------------------------------------------------------
 void lanes(Lane* out)const{
  bool solo=false;for(const auto& k:track)if(k.solo)solo=true;
  for(unsigned t=0;t<track_count;++t){
   const Track& k=track[t];Lane& l=out[t];
   l.on=(solo?k.solo:!k.mute)&&k.fader>0&&k.length>0;
   const int64_t g=fader_gain[clamp(k.fader,0,fader_top)];const int p=clamp(k.pan,-pan_range,pan_range);
   l.left=int32_t(g*pan_law[p+pan_range]>>15);l.right=int32_t(g*pan_law[pan_range-p]>>15);
   const tfx::Strip& x=strip[t];l.fx=l.on&&x.active();l.gain=int32_t(g);
   l.rev=l.on?x.val(tfx::T_REV):0;l.dly=l.on?x.val(tfx::T_DLY):0;
  }
 }
 // 0.29.9: the effects start clean (at play, Mix down and measuring).
 void fx_clear(){for(auto& x:strip)x.clear();bus.clear();}
 // Whether anything is sent to the reverb or the delay (and they are turned up).
 bool reverb_used()const{if(!bus.val(tfx::S_RLEVEL))return false;for(unsigned t=0;t<tracks&&t<track_count;++t)if(strip[t].v[tfx::T_REV]&&track[t].length)return true;return false;}
 bool delay_used()const{if(!bus.val(tfx::S_DLEVEL))return false;for(unsigned t=0;t<tracks&&t<track_count;++t)if(strip[t].v[tfx::T_DLY]&&track[t].length)return true;return false;}
 // How long the reverb and echoes ring on after the last note, so Mix down keeps them.
 uint32_t tail_frames()const{return reverb_used()||delay_used()?rate*4:0;}
 // The metronome at position pos (negative positions are the count-in).
 int32_t click_at(int64_t pos)const{
  const int64_t beat=beat_frames();
  int64_t index=pos/beat,in=pos%beat;if(in<0){in+=beat;--index;}
  constexpr int64_t length=rate*30/1000;
  if(in>=length)return 0;
  const bool accent=((index%4)+4)%4==0;
  const int64_t hz=accent?1760:880;
  const int32_t wave=sine256[(in*hz*256/rate)&255];
  return int32_t(int64_t(wave)*(length-in)/length*(accent?14000:9000)/32767);
 }
 // Fill `frames` stereo frames from position pos onward; pos moves on (and loops when asked).
 // With metronome, the click plays too; meters follow what is mixed. With mastering switched on
 // (and `master` allowed: not while recording) the mix goes through the chain before it is
 // rounded to 16 bits; the click is added after it. The loudness meter always listens.
 void mix(int16_t* out,uint32_t frames,int64_t& pos,bool metronome,bool looping,bool meters=true,bool mastering=true){
  Lane lane[track_count];lanes(lane);
  const int64_t mg=fader_gain[clamp(master,0,fader_top)];
  bool rev_on=false,dly_on=false;
  for(unsigned t=0;t<track_count;++t){if(lane[t].rev)rev_on=true;if(lane[t].dly)dly_on=true;}
  rev_on=rev_on&&bus.val(tfx::S_RLEVEL)>0;dly_on=dly_on&&bus.val(tfx::S_DLEVEL)>0;
  if(bus.changed||bus.d_beat!=beat_frames())bus.design(beat_frames());
  const bool do_loop=looping&&loop&&loop_out>loop_in;
  const bool chain=mastering&&mst.set.on;
  // 0.34.0: the drums, worked out a block at a time from the song position (a loop jump starts a new block)
  static int32_t dl[2048],dr[2048];int64_t dbase=0;uint32_t dn=0;
  const bool drums_on=drum.on;const int64_t dg=fader_gain[clamp(drum.level,0,fader_top)];const uint32_t bar=bar_frames();
  for(uint32_t i=0;i<frames;++i){
   int64_t l=0,r=0;int64_t rin=0,din=0;
   if(drums_on){
    if(!dn||pos<dbase||pos>=dbase+int64_t(dn)){
     dn=frames-i<2048?frames-i:2048;dbase=pos;
     for(uint32_t j=0;j<dn;++j)dl[j]=dr[j]=0;
     drums::render(drum,kit,bar,pos,dn,dl,dr);
    }
    const uint32_t di=uint32_t(pos-dbase);
    const int64_t a=int64_t(dl[di])*dg,b=int64_t(dr[di])*dg;l+=a;r+=b;
    if(meters){const int64_t m=(a<0?-a:a)>(b<0?-b:b)?(a<0?-a:a):(b<0?-b:b);const uint16_t q=mag(sat16(m>>16));if(q>drum_meter)drum_meter=q;}
   }
   if(pos>=0&&pos<int64_t(max_frames)){
    const uint32_t f=uint32_t(pos),pg=f/page_frames,at=f%page_frames;
    for(unsigned t=0;t<track_count;++t){
     if(!lane[t].on)continue;const Track& k=track[t];
     if(k.arm&&pos>=quiet_from&&pos<quiet_to)continue;      // 0.34.1: being recorded over
     if(f>=k.length||!k.page[pg])continue;
     int32_t s=k.page[pg][at];
     int64_t sl,sr;
     if(lane[t].fx||lane[t].rev||lane[t].dly){              // 0.29.9: through the track's effects (Q8)
      const int32_t x=lane[t].fx?strip[t].process(s<<8):s<<8;
      sl=int64_t(x)*lane[t].left>>8;sr=int64_t(x)*lane[t].right>>8;
      const int64_t post=int64_t(x)*lane[t].gain>>16;
      rin+=post*lane[t].rev/100;din+=post*lane[t].dly/100;
     }else{sl=s*int64_t(lane[t].left);sr=s*int64_t(lane[t].right);}
     l+=sl;r+=sr;
     if(meters){const int64_t al=sl<0?-sl:sl,ar=sr<0?-sr:sr;const uint16_t m=mag(sat16((al>ar?al:ar)>>16));if(m>track[t].meter)track[t].meter=m;}
    }
   }
   if(rev_on||dly_on){                               // 0.29.9: the shared reverb and delay, back into the mix
    int64_t bl=0,br=0;bus.process(mfx::clip(rin),mfx::clip(din),bl,br,rev_on,dly_on);
    l+=bl<<8;r+=br<<8;
   }
   int32_t wl=0,wr=0;                               // 0.35.0: the same frame at 24 bits, for Mix down to 24 or 32 bits
   if(l||r){
    if(chain||wide){l=(l>>8)*mg>>16;r=(r>>8)*mg>>16;}    // 8 more bits for the chain
    else{l=(l>>16)*mg>>16;r=(r>>16)*mg>>16;}
   }
   if(chain){
    int32_t ql=mfx::clip(l),qr=mfx::clip(r);mst.process(ql,qr);mst.measure(ql,qr);
    wl=ql;wr=qr;
    l=mst.out16(ql);r=mst.out16(qr);
   }else if(wide){wl=mfx::clip(l);wr=mfx::clip(r);l=(wl+128)>>8;r=(wr+128)>>8;}
   else if(meters)mst.measure(mfx::clip(l<<8),mfx::clip(r<<8));
   if(metronome){const int32_t c=click_at(pos);l+=c;r+=c;}
   const int16_t ol=sat16(l),orr=sat16(r);
   out[2*i]=ol;out[2*i+1]=orr;
   if(wide){wide[2*i]=wl;wide[2*i+1]=wr;}
   if(spec.on&&meters)spec.feed(ol-(metronome?click_at(pos):0),orr-(metronome?click_at(pos):0));   // 0.32.0: the analyzer hears the song, not the click
   if(meters){if(mag(ol)>meter_left)meter_left=mag(ol);if(mag(orr)>meter_right)meter_right=mag(orr);}
   ++pos;
   if(do_loop&&pos>=int64_t(loop_out))pos=loop_in;
  }
 }

 // ---- editing a range of one track --------------------------------------------------------------
 // Each returns false (with error set) when it could not be done; the edit is then still undoable.
 bool silence(unsigned t,uint32_t a,uint32_t b){
  if(t>=track_count)return false;if(b>track[t].length)b=track[t].length;if(a>=b)return true;
  uint32_t f=a;
  while(f<b){
   const uint32_t pg=f/page_frames,start=pg*page_frames,end=start+page_frames;
   if(f==start&&end<=b){drop_page(t,pg);f=end;continue;}       // whole pages are simply freed
   const uint32_t stop=end<b?end:b;
   if(track[t].page[pg]){int16_t* p=writable(t,pg);if(!p)return false;for(uint32_t i=f;i<stop;++i)p[i-start]=0;}
   f=stop;
  }
  repeak(t,a,b);trim(t);return true;
 }
 // Fade in (rising) or out over a..b-1.
 bool fade(unsigned t,uint32_t a,uint32_t b,bool rising){
  if(t>=track_count)return false;if(b>track[t].length)b=track[t].length;if(a>=b)return true;
  const int64_t n=b-a;
  for(uint32_t f=a;f<b;++f){
   const int16_t s=sample(t,f);if(!s)continue;
   const int64_t k=rising?int64_t(f-a):int64_t(b-1-f);
   if(!put(t,f,int16_t(int64_t(s)*k/n)))return false;
  }
  repeak(t,a,b);return true;
 }
 // Scale a..b-1 so its loudest sample reaches -1 dB.
 bool normalize(unsigned t,uint32_t a,uint32_t b){
  if(t>=track_count)return false;if(b>track[t].length)b=track[t].length;if(a>=b)return true;
  uint16_t top=0;for(uint32_t f=a;f<b;++f){const uint16_t m=mag(sample(t,f));if(m>top)top=m;}
  if(!top){error="That part is silent.";return false;}
  const int64_t scale=int64_t(29204)*65536/top;
  for(uint32_t f=a;f<b;++f){const int16_t s=sample(t,f);if(s&&!put(t,f,sat16(int64_t(s)*scale>>16)))return false;}
  repeak(t,a,b);return true;
 }
 // Copy a..b-1 of track t to the clipboard (no undo needed: the track is unchanged).
 bool copy_range(unsigned t,uint32_t a,uint32_t b){
  if(t>=track_count)return false;if(b>track[t].length)b=track[t].length;
  if(a>=b){error="Nothing selected to copy.";return false;}
  clear_clip();
  const uint32_t n=b-a;
  for(uint32_t i=0;i<n;++i){
   const int16_t s=sample(t,a+i);const uint32_t pg=i/page_frames;
   if(!clip[pg]){if(!s)continue;clip[pg]=get_page();if(!clip[pg]){clear_clip();return false;}for(uint32_t k=0;k<page_frames;++k)clip[pg][k]=0;}
   clip[pg][i%page_frames]=s;
  }
  clip_length=n;return true;
 }
 // Write the clipboard over track t from frame at onward.
 bool paste(unsigned t,uint32_t at){
  if(t>=track_count)return false;if(!clip_length){error="The clipboard is empty.";return false;}
  uint32_t n=clip_length;if(at>=max_frames)return false;if(at+n>max_frames)n=max_frames-at;
  for(uint32_t i=0;i<n;++i){
   const int16_t* p=clip[i/page_frames];const int16_t s=p?p[i%page_frames]:0;
   if(!s&&at+i>=track[t].length&&i+1<n)continue;            // silence past the end costs nothing
   if(!put(t,at+i,s))return false;
  }
  repeak(t,at,at+n);return true;
 }
 bool clear_track(unsigned t){
  if(t>=track_count)return false;
  for(uint32_t pg=0;pg<max_pages;++pg)if(track[t].page[pg])drop_page(t,pg);
  track[t].length=0;track[t].dirty=true;return true;
 }
 void clear_clip(){for(auto& p:clip)if(p){put_page(p);p=nullptr;}clip_length=0;}
 // ---- 0.33.0: the note editor's session ----------------------------------------------------------------
 int16_t ns_sample(uint32_t f)const{if(f>=ns.length)return 0;const int16_t* p=ns.page[f/page_frames];return p?p[f%page_frames]:0;}
 void notes_close(){for(auto& p:ns.page)if(p){put_page(p);p=nullptr;}ns.open=false;ns.length=0;ned.hops=0;}
 // Still good for track t? (Nothing has changed its sound since the editor last looked.)
 bool notes_current(unsigned t)const{return ns.open&&ns.track==t&&ns.edits==edits&&ns.length==track[t].length;}
 // Copy track t's sound and listen to it.
 bool notes_listen(unsigned t){
  notes_close();
  if(t>=track_count||!track[t].length){error="There is nothing recorded on this track.";return false;}
  const Track& k=track[t];
  for(uint32_t pg=0;pg*page_frames<k.length;++pg){
   if(!k.page[pg])continue;
   int16_t* p=get_page();if(!p){notes_close();error="There is not enough memory to edit this track's notes.";return false;}
   for(uint32_t i=0;i<page_frames;++i)p[i]=k.page[pg][i];
   ns.page[pg]=p;
  }
  ns.length=k.length;ns.track=t;ns.open=true;ns.edits=edits;
  ned.listen([&](uint32_t f){return ns_sample(f);},ns.length);
  return true;
 }
 // Tune frames a..b of the session's track with the song's settings. Call inside an edit. Long
 // stretches are sung 8 s at a time, cut where the voice is quiet if it can be, and overlapped and
 // blended where it cannot.
 bool tune_apply(uint32_t a,uint32_t b){
  if(!ns.open)return false;
  if(b>ns.length)b=ns.length;
  if(b<=a)return true;
  ned.make_tune(tune_key,tune_scale,tune_speed,tune_strength,a/pitch::hop,(b+pitch::hop-1)/pitch::hop);
  static int16_t part[pitch::max_note_frames+48000];
  static int16_t tail[480];uint32_t tail_n=0;      // the end of the last piece, to blend into the next
  const unsigned t=ns.track;const uint32_t X=480,most=pitch::max_note_frames;
  auto get=[&](uint32_t f){return ns_sample(f);};
  uint32_t ca=a;
  while(ca<b){
   uint32_t cb=b;
   if(b-ca>most){
    cb=ca+most;
    // a quiet place in the last 4 s of the piece: three readings with no pitch and no pull
    for(uint32_t h=cb/pitch::hop;h>(ca+most/2)/pitch::hop;--h)
     if(!ned.cents[h]&&!ned.cents[h-1]&&!ned.cents[h-2]&&!ned.tune[h]){cb=h*pitch::hop;break;}
   }
   const bool last=cb>=b;const uint32_t end=last?cb:(cb+X<ns.length?cb+X:ns.length);
   if(!ned.render(get,ns.length,ca,end,part,ca==a,last))return false;
   for(uint32_t f=ca;f<cb;++f){
    int32_t v=part[f-ca];
    if(f-ca<tail_n){const int32_t i=int32_t(f-ca);v=(v*i+int32_t(tail[f-ca])*(int32_t(tail_n)-i))/int32_t(tail_n);}
    if((v||f<track[t].length)&&v!=sample(t,f)&&!put(t,f,int16_t(v)))return false;
   }
   tail_n=0;if(!last){tail_n=end-cb;for(uint32_t i=0;i<tail_n;++i)tail[i]=part[cb-ca+i];}
   ca=cb;
  }
  repeak(t,a,b);track[t].dirty=true;
  return true;
 }
 // ---- 0.33.0: whole tracks ---------------------------------------------------------------------------
 void clear_track_clip(){for(auto& p:tclip.page)if(p){put_page(p);p=nullptr;}tclip.full=false;tclip.length=0;}
 bool copy_track(unsigned t){
  if(t>=track_count)return false;
  clear_track_clip();
  const Track& k=track[t];
  for(uint32_t pg=0;pg*page_frames<k.length;++pg){
   if(!k.page[pg])continue;
   int16_t* p=get_page();if(!p){clear_track_clip();error="There is not enough memory to copy that track.";return false;}
   for(uint32_t i=0;i<page_frames;++i)p[i]=k.page[pg][i];
   tclip.page[pg]=p;
  }
  tclip.length=k.length;tclip.fader=k.fader;tclip.pan=k.pan;
  tclip.name[0]=0;cat(tclip.name,sizeof tclip.name,k.name);
  tclip.fx=strip[t];tclip.full=true;
  return true;
 }
 // Over track t: its sound (undoable) and its name, volume, pan and effects.
 bool paste_track(unsigned t){
  if(t>=track_count)return false;
  if(!tclip.full){error="Copy a track first (right-click its name).";return false;}
  Track& k=track[t];
  if(!silence(t,0,k.length))return false;
  for(uint32_t pg=0;pg*page_frames<tclip.length;++pg){
   if(!tclip.page[pg])continue;
   int16_t* d=writable(t,pg);if(!d)return false;
   for(uint32_t i=0;i<page_frames;++i)d[i]=tclip.page[pg][i];
  }
  const uint32_t old=k.length;k.length=tclip.length;
  repeak(t,0,old>k.length?old:k.length);k.dirty=true;
  k.fader=tclip.fader;k.pan=tclip.pan;k.name[0]=0;cat(k.name,sizeof k.name,tclip.name);
  strip[t]=tclip.fx;strip[t].changed=true;strip[t].clear();
  if(t>=tracks)tracks=t+1;
  settings_dirty=true;return true;
 }
 // Forget silent pages at the end of a track so its length shrinks.
 void trim(unsigned t){
  Track& k=track[t];
  while(k.length){
   const uint32_t pg=(k.length-1)/page_frames;const int16_t* p=k.page[pg];
   if(!p){k.length=pg*page_frames;continue;}
   uint32_t last=(k.length-1)%page_frames+1;while(last&&!p[last-1])--last;
   k.length=pg*page_frames+last;
   if(last)break;
  }
 }

 // ---- project file (SONG.MST) -------------------------------------------------------------------
 unsigned save_text(char* out,unsigned cap)const{
  out[0]=0;
  auto line=[&](const char* key,int64_t v){cat(out,cap,key);cat(out,cap,"=");cat_num(out,cap,v);cat(out,cap,"\n");};
  cat(out,cap,"MOKI STUDIO 1\n");
  cat(out,cap,"NAME=");cat(out,cap,name);cat(out,cap,"\n");
  line("BPM",bpm);line("MASTER",master);line("CLICK",click);line("COUNTIN",count_in);
  line("LOOP",loop);line("LOOPIN",loop_in);line("LOOPOUT",loop_out);line("LATENCY",latency_ms);line("MIXBITS",mix_bits);
  {const mfx::Settings& m=mst.set;                     // 0.29.1: mastering
   cat(out,cap,"MASTERING=");cat_num(out,cap,m.on);cat(out,cap,",");cat_num(out,cap,m.eq_on);cat(out,cap,",");cat_num(out,cap,m.comp_on);cat(out,cap,",");
   cat_num(out,cap,m.lim_on);cat(out,cap,",");cat_num(out,cap,m.dither);cat(out,cap,",");cat_num(out,cap,m.solo);cat(out,cap,",");cat_num(out,cap,m.target);cat(out,cap,"\n");
   cat(out,cap,"MASTERSET=");for(int p=0;p<mfx::P_COUNT;++p){if(p)cat(out,cap,",");cat_num(out,cap,m.v[p]);}cat(out,cap,"\n");}
  line("TRACKS",tracks);                              // 0.29.7
  if(tune_key||tune_scale||tune_speed!=50||tune_strength!=100){cat(out,cap,"TUNE=");cat_num(out,cap,tune_key);cat(out,cap,",");cat_num(out,cap,tune_scale);cat(out,cap,",");cat_num(out,cap,tune_speed);cat(out,cap,",");cat_num(out,cap,tune_strength);cat(out,cap,"\n");}   // 0.33.2
  if(mark_start)line("START",int64_t(mark_start));if(mark_end)line("END",int64_t(mark_end));   // 0.32.0
  if(drum.kit) {cat(out,cap,"DRUMKIT=");cat_num(out,cap,drum.kit);cat(out,cap,"\n");}
  if(drum.on||drum.style||!drum.same_as_style()||drum.level!=fader_unity){   // 0.34.0: the drums
   const drums::Part& d=drum;cat(out,cap,"DRUMS=");
   const int64_t f[10]={d.on,d.style,d.level,d.swing,d.human,d.fill_every,d.ending,d.first,d.last,0};
   for(int j=0;j<9;++j){if(j)cat(out,cap,",");cat_num(out,cap,f[j]);}cat(out,cap,"\n");
   if(!d.same_as_style())for(int k=0;k<drums::kinds;++k){
    cat(out,cap,k==0?"DRUMBEAT=":k==1?"DRUMFILL=":"DRUMEND=");
    char row[drums::voices*drums::steps+1];int n=0;for(int v=0;v<drums::voices;++v)for(int s=0;s<drums::steps;++s)row[n++]=char('0'+d.grid[k][v][s]);row[n]=0;
    cat(out,cap,row);cat(out,cap,"\n");
   }
  }
  {bool any=false;for(unsigned t=0;t<tracks&&t<track_count;++t)if(track[t].input)any=true;      // 0.33.0: each track's input
   if(any){cat(out,cap,"INPUTS=");for(unsigned t=0;t<tracks&&t<track_count;++t){if(t)cat(out,cap,",");cat_num(out,cap,track[t].input);}cat(out,cap,"\n");}}
  // 0.29.9: the shared reverb and delay, then each track's effects (only those changed from new)
  cat(out,cap,"FXBUS=");for(int p=0;p<tfx::S_COUNT;++p){if(p)cat(out,cap,",");cat_num(out,cap,bus.v[p]);}cat(out,cap,"\n");
  for(unsigned t=0;t<tracks&&t<track_count;++t){
   const tfx::Strip& x=strip[t];bool plain=!x.gate_on&&!x.eq_on&&!x.comp_on;
   for(int p=0;p<tfx::T_COUNT&&plain;++p)if(x.v[p]!=tfx::tinfo(p).def)plain=false;
   if(plain)continue;
   cat(out,cap,"FX");cat_num(out,cap,t+1);cat(out,cap,"=");cat_num(out,cap,x.gate_on);cat(out,cap,",");cat_num(out,cap,x.eq_on);cat(out,cap,",");cat_num(out,cap,x.comp_on);
   for(int p=0;p<tfx::T_COUNT;++p){cat(out,cap,",");cat_num(out,cap,x.v[p]);}
   cat(out,cap,"\n");
  }
  for(unsigned t=0;t<tracks&&t<track_count;++t){
   const Track& k=track[t];
   cat(out,cap,"T");cat_num(out,cap,t+1);cat(out,cap,"=");
   cat_num(out,cap,k.fader);cat(out,cap,",");cat_num(out,cap,k.pan);cat(out,cap,",");
   cat_num(out,cap,k.mute);cat(out,cap,",");cat_num(out,cap,k.solo);cat(out,cap,",");cat_num(out,cap,k.arm);cat(out,cap,",");
   cat(out,cap,k.name);cat(out,cap,"\n");
  }
  return len(out);
 }
 static bool number(const char*& p,int64_t& v){
  bool neg=false;if(*p=='-'){neg=true;++p;}
  if(*p<'0'||*p>'9')return false;
  v=0;while(*p>='0'&&*p<='9'){v=v*10+(*p-'0');if(v>1000000000)return false;++p;}
  if(neg)v=-v;return true;
 }
 // Reads the settings back; audio comes from the WAV files. Unknown lines are ignored.
 bool load_text(const char* text,unsigned n){
  if(n<13||!starts(text,"MOKI STUDIO 1")){error="That is not a Moki Studio song.";return false;}
  char line[160];unsigned i=0;
  while(i<n){
   unsigned k=0;while(i<n&&text[i]!='\n'){if(text[i]!='\r'&&k+1<sizeof line)line[k++]=text[i];++i;}line[k]=0;++i;
   char* eq=line;while(*eq&&*eq!='=')++eq;if(!*eq)continue;*eq=0;const char* v=eq+1;
   int64_t x=0;const char* p=v;
   if(starts(line,"NAME")&&!line[4]){copy(name,v,sizeof name);continue;}
   unsigned tn=0;                                      // T1 ... T32 (0.29.7: two digits)
   if(line[0]=='T'&&line[1]>='1'&&line[1]<='9'){tn=unsigned(line[1]-'0');if(line[2]>='0'&&line[2]<='9'&&!line[3])tn=tn*10+unsigned(line[2]-'0');else if(line[2])tn=0;}
   if(tn>=1&&tn<=track_count){
    Track& t=track[tn-1];if(tn>tracks)tracks=tn;int64_t f[5];bool ok=true;
    for(int j=0;j<5&&ok;++j){ok=number(p,f[j])&&*p==',';if(ok)++p;}
    if(!ok)continue;
    t.fader=clamp(int(f[0]),0,fader_top);t.pan=clamp(int(f[1]),-pan_range,pan_range);
    t.mute=f[2]!=0;t.solo=f[3]!=0;t.arm=f[4]!=0;copy(t.name,p,sizeof t.name);
    continue;
   }
   if(starts(line,"TUNE")&&!line[4]){                  // 0.33.2: auto-tune's key, scale, speed, strength
    int64_t f[4];int k=0;while(k<4&&number(p,f[k])){++k;if(*p==',')++p;else break;}
    if(k==4){tune_key=clamp(int(f[0]),0,11);tune_scale=clamp(int(f[1]),0,2);tune_speed=clamp(int(f[2]),0,100);tune_strength=clamp(int(f[3]),0,100);}
    continue;
   }
   if(starts(line,"DRUMKIT")&&!line[7]){              // 0.34.2: shared installed sample bank
    if(number(p,x))drum.kit=clamp(int(x),0,2);continue;
   }
   if(starts(line,"DRUMS")&&!line[5]){                 // 0.34.0: on, style, level, swing, human, fill every, ending, first, last
    int64_t f[9];int k=0;while(k<9&&number(p,f[k])){++k;if(*p==',')++p;else break;}
    if(k==9){drums::Part& d=drum;d.load_style(clamp(int(f[1]),0,drums::style_count-1));d.on=f[0]!=0;d.level=clamp(int(f[2]),0,fader_top);
     d.swing=clamp(int(f[3]),0,100);d.human=f[4]!=0;d.fill_every=clamp(int(f[5]),0,16);d.ending=f[6]!=0;d.first=clamp(int(f[7]),1,9999);d.last=clamp(int(f[8]),0,9999);
     if(d.last&&d.last<d.first)d.last=d.first;}
    continue;
   }
   {const int dk=starts(line,"DRUMBEAT")&&!line[8]?0:starts(line,"DRUMFILL")&&!line[8]?1:starts(line,"DRUMEND")&&!line[7]?2:-1;
    if(dk>=0){unsigned c=0;while(v[c]>='0'&&v[c]<='3'&&c<unsigned(drums::voices*drums::steps))++c;
     if(c==unsigned(drums::voices*drums::steps)){for(int q=0;q<drums::voices;++q)for(int s=0;s<drums::steps;++s)drum.grid[dk][q][s]=uint8_t(v[q*drums::steps+s]-'0');drum.edited=true;}
     continue;}}
   if(starts(line,"INPUTS")&&!line[6]){               // 0.33.0
    for(unsigned t=0;t<track_count;++t){int64_t x=0;if(!number(p,x))break;track[t].input=uint8_t(clamp(int(x),0,2));if(*p==',')++p;else break;}
    continue;
   }
   if(line[0]=='F'&&line[1]=='X'){                    // 0.29.9: FXBUS= and FX1= ... FX32=
    const bool shared=starts(line,"FXBUS")&&!line[5];
    unsigned n=0;const char* q=line+2;while(*q>='0'&&*q<='9'&&n<1000)n=n*10+unsigned(*q++-'0');
    if(!shared&&(*q||n<1||n>track_count))continue;
    const int want=shared?tfx::S_COUNT:3+tfx::T_COUNT;
    int64_t f[3+tfx::T_COUNT];int k=0;while(k<want&&number(p,f[k])){++k;if(*p==',')++p;else break;}
    if(k!=want)continue;
    if(shared){for(int i=0;i<k;++i)bus.v[i]=uint8_t(clamp(int(f[i]),0,tfx::sinfo(i).count-1));bus.changed=true;}
    else{tfx::Strip& x=strip[n-1];x.gate_on=f[0]!=0;x.eq_on=f[1]!=0;x.comp_on=f[2]!=0;
     for(int i=0;i<tfx::T_COUNT;++i)x.v[i]=uint8_t(clamp(int(f[3+i]),0,tfx::tinfo(i).count-1));x.changed=true;if(n>tracks)tracks=n;}
    continue;
   }
   if(starts(line,"MASTERING")&&!line[9]){
    int64_t f[7];int k=0;while(k<7&&number(p,f[k])){++k;if(*p==',')++p;else break;}
    if(k==7){mfx::Settings& m=mst.set;m.on=f[0]!=0;m.eq_on=f[1]!=0;m.comp_on=f[2]!=0;m.lim_on=f[3]!=0;m.dither=f[4]!=0;
     m.solo=int8_t(clamp(int(f[5]),-1,mfx::comp_bands-1));m.target=uint8_t(clamp(int(f[6]),0,6));mst.changed=true;}
    continue;
   }
   if(starts(line,"MASTERSET")&&!line[9]){
    uint8_t got[mfx::P_COUNT];int k=0;int64_t y;
    while(k<mfx::P_COUNT&&number(p,y)){got[k]=uint8_t(clamp(int(y),0,mfx::info(k).count-1));++k;if(*p==',')++p;else break;}
    if(k==mfx::P_COUNT){for(int i=0;i<k;++i)mst.set.v[i]=got[i];mst.changed=true;}
    continue;
   }
   if(!number(p,x))continue;
   if(starts(line,"BPM")&&!line[3])bpm=clamp(int(x),min_bpm,max_bpm);
   else if(starts(line,"MASTER")&&!line[6])master=clamp(int(x),0,fader_top);
   else if(starts(line,"CLICK")&&!line[5])click=x!=0;
   else if(starts(line,"COUNTIN")&&!line[7])count_in=x!=0;
   else if(starts(line,"LOOPIN")&&!line[6])loop_in=uint32_t(clamp(int(x),0,int(max_frames)));
   else if(starts(line,"LOOPOUT")&&!line[7])loop_out=uint32_t(clamp(int(x),0,int(max_frames)));
   else if(starts(line,"LOOP")&&!line[4])loop=x!=0;
   else if(starts(line,"LATENCY")&&!line[7])latency_ms=clamp(int(x),-500,500);
   else if(starts(line,"MIXBITS")&&!line[7])mix_bits=(x==24||x==32)?int(x):16;
   else if(starts(line,"TRACKS")&&!line[6])tracks=unsigned(clamp(int(x),1,int(track_count)));   // 0.32.0: fewer than 8 too
   else if(starts(line,"START")&&!line[5])mark_start=uint32_t(clamp(int(x),0,int(max_frames)));
   else if(starts(line,"END")&&!line[3])mark_end=uint32_t(clamp(int(x),0,int(max_frames)));
  }
  return true;
 }

 // ---- WAV out -----------------------------------------------------------------------------------
 static void put16(uint8_t* p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
 static void put32(uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
 static void wav_header(uint8_t* h,uint16_t channels,uint32_t data_bytes,uint16_t bits=16){
  const uint16_t width=uint16_t(bits/8);
  h[0]='R';h[1]='I';h[2]='F';h[3]='F';put32(h+4,36+data_bytes);h[8]='W';h[9]='A';h[10]='V';h[11]='E';
  h[12]='f';h[13]='m';h[14]='t';h[15]=' ';put32(h+16,16);put16(h+20,1);put16(h+22,channels);
  put32(h+24,rate);put32(h+28,rate*width*channels);put16(h+32,uint16_t(width*channels));put16(h+34,bits);
  h[36]='d';h[37]='a';h[38]='t';h[39]='a';put32(h+40,data_bytes);
 }
 uint64_t track_wav_size(unsigned t)const{return 44+uint64_t(track[t].length)*2;}
 void track_wav(unsigned t,uint8_t* out)const{
  const uint32_t n=track[t].length;wav_header(out,1,n*2);
  for(uint32_t f=0;f<n;++f)put16(out+44+2*f,uint16_t(sample(t,f)));
 }
 // bits: 16 (the default), 24 or 32 (0.35.0)
 static unsigned wav_bits(int bits){return bits==24||bits==32?unsigned(bits):16u;}
 uint64_t mix_wav_size(uint32_t frames,int bits=16)const{return 44+uint64_t(frames)*2*(wav_bits(bits)/8);}
 // The whole song mixed to stereo (no metronome, no loop), as a WAV file. Mastered when
 // mastering is on: the limiter's lookahead delay is taken off the front, so the file starts
 // exactly where the song does, and the loudness meter ends up measuring the whole file.
 // 0.29.5: progress(done,frames) every few seconds of song, so the screen can say how far it is.
 void mix_wav(uint8_t* out,uint32_t frames,void(*progress)(uint32_t,uint32_t)=nullptr,int bits_wanted=16){
  const unsigned bits=wav_bits(bits_wanted),width=bits/8;
  wav_header(out,2,frames*2*width,uint16_t(bits));uint32_t next=1u<<18;
  int16_t block[2*256];int32_t fine[2*256];int64_t pos=mix_start();uint32_t done=0;   // 0.32.0: from the start marker
  wide=bits>16?fine:nullptr;                                     // 0.35.0: 24 and 32 bits are written from the full-precision samples
  uint32_t skip=0;
  fx_clear();
  if(mst.set.on){mst.reset();mst.reset_meters();skip=mfx::Mastering::latency();}
  while(done<frames){
   uint32_t n=frames-done<256?frames-done:256;
   if(skip){n=skip<256?skip:256;mix(block,n,pos,false,false,false);skip-=n;continue;}
   mix(block,n,pos,false,false,false);
   if(bits==16){for(uint32_t i=0;i<2*n;++i)put16(out+44+4*done+2*i,uint16_t(block[i]));}
   else{
    for(uint32_t i=0;i<2*n;++i){
     int32_t v=fine[i];if(v>8388607)v=8388607;if(v<-8388608)v=-8388608;     // 24 bits: 16-bit full scale is 32767 * 256
     uint8_t* q=out+44+uint64_t(width)*2*done+uint64_t(width)*i;
     if(bits==24){q[0]=uint8_t(v);q[1]=uint8_t(v>>8);q[2]=uint8_t(v>>16);}
     else{const uint32_t u=uint32_t(v)<<8;q[0]=uint8_t(u);q[1]=uint8_t(u>>8);q[2]=uint8_t(u>>16);q[3]=uint8_t(u>>24);}
    }
   }
   done+=n;
   if(progress&&done>=next&&done<frames){progress(done,frames);next=done+(1u<<18);}
  }
  wide=nullptr;
 }
 // ---- mastering helpers -------------------------------------------------------------------------
 // Play the whole song through the chain without a sound card, to measure it. Returns the
 // integrated loudness in tenths of LUFS (-1000 when silent); the meters keep the result.
 int32_t measure_song(){
  const uint32_t frames=mix_frames()+tail_frames();
  mst.reset();mst.reset_meters();fx_clear();
  int16_t block[2*256];int64_t pos=mix_start();uint32_t done=0;const uint32_t total=frames+mfx::Mastering::latency();
  while(done<total){const uint32_t n=total-done<256?total-done:256;mix(block,n,pos,false,false,true,true);done+=n;}
  return mst.loud.integrated();
 }
 // One step towards a loudness target (tenths of LUFS), after a measurement: moves the
 // limiter's gain (0 to +24 dB, then the input gain below 0 dB). False when nothing more can move.
 bool match_step(int32_t target,int32_t measured){
  if(measured<=-1000)return false;
  int delta=target-measured;if(delta>-2&&delta<2)return false;
  auto& v=mst.set.v;
  const int gain=mfx::value(mfx::P_LGAIN,v[mfx::P_LGAIN])+(v[mfx::P_INPUT]<24?mfx::value(mfx::P_INPUT,v[mfx::P_INPUT]):0);
  int want=gain+delta;
  if(want>240)want=240;
  if(want<-120)want=-120;
  if(want==gain)return false;
  if(want>=0){v[mfx::P_LGAIN]=uint8_t(want);if(v[mfx::P_INPUT]<24)v[mfx::P_INPUT]=24;}
  else{v[mfx::P_LGAIN]=0;v[mfx::P_INPUT]=uint8_t(mfx::index_of(mfx::P_INPUT,want));}
  mst.set.lim_on=true;mst.changed=true;settings_dirty=true;
  return true;
 }
};

// ---- WAV in, streamed -----------------------------------------------------------------------------
// Takes a WAV file in pieces of any size (so it can read straight off either drive) and gives
// mono 16-bit samples at 48 kHz: PCM 8, 16, 24 or 32 bit, or 32-bit float, any channel count
// up to 8 (mixed to mono), any sample rate (converted with linear interpolation).
struct WavReader {
 enum State:uint8_t{Header,ChunkHead,Fmt,Skip,Data,Done,Bad};
 State state=Header;uint8_t buf[48]{};unsigned have=0,want=12;
 uint32_t chunk_left=0;bool pad=false;
 uint16_t format=0,channels=0,bits=0;uint32_t in_rate=0;bool fmt_ok=false;
 uint32_t data_left=0;uint8_t frame[32]{};unsigned frame_have=0,frame_bytes=0;
 uint64_t inputs=0,step=0,t=0;int32_t prev=0;
 int pick=-1;               // 0.29.1: one channel only (0 left, 1 right; past the last: the last), or -1 for all mixed
 const char* error=nullptr;
 static uint32_t get32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
 static uint16_t get16(const uint8_t* p){return uint16_t(p[0]|p[1]<<8);}
 bool fail(const char* e){error=e;state=Bad;return false;}
 // 32-bit IEEE float (as bits) to a 16-bit sample, without the FPU.
 static int32_t float16(uint32_t b){
  const bool neg=b>>31;const int e=int((b>>23)&255);
  if(e==255)return neg?-32768:32767;if(e<100)return 0;
  const uint64_t m=(b&0x7fffff)|0x800000;const int shift=150-e;
  int64_t v=shift<=0?65536:shift>=63?0:int64_t((m*32767)>>shift);
  if(v>32767)v=32767;return int32_t(neg?-v:v);
 }
 int32_t decode(const uint8_t* p)const{
  const bool fl=format==3;
  if(bits==8)return (int32_t(p[0])-128)<<8;
  if(bits==16)return int16_t(get16(p));
  if(bits==24)return int16_t(uint16_t(p[1]|p[2]<<8));
  if(bits==32)return fl?float16(get32(p)):int16_t(uint16_t(p[2]|p[3]<<8));
  return 0;
 }
 template<class Out> bool sample(int32_t x,Out& out){
  if(!inputs){prev=x;}
  const uint64_t n=inputs++;
  // emit every output position up to this input sample
  while(t<=(n<<32)){
   int32_t y=x;
   if(n){const int64_t f=int64_t((t-((n-1)<<32))>>16);y=prev+int32_t((int64_t(x-prev)*f)>>16);}
   if(!out(sat16(y))){state=Done;return false;}
   t+=step;
  }
  prev=x;return true;
 }
 template<class Out> bool feed(const uint8_t* p,size_t n,Out out){
  size_t i=0;
  while(i<n){
   switch(state){
   case Done:case Bad:return state==Done;
   case Header:case ChunkHead:case Fmt:{
    while(have<want&&i<n)buf[have++]=p[i++];
    if(have<want)return true;
    if(state==Header){
     if(get32(buf)!=0x46464952u||get32(buf+8)!=0x45564157u)return fail("That is not a WAV file.");
     state=ChunkHead;have=0;want=8;break;
    }
    if(state==ChunkHead){
     const uint32_t id=get32(buf),size=get32(buf+4);have=0;
     if(id==0x20746d66u){if(size<16)return fail("The WAV file's format is damaged.");state=Fmt;want=size<40?size:40;chunk_left=size-want;pad=size&1;break;}
     if(id==0x61746164u){
      if(!fmt_ok)return fail("The WAV file has no format.");
      state=Data;data_left=size;pad=false;frame_have=0;break;
     }
     state=Skip;chunk_left=size;pad=size&1;break;
    }
    // fmt
    format=get16(buf);channels=get16(buf+2);in_rate=get32(buf+4);bits=get16(buf+14);
    if(format==0xfffe&&want>=26)format=get16(buf+24);             // WAVE_FORMAT_EXTENSIBLE
    if(format!=1&&format!=3)return fail("Only PCM and float WAV files can be read.");
    if(format==3&&bits!=32)return fail("Only 32-bit float WAV files can be read.");
    if(format==1&&bits!=8&&bits!=16&&bits!=24&&bits!=32)return fail("Only 8, 16, 24 and 32-bit WAV files can be read.");
    if(!channels||channels>8)return fail("The WAV file has too many channels.");
    if(in_rate<4000||in_rate>192000)return fail("The WAV file's sample rate is unusual.");
    frame_bytes=channels*(bits/8u);step=(uint64_t(in_rate)<<32)/rate;fmt_ok=true;
    state=Skip;have=0;break;
   }
   case Skip:{
    const size_t take=n-i<chunk_left?n-i:chunk_left;i+=take;chunk_left-=uint32_t(take);
    if(chunk_left)return true;
    if(pad){chunk_left=1;pad=false;break;}
    state=ChunkHead;have=0;want=8;break;
   }
   case Data:{
    while(i<n&&data_left){
     frame[frame_have++]=p[i++];--data_left;
     if(frame_have==frame_bytes){
      int64_t sum=0;
      if(pick>=0)sum=decode(frame+(unsigned(pick)<channels?unsigned(pick):channels-1u)*(bits/8u));
      else{for(unsigned c=0;c<channels;++c)sum+=decode(frame+c*(bits/8u));sum/=channels;}
      frame_have=0;
      if(!sample(int32_t(sum),out))return true;
     }
    }
    if(!data_left){state=Done;return true;}
    break;
   }
   }
  }
  return state!=Bad;
 }
};

} // namespace studio
#pragma GCC diagnostic pop
