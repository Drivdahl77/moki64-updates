// The search path (0.28.1): folders where a file given by name alone is looked for, in order,
// like PATH in DOS. Ruth uses it ("open guitars.bks"), and so do Wordsmith's and Bookkeeper's
// Open boxes when the name typed is not in the folder shown. Kept in C:\SYSTEM\PATH.TXT, one
// folder per line; set it from the Control Panel (Search Path), the Console (PATH) or Ruth.
// With no PATH.TXT yet, the path is C:\DOCS;C:\DOCS\TUEY;C:\ . Included by tuey.inc.
namespace spath{
constexpr int most=8;constexpr unsigned len=256;
char dir[most][len];int n=0;bool loaded=false;
char text[most*(len+2)+128];
const char* const defaults="C:\\DOCS;C:\\DOCS\\TUEY;C:\\";
char defaults_buf[300];
}
#include "accounts_core.inc"
// search_path_file lives in accounts_core.inc
// 0.66.33: the defaults start with the person's own DOCUMENTS folder (when logged in)
const char* spath_defaults(){
 char mine[200];spath::defaults_buf[0]=0;
 if(user_docs_folder(mine,sizeof mine)){unsigned n=0;for(const char* q=mine;*q&&n+2<sizeof spath::defaults_buf;++q)spath::defaults_buf[n++]=*q;spath::defaults_buf[n++]=';';spath::defaults_buf[n]=0;}
 unsigned n=0;while(spath::defaults_buf[n])++n;
 for(const char* q=spath::defaults;*q&&n+1<sizeof spath::defaults_buf;++q)spath::defaults_buf[n++]=*q;
 spath::defaults_buf[n]=0;return spath::defaults_buf;
}
char sp_up(char c){return c>='a'&&c<='z'?char(c-32):c;}
// " c:/music/ " -> "C:\MUSIC"; "b:" -> "B:\". Returns false (with a reason) if it is not a folder path on C: or B:.
bool search_path_normalize(const char* in,char* out,unsigned cap,const char*& why){
 while(*in==' '||*in=='"')++in;
 unsigned k=0;
 for(;*in&&k+1<cap;++in)out[k++]=*in=='/'?'\\':*in;
 while(k&&(out[k-1]==' '||out[k-1]=='"'))--k;
 out[k]=0;
 if(!k){why="That is empty.";return false;}
 if(k<2||out[1]!=':'){why="A folder in the search path starts with its drive, like C:\\DOCS or B:\\.";return false;}
 out[0]=sp_up(out[0]);
 if(out[0]!='C'&&out[0]!='B'){why="Only drives C: and B: can be searched.";return false;}
 if(k==2){if(cap<4){why="Too long.";return false;}out[2]='\\';out[3]=0;k=3;}
 if(out[2]!='\\'){why="Write the folder from the top of the drive, like C:\\DOCS.";return false;}
 while(k>3&&out[k-1]=='\\')out[--k]=0;
 for(unsigned i=3;i<k;++i)if(out[i]=='\\'&&out[i-1]=='\\'){why="That folder name has \\\\ in it.";return false;}
 if(k>=spath::len){why="That folder path is too long.";return false;}
 return true;
}
bool search_path_folder_exists(const char* p){
 if(is_b_path(p))return b_kind(p)==2;
 if(!filesystem.mounted)return false;
 const int id=filesystem.resolve(p);return id>=0&&filesystem.entries()[id].kind==2;
}
int search_path_index(const char* p){for(int i=0;i<spath::n;++i)if(jfs::same(spath::dir[i],p))return i;return -1;}
// Replace the whole path with "C:\A;C:\B" (semicolons, commas or new lines between folders).
// Nothing changes if any folder is not a proper path.
bool search_path_parse(const char* text,const char*& why){
 char got[spath::most][spath::len];int m=0;
 for(const char* p=text;;){
  const char* e=p;while(*e&&*e!=';'&&*e!=','&&*e!='\n'&&*e!='\r')++e;
  char one[spath::len+8];unsigned l=unsigned(e-p);if(l>=sizeof one)l=sizeof one-1;
  for(unsigned i=0;i<l;++i)one[i]=p[i];one[l]=0;
  bool blank=true;for(unsigned i=0;i<l;++i)if(one[i]!=' '&&one[i]!='"')blank=false;
  if(!blank){
   char norm[spath::len];if(!search_path_normalize(one,norm,sizeof norm,why))return false;
   bool dup=false;for(int i=0;i<m;++i)if(jfs::same(got[i],norm))dup=true;
   if(!dup){if(m>=spath::most){why="The search path holds up to 8 folders.";return false;}copystr(got[m++],norm,spath::len);}
  }
  if(!*e)break;p=e+1;
 }
 for(int i=0;i<m;++i)copystr(spath::dir[i],got[i],spath::len);
 spath::n=m;spath::loaded=true;return true;
}
void search_path_text(char* out,unsigned cap){out[0]=0;for(int i=0;i<spath::n;++i){if(i)append(out,cap,";");append(out,cap,spath::dir[i]);}}
void search_path_load(){
 if(spath::loaded)return;
 const char* why=nullptr;
 if(!filesystem.mounted){search_path_parse(spath_defaults(),why);spath::loaded=false;return;}   // try the file again once C: is ready
 spath::loaded=true;
 const int id=filesystem.resolve(search_path_file);
 if(id<0||filesystem.entries()[id].kind!=1){search_path_parse(spath_defaults(),why);return;}
 const uint64_t size=filesystem.entries()[id].size;
 if(size>=sizeof spath::text||(size&&!filesystem.read_at(unsigned(id),0,spath::text,size_t(size)))){search_path_parse(spath_defaults(),why);return;}
 spath::text[size]=0;
 // drop comment lines, then read the rest as a list
 char list[sizeof spath::text];list[0]=0;
 for(char* p=spath::text;*p;){
  char* e=p;while(*e&&*e!='\n')++e;const bool more=*e!=0;*e=0;
  if(p[0]!='#'){append(list,sizeof list,p);append(list,sizeof list,"\n");}
  p=more?e+1:e;
 }
 if(!search_path_parse(list,why))search_path_parse(spath_defaults(),why);
 spath::loaded=true;
}
bool search_path_save(){
 if(!filesystem.mounted)return false;
 char* t=spath::text;t[0]=0;const unsigned cap=sizeof spath::text;
 append(t,cap,"# MOKI 64 search path: folders searched in order for a file given by name alone\n");
 for(int i=0;i<spath::n;++i){append(t,cap,spath::dir[i]);append(t,cap,"\n");}
 if(!filesystem.store_text(search_path_file,t,jfs::length(t))){log("PATH: not saved\n");return false;}
 log("PATH: saved\n");return true;
}
int search_path_count(){search_path_load();return spath::n;}
const char* search_path_dir(int i){search_path_load();return i>=0&&i<spath::n?spath::dir[i]:"";}
bool search_path_set(const char* text,const char*& why){search_path_load();if(!search_path_parse(text,why))return false;search_path_save();return true;}
bool search_path_add(const char* folder,const char*& why){
 search_path_load();
 char norm[spath::len];if(!search_path_normalize(folder,norm,sizeof norm,why))return false;
 if(search_path_index(norm)>=0){why="That folder is already in the search path.";return false;}
 if(spath::n>=spath::most){why="The search path holds up to 8 folders. Take one out first.";return false;}
 copystr(spath::dir[spath::n++],norm,spath::len);search_path_save();return true;
}
bool search_path_remove(int i){search_path_load();if(i<0||i>=spath::n)return false;for(int k=i;k+1<spath::n;++k)copystr(spath::dir[k],spath::dir[k+1],spath::len);--spath::n;search_path_save();return true;}
bool search_path_move(int i,int dir){
 search_path_load();const int j=i+dir;if(i<0||i>=spath::n||j<0||j>=spath::n)return false;
 char t[spath::len];copystr(t,spath::dir[i],spath::len);copystr(spath::dir[i],spath::dir[j],spath::len);copystr(spath::dir[j],t,spath::len);
 search_path_save();return true;
}
void search_path_defaults(){const char* why=nullptr;search_path_load();search_path_parse(spath_defaults(),why);search_path_save();}
// folder + name -> full path; false if too long
bool sp_join(char* out,unsigned cap,const char* folder,const char* name){
 const unsigned a=unsigned(jfs::length(folder)),b=unsigned(jfs::length(name));
 if(a+b+2>=cap)return false;
 copystr(out,folder,cap);if(a>3)append(out,cap,"\\");append(out,cap,name);return true;
}
bool sp_is_file(const char* p){
 if(is_b_path(p))return b_kind(p)==1;
 if(!filesystem.mounted)return false;
 const int id=filesystem.resolve(p);return id>=0&&filesystem.entries()[id].kind==1;
}
// "guitars.bks": the first folder in the path that has it. out gets the full path.
bool search_path_find(const char* name,char* out,unsigned cap,int* where=nullptr){
 search_path_load();
 if(!name||!name[0])return false;
 for(const char* p=name;*p;++p)if(*p=='\\'||*p==':')return false;   // already a path
 for(int i=0;i<spath::n;++i){
  char full[1024];if(!sp_join(full,sizeof full,spath::dir[i],name))continue;
  if(sp_is_file(full)){
   // the name as stored (GUITARS.BKS, not guitars.bks)
   if(!is_b_path(full)){const int id=filesystem.resolve(full);if(id>=0){char real[1024];if(filesystem.path(unsigned(id),real,sizeof real)){copystr(out,real,cap);if(where)*where=i;return true;}}}
   copystr(out,full,cap);if(where)*where=i;return true;
  }
 }
 return false;
}
// "guitars" with no type: files in the first folder of the path that has any GUITARS.* that
// `wanted` accepts. Returns how many it found there (the first goes in out).
template<class F> int search_path_find_stem(const char* stem,char* out,unsigned cap,F wanted){
 search_path_load();
 const unsigned sl=unsigned(jfs::length(stem));if(!sl)return 0;
 auto matches=[&](const char* name){
  for(unsigned i=0;i<sl;++i)if(jfs::fold(name[i])!=jfs::fold(stem[i]))return false;
  return name[sl]=='.'&&name[sl+1]!=0&&wanted(name);
 };
 for(int i=0;i<spath::n;++i){
  int found=0;const char* folder=spath::dir[i];
  if(is_b_path(folder)){
   b_list(folder,[&](const char* name,bool d,uint32_t){if(!d&&matches(name)){if(!found)sp_join(out,cap,folder,name);++found;}return true;});
  }else if(filesystem.mounted){
   const int f=filesystem.resolve(folder);if(f<0||filesystem.entries()[f].kind!=2)continue;
   for(unsigned k=1;k<jfs::capacity;++k){const auto& e=filesystem.entries()[k];if(e.kind!=1||e.parent!=unsigned(f)||!matches(e.name))continue;if(!found)sp_join(out,cap,folder,e.name);++found;}
  }
  if(found)return found;
 }
 return 0;
}
// For Ruth and the Console: "C:\DOCS, C:\DOCS\TUEY and C:\"
void search_path_spoken(char* out,unsigned cap){
 search_path_load();out[0]=0;
 for(int i=0;i<spath::n;++i){if(i)append(out,cap,i+1==spath::n?" and ":", ");append(out,cap,spath::dir[i]);}
}
