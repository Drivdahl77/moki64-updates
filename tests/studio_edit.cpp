// Host tests for Moki Studio 0.32.0's editing of time and tracks: Remove time (all tracks at once,
// in line, with Undo), Trim start, Remove track, and the song's start and end markers (saved, and
// used by Mix down).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>
#include "../apps/studio/engine.hpp"

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)
static long live_pages=0;
static int16_t* host_alloc(void*){++live_pages;auto p=(int16_t*)std::malloc(4096);std::memset(p,0,4096);return p;}
static void host_release(void*,int16_t* p){--live_pages;std::free(p);}
static studio::Studio S;
using namespace studio;

// A recognisable value for frame f of track t (never 0).
static int16_t mark(unsigned t,uint32_t f){return int16_t(1+(f*7+t*1000)%30000);}
static void fill(unsigned t,uint32_t from,uint32_t to){S.begin_edit("f");for(uint32_t f=from;f<to;++f)S.put(t,f,mark(t,f));S.end_edit();S.repeak(t,0,S.track[t].length);}
static bool same_as_moved(unsigned t,uint32_t from,uint32_t to,uint32_t d){   // frame f now holds what was at f+d
 for(uint32_t f=from;f<to;++f){if(S.sample(t,f)!=mark(t,f+d))return false;}return true;}
static bool silent(unsigned t,uint32_t from,uint32_t to){for(uint32_t f=from;f<to;++f){if(S.sample(t,f))return false;}return true;}

int main(){
 S.mem={nullptr,host_alloc,host_release};S.reset();

 // ---- Remove time: a lead-in of 1.5 s (not a whole number of pages) on three tracks of different lengths
 const uint32_t lead=72001;
 fill(0,lead,lead+100000);fill(1,lead+5000,lead+30000);fill(2,lead,lead+3);   // track 3: just 3 frames
 S.loop_in=lead+1000;S.loop_out=lead+9000;S.loop=true;S.mark_start=lead-500;S.mark_end=lead+60000;
 const uint32_t len0=S.track[0].length,len1=S.track[1].length;
 S.begin_edit("Remove time");CHECK(S.remove_time(0,lead));S.end_edit();
 CHECK(S.track[0].length==len0-lead&&S.track[1].length==len1-lead&&S.track[2].length==3);
 CHECK(same_as_moved(0,0,100000,lead)&&silent(1,0,5000)&&same_as_moved(1,5000,30000,lead)&&same_as_moved(2,0,3,lead));
 CHECK(S.loop_in==1000&&S.loop_out==9000&&S.loop);
 CHECK(S.mark_start==0&&S.mark_end==60000);                          // a marker inside the cut goes to its start
 CHECK(S.first_sound()==0);
 // Undo puts it all back, Redo takes it out again
 S.swap_undo();CHECK(S.loop_in==lead+1000&&S.mark_start==lead-500&&S.mark_end==lead+60000);S.swap_undo();
 S.swap_undo();CHECK(S.track[0].length==len0&&silent(0,0,lead)&&S.sample(0,lead)==mark(0,lead)&&S.sample(1,lead+5000)==mark(1,lead+5000));
 S.swap_undo();CHECK(S.track[0].length==len0-lead&&same_as_moved(0,0,1000,lead));
 S.drop_undo();
 // a stretch from the middle of one page to the middle of another, past the end of some tracks
 fill(4,0,15000);                                                  // a track that ends inside the stretch
 {const uint32_t a=10000,b=27777,d=b-a;const uint32_t l0=S.track[0].length,l1=S.track[1].length;
  S.begin_edit("x");CHECK(S.remove_time(a,b));S.end_edit();
  CHECK(S.track[0].length==l0-d&&same_as_moved(0,0,a,lead)&&same_as_moved(0,a,l0-d,lead+d));
  CHECK(S.track[1].length==l1-d&&same_as_moved(1,5000,a,lead)&&same_as_moved(1,a,l1-d,lead+d));
  CHECK(S.track[4].length==a&&same_as_moved(4,0,a,0)&&silent(4,a,15000));
  CHECK(S.track[2].length==3);
  CHECK(silent(0,l0-d,l0));S.drop_undo();}
 {long before=live_pages;S.begin_edit("y");S.remove_time(0,S.song_length());S.end_edit();S.drop_undo();
  CHECK(S.song_length()==0&&live_pages<before);}                     // taking out everything frees the memory
 CHECK(S.remove_time(500,500));                                       // nothing to take out

 // ---- 0.33.0: Insert time: space into every track, what follows moves later, all in line; Undo
 S.reset();fill(0,0,60000);fill(1,10000,20000);fill(2,0,5000);S.loop_in=30000;S.loop_out=40000;S.mark_end=55000;
 {const uint32_t at=12345,n=33333;
  S.begin_edit("Insert");CHECK(S.insert_time(at,n));S.end_edit();
  CHECK(S.track[0].length==60000+n&&same_as_moved(0,0,at,0)&&silent(0,at,at+n)&&same_as_moved(0,at+n,60000+n,0-n));
  CHECK(S.track[1].length==20000+n&&silent(1,0,10000)&&same_as_moved(1,10000,at,0)&&silent(1,at,at+n)&&same_as_moved(1,at+n,20000+n,0-n));
  CHECK(S.track[2].length==5000&&same_as_moved(2,0,5000,0));               // it ends before: untouched
  CHECK(S.loop_in==30000+n&&S.loop_out==40000+n&&S.mark_end==55000+n);
  S.swap_undo();CHECK(S.track[0].length==60000&&same_as_moved(0,0,60000,0)&&S.loop_in==30000&&S.mark_end==55000);
  S.swap_undo();CHECK(S.track[0].length==60000+n&&same_as_moved(0,at+n,60000+n,0-n));S.drop_undo();}
 // whole pages, at the very start; and too long for 10 minutes
 S.reset();fill(0,0,4096);S.begin_edit("i");CHECK(S.insert_time(0,2048*3));S.end_edit();CHECK(silent(0,0,6144)&&same_as_moved(0,6144,6144+4096,0-6144));
 CHECK(!S.insert_time(0,max_frames)&&S.error&&S.track[0].length==4096+6144);
 CHECK(S.insert_time(0,0));

 // ---- 0.33.0: whole tracks: copy (sound, settings, effects), open another song, paste; Undo
 S.reset();fill(2,1000,40000);S.track[2].fader=90;S.track[2].pan=-7;copy(S.track[2].name,"Lead vocal",sizeof S.track[2].name);
 S.strip[2].comp_on=true;S.strip[2].v[tfx::T_REV]=20;
 {const long before=live_pages;CHECK(S.copy_track(2)&&S.tclip.full&&live_pages>before);}
 S.reset();CHECK(S.tclip.full&&S.track[2].length==0);                  // another song: the copy is still there
 fill(5,0,60000);
 S.begin_edit("Paste track");CHECK(S.paste_track(5));S.end_edit();
 CHECK(S.track[5].length==40000&&silent(5,0,1000)&&same_as_moved(5,1000,40000,0-0)==false);   // its own sound, not the old one
 {bool same=true;for(uint32_t f=1000;f<40000&&same;++f)same=S.sample(5,f)==mark(2,f);CHECK(same);}
 CHECK(std::strcmp(S.track[5].name,"Lead vocal")==0&&S.track[5].fader==90&&S.track[5].pan==-7&&S.strip[5].comp_on&&S.strip[5].v[tfx::T_REV]==20);
 S.swap_undo();CHECK(S.track[5].length==60000&&same_as_moved(5,0,60000,0));   // Undo: the old sound back
 S.swap_undo();S.drop_undo();
 S.begin_edit("p");CHECK(S.paste_track(0));S.end_edit();CHECK(S.track[0].length==40000);   // paste again elsewhere
 S.clear_track_clip();CHECK(!S.tclip.full&&!S.paste_track(1)&&S.error);

 // ---- 0.33.0: each track records its own input: In 1+2 mixed, In 1 (left), In 2 (right)
 S.reset();S.track[0].arm=S.track[1].arm=S.track[2].arm=true;S.track[1].input=1;S.track[2].input=2;
 {int16_t st[2*100];for(int i=0;i<100;++i){st[2*i]=int16_t(1000+i);st[2*i+1]=int16_t(-3000);}
  S.record(st,100,0,0);
  CHECK(S.sample(0,5)==int16_t((1005-3000)/2)&&S.sample(1,5)==1005&&S.sample(2,5)==-3000);
  CHECK(S.meter_in[1]==1099&&S.meter_in[2]==3000);}
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);CHECK(std::strstr(text,"\nINPUTS=0,1,2,0,0,0,0,0\n"));
  static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,n)&&T.track[1].input==1&&T.track[2].input==2&&T.track[0].input==0);T.reset();}
 S.reset();CHECK(S.track[1].input==0);
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);CHECK(!std::strstr(text,"INPUTS"));(void)n;}   // nothing to say: not written

 // ---- Trim start: the first sound on any track
 S.reset();fill(3,48000,49000);fill(5,30000,30010);
 CHECK(S.first_sound()==30000);
 S.begin_edit("Trim");CHECK(S.remove_time(0,S.first_sound()));S.end_edit();
 CHECK(S.first_sound()==0&&S.sample(5,0)==mark(5,30000)&&S.sample(3,18000)==mark(3,48000)&&S.track[3].length==19000);
 S.reset();CHECK(S.first_sound()==0&&S.song_length()==0);
 // a quiet hiss under the floor does not count as the start
 S.reset();S.begin_edit("h");for(uint32_t f=0;f<20000;++f)S.put(0,f,int16_t(f%7-3));S.put(0,20000,5000);S.end_edit();CHECK(S.first_sound()==20000);

 // ---- Remove track: the ones below move up with their sound, settings and effects
 S.reset();S.tracks=5;
 for(unsigned t=0;t<5;++t){fill(t,t*100,t*100+50);S.track[t].fader=100+int(t);S.track[t].pan=int(t);copy(S.track[t].name,"x",sizeof S.track[t].name);S.track[t].name[0]=char('A'+t);}
 S.strip[3].comp_on=true;S.strip[3].v[tfx::T_REV]=7;
 CHECK(S.remove_track(1));
 CHECK(S.tracks==4&&S.track[0].name[0]=='A'&&S.track[1].name[0]=='C'&&S.track[2].name[0]=='D'&&S.track[3].name[0]=='E');
 CHECK(S.sample(1,200)==mark(2,200)&&S.track[1].fader==102&&S.track[2].pan==3&&S.strip[2].comp_on&&S.strip[2].v[tfx::T_REV]==7);
 CHECK(S.sample(3,400)==mark(4,400));
 CHECK(S.track[4].length==0&&std::strcmp(S.track[4].name,"Track 5")==0&&!S.strip[3].comp_on&&!S.strip[4].comp_on);
 CHECK(S.remove_track(0)&&S.remove_track(0)&&S.remove_track(0)&&S.tracks==1&&!S.remove_track(0));   // at least one stays
 CHECK(S.track[0].name[0]=='E');
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);CHECK(std::strstr(text,"TRACKS=1\n"));
  static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,n)&&T.tracks==1);T.reset();}   // fewer than 8 stay fewer

 // ---- markers: saved, and Mix down covers start..end
 S.reset();fill(0,0,96000);S.mark_start=24000;S.mark_end=72000;
 CHECK(S.mix_start()==24000&&S.mix_end()==72000&&S.mix_frames()==48000);
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);CHECK(std::strstr(text,"\nSTART=24000\n")&&std::strstr(text,"\nEND=72000\n"));
  static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,n)&&T.mark_start==24000&&T.mark_end==72000);T.reset();}
 {std::vector<uint8_t> w(S.mix_wav_size(S.mix_frames()));S.mix_wav(w.data(),S.mix_frames());
  // the first frame of the mix is frame 24000 of the track, centre pan (-3 dB)
  const int16_t first=int16_t(w[44]|w[45]<<8),src=mark(0,24000);CHECK(std::abs(int(first)-int(src)*46341/65536)<=2);}
 S.mark_end=0;CHECK(S.mix_end()==96000);
 S.mark_start=200000;CHECK(S.mix_frames()==0);                         // a start past the end: nothing to mix
 S.reset();CHECK(S.mark_start==0&&S.mark_end==0);
 // older songs have no markers
 {static Studio T;T.mem=S.mem;T.reset();const char* old="MOKI STUDIO 1\nBPM=100\n";CHECK(T.load_text(old,unsigned(std::strlen(old)))&&!T.mark_start&&!T.mark_end&&T.tracks==8);T.reset();}

 // ---- 0.33.2: auto-tune on the track
 {S.reset();
  // a held, slightly sharp note (C4 +35, with vibrato) for 20 s with no breath: tuned in 8 s pieces, blended
  const uint32_t n=48000*20;double ph=0;
  auto voice=[&](uint32_t from,uint32_t to,double c,std::vector<int16_t>* keep){
   for(uint32_t f=from;f<to;++f){const double cc=c+20*std::sin(2*M_PI*5.5*f/48000);ph+=2*M_PI*440*std::pow(2,(cc-6900)/1200)/48000;
    double x=0;for(int k=1;k<=8;++k)x+=std::sin(k*ph)/k;const int16_t v=int16_t(std::lround(5000*x));S.put(0,f,v);if(keep)(*keep)[f]=v;}};
  std::vector<int16_t> orig(n);S.begin_edit("v");voice(0,n,6035,&orig);S.end_edit();
  CHECK(S.notes_listen(0)&&S.notes_current(0));
  S.tune_key=0;S.tune_scale=0;S.tune_speed=100;S.tune_strength=100;
  S.begin_edit("Auto-tune");CHECK(S.tune_apply(0,n));S.end_edit();
  CHECK(!S.notes_current(0));                                         // the sound changed: the page listens again
  static pitch::Editor M;M.listen([&](uint32_t f){return S.sample(0,f);},n);
  for(double at:{2.0,7.9,8.1,10.0,15.9,16.1,19.0}){double s=0;int k=0;for(uint32_t h=uint32_t((at-0.3)*48000)/256;h<uint32_t((at+0.3)*48000)/256;++h)if(M.cents[h]){s+=M.cents[h];++k;}
   std::printf("tuned at %.1f s: %.1f (%d readings)\n",at,k?s/k:0,k);CHECK(k>100&&std::fabs(s/k-6000)<10);}
  // no clicks where the pieces meet: no jump bigger than the voice ever makes
  {int most_in=0,most_out=0;for(uint32_t f=1;f<n;++f){most_in=std::max(most_in,std::abs(orig[f]-orig[f-1]));most_out=std::max(most_out,std::abs(S.sample(0,f)-S.sample(0,f-1)));}
   std::printf("largest step: %d as sung, %d tuned\n",most_in,most_out);CHECK(most_out<most_in*13/10);}
  S.swap_undo();{bool same=true;for(uint32_t f=0;f<n;++f)if(S.sample(0,f)!=orig[f]){same=false;break;}CHECK(same);}   // Ctrl+Z: as sung
  // a highlight only: the sound outside it stays exactly as sung
  CHECK(S.notes_listen(0));
  S.begin_edit("Auto-tune");CHECK(S.tune_apply(96000,192000));S.end_edit();
  {bool same=true;for(uint32_t f=0;f<n;++f)if((f<96000||f>=192000)&&S.sample(0,f)!=orig[f]){same=false;break;}CHECK(same);
   bool changed=false;for(uint32_t f=120000;f<170000;++f)if(S.sample(0,f)!=orig[f]){changed=true;break;}CHECK(changed);}
  // the settings go with the song (and older songs get C major, 50, 100%)
  S.tune_key=7;S.tune_scale=1;S.tune_speed=30;S.tune_strength=80;
  {static char text[16384];const unsigned tn=S.save_text(text,sizeof text);CHECK(std::strstr(text,"\nTUNE=7,1,30,80\n")!=nullptr);
   static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,tn)&&T.tune_key==7&&T.tune_scale==1&&T.tune_speed==30&&T.tune_strength==80&&T.tracks==8);T.reset();
   S.reset();const unsigned tn2=S.save_text(text,sizeof text);CHECK(!std::strstr(text,"TUNE="));
   T.reset();T.tune_speed=1;CHECK(T.load_text(text,tn2));T.reset();CHECK(T.tune_speed==50&&T.tune_strength==100&&!T.tune_key);}
 }

 S.reset();S.clear_track_clip();CHECK(live_pages==0);
 std::printf("%s: %d editing checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
