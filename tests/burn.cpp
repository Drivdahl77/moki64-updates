// Host test of include/burn.hpp (0.85.0): burns pretend discs in a strict pretend burner and reads them back.   burn OUT.iso SOURCES TITLES
#include "burn.hpp"
#include "pretend_burner.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include <functional>
static std::map<std::string,B> store;static const B* cur=nullptr;static long broken_at=-1;static int opens=0;
static bool f_open(const char*p,uint64_t&n){auto i=store.find(p);if(i==store.end()||cur)return false;cur=&i->second;n=cur->size();++opens;return true;}
static bool f_read(uint64_t a,uint8_t*b,unsigned n){if(!cur||a+n>cur->size())abort();if(broken_at>=0&&long(a+n)>broken_at)return false;if(n)memcpy(b,cur->data()+a,n);return true;}
static void f_close(){if(!cur)abort();cur=nullptr;}
static long checks=0;
#define CHECK(x) do{++checks;if(!(x)){printf("FAILED line %d: %s (%s)\n",__LINE__,#x,j.error);exit(1);}}while(0)
static disc::Drive d;static burn::Job j;static uint64_t ms=0;
static unsigned run(){unsigned n=0,last=0;while(j.step(ms)){ms+=20;if(++n>4000000){printf("FAILED: it never ends (%d)\n",int(j.state));exit(1);}const unsigned p=j.percent();if(p>100)exit(1);last=p;}(void)last;if(cur){printf("FAILED: a file was left open\n");exit(1);}return n;}
static B wav(unsigned rate,unsigned ch,unsigned bits,bool flt,unsigned frames,double hz=440){
 B b;const auto p=[&](uint32_t v,int n){for(int i=0;i<n;++i)b.push_back(uint8_t(v>>(8*i)));};const auto s=[&](const char*t){b.insert(b.end(),t,t+4);};
 s("RIFF");p(0,4);s("WAVE");s("LIST");p(5,4);for(int i=0;i<6;++i)b.push_back('x');s("fmt ");p(16,4);p(flt?3:1,2);p(ch,2);p(rate,4);p(rate*ch*bits/8,4);p(ch*bits/8,2);p(bits,2);s("data");p(frames*ch*bits/8,4);
 for(unsigned i=0;i<frames;++i)for(unsigned c=0;c<ch;++c){const double v=.5*sin(6.283185307179586*hz*(c?2:1)*i/rate);if(flt){float f=float(v);uint32_t x;memcpy(&x,&f,4);p(x,4);}else if(bits==8)p(uint32_t(int(v*127)+128),1);else p(uint32_t(int64_t(v*(double(1u<<(bits-1))-1))),int(bits/8));}
 return b;}
static void fresh(Burner&b,bool music){d=disc::Drive{};d.packet=Burner::packet;d.ctx=&b;j.d=&d;j.out=Burner::out;j.files={f_open,f_read,f_close};j.clear();j.music=music;}
int main(int c,char**v){
 memset((void*)&j,0,sizeof j);                                            // 0.88.1: like in the kernel, where no constructors run: everything begins as zeros
 // ---- songs of every kind come out as the same tone ----
 for(unsigned rate:{8000u,11025u,22050u,32000u,44100u,48000u,88200u,96000u,192000u})for(int k=0;k<6;++k){
  const unsigned bits[]={8,16,24,32,32,16},ch[]={2,2,2,2,2,1};const bool fl=k==4;store.clear();store["S"]=wav(rate,ch[k],bits[k],fl,rate*2);static burn::Song s;memset((void*)&s,0,sizeof s);uint64_t n;f_open("S",n);
  burn::Files f{f_open,f_read,f_close};const char*e=s.open(f,n);++checks;if(e||s.out!=88200){printf("FAILED song %u %d: %s\n",rate,k,e?e:"length");return 1;}
  B o(88200*4);for(unsigned a=0;a<88200;a+=588*13)s.make(a,a+588*13>88200?88200-a:588*13,&o[a*4]);f_close();
  double worst=0;for(unsigned i=200;i<88000-200;++i)for(int q=0;q<2;++q){const double want=16383.5*sin(6.283185307179586*440*(q&&ch[k]>1?2:1)*i/44100),got=int16_t(o[i*4+unsigned(q)*2]|o[i*4+unsigned(q)*2+1]<<8);if(fabs(want-got)>worst)worst=fabs(want-got);}
  const double allow=k==0?600:4;++checks;if(worst>allow){printf("FAILED sound: %u Hz kind %d off by %.0f\n",rate,k,worst);return 1;}
 }
 // ---- treble goes through unchanged, and what a CD cannot hold does not fold back (0.89.1) ----
 for(unsigned rate:{48000u,88200u,96000u,192000u})for(const double hz:{1000.0,10000.0,16000.0,19500.0,25000.0,30000.0,40000.0}){
  if(hz>rate*.499)continue;B w=wav(rate,2,24,false,rate);for(unsigned i=0;i<rate;++i){const int v=int(lrint(6000000*sin(6.283185307179586*hz*i/rate)));for(int q=0;q<2;++q)for(int z=0;z<3;++z)w[w.size()-size_t(rate-i)*6+size_t(q)*3+size_t(z)]=uint8_t(v>>(8*z));}
  store.clear();store["S"]=w;static burn::Song s;memset((void*)&s,0,sizeof s);s.fine=true;uint64_t n;f_open("S",n);burn::Files f{f_open,f_read,f_close};CHECK(!s.open(f,n)&&s.out==44100);
  std::vector<int32_t> o(88200);s.make24(0,44100,o.data());f_close();double worst=0;for(unsigned i=500;i<43600;++i){const double e=fabs(o[2*i]-(hz<20000?6000000*sin(6.283185307179586*hz*i/44100):0));if(e>worst)worst=e;}
  ++checks;const double db=20*log10(worst/6000000+1e-12);if(c>3)printf("%u Hz file, tone %.0f: error %.1f dB\n",rate,hz,db);if(db>-80){printf("FAILED treble: %u Hz, tone %.0f: %.1f dB\n",rate,hz,db);return 1;}}
 {store.clear();store["S"]=B(100,1);Burner b;fresh(b,true);CHECK(j.add_song("S")&&j.add_song("nothing")&&!j.tracks);}
 // ---- music CDs ----
 for(int k=0;k<8;++k){
  store.clear();store["C:\\a.wav"]=wav(44100,2,16,false,44100*7+123,300);store["C:\\b.wav"]=wav(48000,1,24,false,48000*5);store["C:\\c.wav"]=wav(44100,2,16,false,1000);
  Burner b;b.full=k&1?5:0;b.no_bufe=k==2;b.implicit=k!=3;b.ua=k==4;b.rw=k==5;if(k==5){b.status=2;b.t.push_back({false,0,B(2352*300),true});}b.sees=k!=6;
  fresh(b,true);CHECK(!j.add_song("C:\\a.wav")&&!j.add_song("C:\\b.wav")&&!j.add_song("C:\\c.wav")&&j.tracks==3&&!cur);
  burn::Media m;CHECK(j.media(m)&&m.in&&m.cd&&m.blank==(k!=5)&&m.rewritable==(k==5)&&(k==5||m.room==359844));
  j.practice=k==7;j.erase_first=k==5;j.begin();CHECK(j.busy());run();
  if(k==7){CHECK(j.state==burn::State::Done&&!j.checked&&b.t.empty()&&b.status==0&&!b.rules&&!b.locked);CHECK(j.media(m)&&m.blank);j.practice=false;j.begin();run();}   // practicing leaves it blank, then for real
  if(j.state!=burn::State::Done||b.rules||b.locked||j.checked!=(k!=6))printf("k %d state %d rules %ld locked %d status %d tracks %zu checked %d songs %u sense %x/%x\n",k,int(j.state),b.rules,b.locked,b.status,b.t.size(),j.checked,d.songs,j.why.key,j.why.asc);
  CHECK(j.state==burn::State::Done&&!b.rules&&!b.locked&&b.status==2&&b.t.size()==3&&j.checked==(k!=6)&&b.speed==2822);
  CHECK(j.took_write&&j.took_end&&j.written&&(j.waits>0)==bool(k&1));
  const B&a=store["C:\\a.wav"];const size_t at=a.size()-size_t(44100*7+123)*4;CHECK(!memcmp(b.t[0].d.data(),&a[at],a.size()-at));for(size_t i=a.size()-at;i<b.t[0].d.size();++i)CHECK(!b.t[0].d[i]);   // to the last bit, then silence
  CHECK(b.t[2].d.size()==300*2352&&b.t[1].d.size()/2352==375);
 }
 // ---- 0.111.0: music CDs with titles, the whole disc in one go ----
 {char t[64];const auto name=[&](const char* a){cdtext::from_name(a,t);return std::string(t);};
  CHECK(name("C:\\MUSIC\\01 - Bartenders_Blues master.wav")=="Bartenders Blues"&&name("Z:\\x.y\\99 Bottles.mp3")=="99 Bottles"&&name("B:\\07 Home.WAV")=="Home"&&name("B:\\3. Home (2).wav")=="Home"&&name("C:\\a master 24-bit.wav")=="a"&&name("C:\\Song (live).wav")=="Song (live)"&&name("C:\\2525.wav")=="2525"&&name("C:\\01.wav")=="01"&&name("C:\\master.wav")=="master"&&name("C:\\Webmaster.wav")=="Webmaster"&&name((std::string("C:\\")+std::string(200,'x')+".wav").c_str())==std::string(63,'x'));}
 const auto say=[](char* to,const std::string& w){burn::copy(to,w.c_str(),64);};
 for(int k=0;k<22;++k){
  store.clear();store["C:\\a.wav"]=wav(44100,2,16,false,44100*7+123,300);store["C:\\b.wav"]=wav(48000,1,24,false,48000*5);store["C:\\c.wav"]=wav(44100,2,16,false,1000);
  Burner b;b.full=k&1?5:0;b.no_bufe=k==2;b.ua=k==4;b.rw=k==5;if(k==5){b.status=2;b.t.push_back({false,0,B(2352*300),true});}b.sees=k!=6;b.says_lead=k!=8;b.tells_titles=k!=9;b.wrong_titles=k==10;
  if(k>=11&&k<19){const int q=(k-11)&3;b.takes=(q&1?2:1)|(q&2?8:4);b.late=k>=15;}
  fresh(b,true);const bool one=k==19;CHECK(!j.add_song("C:\\a.wav"));if(!one)CHECK(!j.add_song("C:\\b.wav")&&!j.add_song("C:\\c.wav"));
  CHECK(j.can_title()==1||b.ua||k==4);
  say(j.text.disc[0],"Bartender's Blues");say(j.text.disc[1],"Joe");for(unsigned i=0;i<j.tracks;++i)say(j.text.song[i][0],"Song number "+std::to_string(i+1)+" with quite a long name");
  CHECK(j.text.any(j.tracks)&&j.text.build(j.tracks));j.titles=true;const unsigned songs=j.tracks;
  j.practice=k==7;j.erase_first=k==5;j.begin();run();
  if(k==7){CHECK(j.state==burn::State::Done&&!j.partly&&b.t.empty()&&!b.status&&!b.rules&&!b.locked);j.practice=false;j.begin();run();}
  if(j.state!=burn::State::Done||b.rules||b.locked||j.checked!=(k!=6))printf("titles, k %d state %d rules %ld status %d tracks %zu checked %d way %u sense %x/%x\n",k,int(j.state),b.rules,b.status,b.t.size(),j.checked,j.way,j.why.key,j.why.asc);
  CHECK(j.state==burn::State::Done&&!b.rules&&!b.locked&&b.status==2&&b.t.size()==songs&&j.checked==(k!=6));
  CHECK(j.shown==(k==6||k==9?0:k==10?-1:1)&&j.percent()==100&&j.done==j.all);
  CHECK(b.titles==B(j.text.pack,j.text.pack+18*j.text.packs));
  const B&a=store["C:\\a.wav"];const size_t at=a.size()-size_t(44100*7+123)*4;CHECK(!memcmp(b.t[0].d.data(),&a[at],a.size()-at));for(size_t i=a.size()-at;i<b.t[0].d.size();++i)CHECK(!b.t[0].d[i]);
  if(!one)CHECK(b.t[2].d.size()==300*2352&&b.t[1].d.size()/2352==375&&b.t[1].first==b.t[0].d.size()/2352+150);
 }
 // it can only say no before anything is written
 for(int k=0;k<8;++k){Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav")&&!j.add_song("C:\\b.wav"));say(j.text.disc[0],"X");CHECK(j.text.build(2));j.titles=true;
  if(k==0)b.takes=0;
  if(k==1){b.takes=0;b.late=true;}
  if(k==2){b.knows_sao=false;CHECK(!j.can_title());}
  if(k==3)store.erase("C:\\b.wav");
  if(k==4)store["C:\\b.wav"]=wav(44100,2,16,false,44100*9);
  if(k==5)b.fail_write=3;
  if(k==6)b.room=600;
  if(k==7)b.fail_write=90;
  j.begin();run();CHECK(j.state==burn::State::Failed&&!b.locked&&!b.rules);CHECK(bool(strstr(j.error,"spoiled"))==(k==5||k==7));CHECK(k<3?bool(strstr(j.error,"No titles")):true);if(k!=5&&k!=7)CHECK(!b.status&&b.titles.empty());
  if(k==0){b.takes=15;j.titles=false;j.begin();run();CHECK(j.state==burn::State::Done&&j.checked&&!b.rules&&b.t.size()==2);}                                // and then without
  store["C:\\b.wav"]=wav(48000,1,24,false,48000*5);}
 // the writing itself: every text comes back out, for the judge too (c>3: a folder for what is on the discs)
 {srand(5);static cdtext::Text x;unsigned full=0,tabs=0;
  for(int k=0;k<400;++k){
   x.clear();const unsigned n=k==0?3:1+unsigned(rand())%99,longest=2+unsigned(rand())%62;const auto word=[&]{std::string w;for(unsigned l=unsigned(rand())%longest;l--;)w+=char(33+rand()%94);return w;};
   if(k==0){say(x.disc[0],"Night Cats II");say(x.song[0][0],"Song of Joy");say(x.song[1][0],"The Hunt");say(x.song[2][0],"Mee Owwww");}
   else{for(auto& d:x.disc)if(rand()%3)say(d,word());if(rand()%3==0)say(x.note,word());for(unsigned i=0;i<n;++i)for(auto& d:x.song[i])if(rand()%3)say(d,rand()%2&&i?x.song[i-1][&d-x.song[i]]:word());}
   const bool any=x.any(n),ok=x.build(n);if(!any){CHECK(!ok);continue;}if(!ok){++full;CHECK(n>15);continue;}
   CHECK(x.packs<=253&&x.pack[18*x.packs-18]==0x8f&&x.matches(x.pack,18*x.packs));
   std::map<int,std::vector<std::string>> got;std::string w;for(unsigned p=0;p+3<x.packs;++p){const uint8_t* q=x.pack+18*p;if(w.empty())CHECK(!q[3]);CHECK(q[3]==(w.size()<15?w.size():15));CHECK(q[2]==p);auto& g=got[q[0]];if(g.size()<=n)CHECK(q[1]==g.size());for(int i=4;i<16;++i)if(q[i])w+=char(q[i]);else{if(w=="\t"){w=g.back();++tabs;}g.push_back(w);w.clear();}}
   CHECK(w.empty());for(auto&[kind,g]:got){CHECK(g.size()>n);for(size_t i=0;i<g.size();++i){const std::string want=i>n?"":kind==0x85?(i?"":x.note):i?x.of(unsigned(i)-1,unsigned(kind)-0x80):x.disc[kind-0x80];CHECK(g[i]==want);}}
   if(c>3){char f[300];snprintf(f,300,"%s/%d.cdt",v[3],k);FILE*o=fopen(f,"wb");fwrite(x.pack,18,x.packs,o);fclose(o);snprintf(f,300,"%s/%d.txt",v[3],k);o=fopen(f,"wb");
    for(unsigned i=0;i<=n;++i)for(unsigned w=0;w<4;++w){const char* s=w==3?(i?"":x.note):i?x.of(i-1,w):x.disc[w];if(s[0])fprintf(o,"%u %u %s\n",i,w,s);}fclose(o);}
  }
  CHECK(full&&tabs);}
 // things that go wrong
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));b.room=400;j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"fit")&&b.t.empty()&&!b.locked);}
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));b.fail_write=9;j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"spoiled")&&j.why.key==3&&j.why.asc==0x0c&&!b.locked);}
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));b.status=2;j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"blank")&&!b.rules);}
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));b.dvd=true;j.begin();run();CHECK(j.state==burn::State::Failed);}
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));b.in=false;j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"gone"));}
 {Burner b;b.no_test=true;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));j.practice=true;j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"practice")&&b.t.empty());}
 {Burner b;fresh(b,true);CHECK(!j.add_song("C:\\a.wav"));store.erase("C:\\a.wav");j.begin();run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"not touched")&&b.t.empty());}
 {Burner b;b.rw=true;b.status=2;fresh(b,false);j.only_erase=true;j.begin();run();CHECK(j.state==burn::State::Done&&b.status==0&&!b.locked&&!b.rules);}
 // ---- discs with files ----
 srand(2);
 for(int k=0;k<14;++k){
  store.clear();Burner b;b.full=k%3?7:0;b.implicit=k&1;fresh(b,false);burn::copy(j.tree.label,"JOES FILES",17);
  std::vector<std::pair<std::string,std::string>> want;                    // on the disc, where from
  const auto file=[&](int p,const std::string&disk,const std::string&src,const char*n,size_t size,int root){B x(size);for(auto&y:x)y=uint8_t(rand());store[src]=x;CHECK(j.tree.add(p,n,false,size,root)>0);want.push_back({disk+"\\"+n,src});};
  burn::copy(j.tree.root[0],"C:\\Users\\joe\\Pictures",512);burn::copy(j.tree.root[1],"B:\\letter to Ruth.txt",512);j.tree.roots=2;
  const int pics=j.tree.add(0,"Pictures",true,0,0);file(0,"D:",j.tree.root[1],"letter to Ruth.txt",777,1);
  const int n=k==0?3:k==1?600:20+rand()%60;std::vector<std::pair<int,std::string>> dirs{{pics,"Pictures"}};
  for(size_t q=0;q<dirs.size()&&q<40;++q){const auto [p,path]=dirs[q];                    // each folder's things one after another, as they are listed
   for(int i=0;i<(q?n/8:n);++i){char nm[100];const int r=rand()%6;if(r==0)snprintf(nm,100,"photo %d.jpg",i);else if(r==1)snprintf(nm,100,"A very long name indeed, of the kind that people give %d.txt",i);else if(r==2)snprintf(nm,100,"noext%d",i);else if(r==3)snprintf(nm,100,"%d.tar.gz",i);else snprintf(nm,100,"Summer Holiday in Montana (%d).JPEG",i);
    if(rand()%9==0&&k){snprintf(nm,100,"Folder %d",i);const int x=j.tree.add(p,nm,true,0,-1);size_t depth=0;for(char ch:path)depth+=ch=='\\';if(depth<5)dirs.push_back({x,path+"\\"+nm});continue;}
    file(p,"D:\\"+path,"C:\\Users\\joe\\"+path+"\\"+nm,nm,i%7==0?0:size_t(rand())%9000,-1);}}
  CHECK(!j.tree.layout());j.begin();run();CHECK(j.state==burn::State::Done&&j.checked&&!b.rules&&!b.locked&&b.t.size()==1&&b.status==2);
  CHECK(d.joliet&&d.files&&!strcmp(d.label,"JOES FILES")&&!d.songs);
  for(auto&[disk,src]:want){disc::Entry e;CHECK(d.resolve(disk.c_str(),e)&&e.size==store[src].size());B x(size_t(e.size)+1);CHECK(d.read(e,0,x.data(),unsigned(e.size)));x.pop_back();CHECK(x==store[src]);}
  if(k==2&&c>2){const std::string to=v[2];FILE*f=fopen(v[1],"wb");fwrite(b.t[0].d.data(),1,b.t[0].d.size(),f);fclose(f);(void)!system(("rm -rf \""+to+"\"").c_str());for(auto&[disk,src]:want){std::string p=to+"/"+disk.substr(3);for(auto&ch:p)if(ch=='\\')ch='/';(void)!system(("mkdir -p \"$(dirname \""+p+"\")\"").c_str());FILE*g=fopen(p.c_str(),"wb");if(!store[src].empty())fwrite(store[src].data(),1,store[src].size(),g);fclose(g);}}
  if(k==3){for(auto&x:b.t[0].d)(void)x;b.t[0].d[size_t(j.tree.item[2].lba)*2048+5]^=1;j.state=burn::State::Look;d.buf_n=0;run();CHECK(j.state==burn::State::Failed&&strstr(j.error,"not right"));}
 }
 {store.clear();Burner b;fresh(b,false);store["C:\\x"]=B(300000,5);burn::copy(j.tree.root[0],"C:\\x",512);j.tree.roots=1;j.tree.add(0,"x",false,300000,0);CHECK(!j.tree.layout());broken_at=200000;j.begin();run();broken_at=-1;CHECK(j.state==burn::State::Failed&&strstr(j.error,"spoiled"));}
 {fresh(*new Burner,false);int p=0;for(int i=0;i<9;++i)p=j.tree.add(p,"deep",true,0,-1);CHECK(j.tree.layout());j.clear();for(unsigned i=1;i<burn::max_items;++i)CHECK(j.tree.add(0,("same start of name "+std::to_string(i)).c_str(),false,0,-1)>0);CHECK(j.tree.add(0,"y",false,0,-1)<0);CHECK(!j.tree.layout());}
 printf("PASS burning: %ld checks\n",checks);
}
