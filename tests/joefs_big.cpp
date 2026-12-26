// The big file list (0.90.0): room for 8191 files and folders and 64 deleted ones. Checked against the file system of 0.89.1 (OLD_JOEFS):
// a small drive stays one that it can use, a big one is refused by it untouched, and a power cut at any moment of the change loses nothing.
#include "joefs64.hpp"
#define jfs oldjfs
#include OLD_JOEFS
#undef jfs
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <map>
#include <chrono>
#include <random>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
using Bytes=std::vector<uint8_t>;
struct Mem{Bytes b;int at=-1,calls=0;int torn=0;
 explicit Mem(uint64_t n):b(n*4096){}
 static bool rd(void* p,uint64_t k,void* o){auto& m=*(Mem*)p;if((k+1)*4096>m.b.size())return false;memcpy(o,&m.b[k*4096],4096);return true;}
 static bool wr(void* p,uint64_t k,const void* i){auto& m=*(Mem*)p;if((k+1)*4096>m.b.size())return false;if(m.at>=0&&m.calls>=m.at){if(m.calls++==m.at&&m.torn)memcpy(&m.b[k*4096],i,size_t(m.torn));return false;}++m.calls;memcpy(&m.b[k*4096],i,4096);return true;}
 static bool fl(void* p){auto& m=*(Mem*)p;if(m.at>=0&&m.calls>=m.at){++m.calls;return false;}++m.calls;return true;}
 jfs::Device dev(){return {this,rd,wr,fl};}
 oldjfs::Device old(){return {this,rd,wr,fl};}};
static jfs::Fs fs,two;static oldjfs::Fs old;
constexpr uint64_t now0=1794787200;static uint64_t now=now0;static uint64_t clk(){return now;}
template<class F> std::map<std::string,std::string> all(F& f){std::map<std::string,std::string> r;char p[1100];
 for(unsigned i=1;i<sizeof f.banks[0].entries/sizeof f.banks[0].entries[0];++i){const auto& e=f.entries()[i];if(!e.kind)continue;CHECK(f.path(i,p,sizeof p));std::string s=e.kind==2?"<DIR>":std::string(e.size,'\0');
  if(e.kind==1&&e.size)CHECK(f.read_at(i,0,s.data(),s.size()));s+="|"+std::string((const char*)e.reserved,32);r[p]=s;}
 return r;}
template<class F> unsigned kept(F& f){unsigned n=0;for(const auto& r:f.recovery_array())if(r.file.kind)++n;return n;}
static std::string body(unsigned k){std::string s((k*7919)%9000,'\0');for(size_t i=0;i<s.size();++i)s[i]=char(k*31+i*17);return s;}
static bool put(jfs::Fs& f,const std::string& p,const std::string& s){return f.store_text(p.c_str(),s.data(),s.size());}
static void sound(jfs::Fs& f){const auto a=f.accounting();CHECK(a.reconciles());CHECK(a.available==f.free_blocks());}
int main(){
 fs.clock=two.clock=clk;old.clock=clk;
 auto mem=std::make_unique<Mem>(40000);auto& m=*mem;
 // 1. A drive made and used by 0.89.1
 CHECK(old.format_blank(m.old()));CHECK(old.grow(40000));
 for(unsigned d=0;d<5;++d)CHECK(old.create(("/D"+std::to_string(d)).c_str(),true));
 for(unsigned i=0;i<100;++i){const auto s=body(i);CHECK(old.store_text(("/D"+std::to_string(i%5)+"/f"+std::to_string(i)).c_str(),s.data(),s.size()));}
 CHECK(old.set_attr(unsigned(old.resolve("/D1/f1")),4,0));
 for(unsigned i=10;i<16;++i)CHECK(old.protected_delete(("/D"+std::to_string(i%5)+"/f"+std::to_string(i)).c_str(),now));
 const auto first=all(old);
 CHECK(fs.mount(m.dev()));CHECK(!fs.big&&fs.nb==40000);CHECK(all(fs)==first);CHECK(kept(fs)==6);sound(fs);
 // the new one changes it, the old one carries on
 CHECK(put(fs,"/D2/from new","hello"));CHECK(fs.protected_delete("/D0/f20",now));CHECK(old.mount(m.old()));CHECK(all(old)==all(fs));CHECK(kept(old)==7);
 CHECK(old.store_text("/D2/from old","there",5));CHECK(fs.mount(m.dev()));CHECK(all(old)==all(fs));CHECK(!fs.fewer_files());
 {unsigned n=0;auto keep=m.b;while(fs.create(("/TEMP/x"+std::to_string(n)).c_str()))++n;CHECK(fs.accounting().files+fs.accounting().directories==255);CHECK(strstr(fs.error,"GROW FILES"));CHECK(old.mount(m.old()));CHECK(all(old)==all(fs));m.b=keep;CHECK(fs.mount(m.dev()));}
 puts("PASS small layout: 0.89.1 and this one take turns on the same drive");
 // 2. The change, with the power cut at every write and flush (whole and torn blocks)
 const auto files=all(fs);const Bytes base=m.b;
 m.calls=0;CHECK(fs.more_files());const int steps=m.calls;CHECK(fs.big);CHECK(all(fs)==files);CHECK(kept(fs)==7);sound(fs);CHECK(!fs.more_files());
 {const Bytes same=m.b;CHECK(!old.mount(m.old()));CHECK(m.b==same);CHECK(!old.format_blank(m.old()));CHECK(m.b==same);}   // 0.89.1 refuses it and writes nothing
 CHECK(two.mount(m.dev()));CHECK(two.big&&two.valid[0]&&two.valid[1]);CHECK(all(two)==files);sound(two);
 const Bytes done=m.b;
 unsigned cuts=0,stayed=0;
 for(int torn:{0,512,2048,3584})for(int at=0;at<steps;++at){
  if(at>40&&at<steps-40&&(at%97||torn))continue;                       // the long middle is all the same kind of block
  m.b=base;m.at=-1;CHECK(fs.mount(m.dev()));m.calls=0;m.at=at;m.torn=torn;CHECK(!fs.more_files());m.at=-1;
  CHECK(two.mount(m.dev()));CHECK(all(two)==files);CHECK(kept(two)==7);sound(two);if(!two.big)++stayed;
  const bool was_big=two.big;
  CHECK(put(two,"/after","cut"));CHECK(two.mount(m.dev()));CHECK(two.big==was_big&&!two.super_split&&two.super_valid[0]);
  if(!was_big){CHECK(old.mount(m.old()));CHECK(all(old)==all(two));CHECK(two.more_files());}
  CHECK(two.remove("/after",false));CHECK(all(two)==files);++cuts;}
 printf("PASS %u power cuts during the change (%u of them left the old layout): nothing lost, and it goes on from there\n",cuts,stayed);
 // 0.89.1 started in the middle of the change (superblock 1 new, 0 old): it sees and keeps its own drive
 m.b=base;memcpy(&m.b[4096],&done[4096],4096);CHECK(old.mount(m.old()));CHECK(all(old)==files);CHECK(old.store_text("/late","x",1));
 CHECK(fs.mount(m.dev()));CHECK(!fs.big&&fs.super_split);CHECK(all(fs)==all(old));CHECK(put(fs,"/later","y"));CHECK(!memcmp(&m.b[0],&m.b[4096],4096));
 // 3. Filling the big one
 m.b=done;CHECK(fs.mount(m.dev()));unsigned n=0;const auto t0=std::chrono::steady_clock::now();unsigned made=0;
 for(unsigned d=0;d<8;++d)CHECK(fs.create(("/TEMP/dir"+std::to_string(d)).c_str(),true));
 while(fs.create(("/TEMP/dir"+std::to_string(n%8)+"/file number "+std::to_string(n)).c_str())){++n;++made;}
 const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count()/made;
 auto a=fs.accounting();CHECK(a.files+a.directories==8191);CHECK(strstr(fs.error,"8191"));sound(fs);
 CHECK(put(fs,"/TEMP/dir3/file number 3","now it has something in it"));CHECK(!fs.create("/TEMP/DIR3/FILE NUMBER 11"));CHECK(!strcmp(fs.error,"NAME ALREADY EXISTS."));
 CHECK(two.mount(m.dev()));CHECK(all(two)==all(fs));for(const auto& [k,v]:files)CHECK(all(two).count(k));
 printf("PASS 8191 files and folders; making one took %.2f ms on average here\n",ms);
 // 64 deleted files kept, the 65th refused; expiry leaves notes; all come back
 for(unsigned i=0;i<57;++i)CHECK(fs.protected_delete(("/TEMP/dir"+std::to_string(i%8)+"/file number "+std::to_string(i)).c_str(),now));
 CHECK(kept(fs)==64);CHECK(!fs.protected_delete("/TEMP/dir2/file number 66",now));CHECK(!strcmp(fs.error,"RECOVERY CATALOG FULL. FILE LEFT INTACT."));CHECK(fs.resolve("/TEMP/dir2/file number 66")>0);
 CHECK(two.mount(m.dev()));CHECK(kept(two)==64);CHECK(two.restore(63));
 CHECK(!fs.fewer_files());CHECK(strstr(fs.error,"255"));
 // one snapshot damaged: the other is used, and CHECKDISK /F's repair brings both back
 {const Bytes keep=m.b;for(unsigned k=0;k<2;++k){m.b=keep;CHECK(fs.mount(m.dev()));m.b[fs.bank_at[k]*4096+300000]^=1;CHECK(two.mount(m.dev()));CHECK(!two.valid[k]&&two.valid[1-k]);unsigned fixed=0;CHECK(two.repair_metadata(fixed)&&fixed==1);CHECK(two.mount(m.dev())&&two.valid[0]&&two.valid[1]);}
  m.b=keep;m.b[7]^=1;CHECK(two.mount(m.dev())&&two.big&&!two.super_valid[0]);unsigned fixed=0;CHECK(two.repair_metadata(fixed));CHECK(two.mount(m.dev())&&two.super_valid[0]&&two.super_valid[1]);m.b=keep;}
 // 4. Changes in the big layout, power cut at every step: the state before or the state after, never anything else
 m.b=done;CHECK(fs.mount(m.dev()));for(unsigned i=0;i<700;++i)CHECK(fs.create(("/TEMP/n"+std::to_string(i)).c_str()));CHECK(put(fs,"/TEMP/n650",body(5)));
 const Bytes start=m.b;const auto before=all(fs);cuts=0;
 for(unsigned op=0;op<7;++op){
  const auto act=[&](jfs::Fs& f){switch(op){case 0:return f.create("/TEMP/new thing");case 1:return put(f,"/TEMP/n650",body(77));case 2:return f.rename("/TEMP/n650","/D1/moved");case 3:return f.remove("/TEMP/n10",false);
   case 4:return f.copy_file("/TEMP/n650","/D3/copy");case 5:return f.protected_delete("/TEMP/n650",now);default:return f.restore(2);}};
  m.b=start;m.at=-1;CHECK(fs.mount(m.dev()));m.calls=0;CHECK(act(fs));const int c=m.calls;const auto after=all(fs);CHECK(after!=before);
  for(int torn:{0,512})for(int at=0;at<c;++at){m.b=start;CHECK(fs.mount(m.dev()));m.calls=0;m.at=at;m.torn=torn;CHECK(!act(fs));m.at=-1;CHECK(two.mount(m.dev()));const auto s=all(two);CHECK(s==before||s==after);sound(two);++cuts;}
 }
 printf("PASS %u power cuts during changes in the big layout\n",cuts);
 // 5. And back, with entries, folders, kept files and the current folder in the high places
 m.b=start;CHECK(fs.mount(m.dev()));CHECK(fs.create("/High",true));CHECK(fs.resolve("/High")>=256);CHECK(put(fs,"/High/inside",body(9)));CHECK(fs.create("/High/deeper",true));CHECK(put(fs,"/High/deeper/x",body(8)));
 for(unsigned i=0;i<700;++i)if(i%9)CHECK(fs.remove(("/TEMP/n"+std::to_string(i)).c_str(),false));
 for(unsigned i=0;i<7;++i)CHECK(fs.restore(i));for(unsigned i=0;i<8;++i)CHECK(put(fs,"/TEMP/k","kept"+std::to_string(i))&&fs.protected_delete("/TEMP/k",now));
 CHECK(fs.chdir("/High/deeper"));CHECK(fs.cwd>=256);
 const auto wide=all(fs);const Bytes full=m.b;m.calls=0;CHECK(fs.fewer_files());const int back=m.calls;CHECK(!fs.big);CHECK(all(fs)==wide);char p[1100];CHECK(fs.path(fs.cwd,p,sizeof p)&&!strcmp(p,"C:\\High\\deeper"));sound(fs);
 CHECK(old.mount(m.old()));CHECK(all(old)==wide);CHECK(kept(old)==8);CHECK(old.accounting().reconciles());CHECK(old.restore(3,"/back"));CHECK(fs.mount(m.dev()));CHECK(all(fs)==all(old));CHECK(fs.more_files());CHECK(two.mount(m.dev())&&two.big&&all(two)==all(old));
 cuts=0;for(int torn:{0,512,2048})for(int at=0;at<back;++at){m.b=full;CHECK(fs.mount(m.dev()));m.calls=0;m.at=at;m.torn=torn;CHECK(!fs.fewer_files());m.at=-1;CHECK(two.mount(m.dev()));CHECK(all(two)==wide);
  if(old.mount(m.old())){CHECK(!two.big);CHECK(all(old)==wide);}else CHECK(two.big);
  CHECK(put(two,"/after","cut"));CHECK(two.mount(m.dev()));CHECK(!two.super_split);++cuts;}
 printf("PASS %u power cuts on the way back; 0.89.1 then opens the drive and finds everything\n",cuts);
 // 6. No room for the new list: refused, nothing written
 m.b=base;CHECK(fs.mount(m.dev()));while(true){const uint64_t f=fs.free_blocks();if(f<700)break;const uint64_t k=f/2>400?f/2:400;std::string s(k*4096,'z');if(!put(fs,"/TEMP/fill"+std::to_string(f),s))break;}
 {const Bytes same=m.b;CHECK(!fs.more_files());CHECK(fs.mounted&&!fs.big&&m.b==same);}
 // 7. Thousands of changes by chance beside a plain list, with new mounts in between
 m.b=done;CHECK(fs.mount(m.dev()));std::mt19937 r(7);std::map<std::string,std::string> want;for(unsigned i=0;i<6000;++i){const std::string q="/TEMP/r"+std::to_string(r()%900);const unsigned w=r()%10;
  if(w<6){const auto s=body(r()%500);CHECK(put(fs,q,s));want[q]=s;}
  else if(w<8){CHECK(fs.remove(q.c_str(),false)==(want.erase(q)==1));}
  else if(w<9){const std::string t="/TEMP/r"+std::to_string(r()%900);if(want.count(q)&&!want.count(t)){CHECK(fs.rename(q.c_str(),t.c_str()));want[t]=want[q];want.erase(q);}}
  else if(i%50==9){CHECK(fs.mount(m.dev()));CHECK(fs.valid[0]&&fs.valid[1]);}}
 for(const auto& [k,v]:want){const int id=fs.resolve(k.c_str());CHECK(id>0);std::string s(fs.entries()[id].size,'\0');if(s.size())CHECK(fs.read_at(unsigned(id),0,s.data(),s.size()));CHECK(s==v);}
 sound(fs);printf("PASS 6000 changes by chance\nALL BIG FILE LIST TESTS PASSED\n");return 0;
}
