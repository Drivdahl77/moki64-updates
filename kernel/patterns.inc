// One snapshot and matcher for C: and B: file batches.
struct PatternEntry {unsigned id;fat32::Entry file;};
constexpr unsigned pattern_most=2048;                        // files one * can take at a time (256 before 0.90.0)
struct PatternSet {PatternEntry entries[pattern_most];unsigned count;bool on_b;char parent[1024];};
static PatternSet matches;
bool pattern_error(const char* message){say(message);say("\n");return true;}
bool join_name(const char* parent,const char* name,char* result){size_t n=jfs::length(parent),m=jfs::length(name);if(n+m+2>=1024)return false;jfs::copy(result,parent,n);if(n>3)result[n++]='\\';jfs::copy(result+n,name,m+1);return true;}
bool collect_pattern(const char* source,bool directories){
 auto& set=matches;set.count=0;set.on_b=bpath(source);
 char prefix[1024],leaf[256];size_t len=jfs::length(source),split=len;
 if(len>=1024)return filesystem.fail("PATH TOO LONG.");
 while(split&&source[split-1]!='/'&&source[split-1]!='\\'&&source[split-1]!=':')--split;
 jfs::copy(prefix,source,split);prefix[split]=0;
 if(mokie::has_pattern(prefix))return filesystem.fail("WILDCARD DIRECTORIES ARE UNSUPPORTED; USE AN EXPLICIT DIRECTORY.");
 if(len-split>=sizeof leaf)return filesystem.fail("PATTERN TOO LONG.");
 jfs::copy(leaf,source+split,len-split+1);
 if(!*leaf)jfs::copy(leaf,"*",2);
 if(set.on_b){
 if(!exchange.mounted)return filesystem.fail(exchange.error);
 // DIR accepts a literal directory, while other commands select its file leaf.
 char full[1024];fat32::Entry e;
 if(directories&&!mokie::has_pattern(source)&&exchange_path(source,full)&&exchange.resolve(full,e)&&e.directory){jfs::copy(set.parent,full,jfs::length(full)+1);jfs::copy(leaf,"*",2);}
 else {if(!exchange_path(prefix,set.parent)||!exchange.resolve(set.parent,e))return filesystem.fail(exchange.error);}
 if(!e.directory)return filesystem.fail("PATTERN PARENT IS NOT A DIRECTORY.");
 bool overflow=false;
 bool ok=exchange.list(e.cluster,[&](const fat32::Entry& f){if((directories||!f.directory)&&mokie::filename_match(leaf,f.name)){if(set.count==pattern_most){overflow=true;return false;}set.entries[set.count++]={0,f};}return true;});
 if(!ok)return filesystem.fail(overflow?"TOO MANY MATCHES; NO ACTION TAKEN (2048 MAX).":exchange.error);
 }else {
 auto& fs=filesystem;if(!fs.mounted)return fs.fail("NO FILESYSTEM MOUNTED.");
 int parent=-1;if(directories&&!mokie::has_pattern(source)){parent=fs.resolve(source);if(parent>=0&&fs.entries()[parent].kind==2)jfs::copy(leaf,"*",2);else parent=-1;}
 if(parent<0)parent=fs.resolve(prefix);
 if(parent<0)return false;if(fs.entries()[parent].kind!=2)return fs.fail("PATTERN PARENT IS NOT A DIRECTORY.");
 if(!fs.path(unsigned(parent),set.parent,sizeof set.parent))return false;
 for(unsigned i=1;i<jfs::capacity;++i){const auto& e=fs.entries()[i];if(e.kind&&(directories||e.kind==1)&&e.parent==unsigned(parent)&&mokie::filename_match(leaf,e.name)){
 if(set.count==pattern_most)return fs.fail("TOO MANY MATCHES; NO ACTION TAKEN (2048 MAX).");
 auto& m=set.entries[set.count++];m.id=i;jfs::zero(&m.file,sizeof m.file);jfs::copy(m.file.name,e.name,jfs::length(e.name)+1);m.file.size=0;m.file.directory=e.kind==2;}}
 }
 // Bounded display-only ordering, directories first for DIR on either drive.
 auto before=[](const PatternEntry& x,const PatternEntry& y){
  if(x.file.directory!=y.file.directory)return x.file.directory;
  const char* a=x.file.name;const char* b=y.file.name;
  while(*a&&jfs::fold(*a)==jfs::fold(*b)){++a;++b;}
  if(jfs::fold(*a)!=jfs::fold(*b))return uint8_t(jfs::fold(*a))<uint8_t(jfs::fold(*b));
  a=x.file.name;b=y.file.name;while(*a&&*a==*b){++a;++b;}
  if(*a!=*b)return uint8_t(*a)<uint8_t(*b);return x.id<y.id;
 };
 for(unsigned gap=3280;gap;gap/=3)for(unsigned i=gap;i<set.count;++i){const auto item=set.entries[i];unsigned j=i;while(j>=gap&&before(item,set.entries[j-gap])){set.entries[j]=set.entries[j-gap];j-=gap;}set.entries[j]=item;}
 if(!set.count&&!(directories&&!mokie::has_pattern(source)))return filesystem.fail("No matching files.");return true;
}
bool batch_confirm(unsigned count){number(count);say(" matching files. Continue? Y/N: ");char answer=0;
 for(;;){char c=key();if(!c){asm volatile("pause");continue;}
 if(c==27){say("\nCANCELLED.\n");return false;}
 if(c=='y'||c=='Y'||c=='n'||c=='N'){answer=jfs::fold(c);char echo[2]={answer,0};say(echo);}
 else if(c=='\b')answer=0;
 else if(c=='\n'){say("\n");if(answer=='Y')return true;say("CANCELLED.\n");return false;}}
}

bool batch_type(const PatternEntry& m){
 bool cancelled=false,ok=true;say("--- ");display_name(m.file.name);say(" ---\n");
 auto display=[&](const uint8_t* p,unsigned n){if(key()==27){cancelled=true;return false;}char buffer[513];for(unsigned offset=0;offset<n;){unsigned count=n-offset;if(count>512)count=512;for(unsigned i=0;i<count;++i){unsigned c=p[offset+i];buffer[i]=(c=='\n'||(c>=32&&c<127))?char(c):'.';}buffer[count]=0;say(buffer);offset+=count;}return true;};
 if(matches.on_b)ok=exchange.file(m.file,display);
 else {jfs::File f;char source[1024];if(!filesystem.path(m.id,source,sizeof source)||!filesystem.open(source,f))return false;uint64_t size=filesystem.entries()[m.id].size;uint8_t buffer[512];while(f.position<size){unsigned n=size-f.position>512?512:unsigned(size-f.position);if(!filesystem.read_file(f,buffer,n)){ok=false;break;}if(!display(buffer,n)){ok=false;break;}}filesystem.close(f);}
 say("\n");if(cancelled)return filesystem.fail("TYPE CANCELLED.");if(!ok&&matches.on_b)return filesystem.fail(exchange.error);return ok;
}
bool rename_mapping(const char* name,const char* pattern,char* result){
 // Only *.EXT is supported as a destination. Preserve the complete stem.
 if(pattern[0]!='*'||pattern[1]!='.'||!pattern[2]||mokie::has_pattern(pattern+2))return false;
 const char* dot=nullptr;for(const char* p=name;*p;++p)if(*p=='.')dot=p;
 if(!dot||dot==name)return false;size_t stem=size_t(dot-name),ext=jfs::length(pattern+1);if(stem+ext>127)return false;
 jfs::copy(result,name,stem);jfs::copy(result+stem,pattern+1,ext+1);return jfs::name_ok(result);
}
#include "dir.inc"
// 0.27.0: wildcard COPY/MOVE to B:, and DELETE/REN/MOVE of files on B:.
bool pattern_b(int argc,char** a,const char* source,bool copy,bool move,bool del,bool ren){
 if(!exchange.mounted)return pattern_error(exchange.error);
 if(!exchange.writable)return pattern_error("B: IS READ-ONLY ON THIS COMPUTER.");
 if(!collect_pattern(source,false)){storage_error();return true;}
 auto& set=matches;
 if(!set.count)return pattern_error("NO MATCHING FILES.");
 const bool to_b=(copy||move)&&bpath(a[2]);
 char folder[1024]="";int c_folder=-1;
 if(copy||move){
  if(to_b){fat32::Entry d;if(!exchange_path(a[2],folder)||!exchange.resolve(folder,d)||!d.directory)return pattern_error("WILDCARD COPY/MOVE REQUIRES AN EXISTING DESTINATION DIRECTORY.");}
  else {c_folder=filesystem.resolve(a[2]);if(c_folder<0||filesystem.entries()[c_folder].kind!=2)return pattern_error("WILDCARD COPY/MOVE REQUIRES AN EXISTING C: DESTINATION DIRECTORY.");filesystem.path(unsigned(c_folder),folder,sizeof folder);}
 }
 static char renamed[pattern_most][128];
 if(ren)for(unsigned i=0;i<set.count;++i)if(!rename_mapping(set.entries[i].file.name,a[2],renamed[i]))return pattern_error("AMBIGUOUS OR INVALID RENAME; NO CHANGES MADE.");
 if(del&&!batch_confirm(set.count))return true;
 if(del&&set.on_b&&!confirm("B: HAS NO UNDELETE. DELETE PERMANENTLY?"))return true;
 (void)argc;
 unsigned done=0,skipped=0,failed=0;
 for(unsigned i=0;i<set.count;++i){auto& m=set.entries[i];char src[1024],dst[1024];bool ok=true;
  if(!join_name(set.parent,m.file.name,src)){pattern_error("PATH TOO LONG.");++failed;break;}
  if(del)ok=exchange.remove(src);
  else if(ren){if(!join_name(set.parent,renamed[i],dst))ok=exchange.fail("PATH TOO LONG.");else ok=exchange.move(src,dst);}
  else {
   if(!join_name(folder,m.file.name,dst)){pattern_error("DESTINATION PATH TOO LONG.");++failed;break;}
   if(to_b){
    fat32::Entry there;
    if(exchange_exists(dst,there)){
     if(set.on_b&&fat32::Fs::same(src,dst)){say("SKIPPED SAME SOURCE/DESTINATION: ");display_name(m.file.name);say("\n");++skipped;continue;}
     if(there.directory)ok=exchange.fail("CANNOT OVERWRITE A DIRECTORY.");
     else if(!confirm("OVERWRITE DESTINATION FILE?")){++skipped;continue;}
     else if(move&&set.on_b)ok=exchange.remove(dst);
    }
    if(ok)ok=set.on_b?(move?exchange.move(src,dst):exchange.copy_file(src,dst)):export_file(src,dst);
    if(ok&&move&&!set.on_b){uint64_t now=clock_now();if(!filesystem.cleanup(now)||!filesystem.protected_delete(src,now))ok=exchange.fail(filesystem.error);}
   }else{   // MOVE B: -> C:
    ok=import_file(m.file,dst);if(!ok)exchange.fail(filesystem.error);
    if(ok)ok=exchange.remove(src);
   }
  }
  if(!ok){say(exchange.error);say("\n");++failed;break;}++done;display_name(m.file.name);say(" OK\n");
 }
 number(done);say(" COMPLETED, ");number(skipped);say(" SKIPPED, ");number(failed);say(" FAILED, ");number(set.count-done-skipped-failed);say(" NOT ATTEMPTED.\n");return true;
}
bool pattern_command(int argc,char** a){
 if(jfs::same(a[0],"DIR")||jfs::same(a[0],"LS"))return dir_command(argc,a);
 if(jfs::same(a[0],"ATTRIB")||jfs::same(a[0],"ATTR")||jfs::same(a[0],"CHECKDISK")||jfs::same(a[0],"SPARE"))return false;   // they read their own switches and patterns
 const char* cmd=a[0];bool dir=jfs::same(cmd,"DIR"),type=jfs::same(cmd,"TYPE"),copy=jfs::same(cmd,"COPY"),move=jfs::same(cmd,"MOVE"),del=jfs::same(cmd,"DELETE"),ren=jfs::same(cmd,"REN")||jfs::same(cmd,"RENAME");
 bool wild=false;for(int i=1;i<argc;++i){if((jfs::same(cmd,"WRITE")||jfs::same(cmd,"APPEND"))&&((argc==3&&i==2)||(argc==4&&i>=2)))continue;if(mokie::has_pattern(a[i]))wild=true;}
 if(!wild&&!dir)return false;
 if(!(dir||type||copy||move||del||ren))return pattern_error("THIS COMMAND DOES NOT ACCEPT WILDCARDS.");
 if((dir&&argc>2)||(type&&argc!=2)||((copy||move||ren)&&argc!=3)||(del&&(argc<2||argc>3||(argc==3&&!jfs::same(a[2],"/P")))))return pattern_error("INVALID ARGUMENTS. TYPE HELP COMMAND.");
 if((copy||move)&&mokie::has_pattern(a[2]))return pattern_error("DESTINATION MUST BE A LITERAL DIRECTORY OR FILENAME.");
 if(ren&&(!mokie::has_pattern(a[1])||!mokie::has_pattern(a[2])))return pattern_error("PATTERN REN REQUIRES SOURCE *.EXT AND DESTINATION *.EXT; NO CHANGES MADE.");
 const char* source=argc>1?a[1]:"";
 if(((copy||move)&&bpath(a[2]))||(bpath(source)&&(del||move||ren)))return pattern_b(argc,a,source,copy,move,del,ren);
 if(!collect_pattern(source,dir)){storage_error();return true;}
 auto& set=matches;auto& fs=filesystem;
 int destination_id=-1;
 if(copy||move){destination_id=fs.resolve(a[2]);if(destination_id<0||fs.entries()[destination_id].kind!=2)return pattern_error("WILDCARD COPY/MOVE REQUIRES AN EXISTING C: DESTINATION DIRECTORY.");}
 static char renamed[pattern_most][128];
 if(ren){
 const char* leaf=source;for(const char* p=source;*p;++p)if(*p=='/'||*p=='\\'||*p==':')leaf=p+1;
 if(leaf[0]!='*'||leaf[1]!='.'||!leaf[2]||mokie::has_pattern(leaf+2))return pattern_error("REN SUPPORTS ONLY *.EXT TO *.EXT; NO CHANGES MADE.");
 for(unsigned i=0;i<set.count;++i){if(!rename_mapping(set.entries[i].file.name,a[2],renamed[i]))return pattern_error("AMBIGUOUS OR INVALID RENAME; NO CHANGES MADE.");int existing=fs.child(fs.entries()[set.entries[i].id].parent,renamed[i]);if(existing>=0&&existing!=int(set.entries[i].id))return pattern_error("RENAME COLLISION; NO CHANGES MADE.");for(unsigned j=0;j<i;++j)if(jfs::same(renamed[i],renamed[j]))return pattern_error("RENAME COLLISION; NO CHANGES MADE.");}
 }
 if(del){if((set.count>1||argc==3)&&!batch_confirm(set.count))return true;if(argc==3&&!confirm("PERMANENT DELETE AND VERIFIED ZERO FILL; NO UNDELETE."))return true;
 if(argc==2){if(!fs.cleanup(clock_now())){storage_error();return true;}unsigned free=fs.recovery_limit();for(unsigned i=0;i<jfs::recovery_capacity;++i)if(fs.banks[fs.active].version==2&&fs.recovery()[i].file.kind)--free;if(set.count>free)return pattern_error("RECOVERY CATALOG WOULD FILL; NO FILES DELETED. RESTORE FILES OR USE SMALLER BATCHES.");}}
 unsigned done=0,skipped=0,failed=0;
 for(unsigned i=0;i<set.count;++i){auto& m=set.entries[i];char src[1024],dst[1024];bool ok=true;
 if(!join_name(set.parent,m.file.name,src)){pattern_error("PATH TOO LONG.");++failed;break;}
 if(type)ok=batch_type(m);
 else if(del)ok=argc==3?fs.purge(src):fs.protected_delete(src,clock_now());
 else if(ren){ok=destination(src,renamed[i],dst,true);if(ok)ok=fs.rename(src,dst,false,true);}
 else {
 char parent[1024];ok=fs.path(unsigned(destination_id),parent,sizeof parent)&&join_name(parent,m.file.name,dst);
 if(!ok)fs.fail("DESTINATION PATH TOO LONG.");
 if(ok){int existing=fs.resolve(dst);if(!set.on_b&&existing==int(m.id)){say("SKIPPED SAME SOURCE/DESTINATION: ");display_name(m.file.name);say("\n");++skipped;continue;}
 if(set.on_b)ok=import_file(m.file,dst);
 else {bool overwrite=existing>=0;if(overwrite&&fs.entries()[existing].kind!=1){ok=fs.fail("CANNOT OVERWRITE A DIRECTORY.");}else if(overwrite&&!confirm("OVERWRITE DESTINATION FILE?")){++skipped;continue;}
 if(ok)ok=copy?fs.copy_file(src,dst,overwrite):fs.rename(src,dst,overwrite);}}
 }
 if(!ok){storage_error();++failed;break;}++done;if(!type){display_name(m.file.name);say(" OK\n");}
 }
 number(done);say(" COMPLETED, ");number(skipped);say(" SKIPPED, ");number(failed);say(" FAILED, ");number(set.count-done-skipped-failed);say(" NOT ATTEMPTED.\n");return true;
}
