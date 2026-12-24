// Recently used files (0.28.0): the three newest for Wordsmith and for Bookkeeper, listed at the
// top of each program's File menu. Kept in C:\SYSTEM\RECENT.TXT as WORDSMITH=path and
// BOOKKEEPER=path lines, newest first. Like the Control Panel's settings, the file is written
// half a second after a change (recent_tick), not during the save that caused it, and saving the
// file that is already at the top changes nothing at all. Included by tuey.inc.
namespace recent{
enum App{WORDSMITH,BOOKKEEPER,APPS};
constexpr int keep=3;
constexpr unsigned path_max=1024;
const char* const keys[APPS]={"WORDSMITH","BOOKKEEPER"};
char path[APPS][keep][path_max];
bool loaded=false,pending=false;uint64_t pending_at=0;
char text[APPS*keep*(path_max+16)+64];
}
#include "accounts_core.inc"
// recent_file lives in accounts_core.inc (0.55.0: one list per person)
int recent_count(int app){int n=0;while(n<recent::keep&&recent::path[app][n][0])++n;return n;}
// Read RECENT.TXT the first time the list is needed (C: may not be ready earlier).
void recent_load(){
 if(recent::loaded||!filesystem.mounted)return;
 recent::loaded=true;
 const int id=filesystem.resolve(recent_file);
 if(id<0||filesystem.entries()[id].kind!=1)return;
 const uint64_t n=filesystem.entries()[id].size;
 if(!n||n>=sizeof recent::text||!filesystem.read_at(unsigned(id),0,recent::text,size_t(n)))return;
 recent::text[n]=0;
 for(char* p=recent::text;*p;){
  char* e=p;while(*e&&*e!='\n')++e;const bool more=*e!=0;*e=0;
  if(e>p&&e[-1]=='\r')e[-1]=0;
  char* eq=p;while(*eq&&*eq!='=')++eq;
  if(*eq&&p[0]!='#'){
   *eq=0;const char* value=eq+1;
   for(int a=0;a<recent::APPS;++a){
    if(!jfs::same(p,recent::keys[a])||!value[0])continue;
    const int k=recent_count(a);
    if(k<recent::keep)copystr(recent::path[a][k],value,recent::path_max);
   }
  }
  p=more?e+1:e;
 }
}
bool recent_save(){
 if(!filesystem.mounted)return false;
 char* t=recent::text;t[0]=0;const unsigned cap=sizeof recent::text;
 append(t,cap,"# Files opened or saved most recently, newest first (Wordsmith and Bookkeeper File menus)\n");
 for(int a=0;a<recent::APPS;++a)for(int k=0;k<recent_count(a);++k){append(t,cap,recent::keys[a]);append(t,cap,"=");append(t,cap,recent::path[a][k]);append(t,cap,"\n");}
 if(!filesystem.store_text(recent_file,t,jfs::length(t))){log("RECENT: not saved\n");return false;}
 return true;
}
void recent_changed(){recent::pending=true;recent::pending_at=click_time();}
void recent_flush(){if(recent::pending){recent::pending=false;recent_save();}}
void recent_tick(){if(recent::pending&&folder_elapsed(click_time(),recent::pending_at)>=folder_interval(500))recent_flush();}
// A file was opened or saved: it goes to the top of the program's list.
void recent_add(int app,const char* p){
 if(app<0||app>=recent::APPS||!p||!p[0]||jfs::length(p)>=recent::path_max)return;
 recent_load();
 auto& l=recent::path[app];
 int at=recent::keep-1;
 for(int k=0;k<recent::keep;++k)if(l[k][0]&&jfs::same(l[k],p)){at=k;break;}
 if(at==0&&l[0][0]&&jfs::same(l[0],p)){unsigned i=0;while(p[i]&&l[0][i]==p[i])++i;if(!p[i]&&!l[0][i])return;}   // already newest
 for(int k=at;k>0;--k)copystr(l[k],l[k-1],recent::path_max);
 copystr(l[0],p,recent::path_max);
 recent_changed();
}
// A file on the list could not be opened: take it off.
void recent_remove(int app,const char* p){
 if(app<0||app>=recent::APPS||!p)return;
 recent_load();
 auto& l=recent::path[app];
 for(int k=0;k<recent::keep;++k){
  if(!l[k][0]||!jfs::same(l[k],p))continue;
  for(int j=k;j+1<recent::keep;++j)copystr(l[j],l[j+1],recent::path_max);
  l[recent::keep-1][0]=0;recent_changed();return;
 }
}
const char* recent_path(int app,int k){recent_load();return k>=0&&k<recent_count(app)?recent::path[app][k]:"";}
// The menu label: "1  BUDGET.BKS" (the file name only, shortened to fit).
[[maybe_unused]] void recent_label(int app,int k,char* out,unsigned cap,unsigned room){
 out[0]=0;const char* p=recent_path(app,k);if(!p[0])return;
 const char* leaf=p;for(const char* q=p;*q;++q)if(*q=='\\')leaf=q+1;
 char n[4]={char('1'+k),' ',' ',0};copystr(out,n,cap);
 const unsigned l=unsigned(jfs::length(leaf));
 if(l+3<=room)append(out,cap,leaf);
 else{char cut[128];copystr(cut,leaf,room>6&&room-5<sizeof cut?room-5:4);append(out,cap,cut);append(out,cap,"...");}
}
