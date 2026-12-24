// Host tests for Moki Studio's engine (apps/studio/engine.hpp). No VM, no sound card.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include "../apps/studio/engine.hpp"

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)

static long live_pages=0;
static int16_t* host_alloc(void*){++live_pages;auto p=(int16_t*)std::malloc(4096);std::memset(p,0x5a,4096);return p;}  // dirty on purpose
static void host_release(void*,int16_t* p){--live_pages;std::free(p);}
static studio::Studio S;   // ~5 MB: static, like the kernel's

static std::vector<int16_t> mixdown(studio::Studio& s,uint32_t frames,int64_t start=0,bool click=false,bool loop=false){
 std::vector<int16_t> v(frames*2);int64_t pos=start;s.mix(v.data(),frames,pos,click,loop);return v;
}

int main(){
 using namespace studio;
 S.mem={nullptr,host_alloc,host_release};
 S.reset();
 CHECK(S.bpm==120&&S.master==fader_unity&&S.track[0].arm&&!S.track[1].arm);
 CHECK(fader_gain[fader_unity]==65536&&fader_gain[0]==0);
 CHECK(std::strcmp(S.track[7].name,"Track 8")==0);
 CHECK(max_pages==14063);

 // ---- writing, reading, overview
 S.begin_edit("Write");
 for(uint32_t f=0;f<10000;++f)CHECK(S.put(1,f,int16_t(f%2?20000:-20000))||true);
 S.end_edit();S.repeak(1,0,10000);
 CHECK(S.track[1].length==10000);
 CHECK(S.sample(1,1)==20000&&S.sample(1,2)==-20000&&S.sample(1,10000)==0);
 CHECK(S.track[1].peak[0]==20000>>7);
 CHECK(S.level(1,0,10000)>=19900);
 CHECK(live_pages==5);                          // 10000 frames = 5 pages, plus no undo copies (pages were new)

 // ---- undo and redo
 const long before=live_pages;
 S.swap_undo();                                 // undo the write
 CHECK(S.track[1].length==0&&S.sample(1,1)==0);
 S.swap_undo();                                 // redo
 CHECK(S.track[1].length==10000&&S.sample(1,1)==20000);
 CHECK(live_pages==before);

 // ---- recording: stereo in, mono to the armed track, before `from` is dropped
 S.track[0].arm=true;
 std::vector<int16_t> in(2*3000);
 for(int i=0;i<3000;++i){in[2*i]=int16_t(1000);in[2*i+1]=int16_t(3000);}
 S.begin_edit("Record");
 S.record(in.data(),3000,-1000,0);              // count-in: the first 1000 frames are before 0
 S.end_edit();
 CHECK(S.track[0].length==2000);
 CHECK(S.sample(0,0)==2000&&S.sample(0,1999)==2000);
 CHECK(S.meter_input==2000);
 CHECK(S.can_undo());
 S.swap_undo();CHECK(S.track[0].length==0);CHECK(S.can_redo());
 S.swap_undo();CHECK(S.track[0].length==2000);

 // overdub over existing audio keeps the old take for undo
 S.begin_edit("Record");
 for(int i=0;i<3000;++i){in[2*i]=in[2*i+1]=-500;}
 S.record(in.data(),1000,500,0);
 S.end_edit();
 CHECK(S.sample(0,499)==2000&&S.sample(0,500)==-500&&S.sample(0,1499)==-500&&S.sample(0,1500)==2000);
 S.swap_undo();
 CHECK(S.sample(0,500)==2000&&S.sample(0,1499)==2000);
 S.swap_undo();

 // ---- mixing
 S.reset();CHECK(live_pages==0);
 S.begin_edit("w");for(uint32_t f=0;f<4096;++f)S.put(0,f,16384);S.end_edit();
 auto m=mixdown(S,4);
 const int expect=16384*23170/32767;           // centre pan: -3 dB each side
 CHECK(std::abs(m[0]-expect)<=2&&std::abs(m[1]-expect)<=2);
 S.track[0].pan=-32;m=mixdown(S,4);CHECK(std::abs(m[0]-16384)<=2&&m[1]==0);
 S.track[0].pan=32;m=mixdown(S,4);CHECK(m[0]==0&&std::abs(m[1]-16384)<=2);
 S.track[0].pan=0;
 S.track[0].mute=true;m=mixdown(S,4);CHECK(m[0]==0&&m[1]==0);
 S.track[0].mute=false;
 S.begin_edit("w");for(uint32_t f=0;f<4096;++f)S.put(1,f,8192);S.end_edit();
 S.track[1].solo=true;m=mixdown(S,4);CHECK(std::abs(m[0]-8192*23170/32767)<=2);   // only track 2
 S.track[1].solo=false;
 S.track[0].fader=fader_top;S.track[1].fader=fader_top;S.master=fader_top;
 for(int i=0;i<4;++i){S.begin_edit("w");for(uint32_t f=0;f<4096;++f)S.put(i,f,32000);S.end_edit();}
 m=mixdown(S,4);CHECK(m[0]==32767&&m[1]==32767);           // clipped, not wrapped
 S.track[0].fader=fader_unity-12;                             // -6 dB
 CHECK(std::abs(fader_gain[fader_unity-12]-32845)<=2);
 S.reset();

 // ---- metronome and count-in
 CHECK(S.beat_frames()==24000);
 CHECK(S.click_at(0)==0);                       // sine starts at zero...
 int64_t energy=0;for(int64_t f=0;f<1440;++f)energy+=std::abs(S.click_at(f));
 CHECK(energy>1000000);
 CHECK(S.click_at(2000)==0);                    // silent between clicks
 energy=0;for(int64_t f=-96000;f<-96000+1440;++f)energy+=std::abs(S.click_at(f));
 CHECK(energy>1000000);                         // count-in clicks too
 m=mixdown(S,2000,-96000,true);int64_t heard=0;for(auto v:m)heard+=std::abs(v);CHECK(heard>1000000);

 // ---- looping
 S.begin_edit("w");for(uint32_t f=0;f<100;++f)S.put(0,f,int16_t(f+1));S.end_edit();
 S.loop=true;S.loop_in=10;S.loop_out=20;
 {std::vector<int16_t> v(2*25);int64_t pos=15;S.mix(v.data(),25,pos,false,true);
  CHECK(pos==20-10+10||pos==10+ (15+25-20)%10);   // landed back inside the loop
  CHECK(pos>=10&&pos<20);}
 S.loop=false;S.reset();

 // ---- editing: silence frees whole pages, trim shrinks the length
 S.begin_edit("w");for(uint32_t f=0;f<page_frames*4;++f)S.put(2,f,1000);S.end_edit();
 const long p4=live_pages;
 S.begin_edit("Silence");CHECK(S.silence(2,page_frames,page_frames*4));S.end_edit();
 CHECK(S.track[2].length==page_frames);         // trimmed
 S.drop_undo();CHECK(live_pages==p4-3);
 S.begin_edit("Silence");CHECK(S.silence(2,10,20));S.end_edit();
 CHECK(S.sample(2,9)==1000&&S.sample(2,10)==0&&S.sample(2,19)==0&&S.sample(2,20)==1000);
 S.swap_undo();CHECK(S.sample(2,15)==1000);S.swap_undo();

 // fades and normalize
 S.reset();
 S.begin_edit("w");for(uint32_t f=0;f<1000;++f)S.put(0,f,10000);S.end_edit();
 S.begin_edit("Fade in");S.fade(0,0,1000,true);S.end_edit();
 CHECK(S.sample(0,0)==0&&S.sample(0,500)==5000&&S.sample(0,999)==9990);
 S.begin_edit("Fade out");S.fade(0,0,1000,false);S.end_edit();
 CHECK(S.sample(0,999)==0);
 S.reset();
 S.begin_edit("w");for(uint32_t f=0;f<1000;++f)S.put(0,f,int16_t(f%2?8000:-4000));S.end_edit();
 S.begin_edit("Normalize");CHECK(S.normalize(0,0,1000));S.end_edit();
 CHECK(std::abs(S.sample(0,1)-29204)<=1&&std::abs(S.sample(0,0)+14602)<=2);
 S.begin_edit("Normalize");CHECK(!S.normalize(0,2000,3000)||S.track[0].length<2000);S.end_edit();

 // copy and paste
 CHECK(S.copy_range(0,0,10));CHECK(S.clip_length==10);
 S.begin_edit("Paste");CHECK(S.paste(3,5000));S.end_edit();
 CHECK(S.track[3].length==5010&&S.sample(3,5001)==S.sample(0,1)&&S.sample(3,4999)==0);
 CHECK(S.track[3].page[0]==nullptr);            // leading silence was not stored
 S.swap_undo();CHECK(S.track[3].length==0);
 S.begin_edit("Clear");S.clear_track(0);S.end_edit();CHECK(S.track[0].length==0&&S.sample(0,1)==0);
 S.swap_undo();CHECK(S.track[0].length==1000&&std::abs(S.sample(0,1)-29204)<=1);

 // ---- WAV out and back in, in awkward pieces
 S.reset();
 S.begin_edit("w");for(uint32_t f=0;f<70001;++f)S.put(4,f,int16_t((f*37)%60000-30000));S.end_edit();
 std::vector<uint8_t> wav(S.track_wav_size(4));S.track_wav(4,wav.data());
 CHECK(wav.size()==44+70001*2&&std::memcmp(wav.data(),"RIFF",4)==0);
 {WavReader r;std::vector<int16_t> got;
  auto out=[&](int16_t s){got.push_back(s);return true;};
  size_t i=0,piece=1;while(i<wav.size()){size_t n=std::min(piece,wav.size()-i);CHECK(r.feed(wav.data()+i,n,out));i+=n;piece=piece*3%997+1;}
  CHECK(r.state==WavReader::Done);
  CHECK(got.size()==70001);
  bool same=got.size()==70001;for(uint32_t f=0;same&&f<70001;++f)same=got[f]==S.sample(4,f);CHECK(same);}

 // stereo mixdown is a valid stereo WAV
 {std::vector<uint8_t> mx(S.mix_wav_size(1000));S.mix_wav(mx.data(),1000);
  CHECK(mx[22]==2&&mx.size()==44+4000);
  WavReader r;std::vector<int16_t> got;auto out=[&](int16_t s){got.push_back(s);return true;};
  CHECK(r.feed(mx.data(),mx.size(),out));CHECK(got.size()==1000&&r.channels==2);}

 // 0.35.0: Mix down at 16, 24 and 32 bits: the same song, the headers right, the 24 and 32 bits real
 {S.mst.set.on=false;S.mix_bits=16;
  const uint32_t N=2000;
  std::vector<uint8_t> w16(S.mix_wav_size(N,16)),w24(S.mix_wav_size(N,24)),w32(S.mix_wav_size(N,32));
  CHECK(w16.size()==44+N*4&&w24.size()==44+N*6&&w32.size()==44+N*8);
  S.mix_wav(w16.data(),N);S.mix_wav(w24.data(),N,nullptr,24);S.mix_wav(w32.data(),N,nullptr,32);
  auto u32=[&](const std::vector<uint8_t>& v,size_t o){return uint32_t(v[o]|v[o+1]<<8|v[o+2]<<16|uint32_t(v[o+3])<<24);};
  CHECK(w24[34]==24&&w32[34]==32&&u32(w24,28)==48000*6&&u32(w32,28)==48000*8&&w24[32]==6&&w32[32]==8);
  CHECK(u32(w24,40)==N*6&&u32(w32,40)==N*8&&u32(w24,4)==36+N*6);
  int worst24=0,worst32=0;bool any=false;
  for(uint32_t i=0;i<2*N;++i){
   const int s16=int16_t(w16[44+2*i]|w16[45+2*i]<<8);
   const int s24=int32_t(uint32_t(w24[44+3*i]|w24[45+3*i]<<8|w24[46+3*i]<<16)<<8)>>8;
   const int32_t s32=int32_t(u32(w32,44+4*i));
   if(s16)any=true;
   worst24=std::max(worst24,std::abs(s24/256-s16));
   worst32=std::max(worst32,std::abs(int(s32/65536)-s16));
   CHECK(s32==int32_t(uint32_t(s24)<<8));
  }
  CHECK(any&&worst24<=1&&worst32<=1);
  // with mastering on (dither off so the rounding is plain), the wide files carry more than the 16-bit file does
  S.mst.set.on=true;S.mst.set.dither=false;S.mst.changed=true;S.mst.reset();
  w16.assign(S.mix_wav_size(N,16),0);w24.assign(S.mix_wav_size(N,24),0);
  S.mix_wav(w16.data(),N);S.mix_wav(w24.data(),N,nullptr,24);
  int w2=0;bool fine=false;
  for(uint32_t i=0;i<2*N;++i){
   const int s16=int16_t(w16[44+2*i]|w16[45+2*i]<<8);
   const int s24=int32_t(uint32_t(w24[44+3*i]|w24[45+3*i]<<8|w24[46+3*i]<<16)<<8)>>8;
   w2=std::max(w2,std::abs(s24/256-s16));if(s24%256)fine=true;
  }
  CHECK(w2<=1&&fine);
  S.mst.set.on=false;S.mst.set.dither=true;S.mst.changed=true;
  // the song file remembers the choice
  S.mix_bits=24;{char txt[8192];S.save_text(txt,sizeof txt);CHECK(std::strstr(txt,"MIXBITS=24")!=nullptr);}
  S.mix_bits=16;
 }

 // 44.1 kHz stereo 24-bit with an extra chunk, resampled to 48 kHz
 {std::vector<uint8_t> f;auto p32=[&](uint32_t v){for(int i=0;i<4;++i)f.push_back(uint8_t(v>>(8*i)));};auto p16=[&](uint16_t v){f.push_back(uint8_t(v));f.push_back(uint8_t(v>>8));};
  const uint32_t n=44100;f.insert(f.end(),{'R','I','F','F'});p32(0);f.insert(f.end(),{'W','A','V','E'});
  f.insert(f.end(),{'L','I','S','T'});p32(3);f.insert(f.end(),{'a','b','c',0});   // odd chunk, padded
  f.insert(f.end(),{'f','m','t',' '});p32(16);p16(1);p16(2);p32(44100);p32(44100*6);p16(6);p16(24);
  f.insert(f.end(),{'d','a','t','a'});p32(n*6);
  for(uint32_t i=0;i<n;++i){const int32_t v=int32_t(std::lround(std::sin(i*2*M_PI*441/44100.0)*4000000.0));for(int c=0;c<2;++c){f.push_back(uint8_t(v));f.push_back(uint8_t(v>>8));f.push_back(uint8_t(v>>16));}}
  WavReader r;std::vector<int16_t> got;auto out=[&](int16_t s){got.push_back(s);return true;};
  CHECK(r.feed(f.data(),f.size(),out));CHECK(r.in_rate==44100&&r.bits==24);
  CHECK(std::abs(int(got.size())-48000)<=2);
  // the 441 Hz sine is still a 441 Hz sine at 48 kHz
  double worst=0;for(size_t k=100;k<got.size()-100;++k){double want=std::sin(k*2*M_PI*441/48000.0)*(4000000.0/256);worst=std::max(worst,std::abs(got[k]-want));}
  CHECK(worst<60);}

 // 32-bit float, mono
 {std::vector<uint8_t> f;auto p32=[&](uint32_t v){for(int i=0;i<4;++i)f.push_back(uint8_t(v>>(8*i)));};auto p16=[&](uint16_t v){f.push_back(uint8_t(v));f.push_back(uint8_t(v>>8));};
  f.insert(f.end(),{'R','I','F','F'});p32(0);f.insert(f.end(),{'W','A','V','E'});
  f.insert(f.end(),{'f','m','t',' '});p32(16);p16(3);p16(1);p32(48000);p32(48000*4);p16(4);p16(32);
  const float vals[]={0.0f,0.5f,-0.5f,1.0f,-1.0f,2.0f,0.25f,1e-9f};
  f.insert(f.end(),{'d','a','t','a'});p32(sizeof vals);
  for(float v:vals){uint32_t b;std::memcpy(&b,&v,4);p32(b);}
  WavReader r;std::vector<int16_t> got;auto out=[&](int16_t s){got.push_back(s);return true;};
  CHECK(r.feed(f.data(),f.size(),out));
  CHECK(got.size()==8);
  CHECK(got[0]==0&&std::abs(got[1]-16383)<=1&&std::abs(got[2]+16383)<=1&&got[3]==32767&&got[4]==-32767&&got[5]==32767&&std::abs(got[6]-8191)<=1&&got[7]==0);}

 {WavReader r;auto out=[](int16_t){return true;};const char junk[]="hello world, not a wav";CHECK(!r.feed((const uint8_t*)junk,sizeof junk,out));CHECK(r.error!=nullptr);}

 // ---- the project file
 S.reset();
 S.bpm=97;S.click=true;S.loop=true;S.loop_in=480;S.loop_out=96000;S.latency_ms=-35;studio::copy(S.name,"Demo Song",sizeof S.name);
 S.track[2].fader=99;S.track[2].pan=-7;S.track[2].mute=true;S.track[5].solo=true;studio::copy(S.track[5].name,"Vox, lead",sizeof S.track[5].name);
 char text[2048];const unsigned n=S.save_text(text,sizeof text);
 Studio* T=new Studio();T->mem=S.mem;T->reset();
 CHECK(T->load_text(text,n));
 CHECK(T->bpm==97&&T->click&&T->loop&&T->loop_in==480&&T->loop_out==96000&&T->latency_ms==-35);
 CHECK(std::strcmp(T->name,"Demo Song")==0);
 CHECK(T->track[2].fader==99&&T->track[2].pan==-7&&T->track[2].mute&&T->track[5].solo);
 CHECK(std::strcmp(T->track[5].name,"Vox, lead")==0);
 // 0.29.7: 8 tracks to start, + Track up to 32, saved and opened again
 CHECK(S.tracks==8&&T->tracks==8&&std::strstr(text,"TRACKS=8\n")&&!std::strstr(text,"T9="));
 {for(unsigned i=8;i<32;++i)CHECK(S.add_track());CHECK(S.tracks==32&&!S.add_track()&&S.error);
  studio::copy(S.track[31].name,"Last one",sizeof S.track[31].name);S.track[31].pan=5;S.track[19].mute=true;
  char t2[4096];const unsigned n2=S.save_text(t2,sizeof t2);CHECK(n2<sizeof t2-1&&std::strstr(t2,"TRACKS=32\n")&&std::strstr(t2,"T32="));
  T->reset();CHECK(T->tracks==8&&T->load_text(t2,n2)&&T->tracks==32);
  CHECK(std::strcmp(T->track[31].name,"Last one")==0&&T->track[31].pan==5&&T->track[19].mute);
  // older songs (no TRACKS line) open with 8; a T12 line alone shows 12; junk like T0, T33, T123 is ignored
  T->reset();CHECK(T->load_text("MOKI STUDIO 1\nT3=100,0,0,0,0,Bass\n",34)&&T->tracks==8);
  T->reset();const char* odd="MOKI STUDIO 1\nT12=100,0,1,0,0,Twelve\nT0=1,0,0,0,0,x\nT33=1,0,0,0,0,x\nT123=1,0,0,0,0,x\n";
  CHECK(T->load_text(odd,unsigned(std::strlen(odd)))&&T->tracks==12&&T->track[11].mute&&std::strcmp(T->track[11].name,"Twelve")==0);
  // audio on a track past the count shows it (show_used)
  T->reset();T->track[20].length=5;T->show_used();CHECK(T->tracks==21);T->track[20].length=0;T->reset();
  S.reset();CHECK(S.tracks==8);}
 CHECK(T->track[0].arm&&!T->track[1].arm);
 CHECK(!T->load_text("garbage",7));
 delete T;

 // ---- 0.29.1: mastering ---------------------------------------------------------------------------------------
 {S.reset();
  CHECK(!S.mst.set.on&&S.mst.set.target==3);                  // off for a new song, "Gentle polish" ready
  // a stereo tone on two tracks panned hard left and right
  S.begin_edit("Tone");
  for(uint32_t f=0;f<48000*3;++f){const int16_t v=int16_t(lround(8000*sin(2*M_PI*440*f/48000.0)));S.put(0,f,v);S.put(1,f,int16_t(v/2));}
  S.end_edit();S.track[0].pan=-pan_range;S.track[1].pan=pan_range;
  const auto plain=mixdown(S,48000);
  CHECK(std::abs(plain[2*1000]-S.sample(0,1000))<=1&&std::abs(plain[2*1000+1]-S.sample(1,1000))<=1);   // hard pans keep L and R apart
  // mastering on, everything neutral, no limiter, no dither: the same sound, to the last bit or one off
  // (with the compressor's bands too, the level is the same but the crossovers shift the phase)
  S.mst.set.on=true;S.mst.set.neutral();S.mst.set.lim_on=false;S.mst.set.comp_on=false;S.mst.set.dither=false;S.mst.changed=true;S.mst.reset();
  {const auto m=mixdown(S,48000);int worst=0;for(size_t i=0;i<m.size();++i)worst=std::max(worst,std::abs(m[i]-plain[i]));CHECK(worst<=1);}
  S.mst.set.comp_on=true;S.mst.reset();
  {const auto m=mixdown(S,48000);double a=0,b=0;for(size_t i=9600;i<m.size();++i){a+=double(m[i])*m[i];b+=double(plain[i])*plain[i];}CHECK(std::fabs(10*log10(a/b))<0.01);}
  // the limiter: +12 dB into a -1 dB ceiling; nothing over it, and the file lines up with the song
  S.mst.set.lim_on=true;S.mst.set.v[mfx::P_LGAIN]=120;S.mst.changed=true;
  {const uint64_t size=S.mix_wav_size(48000*3);std::vector<uint8_t> w(size);S.mix_wav(w.data(),48000*3);
   int top=0;int first=-1;for(uint32_t f=0;f<48000*3;++f){const int16_t l=int16_t(w[44+4*f]|w[45+4*f]<<8);top=std::max(top,std::abs(int(l)));if(first<0&&l)first=int(f);}
   CHECK(top<=29205&&top>=28000);                              // -1 dB is 29204
   CHECK(first>=0&&first<=2);                                  // no 2 ms of silence at the front
   CHECK(S.mst.loud.integrated()>-100&&S.mst.loud.integrated()<0);}
  // not while recording: mix(..., mastering=false) leaves the plain mix
  {std::vector<int16_t> v(2*4800);int64_t pos=0;S.mix(v.data(),4800,pos,false,false,true,false);bool same=true;for(int i=0;i<2*4800;++i)if(v[i]!=plain[i])same=false;CHECK(same);}
  // matching loudness: measure, step, measure... lands within 0.3 LU of -14
  S.mst.set.v[mfx::P_LGAIN]=0;S.mst.changed=true;
  int32_t got=S.measure_song();int passes=0;
  while(passes<5&&S.match_step(-140,got)){got=S.measure_song();++passes;}
  printf("loudness match: %.1f LUFS after %d steps (limiter gain %.1f dB)\n",got/10.0,passes,mfx::value(mfx::P_LGAIN,S.mst.set.v[mfx::P_LGAIN])/10.0);
  CHECK(std::abs(got+140)<=3&&passes>=1);
  // too loud already: the input gain comes down instead
  S.mst.set.v[mfx::P_LGAIN]=200;S.mst.changed=true;got=S.measure_song();CHECK(got>-90);
  for(int k=0;k<5&&S.match_step(-230,got);++k)got=S.measure_song();
  CHECK(std::abs(got+230)<=5&&mfx::value(mfx::P_LGAIN,S.mst.set.v[mfx::P_LGAIN])==0&&mfx::value(mfx::P_INPUT,S.mst.set.v[mfx::P_INPUT])<0);
  // the song file keeps it all
  apply_preset(S.mst.set,4);S.mst.set.solo=2;S.mst.set.target=1;S.mst.set.dither=false;S.mst.set.comp_on=false;
  char text2[4096];const unsigned n2=S.save_text(text2,sizeof text2);
  Studio* U=new Studio();U->mem=S.mem;U->reset();CHECK(!U->mst.set.on);
  CHECK(U->load_text(text2,n2));
  CHECK(U->mst.set.on&&U->mst.set.solo==2&&U->mst.set.target==1&&!U->mst.set.dither&&!U->mst.set.comp_on&&U->mst.set.eq_on);
  bool all=true;for(int p=0;p<mfx::P_COUNT;++p)if(U->mst.set.v[p]!=S.mst.set.v[p])all=false;CHECK(all);
  // an older song (no mastering lines) opens with mastering off
  U->reset();CHECK(U->load_text("MOKI STUDIO 1\nBPM=90\n",22)&&!U->mst.set.on&&U->bpm==90);
  delete U;}
 // a stereo WAV read one channel at a time
 {uint8_t w[44+8*4];Studio::wav_header(w,2,32);for(int i=0;i<8;++i){Studio::put16(w+44+4*i,uint16_t(int16_t(100*i)));Studio::put16(w+46+4*i,uint16_t(int16_t(-7*i)));}
  for(int pick:{-1,0,1,5}){WavReader r;r.pick=pick;std::vector<int16_t> got;r.feed(w,sizeof w,[&](int16_t v){got.push_back(v);return true;});
   CHECK(got.size()==8&&r.channels==2);
   for(int i=0;i<8;++i)CHECK(got[i]==(pick<0?int16_t((100*i-7*i)/2):pick==0?int16_t(100*i):int16_t(-7*i)));}}

 // ---- time text
 char t[32];studio::time_text(t,sizeof t,48000*61+24000);CHECK(std::strcmp(t,"1:01.500")==0);
 studio::time_text(t,sizeof t,-48000);CHECK(std::strcmp(t,"-0:01.000")==0);

 // ---- nothing leaks
 S.reset();CHECK(live_pages==0);

 std::printf("%s: %d checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
