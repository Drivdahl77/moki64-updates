// MOKI 64 0.110.0: after an image was put back, the files that were saved since then come from the nightly backup (BACKUP\NIGHTLY\LATEST).
// kernel/rescue.inc uses it, on the thumb drive's screen, while nothing else touches drive C.
// Which ones: a file that is newer in LATEST than on drive C; and one that drive C does not have, if a whole nightly backup was made after the image
// (LAST.TXT says when) or the file itself is younger than the image. So an image that is newer than the nightly backup keeps what it has, and what was
// deleted before the image stays deleted. Nothing on drive C is ever removed. Each file is stored whole or not at all, with its own date: whatever
// interrupts it, it can simply be done again, and the next nightly backup sees that they are the same.
#pragma once
#include "nightly.hpp"
namespace nb{
struct Node{uint16_t up;char name[126];};
struct CatchUp{
 jfs::Fs* fs=nullptr;smb::Client* cl=nullptr;Item* item=nullptr;unsigned item_most=0;Node* node=nullptr;unsigned node_most=0;uint8_t* buf=nullptr;   // buf: 64 KB
 uint64_t image=0;bool after=false;                                         // when the image was made; is the nightly backup younger?
 unsigned files=0,failed=0;uint64_t bytes=0,newest=0;const char* fatal=nullptr;char why_name[160]="",why[100]="";
 inline static uint64_t date=0;static uint64_t its_date(){return date;}
 bool dead()const{return cl->status==0xffffffffu;}
 bool lost(){fatal="The Dell stopped answering.";return false;}
 void bad(const char* n,const char* w){if(!failed){why_name[0]=why[0]=0;put(why_name,sizeof why_name,n);put(why,sizeof why,w);}++failed;}
 static uint64_t unix_of(uint64_t w){const uint64_t s=w/10000000ull;return s<=11644473600ull+315532800ull?0:s-11644473600ull;}      // 1980 stands for "no date"
 bool full(unsigned k,char* o,unsigned cap){                                 // the folder k below LATEST, as \A\B; false: too long
  uint16_t way[40];unsigned n=0;for(;k;k=node[k].up){if(n==40)return false;way[n++]=uint16_t(k);}
  o[0]=0;unsigned l=0;while(n){const char* s=node[way[--n]].name;l+=unsigned(jfs::length(s))+1;if(l>=cap)return false;put(o,cap,"\\");put(o,cap,s);}return true;}
 // Never from the Dell, whatever lies there: accounts, keys, saved logins, this backup's own note.
 bool stays(const char* p)const{
  for(const char* x:never)if(jfs::same(p,x))return true;
  const char* c="C:\\TEMP\\";unsigned i=0;while(c[i]&&jfs::fold(p[i])==jfs::fold(c[i]))++i;if(!c[i])return true;
  c="C:\\SPARE\\";i=0;while(c[i]&&jfs::fold(p[i])==jfs::fold(c[i]))++i;return !c[i];}
 static constexpr const char* never[6]={"C:\\SMB.KEY","C:\\WIFI.KEY","C:\\SYSTEM\\USERS.TXT","C:\\SYSTEM\\USERS.BAK","C:\\SYSTEM\\NIGHTLY.TXT","C:\\SYSTEM\\SMB.KEY"};
 // Was there a whole nightly backup after the image?
 bool look(uint64_t made){
  image=made;after=false;smb::FileId id;uint64_t size=0;
  if(!cl->create(mark,0x00120089u,1,0x40,0,id,&size))return !dead()||lost();
  char t[32];const int r=cl->read(id,0,reinterpret_cast<uint8_t*>(t),sizeof t-1);if(r<0&&dead())return lost();cl->close(id);if(dead())return lost();
  uint64_t v=0;for(int i=0;i<r&&t[i]>='0'&&t[i]<='9';++i)v=v*10+uint64_t(t[i]-'0');after=v>=made&&v;return true;}
 bool fetch(const char* from,const char* to,const Item& e,const char* folder){
  if(!fs->make_dirs(folder)){bad(e.name,fs->error);return !fs->failed;}
  smb::FileId id;uint64_t size=0;if(!cl->create(from,0x00120089u,1,0x40,0,id,&size)){if(dead())return lost();bad(e.name,"the Dell would not open it");return true;}
  uint64_t at=0;unsigned have=0,used=0;bool line=true;
  uint64_t (*const was)()=fs->clock;date=unix_of(e.written);fs->clock=its_date;
  const bool ok=size==e.size&&fs->store_stream(to,size,[&](uint8_t* o,unsigned n){
   for(unsigned d=0;d<n;){
    if(used==have){const uint64_t left=size-at;const int r=left?cl->read(id,at,buf,left<65536?unsigned(left):65536u):0;if(r<=0){line=!dead();return false;}have=unsigned(r);used=0;at+=have;}
    while(d<n&&used<have)o[d++]=buf[used++];}
   return true;});
  fs->clock=was;
  if(!line)return lost();
  cl->close(id);if(dead())return lost();
  if(ok){++files;bytes+=size;return true;}
  bad(e.name,size!=e.size?"it changed on the Dell meanwhile":fs->error);
  if(fs->failed){fatal="Drive C could not be written.";return false;}
  return true;}
 // bring=false: only counts (files, bytes, newest). `tell` hears of every file. False: fatal says why; it can be done again from the start.
 template<class Tell> bool run(bool bring,Tell tell){
  files=failed=0;bytes=newest=0;fatal=nullptr;why[0]=why_name[0]=0;unsigned nodes=1;node[0].up=0;node[0].name[0]=0;
  for(unsigned k=0;k<nodes;++k){
   char sub[300],dir[600],p[900],c[900];if(!full(k,sub,230)){bad(node[k].name,"its folders are nested too deeply");continue;}
   dir[0]=0;put(dir,sizeof dir,latest);put(dir,sizeof dir,sub);
   unsigned n=0;bool many=false;
   if(!cl->list(dir,[&](const smb::DirEntry& d){if(n>=item_most){many=true;return false;}auto& e=item[n++];e.longer=jfs::length(d.name)>=sizeof node[0].name;e.name[0]=0;put(e.name,sizeof e.name,d.name);e.size=d.size;e.written=d.written;e.dir=d.dir;return true;})){
    if(dead())return lost();
    if(!k&&(cl->status==smb::ST_NOT_FOUND||cl->status==smb::ST_PATH_NOT_FOUND))return true;                        // there is no nightly backup
    bad(k?node[k].name:"LATEST","the Dell would not show the folder");continue;}
   if(many)bad(k?node[k].name:"LATEST","there are too many files in it");
   for(unsigned i=0;i<n;++i){
    const Item& e=item[i];if(e.longer){bad(e.name,"its name is too long");continue;}
    if(e.dir){if(nodes==node_most||nodes==65535){bad(e.name,"there are too many folders");continue;}node[nodes].up=uint16_t(k);node[nodes].name[0]=0;put(node[nodes].name,sizeof node[0].name,e.name);++nodes;continue;}
    c[0]=0;put(c,sizeof c,"C:");put(c,sizeof c,sub);put(c,sizeof c,"\\");put(c,sizeof c,e.name);if(stays(c))continue;
    const uint64_t t=unix_of(e.written);const int id=fs->resolve(c);
    if(id>=0){const auto& l=fs->entries()[id];const uint8_t a=jfs::attrs(l);
     if(l.kind!=1){bad(e.name,"there is a folder with its name");continue;}
     if((a&jfs::attr_hidden)&&(a&jfs::attr_system))continue;
     if(t<=jfs::modified(l)+2)continue;}
    else if(!after&&t<=image)continue;
    if(t>newest)newest=t;
    if(!bring){++files;bytes+=e.size;continue;}
    p[0]=0;put(p,sizeof p,dir);put(p,sizeof p,"\\");put(p,sizeof p,e.name);char f[320]="";put(f,sizeof f,"C:");put(f,sizeof f,sub[0]?sub:"\\");
    if(!fetch(p,c,e,f)){if(!fatal)fatal="Drive C could not be written.";return false;}
    tell();}}
  return true;}
};
}
