// ATTRIB, SPARE and the CHECKDISK switches (0.46.0). Included by storage_shell.inc after the storage helpers.
// Attributes: R read-only, H hidden, S system (kept safe: it has a spare copy, checked at boot), A archive.
// Everything here works on C: (JoeFS) only; B: (FAT32) keeps its own attributes and is not changed by these commands.
namespace attribx{
void letters(uint8_t a,char* out){out[0]=(a&jfs::attr_archive)?'A':' ';out[1]=(a&jfs::attr_system)?'S':' ';out[2]=(a&jfs::attr_hidden)?'H':' ';out[3]=(a&jfs::attr_readonly)?'R':' ';out[4]=0;}
uint8_t bit_for(char c){switch(jfs::fold(c)){case 'R':return jfs::attr_readonly;case 'H':return jfs::attr_hidden;case 'S':return jfs::attr_system;case 'A':return jfs::attr_archive;}return 0;}
void show(unsigned id){
 char l[5],p[1024];letters(jfs::attrs(filesystem.entries()[id]),l);
 if(!filesystem.path(id,p,sizeof p))return;
 say("  ");say(l);say("  ");say(p);say("\n");
}
bool in_spare(unsigned id){const int d=filesystem.spare_dir(false);if(d<0)return false;return id==unsigned(d)||filesystem.entries()[id].parent==unsigned(d);}
unsigned list[jfs::capacity],list_n=0;
void collect(unsigned id,bool tree,unsigned depth=0){
 if(list_n<jfs::capacity)list[list_n++]=id;
 if(!tree||filesystem.entries()[id].kind!=2||depth>jfs::capacity)return;
 for(unsigned i=1;i<jfs::capacity;++i){const auto& e=filesystem.entries()[i];if(e.kind&&e.parent==id)collect(i,true,depth+1);}
}
void attrib_help(){
 say("ATTRIB [+R|-R] [+H|-H] [+S|-S] [+A|-A] [PATH OR PATTERN] [/T]\n");
 say("  R READ-ONLY: CANNOT BE CHANGED, DELETED OR RENAMED.\n");
 say("  H HIDDEN: NOT SHOWN BY DIR OR IN THE FILE LISTS (DIR /A SHOWS IT).\n");
 say("  S SYSTEM: PROTECTED LIKE R, AND MOKI 64 KEEPS A SPARE COPY AND PUTS IT BACK IF THE FILE IS DAMAGED OR LOST. -S FIRST TO CHANGE IT.\n");
 say("  A ARCHIVE: A MARK FOR YOU (BACKUPS).   /H /S /R /A ALSO WORK AS +H +S +R +A; /-H TURNS ONE OFF.\n");
 say("  /T DOES FOLDERS TOO: EVERYTHING INSIDE. ATTRIB ALONE LISTS THIS FOLDER; ATTRIB NAME LISTS ONE ITEM.\n");
}
bool attrib(int argc,char** a){
 auto& fs=filesystem;uint8_t add=0,clear=0;bool tree=false;const char* target=nullptr;
 for(int i=1;i<argc;++i){
  const char* t=a[i];const size_t n=jfs::length(t);
  if(n==2&&(t[0]=='+'||t[0]=='-')&&bit_for(t[1])){(t[0]=='+'?add:clear)|=bit_for(t[1]);}
  else if(n==2&&t[0]=='/'&&jfs::fold(t[1])=='T')tree=true;
  else if(n==2&&t[0]=='/'&&t[1]=='?'){attrib_help();return true;}
  else if(n==2&&t[0]=='/'&&bit_for(t[1])&&!(target&&false)){add|=bit_for(t[1]);}
  else if(n==3&&t[0]=='/'&&t[1]=='-'&&bit_for(t[2])){clear|=bit_for(t[2]);}
  else if(!target)target=t;
  else{say("USE ATTRIB [+R -R +H -H +S -S +A -A] [PATH] [/T]. TYPE ATTRIB /? FOR HELP.\n");return true;}
 }
 if(add&clear){say("THE SAME ATTRIBUTE CANNOT BE TURNED ON AND OFF AT ONCE.\n");return true;}
 if(!fs.mounted){storage_error();return true;}
 // which items
 list_n=0;
 if(!target||!*target){
  if(!add&&!clear)for(unsigned i=1;i<jfs::capacity;++i){const auto& e=fs.entries()[i];if(e.kind&&e.parent==fs.cwd)collect(i,tree);}
  else{say("NAME THE FILE OR FOLDER TO CHANGE. ATTRIB +R NOTES.TXT\n");return true;}
 }else if(mokie::has_pattern(target)){
  char prefix[1024],leaf[256];const size_t len=jfs::length(target);size_t split=len;
  if(len>=sizeof prefix||len>=sizeof leaf+sizeof prefix){say("PATH TOO LONG.\n");return true;}
  while(split&&target[split-1]!='/'&&target[split-1]!='\\'&&target[split-1]!=':')--split;
  jfs::copy(prefix,target,split);prefix[split]=0;
  if(len-split>=sizeof leaf){say("PATTERN TOO LONG.\n");return true;}
  jfs::copy(leaf,target+split,len-split+1);
  const int d=fs.resolve(prefix);
  if(d<0||fs.entries()[d].kind!=2){storage_error();return true;}
  for(unsigned i=1;i<jfs::capacity;++i){const auto& e=fs.entries()[i];if(e.kind&&e.parent==unsigned(d)&&mokie::filename_match(leaf,e.name))collect(i,tree);}
 }else{
  const int id=fs.resolve(target);
  if(id<0){storage_error();return true;}
  if(id==0){say("THE TOP FOLDER HAS NO ATTRIBUTES.\n");return true;}
  collect(unsigned(id),tree);
 }
 if(!list_n){say("NO MATCHING FILES.\n");return true;}
 if(!add&&!clear){for(unsigned k=0;k<list_n;++k)if(!in_spare(list[k]))show(list[k]);return true;}
 unsigned changed=0;
 for(unsigned k=0;k<list_n;++k){
  const unsigned id=list[k];if(in_spare(id)){say("THE SPARE FOLDER IS LOOKED AFTER BY MOKI 64; LEFT ALONE.\n");continue;}
  uint8_t ad=add;if(fs.entries()[id].kind==2&&(ad&jfs::attr_system)){if(!tree&&k==0&&list_n==1){}ad&=uint8_t(~jfs::attr_system);if(!ad&&!clear)continue;}
  const uint8_t before=jfs::attrs(fs.entries()[id]);
  if(!fs.set_attr(id,ad,clear)){storage_error();say("STOPPED. ");number(changed);say(" CHANGED BEFORE THAT.\n");return true;}
  if(jfs::attrs(fs.entries()[id])!=before)++changed;
 }
 number(changed);say(changed==1?" ITEM CHANGED.\n":" ITEMS CHANGED.\n");
 return true;
}
// ---- spare copies -----------------------------------------------------------------------------------------
void spare_report(const char* path,const char* what){say("  ");say(path);say(" ");say(what);say(".\n");}
void spare_summary(const jfs::Fs::SpareResult& r,bool fix){
 number(r.checked);say(r.checked==1?" SYSTEM FILE":" SYSTEM FILES");say(" CHECKED: ");number(r.good);say(" GOOD");
 if(r.repaired){say(", ");number(r.repaired);say(fix?" REPAIRED":" TO REPAIR");}
 if(r.damaged){say(", ");number(r.damaged);say(" DAMAGED OR MISSING");}
 say(".\n");
}
bool spare_command(int argc,char** a){
 if(!filesystem.mounted){storage_error();return true;}
 bool fix=false;
 if(argc==2&&jfs::same(a[1],"FIX"))fix=true;
 else if(argc>2||(argc==2&&!jfs::same(a[1],"CHECK"))){say("USE SPARE (CHECK) OR SPARE FIX. ATTRIB +S NAME MAKES A SYSTEM FILE AND ITS SPARE COPY.\n");return true;}
 const auto r=filesystem.check_spares(fix,spare_report);
 if(!r.checked)say("NO SYSTEM FILES YET. ATTRIB +S NAME PROTECTS A FILE AND KEEPS A SPARE COPY OF IT.\n");
 else spare_summary(r,fix);
 if(r.damaged&&!fix)say("TYPE SPARE FIX TO REPAIR WHAT CAN BE REPAIRED.\n");
 return true;
}
// Quietly at start-up: repair from spares; speak only if something was wrong.
void spare_boot_check(){
 if(!filesystem.mounted)return;
 const auto r=filesystem.check_spares(true,spare_report);
 if(r.repaired||r.damaged){say("SPARE COPIES: ");spare_summary(r,true);}
}
}
