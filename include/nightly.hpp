// MOKI 64 0.109.0: the nightly backup. This file holds what does not touch hardware: when a backup is due, the settings file
// (C:\SYSTEM\NIGHTLY.TXT) and the copying itself, one small step at a time. kernel/nightly.inc gives it turns from the desktop loop.
//
// On the Dell (Z:), in BACKUP\NIGHTLY:
//   LATEST\...               drive C as it was at the last backup. Only what is new or changed crosses the network.
//   LAST.TXT                 when the last whole backup began (UTC seconds); include/catchup.hpp asks after an image was put back
//   OLDER\2026-12-29 ...\    what LATEST held before: files that were changed or deleted since. MOKI never removes anything here.
// How a changed file is found: its copy carries the date of the original. Another size or date: it is copied. The same size and
// another date: the contents are compared first. A new copy arrives as UNFINISHED.TMP; only when it is complete does the old copy
// move to OLDER and the new one take its name, so a broken connection never costs a good copy.
#pragma once
#include "joefs64.hpp"
#include "smb.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
namespace nb{
// ---- when --------------------------------------------------------------------------------------------------------------
// Everything in local seconds since 1970. The last moment that had this time of day (minute = 0..1439).
inline int64_t last_slot(int64_t local,unsigned minute){const int64_t day=local/86400*86400,s=day+int64_t(minute)*60;return s<=local?s:s-86400;}
// ok: when the last complete backup began (0: never). A date from the future comes from a clock that was wrong once.
inline bool due(int64_t local,unsigned minute,int64_t ok){if(ok>local+26*3600)ok=0;return ok<last_slot(local,minute);}
// "3", "3:00", "3 AM", "3:00PM", "15:30" (the words may come as one or two arguments). -1: not a time.
inline int parse_time(const char* a,const char* b=""){
 char t[24];unsigned n=0;const char* both[2]={a,b};for(const char* p:both)for(;*p;++p)if(*p!=' '&&*p!='.'){if(n+1>=sizeof t)return -1;t[n++]=*p>='a'&&*p<='z'?char(*p-32):*p;}t[n]=0;
 unsigned i=0,h=0,m=0,d=0;while(t[i]>='0'&&t[i]<='9'&&d<2){h=h*10+unsigned(t[i++]-'0');++d;}if(!d)return -1;
 if(t[i]==':'){++i;for(d=0;d<2;++d,++i){if(t[i]<'0'||t[i]>'9')return -1;m=m*10+unsigned(t[i]-'0');}}
 if(m>59)return -1;
 if(t[i]=='A'||t[i]=='P'){const bool pm=t[i]=='P';if(t[++i]=='M')++i;if(t[i]||h<1||h>12)return -1;h=h%12+(pm?12:0);}
 if(t[i]||h>23)return -1;
 return int(h*60+m);
}
// ---- the settings file ------------------------------------------------------------------------------------------------------
struct Config{bool on=false;unsigned minute=180;int64_t ok=0,hold=0;char result[200]="";};
inline void put(char* o,unsigned cap,const char* s){unsigned n=unsigned(jfs::length(o));while(*s&&n+1<cap)o[n++]=*s++;o[n]=0;}
inline void num(char* o,unsigned cap,uint64_t v,unsigned wide=1){char t[24];unsigned k=0;do{t[k++]=char('0'+v%10);v/=10;}while(v);while(k<wide)t[k++]='0';char r[25];unsigned n=0;while(k)r[n++]=t[--k];r[n]=0;put(o,cap,r);}
inline void parse(const char* t,unsigned n,Config& c){
 c=Config{};
 for(unsigned at=0;at<n;){
  unsigned e=at;while(e<n&&t[e]!='\n')++e;unsigned q=at;while(q<e&&t[q]!='=')++q;
  char k[16],v[200];unsigned l=0;for(unsigned i=at;i<q&&l+1<sizeof k;++i)k[l++]=t[i];k[l]=0;
  l=0;for(unsigned i=q+1;i<e&&l+1<sizeof v;++i)if(t[i]!='\r')v[l++]=t[i];v[l]=0;at=e+1;
  if(jfs::same(k,"NIGHTLY"))c.on=jfs::same(v,"ON");
  else if(jfs::same(k,"TIME")){const int m=parse_time(v);if(m>=0)c.minute=unsigned(m);}
  else if(jfs::same(k,"LAST")){int64_t x=0;for(unsigned i=0;v[i]>='0'&&v[i]<='9'&&i<15;++i)x=x*10+(v[i]-'0');c.ok=x;}
  else if(jfs::same(k,"HOLD")){int64_t x=0;for(unsigned i=0;v[i]>='0'&&v[i]<='9'&&i<15;++i)x=x*10+(v[i]-'0');c.hold=x;}      // drive C came from an image made then, and the files saved since are not back: no backup now
  else if(jfs::same(k,"RESULT")){c.result[0]=0;put(c.result,sizeof c.result,v);}
 }
}
inline unsigned render(const Config& c,char* o,unsigned cap){
 o[0]=0;put(o,cap,"# The nightly backup of drive C to the Dell. Change it with NIGHTLY in the Console.\nNIGHTLY=");put(o,cap,c.on?"ON":"OFF");
 put(o,cap,"\nTIME=");num(o,cap,c.minute/60,2);put(o,cap,":");num(o,cap,c.minute%60,2);
 put(o,cap,"\nLAST=");num(o,cap,uint64_t(c.ok<0?0:c.ok));if(c.hold>0){put(o,cap,"\nHOLD=");num(o,cap,uint64_t(c.hold));}put(o,cap,"\nRESULT=");put(o,cap,c.result);put(o,cap,"\n");return unsigned(jfs::length(o));
}
// ---- the copying --------------------------------------------------------------------------------------------------------------
constexpr const char* top="BACKUP",* home="BACKUP\\NIGHTLY",* latest="BACKUP\\NIGHTLY\\LATEST",* older="BACKUP\\NIGHTLY\\OLDER",* unfinished="BACKUP\\NIGHTLY\\UNFINISHED.TMP",* mark="BACKUP\\NIGHTLY\\LAST.TXT";
constexpr unsigned path_most=250;                                           // what the client can ask for in one name
inline uint64_t filetime(uint64_t unix_s){return ((unix_s?unix_s:315532800u)+11644473600ull)*10000000ull;}   // a file with no date gets 1980: the first change gives it one
inline bool same_time(uint64_t a,uint64_t b){return (a>b?a-b:b-a)<=20000000ull;}                              // two seconds: what the coarsest disks keep
struct Item{char name[128];uint64_t size,written;bool dir,seen,longer;};
struct Engine{
 jfs::Fs* fs=nullptr;smb::Client* cl=nullptr;Item* item=nullptr;unsigned item_most=0;uint8_t* buf=nullptr;     // buf: 64 KB
 enum Phase{IDLE,START,LIST,ITEMS,COMPARE,TOUCH,COPY,ARRIVED,LEFT,MARK,DONE};
 Phase phase=IDLE;
 uint16_t folder[jfs::capacity];unsigned folders=0,at=0,n=0,scan=0;
 unsigned files=0,looked=0,copied=0,same=0,put_by=0,failed=0;uint64_t sent=0;
 const char* fatal=nullptr;char why_name[160]="",why[80]="";char when[32]="";uint64_t began=0;char made[300]="";
 // the file being worked on
 unsigned cur=0,tries=0;jfs::Entry sig{};smb::FileId id{};bool open=false;uint64_t pos=0;char dst[300]="";
 bool dead()const{return cl->status==0xffffffffu;}
 void bad(const char* name,const char* w){if(!failed){why_name[0]=why[0]=0;put(why_name,sizeof why_name,name);put(why,sizeof why,w);}++failed;}
 const char* reason(){switch(cl->status){case smb::ST_ACCESS_DENIED:return "the Dell does not allow it";case smb::ST_BAD_NAME:return "its name does not work on the Dell";case smb::ST_IN_USE:return "another program is using the copy";default:return "the Dell refused it";}}
 bool stop(const char* w){fatal=w;phase=DONE;return false;}
 bool lost(){open=false;return stop("The Dell stopped answering.");}
 // What stays home: MOKI's keys and the passwords, the spare copies, temporary files, and this backup's own note.
 bool skip(unsigned parent,const jfs::Entry& e)const{
  const uint8_t a=jfs::attrs(e);if(e.kind==1&&(a&jfs::attr_hidden)&&(a&jfs::attr_system))return true;
  if(!parent)return jfs::same(e.name,jfs::spare_dir_name)||jfs::same(e.name,"TEMP")||jfs::same(e.name,"SMB.KEY")||jfs::same(e.name,"WIFI.KEY");
  const auto& p=fs->entries()[parent];
  return !p.parent&&jfs::same(p.name,"SYSTEM")&&(jfs::same(e.name,"USERS.TXT")||jfs::same(e.name,"USERS.BAK")||jfs::same(e.name,"NIGHTLY.TXT"));
 }
 bool where(unsigned i,char* o){                                            // its place in LATEST
  static char p[1100];o[0]=0;if(!fs->path(i,p,sizeof p)||jfs::length(p)-2+jfs::length(latest)>path_most)return false;
  put(o,300,latest);if(p[3]){put(o,300,"\\");put(o,300,p+3);}return true;}
 bool folder_there(const char* p){return cl->make_folder(p)||cl->status==smb::ST_EXISTS;}
 void begin(const char* now,uint64_t utc=0){
  began=utc;                                             // now: "2026-12-29 03-00-12"
  phase=START;folders=at=files=looked=copied=same=put_by=failed=0;sent=0;fatal=nullptr;why[0]=why_name[0]=made[0]=0;open=false;when[0]=0;put(when,sizeof when,now);
  for(unsigned i=1;i<jfs::capacity;++i)files+=fs->entries()[i].kind==1;
 }
 bool drop_open(){if(open){open=false;cl->close(id);if(dead())return false;}return true;}
 void cancel(){if(phase!=IDLE&&phase!=DONE&&!fatal){const bool half=phase==COPY||phase==ARRIVED;if(drop_open()&&half)cl->remove(unfinished,false);}phase=IDLE;}
 // Moves something out of LATEST into tonight's folder in OLDER. `name` is a full name in LATEST.
 bool put_aside(const char* name){
  char to[600]="";put(to,sizeof to,older);put(to,sizeof to,"\\");put(to,sizeof to,when);put(to,sizeof to,name+jfs::length(latest));
  if(jfs::length(to)>path_most){                                            // too long with the date in front: straight into tonight's folder
   const char* b=name;for(const char* q=name;*q;++q)if(*q=='\\')b=q+1;
   to[0]=0;put(to,sizeof to,older);put(to,sizeof to,"\\");put(to,sizeof to,when);put(to,sizeof to,"\\");put(to,sizeof to,b);if(jfs::length(to)>path_most){cl->status=smb::ST_BAD_NAME;return false;}}
  unsigned cut=0;for(unsigned i=0;to[i];++i)if(to[i]=='\\')cut=i;
  char dir[300]="";for(unsigned i=0;i<cut;++i)dir[i]=to[i];dir[cut]=0;
  if(!jfs::same(dir,made)){
   for(unsigned i=unsigned(jfs::length(home))+1;i<=cut;++i)if(dir[i]=='\\'||!dir[i]){const char k=dir[i];dir[i]=0;const bool ok=folder_there(dir);dir[i]=k;if(!ok)return false;}
   made[0]=0;put(made,sizeof made,dir);}
  if(!cl->rename(name,to))return false;
  ++put_by;return true;}
 Item* find(const char* name){for(unsigned i=0;i<n;++i)if(!item[i].longer&&jfs::same(item[i].name,name))return &item[i];return nullptr;}
 bool intact()const{const auto& e=fs->entries()[cur];return e.kind==1&&e.parent==sig.parent&&e.start==sig.start&&e.size==sig.size&&jfs::modified(e)==jfs::modified(sig)&&jfs::same(e.name,sig.name);}
 bool take(uint64_t from,unsigned want){                                    // from C: into buf; from is a multiple of 4096
  return fs->read_run(sig.start+from/4096,(want+4095)/4096,buf);}
 bool next(Phase p){phase=p;return true;}
 // One small piece of work. piece: how many bytes at most cross the network (a multiple of 4096, up to 65536). False: it is over; fatal says why, or is null.
 bool step(unsigned piece){
  if(!fs->mounted&&phase!=IDLE&&phase!=DONE)return stop("Drive C is not there.");
  switch(phase){
  case IDLE:case DONE:return false;
  case START:
   {const char* const need[3]={top,home,latest};for(const char* p:need)if(!folder_there(p))return dead()?lost():stop(cl->status==smb::ST_NO_ROOM?"The Dell's disk is full.":"The Dell does not let MOKI make the backup folder.");}
   folder[0]=0;folders=1;at=0;return next(LIST);
  case LIST:{
   if(at>=folders)return next(MARK);
   const unsigned f=folder[at];if(f&&fs->entries()[f].kind!=2){++at;return true;}
   if(!where(f,dst)){bad(fs->entries()[f].name,"its folders are nested too deeply");++at;return true;}
   n=0;bool many=false;
   if(!cl->list(dst,[&](const smb::DirEntry& d){if(n>=item_most){many=true;return false;}auto& e=item[n++];e.longer=jfs::length(d.name)>=sizeof e.name;e.name[0]=0;put(e.name,sizeof e.name,d.name);e.size=d.size;e.written=d.written;e.dir=d.dir;e.seen=false;return true;})){
    if(dead())return lost();bad(f?fs->entries()[f].name:"C:",reason());++at;return true;}
   if(many){bad(fs->entries()[f].name,"there are too many files in its copy");++at;return true;}
   scan=1;return next(ITEMS);}
  case ITEMS:{
   const unsigned f=folder[at];if(f&&fs->entries()[f].kind!=2){++at;return next(LIST);}
   for(unsigned round=0;scan<jfs::capacity;++scan){
    const auto& e=fs->entries()[scan];if(!e.kind||e.parent!=f||scan==f)continue;
    if(++round>200)return true;
    Item* it=find(e.name);if(it)it->seen=true;
    if(skip(f,e)){if(e.kind==1)++looked;continue;}
    if(!where(scan,dst)){if(e.kind==1)++looked;bad(e.name,"its name with its folders is too long");continue;}
    if(e.kind==2){
     if(it&&!it->dir){if(!put_aside(dst)){if(dead())return lost();bad(e.name,reason());continue;}it=nullptr;}
     if(!it&&!folder_there(dst)){if(dead())return lost();bad(e.name,reason());continue;}
     if(folders<jfs::capacity)folder[folders++]=uint16_t(scan);
     if(it)continue;
     ++scan;return true;}
    ++looked;
    if(it&&it->dir){if(!put_aside(dst)){if(dead())return lost();bad(e.name,reason());continue;}it=nullptr;}
    if(it&&it->size==e.size&&same_time(it->written,filetime(jfs::modified(e)))){++same;continue;}
    cur=scan;sig=e;pos=0;tries=0;++scan;return next(it&&it->size==e.size?COMPARE:COPY);}
   scan=0;return next(LEFT);}
  case COMPARE:{                                                            // the same size, another date
   if(!intact()){return next(COPY);}
   if(!open){if(!cl->create(dst,0x00120089u,1,0x40,0,id)){if(dead())return lost();return next(COPY);}open=true;return true;}
   if(pos>=sig.size){if(!drop_open())return lost();return next(TOUCH);}
   const unsigned k=sig.size-pos<piece?unsigned(sig.size-pos):piece;static uint8_t there[65536];
   unsigned got=0;while(got<k){const int r=cl->read(id,pos+got,there+got,k-got);if(r<=0){if(dead())return lost();break;}got+=unsigned(r);}
   bool equal=got==k&&take(pos,k);for(unsigned i=0;equal&&i<k;++i)equal=there[i]==buf[i];
   if(!equal){pos=0;if(!drop_open())return lost();return next(COPY);}
   pos+=k;return true;}
  case TOUCH:                                                               // only the date was missing
   if(cl->create(dst,0x00100180u,1,0x40,0,id)){cl->set_written(id,filetime(jfs::modified(sig)));if(!dead())cl->close(id);}
   if(dead())return lost();
   ++same;return next(ITEMS);
  case COPY:{
   if(!intact()){                                                           // it was saved again meanwhile: once more from the start
    if(!drop_open())return lost();
    const auto& e=fs->entries()[cur];if(e.kind!=1||e.parent!=sig.parent||!jfs::same(e.name,sig.name))return next(ITEMS);
    if(++tries>3){bad(sig.name,"it was being changed the whole time");return next(ITEMS);}
    sig=e;pos=0;return true;}
   if(!open){
    if(!cl->create(unfinished,0x00120116u,5,0x40,0x80,id)){if(dead())return lost();return stop(cl->status==smb::ST_NO_ROOM?"The Dell's disk is full.":"The Dell does not let MOKI write the backup.");}
    open=true;pos=0;if(sig.size)return true;}
   if(pos<sig.size){
    const unsigned k=sig.size-pos<piece?unsigned(sig.size-pos):piece;
    if(!take(pos,k)){if(!drop_open())return lost();bad(sig.name,"drive C could not read it");return next(ITEMS);}
    for(unsigned d=0;d<k;){const int w=cl->write(id,pos+d,buf+d,k-d);
     if(w<=0){if(dead())return lost();const uint32_t s=cl->status;if(!drop_open())return lost();cl->remove(unfinished,false);if(s==smb::ST_NO_ROOM)return stop("The Dell's disk is full.");cl->status=s;bad(sig.name,reason());return next(ITEMS);}
     d+=unsigned(w);}
    pos+=k;sent+=k;if(pos<sig.size)return true;}
   cl->set_written(id,filetime(jfs::modified(sig)));if(dead())return lost();
   if(!drop_open())return lost();
   return next(ARRIVED);}
  case ARRIVED:{                                                            // all there? Then the old one goes to OLDER and this takes its place
   uint64_t size=0;if(!cl->create(unfinished,0x00120089u,1,0x40,0,id,&size)){if(dead())return lost();bad(sig.name,"the copy did not arrive");return next(ITEMS);}
   cl->close(id);if(dead())return lost();
   if(size!=sig.size){bad(sig.name,"the copy did not arrive whole");return next(ITEMS);}
   Item* it=find(sig.name);
   if(it&&!it->dir&&!put_aside(dst)){if(dead())return lost();bad(sig.name,reason());return next(ITEMS);}
   if(!cl->rename(unfinished,dst)){if(dead())return lost();bad(sig.name,reason());return next(ITEMS);}
   ++copied;return next(ITEMS);}
  case MARK:{                                                               // a whole one: written down on the Dell. Not worth failing for
   char t[24]="";num(t,sizeof t,began);if(began&&cl->create(mark,0x00120116u,5,0x40,0x80,id)){cl->write(id,0,reinterpret_cast<const uint8_t*>(t),unsigned(jfs::length(t)));if(!dead())cl->close(id);}
   if(dead())return lost();
   phase=DONE;return false;}
  case LEFT:{                                                               // in the copy but not on C: any more
   const unsigned f=folder[at];if(f&&fs->entries()[f].kind!=2){++at;return next(LIST);}
   for(;scan<n;++scan)if(!item[scan].seen&&!item[scan].longer){
    char p[600];if(!where(f,p)){break;}put(p,sizeof p,"\\");put(p,sizeof p,item[scan].name);
    if(jfs::length(p)<=path_most&&!put_aside(p)){if(dead())return lost();bad(item[scan].name,reason());}
    ++scan;return true;}
   ++at;return next(LIST);}
  }
  return false;}
 unsigned percent()const{return !files?100:looked>=files?100:unsigned(uint64_t(looked)*100/files);}
};
}
#pragma GCC diagnostic pop
