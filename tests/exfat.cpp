// Tests include/exfat.hpp through include/bdrive.hpp on image files. Used by test-exfat.sh, which lets other exFAT programs judge the images.
//   exfat IMAGE tree                    everything on it: "D path" or "F path size checksum"
//   exfat IMAGE stress SEED STEPS OUT   random work, checked against a model; OUT gets the tree that should be there
//   exfat IMAGE cut SEED                like stress, but the drive stops writing at a random moment: every file must be its old or its new self
#include "bdrive.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
struct Disk{FILE* f;uint64_t n;long left=-1,writes=0;
 static bool r(void* c,uint64_t s,void* p){return rr(c,s,1,p);}
 static bool w(void* c,uint64_t s,const void* p){return ww(c,s,1,p);}
 static bool rr(void* c,uint64_t s,unsigned k,void* p){auto& d=*static_cast<Disk*>(c);if(s+k>d.n)return false;fseeko(d.f,off_t(s*512),0);return fread(p,512,k,d.f)==k;}
 static bool ww(void* c,uint64_t s,unsigned k,const void* p){auto& d=*static_cast<Disk*>(c);if(s+k>d.n)return false;d.writes++;if(d.left==0)return true;           // the plug is out: nothing more arrives
  if(d.left>0)--d.left;fseeko(d.f,off_t(s*512),0);return fwrite(p,512,k,d.f)==k;}
 static bool fl(void*){return true;}};
static BDrive b;
// Which kind of drive it is, as kernel/drives.inc sees it: FAT16 and FAT32 go through the same tests (0.96.0)
static bool again(const fat32::Device& d){uint8_t s[512];return d.read(d.context,0,s)&&!memcmp(s+3,"EXFAT   ",8)?b.mount_ex(d):b.mount(d);}
static bool twice_ok=false;                              // after a cut a file may be there under its name twice, old and new
static uint64_t mix(uint64_t h,const uint8_t* p,size_t n){for(size_t i=0;i<n;++i)h=(h^p[i])*1099511628211ull;return h;}
constexpr uint64_t h0=1469598103934665603ull;
struct Want{bool dir;uint64_t size,sum;};
using Tree=std::map<std::string,Want>;
static bool tree(Tree& t,uint64_t place,const std::string& at){
 std::vector<fat32::Entry> v;if(!b.list(place,[&](const fat32::Entry& e){v.push_back(e);return true;})){printf("LIST %s: %s\n",at.c_str(),b.error);return false;}
 for(auto& e:v){const std::string p=at+"/"+e.name;if(t.count(p)&&twice_ok)continue;if(t.count(p)){printf("TWICE %s\n",p.c_str());return false;}
  if(e.directory){t[p]={true,0,0};if(!tree(t,e.cluster,p))return false;continue;}
  uint64_t h=h0,n=0;if(!b.file(e,[&](const uint8_t* q,unsigned k){h=mix(h,q,k);n+=k;return true;})||n!=e.size){printf("READ %s: %s\n",p.c_str(),b.error);return false;}
  t[p]={false,e.size,h};
  // the same through Reader, in odd pieces, for small ones
  if(e.size<300000){BDrive::Reader r;b.open_reader(e,r);uint64_t g=h0,left=n;uint8_t x[777];while(left){const unsigned k=left<777?unsigned(left):777;if(!b.read_next(r,x,k)){printf("READER %s\n",p.c_str());return false;}g=mix(g,x,k);left-=k;}if(g!=h){printf("READER DIFFERS %s\n",p.c_str());return false;}}
 }
 return true;}
static void print(const Tree& t,FILE* f){for(auto& [p,w]:t)if(w.dir)fprintf(f,"D %s\n",p.c_str());else fprintf(f,"F %s %llu %016llx\n",p.c_str(),(unsigned long long)w.size,(unsigned long long)w.sum);}
static std::string low(std::string s){for(auto& c:s)c=char(toupper(c));return s;}
static std::string dos(const std::string& p){std::string q="B:"+p;for(auto& c:q)if(c=='/')c='\\';return q;}
#define DIE(...) do{printf(__VA_ARGS__);printf("\n");return 1;}while(0)
int main(int,char** a){
 Disk d{fopen(a[1],"r+b"),0};fseeko(d.f,0,2);d.n=uint64_t(ftello(d.f))/512;
 const fat32::Device dev{&d,d.n,Disk::r,Disk::w,Disk::fl,Disk::rr,Disk::ww};
 if(!again(dev))DIE("MOUNT: %s",b.error);
 const std::string k=a[2];
 if(k=="tree"){Tree t;if(!tree(t,b.root,""))return 1;print(t,stdout);return 0;}
 if(k=="get"){fat32::Entry e;if(!b.resolve(a[3],e))DIE("%s",b.error);FILE* f=fopen(a[4],"wb");if(!b.file(e,[&](const uint8_t* q,unsigned n){return fwrite(q,1,n,f)==n;}))DIE("%s",b.error);fclose(f);return 0;}
 if(k=="put"){FILE* f=fopen(a[3],"rb");fseeko(f,0,2);const uint64_t n=uint64_t(ftello(f));fseeko(f,0,0);if(!b.write_stream(a[4],n,[&](uint8_t* q,unsigned m){return fread(q,1,m,f)==m;})||!b.settle())DIE("%s",b.error);return 0;}
 if(k=="rm"){if(!b.remove(a[3])||!b.settle())DIE("%s",b.error);return 0;}
 if(k=="mv"){if(!b.move(a[3],a[4])||!b.settle())DIE("%s",b.error);return 0;}
 std::mt19937 g(unsigned(atoi(a[3])));const auto R=[&](unsigned n){return unsigned(g()%n);};
 const bool cut=k=="cut";const int steps=cut?30+int(R(40)):atoi(a[4]);
 Tree m;if(!tree(m,b.root,""))return 1;
 std::set<std::string> have;for(auto& x:m)have.insert(low(x.first));
 uint64_t total=b.total_bytes();unsigned full=0,done=0;
 const auto pick=[&](int kind)->std::string{std::vector<const std::string*> v;for(auto& x:m)if(kind==2||x.second.dir==(kind==1))v.push_back(&x.first);return v.empty()?"":*v[R(unsigned(v.size()))];};
 const auto name=[&]{const char* set="abcdefghijkLMNOP 0123456789-_()&'!+,;=[]~";std::string s;const unsigned n=R(12)==0?60+R(190):3+R(24);for(unsigned i=0;i<n;++i)s+=set[R(41)];while(s[0]==' ')s.erase(0,1);while(!s.empty()&&s.back()==' ')s.pop_back();if(s.empty())s="x";if(R(3))s=s.substr(0,240)+".Txt";return s;};
 const auto depth=[](const std::string& p){int n=0;for(char x:p)n+=x=='/';return n;};
 Tree old;std::string touched;
 for(int i=0;i<steps;++i){
  if(cut&&i==steps-1-int(R(3))&&d.left<0){d.left=1+long(R(12));}
  const bool out=d.left==0;if(!out)old=m;
  const unsigned what=R(100);
  if(what<45){                                                      // save a file, new or over an old one
   std::string p;if(R(4)==0)p=pick(0);if(p.empty()){p=pick(1);if(p.size()>400||R(3)==0)p="";p+="/"+name();}
   if(have.count(low(p))&&(!m.count(p)||m[p].dir))continue;
   uint64_t n=R(10)==0?0:R(5)==0?R(3000000):R(60000);if(R(40)==0&&!cut)n=total/8+R(1000000);if(R(9)==0)n=n/512*512;
   uint32_t s=g();uint64_t h=h0;
   const bool ok=b.write_stream(dos(p).c_str(),n,[&](uint8_t* q,unsigned z){for(unsigned j=0;j<z;++j){s=s*1664525u+1013904223u;q[j]=uint8_t(s>>24);}h=mix(h,q,z);return true;});
   if(!ok){if(strstr(b.error,"FULL")){++full;continue;}DIE("SAVE %s: %s",p.c_str(),b.error);}
   m[p]={false,n,h};have.insert(low(p));
  }else if(what<60){std::string p=pick(1);if(depth(p)>6||p.size()>400)p="";p+="/"+name();if(have.count(low(p)))continue;
   if(!b.make_dir(dos(p).c_str())){if(strstr(b.error,"FULL")){++full;continue;}DIE("FOLDER %s: %s",p.c_str(),b.error);}m[p]={true,0,0};have.insert(low(p));
  }else if(what<80){std::string p=pick(R(4)?0:1);if(p.empty())continue;bool any=false;for(auto& x:m)if(x.first.rfind(p+"/",0)==0)any=true;
   const bool ok=b.remove(dos(p).c_str());if(ok==any)DIE("DELETE %s: %s, but it %s",p.c_str(),b.error,any?"is not empty":"should work");
   if(ok){m.erase(p);have.erase(low(p));}
  }else if(what<97){const std::string p=pick(2);if(p.empty())continue;std::string q;
   if(R(2)){q=p.substr(0,p.rfind('/'))+"/"+(R(5)?name():p.substr(p.rfind('/')+1));if(R(4)==0){q=p;for(auto& x:q)if(&x>&q[q.rfind('/')])x=char(R(2)?toupper(x):tolower(x));}}
   else{q=pick(1);if(q.size()>400||depth(q)>5)q="";q+="/"+name();}
   const bool dir=m[p].dir,inside=dir&&(q+"/").rfind(p+"/",0)==0&&q!=p,is=have.count(low(q))&&low(q)!=low(p);
   const bool ok=b.move(dos(p).c_str(),dos(q).c_str());
   if(!ok&&strstr(b.error,"FULL")){++full;continue;}
   if(ok==(inside||is))DIE("MOVE %s TO %s: %s",p.c_str(),q.c_str(),b.error);
   if(ok&&q!=p){Tree t;for(auto it=m.begin();it!=m.end();)if(it->first==p||it->first.rfind(p+"/",0)==0){t[q+it->first.substr(p.size())]=it->second;have.erase(low(it->first));it=m.erase(it);}else ++it;for(auto& x:t){m.insert(x);have.insert(low(x.first));}}
  }else if(what<99&&!cut){const std::string p=pick(0);if(p.empty())continue;const std::string q="/copy "+name();if(have.count(low(q)))continue;
   if(!b.copy_file(dos(p).c_str(),dos(q).c_str())){if(strstr(b.error,"FULL")){++full;continue;}DIE("COPY %s: %s",p.c_str(),b.error);}m[q]=m[p];have.insert(low(q));
  }else{if(!b.settle())DIE("SETTLE %s",b.error);if(R(2)){const bool dirty=b.ex.was_dirty;if(!again(dev)||(b.ex.was_dirty&&!dirty&&d.left<0))DIE("AGAIN: %s",b.error);}}
  ++done;
  if(cut&&d.left==0)break;                                          // the step in which the plug was pulled: old is before it, m after it
  if(!cut&&R(60)==0){Tree t;if(!tree(t,b.root,""))return 1;if(t.size()!=m.size())DIE("STEP %d: %zu things instead of %zu",i,t.size(),m.size());for(auto& x:m){auto y=t.find(x.first);if(y==t.end()||y->second.size!=x.second.size||y->second.sum!=x.second.sum||y->second.dir!=x.second.dir)DIE("STEP %d: %s is wrong",i,x.first.c_str());}
   uint64_t f1,f2;if(!b.free_bytes(f1))return 1;b.ex.free_count=b.fat.free_count=0xffffffff;b.free_bytes(f2);if(f1!=f2)DIE("FREE SPACE COUNTED WRONG");}
 }
 if(!cut){if(!b.settle())DIE("%s",b.error);FILE* f=fopen(a[5],"w");print(m,f);fclose(f);printf("%u steps, %zu things, full %u times, %ld writes, clusters %u of %u sectors\n",done,m.size(),full,d.writes,b.is_ex?b.ex.clusters:b.fat.clusters,b.is_ex?b.ex.spc:b.fat.spc);return 0;}
 // after the cut: what was not touched is there, and what was is old or new
 if(d.left<0)return 0;
 if(!again(dev))DIE("AFTER THE CUT: %s",b.error);
 d.left=-1;twice_ok=true;Tree t;if(!tree(t,b.root,""))return 1;
 const auto eq=[](const Want& x,const Want& y){return x.dir==y.dir&&x.size==y.size&&x.sum==y.sum;};
 for(auto& x:old){const bool stays=m.count(x.first)&&eq(m[x.first],x.second);auto y=t.find(x.first);if(stays){if(y==t.end()||!eq(y->second,x.second))DIE("LOST %s",x.first.c_str());}else if(y!=t.end()&&!eq(y->second,x.second)&&!(m.count(x.first)&&eq(m[x.first],y->second)))DIE("DAMAGED %s",x.first.c_str());
  if(y==t.end()&&!stays&&m.count(x.first))DIE("NEITHER OLD NOR NEW %s",x.first.c_str());}
 for(auto& x:t)if(!old.count(x.first)&&!(m.count(x.first)&&eq(m[x.first],x.second)))DIE("STRANGE %s",x.first.c_str());
 // moved things: at one of the two places at least
 for(auto& x:old)if(!t.count(x.first)&&!m.count(x.first)&&m.size()==old.size()){unsigned n=0;for(auto& y:m)if(!old.count(y.first))++n;unsigned k=0;for(auto& y:t)if(!old.count(y.first))++k;if(k<n)DIE("LOST ON THE WAY %s",x.first.c_str());}
 return 0;
}
