// Host test for the engine sound (include/synth.hpp).
#include "synth.hpp"
#include <cmath>
#include <cstdio>
#include <vector>
static unsigned checks=0,bad=0;
static void ok(bool b,const char* w){++checks;if(!b){++bad;printf("FAILED: %s\n",w);}}
static double level(const std::vector<int16_t>& s,size_t from){double t=0;for(size_t i=from;i<s.size();++i)t+=double(s[i])*s[i];return std::sqrt(t/double(s.size()-from));}
static double at(const std::vector<int16_t>& s,size_t from,double hz){double c=0,d=0;for(size_t i=from;i<s.size();++i){const double w=2*M_PI*hz*double(i)/48000;c+=s[i]*std::cos(w);d+=s[i]*std::sin(w);}return std::sqrt(c*c+d*d)*2/double(s.size()-from);}
static std::vector<int16_t> play(synth::Engine& e,unsigned n){std::vector<int16_t> s(n);synth::make(e,48000,n,[&](unsigned i,int16_t v){s[i]=v;});return s;}
int main(int argc,char** argv){
 synth::Engine e;
 auto quiet=play(e,4800);ok(level(quiet,0)==0,"nothing asked for is silence");
 for(unsigned hz:{40u,80u,150u,300u}){
  e=synth::Engine{};synth::set(e,hz*16,60,0);auto s=play(e,96000);
  ok(e.loud==60,"the loudness arrives");ok(std::abs(int(e.pitch)-int(hz*16))<24,"the pitch arrives");
  const double f=double(e.pitch)/16;
  ok(at(s,48000,f)>4*at(s,48000,f*1.23),"the pitch is what was asked for");
  ok(level(s,48000)>800&&level(s,48000)<20000,"it can be heard and does not overload");
 }
 e=synth::Engine{};synth::set(e,100*16,30,0);auto a=play(e,96000);e=synth::Engine{};synth::set(e,100*16,90,0);auto b=play(e,96000);
 ok(level(b,48000)>2.5*level(a,48000),"louder is louder");
 synth::set(e,0,0,0);auto c=play(e,9600);ok(level(c,8000)<=1,"it goes away again");
 int jump=0;for(size_t i=1;i<c.size();++i)jump=std::max(jump,std::abs(c[i]-c[i-1]));ok(jump<9000,"no click when it stops");
 e=synth::Engine{};synth::set(e,99999,999,999);auto d=play(e,96000);ok(e.want_pitch==6400&&e.want_loud==100&&e.want_noise==100,"limits hold");
 for(auto v:d)if(v>32000||v<-32000){ok(false,"clipped");break;}
 if(argc>1){                                                            // a file to listen to: start, throttle up, down, stop
  FILE* f=fopen(argv[1],"wb");std::vector<int16_t> all;e=synth::Engine{};
  const unsigned p[][3]={{25*16,30,5},{60*16,60,15},{110*16,90,35},{70*16,55,30},{25*16,30,5},{0,0,0}};
  for(auto& q:p){synth::set(e,q[0],q[1],q[2]);auto s=play(e,96000);all.insert(all.end(),s.begin(),s.end());}
  const uint32_t n=uint32_t(all.size()*2),r=n+36;auto w32=[&](uint32_t v){fwrite(&v,4,1,f);};auto w16=[&](uint16_t v){fwrite(&v,2,1,f);};
  fwrite("RIFF",4,1,f);w32(r);fwrite("WAVEfmt ",8,1,f);w32(16);w16(1);w16(1);w32(48000);w32(96000);w16(2);w16(16);fwrite("data",4,1,f);w32(n);fwrite(all.data(),2,all.size(),f);fclose(f);
 }
 printf("Engine sound tests %s: %u checks\n",bad?"FAILED":"passed",checks);return bad?1:0;
}
