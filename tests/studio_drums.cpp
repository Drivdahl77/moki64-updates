// Host tests for the drum machine (0.34.0, apps/studio/drums.hpp and its place in the engine):
// every style is well formed; the kit is made the same every time; which bars play what; swing and
// the human feel; drums rendered in any block sizes (as playback, looping and Mix down cut them) are
// the same, sample for sample; the open hi-hat is cut by the next hat; the song file keeps it all.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include "../apps/studio/engine.hpp"
using namespace studio;
static int checks=0,failures=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAILED line %d: %s\n",__LINE__,#c);}}while(0)
static long live=0;
static int16_t* alloc_page(void*){++live;return (int16_t*)std::malloc(page_frames*2);}
static void free_page(void*,int16_t* p){--live;std::free(p);}
static Studio S;

int main(){
 namespace dz=drums;
 // ---- every style: rows of exactly 16 steps (or empty), only . s x X
 for(int st=0;st<dz::style_count;++st)for(int k=0;k<dz::kinds;++k)for(int v=0;v<dz::voices;++v){
  const char* r=dz::style_at(st).row[k][v];const size_t n=std::strlen(r);
  bool ok=n==0||n==16;for(size_t i=0;i<n;++i)if(!std::strchr(".sxX",r[i]))ok=false;
  if(!ok)std::printf("style %s, %s, %s: \"%s\"\n",dz::style_at(st).name,dz::kind_name[k],dz::voice_name[v],r);
  CHECK(ok);
 }
 // The style selector offers country and classic-rock grooves only. Old genre indexes remain
 // in the style table so existing songs can still load, but are not offered to new selections.
 {const int expected[]={0,2,3,4,10,11,12,13,14,15,16};
  CHECK(dz::style_choice_count==int(sizeof expected/sizeof expected[0]));
  for(int i=0;i<dz::style_choice_count;++i)CHECK(dz::style_choices[i]==expected[i]);
  CHECK(dz::step_style(0,1)==2&&dz::step_style(2,-1)==0);
  CHECK(dz::step_style(16,1)==0&&dz::step_style(0,-1)==16);
  CHECK(dz::step_style(5,1)==10&&dz::step_style(7,-1)==4);
 }
 // every style has a beat, and an ending with something on the one
 for(int st=0;st<dz::style_count;++st){bool beat=false,one=false;
  for(int v=0;v<dz::voices;++v){const char* b=dz::style_at(st).row[0][v];if(b[0])for(int i=0;i<16;++i)if(b[i]!='.')beat=true;
   const char* e=dz::style_at(st).row[2][v];if(e[0]&&e[0]!='.')one=true;}
  CHECK(beat&&one);}
 S.mem={nullptr,alloc_page,free_page};S.reset();
 auto& d=S.drum;const auto& kit=S.kit;
 CHECK(kit.made&&!d.on&&d.style==0&&d.level==fader_unity&&d.same_as_style());
 // ---- the kit: every sound there, loud, ending in silence, and the same when made again
 for(int v=0;v<dz::voices;++v){uint32_t n;const int16_t* s=kit.sound(v,n);int peak=0;for(uint32_t i=0;i<n;++i)peak=std::max(peak,std::abs(int(s[i])));
  CHECK(n==dz::built_len[v]&&peak>25000&&std::abs(s[n-1])<200);}
 {static dz::Kit again;again.make();bool same=true;for(int v=0;v<dz::voices;++v)for(uint32_t i=0;i<dz::built_len[v];++i)if(again.built[v][i]!=kit.built[v][i])same=false;CHECK(same);}
 // Sample banks use page-backed stereo data, including samples that cross a 4 KB page boundary.
 {auto& sm=S.kit.bank[dz::KICK][1];for(uint32_t i=0;i<3000;++i){CHECK(S.kit.put_channel(sm,i,0,int16_t(1000+i%100)));CHECK(S.kit.put_channel(sm,i,1,int16_t(3000+i%100)));}
  S.kit.bank_loaded=true;CHECK(S.kit.sample_stereo(dz::KICK,1)&&S.kit.sample_length(dz::KICK,1)==3000);
  int16_t l=0,r=0;S.kit.sample_at(dz::KICK,1,2500,l,r);CHECK(l==1000+2500%100&&r==3000+2500%100);
  S.kit.clear_bank();CHECK(!S.kit.bank_loaded&&live==0);}
 // Pattern hit strengths select the matching recorded velocity layer.
 {dz::Part p;p.reset(fader_unity);p.on=true;p.human=false;p.fill_every=0;
  for(int k=0;k<dz::kinds;++k)for(int v=0;v<dz::voices;++v)for(int q=0;q<dz::steps;++q)p.grid[k][v][q]=0;
  p.grid[dz::BEAT][dz::KICK][0]=1;p.grid[dz::BEAT][dz::KICK][4]=2;p.grid[dz::BEAT][dz::KICK][8]=3;
  int layers[3]={-1,-1,-1};p.hits(0,S.bar_frames(),S.bar_frames(),[&](const dz::Hit& h){if(h.v==dz::KICK)layers[h.at/(S.bar_frames()/16)/4]=h.layer;});
  CHECK(layers[0]==0&&layers[1]==1&&layers[2]==2);}
 // the kick is low, the hi-hat high: count zero crossings in the first 50 ms
 {auto crossings=[&](int v){uint32_t n;const int16_t* s=kit.sound(v,n);int c=0;for(uint32_t i=1;i<2400;++i)if((s[i-1]<0)!=(s[i]<0))++c;return c;};
  std::printf("zero crossings in 50 ms: kick %d, snare %d, hat %d\n",crossings(dz::KICK),crossings(dz::SNARE),crossings(dz::HAT));
  CHECK(crossings(dz::KICK)<30&&crossings(dz::HAT)>300);}
 // ---- which bars play what
 d.on=true;d.first=3;d.last=12;d.fill_every=4;d.ending=true;
 CHECK(d.kind_at(0)==-1&&d.kind_at(1)==-1&&d.kind_at(2)==dz::BEAT);           // bar 3 is the first
 CHECK(d.kind_at(5)==dz::FILL&&d.kind_at(6)==dz::BEAT&&d.kind_at(9)==dz::FILL);  // bars 6 and 10: every 4th from bar 3
 CHECK(d.kind_at(11)==dz::ENDING&&d.kind_at(12)==-1);
 d.ending=false;CHECK(d.kind_at(11)==dz::BEAT);d.ending=true;
 d.fill_every=0;CHECK(d.kind_at(5)==dz::BEAT);d.fill_every=4;
 d.last=0;CHECK(d.kind_at(500)!=-1&&d.end_frame(96000)==0);d.last=12;CHECK(d.end_frame(96000)==12u*96000);
 CHECK(S.song_length()==12u*S.bar_frames());
 // ---- hits: on the grid when human feel is off; a crash on the one after a fill
 d.human=false;d.swing=0;d.first=1;d.last=0;d.fill_every=4;
 const uint32_t bar=S.bar_frames(),step=bar/16,beat=bar/4;
 {std::vector<dz::Hit> h;d.hits(0,bar,bar,[&](const dz::Hit& x){h.push_back(x);});
  bool grid=true;int kicks=0;for(auto& x:h){if(x.at%step)grid=false;if(x.v==dz::KICK)++kicks;}
  CHECK(grid&&kicks==3&&h.front().at==0);}
 {bool crash=false;d.hits(int64_t(4)*bar,int64_t(4)*bar+1,bar,[&](const dz::Hit& x){if(x.v==dz::CRASH)crash=true;});CHECK(crash);}
 {bool crash=false;d.hits(int64_t(1)*bar,int64_t(1)*bar+1,bar,[&](const dz::Hit& x){if(x.v==dz::CRASH)crash=true;});CHECK(!crash);}
 // swing 100: the off-beat eighth moves to the last third of the beat (a shuffle)
 d.swing=100;{int64_t at=-1;d.hits(0,beat,bar,[&](const dz::Hit& x){if(x.v==dz::HAT&&x.at>0)at=x.at;});CHECK(at==int64_t(beat/2+beat/6));}
 d.swing=0;
 // human feel: within 3.5 ms and 11% softer at most, and the same every time
 d.human=true;
 {std::vector<dz::Hit> a,b;d.hits(0,int64_t(bar)*4,bar,[&](const dz::Hit& x){a.push_back(x);});d.hits(0,int64_t(bar)*4,bar,[&](const dz::Hit& x){b.push_back(x);});
  bool same=a.size()==b.size();for(size_t i=0;same&&i<a.size();++i)same=a[i].at==b[i].at&&a[i].gain==b[i].gain;CHECK(same);
  bool near=true,moved=false;for(auto& x:a){const int64_t off=x.at%step;const int64_t dist=std::min(off,int64_t(step)-off);if(dist>168)near=false;if(dist)moved=true;
   if(x.gain>dz::cell_gain[3])near=false;}
  CHECK(near&&moved);}
 // ---- render: the same sound in any block sizes (playback, loops and Mix down all cut it differently)
 const uint32_t N=bar*6;
 std::vector<int32_t> L1(N),R1(N),L2(N),R2(N);
 dz::render(d,kit,bar,0,N,L1.data(),R1.data());
 {unsigned seed=7;uint32_t p=0;while(p<N){seed=seed*1103515245+12345;uint32_t n=1+(seed>>16)%3000;if(p+n>N)n=N-p;dz::render(d,kit,bar,p,n,L2.data()+p,R2.data()+p);p+=n;}}
 {bool same=true;for(uint32_t i=0;i<N;++i)if(L1[i]!=L2[i]||R1[i]!=R2[i]){same=false;break;}CHECK(same);}
 {int64_t e=0;for(uint32_t i=0;i<N;++i)e+=std::abs(L1[i]);CHECK(e>int64_t(N)*200);}
 // panned: the ride (right) is louder on the right, the crash (left) on the left
 {CHECK(dz::voice_pan[dz::RIDE]>0&&dz::voice_pan[dz::CRASH]<0);}
 // ---- the open hat is cut by the next hat
 {dz::Part p{};p.reset(fader_unity);p.on=true;p.human=false;p.fill_every=0;
  for(int k=0;k<dz::kinds;++k)for(int v=0;v<dz::voices;++v)for(int s=0;s<16;++s)p.grid[k][v][s]=0;
  p.grid[0][dz::OPEN_HAT][0]=2;p.grid[0][dz::HAT][2]=2;              // open on 1, closed on the next eighth
  std::vector<int32_t> l(bar),r(bar);dz::render(p,kit,bar,0,bar,l.data(),r.data());
  int64_t before=0,after=0;const uint32_t cut=2*step;
  for(uint32_t i=cut-2000;i<cut-500;++i)before+=std::abs(l[i]);
  for(uint32_t i=cut+6000;i<cut+7500;++i)after+=std::abs(l[i]);   // the closed hat is over by then; the open one would still ring
  std::vector<int32_t> l2(bar),r2(bar);p.grid[0][dz::HAT][2]=0;dz::render(p,kit,bar,0,bar,l2.data(),r2.data());
  int64_t ring=0;for(uint32_t i=cut+6000;i<cut+7500;++i)ring+=std::abs(l2[i]);
  std::printf("open hat: %lld before the closed hat, %lld after it, %lld left alone\n",(long long)before,(long long)after,(long long)ring);
  CHECK(before>0&&ring>after*20);}
 // ---- in the mix: the drums follow their fader; nothing plays during a count-in or before bar 1
 {std::vector<int16_t> out(2*4096);int64_t pos=0;d.first=1;d.last=0;d.human=false;
  S.mix(out.data(),4096,pos,false,false,true,false);int peak=0;for(auto x:out)peak=std::max(peak,std::abs(int(x)));CHECK(peak>3000);
  d.level=0;pos=0;S.mix(out.data(),4096,pos,false,false,true,false);peak=0;for(auto x:out)peak=std::max(peak,std::abs(int(x)));CHECK(peak==0);d.level=fader_unity;
  pos=-4096;S.mix(out.data(),4096,pos,false,false,true,false);peak=0;for(auto x:out)peak=std::max(peak,std::abs(int(x)));CHECK(peak==0);
  // looping: a jump back mid-block still hears the drums from where it lands
  S.loop=true;S.loop_in=0;S.loop_out=bar/2;pos=bar/2-1000;
  std::vector<int16_t> o2(2*3000);S.mix(o2.data(),3000,pos,false,true,true,false);
  std::vector<int16_t> o3(2*2000);int64_t q=0;S.mix(o3.data(),2000,q,false,false,true,false);
  bool same=true;for(int i=0;i<2000;++i)if(o2[2*(1000+i)]!=o3[2*i])same=false;CHECK(same);S.loop=false;}
 // ---- the song file
 d.on=true;d.load_style(3);d.level=100;d.swing=70;d.human=false;d.fill_every=8;d.ending=false;d.first=2;d.last=33;d.kit=2;d.grid[1][dz::RIDE][5]=3;
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);
  CHECK(std::strstr(text,"\nDRUMKIT=2\n")!=nullptr&&std::strstr(text,"\nDRUMS=1,3,100,70,0,8,0,2,33\n")!=nullptr&&std::strstr(text,"\nDRUMFILL=")!=nullptr);
  static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,n));
  CHECK(T.drum.on&&T.drum.kit==2&&T.drum.style==3&&T.drum.level==100&&T.drum.swing==70&&!T.drum.human&&T.drum.fill_every==8&&!T.drum.ending&&T.drum.first==2&&T.drum.last==33);
  CHECK(T.drum.grid[1][dz::RIDE][5]==3&&!T.drum.same_as_style());
  bool same=true;for(int k=0;k<3;++k)for(int v=0;v<8;++v)for(int s=0;s<16;++s)if(T.drum.grid[k][v][s]!=d.grid[k][v][s])same=false;CHECK(same);
  T.reset();}
 // a new song's drums are not written at all
 S.reset();{static char text[16384];S.save_text(text,sizeof text);CHECK(!std::strstr(text,"DRUM"));}
 // ---- punch-in: record() keeps only from .. to
 {std::vector<int16_t> in(2*1000);for(int i=0;i<1000;++i)in[2*i]=in[2*i+1]=int16_t(1000+i);
  S.track[0].arm=true;S.begin_edit("Punch-in");S.record(in.data(),1000,0,200,700);S.end_edit();
  CHECK(S.track[0].length==700&&S.sample(0,199)==0&&S.sample(0,200)==1200&&S.sample(0,699)==1699);}
 S.reset();CHECK(live==0);
 std::printf("%s: %d drum checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
