ata::Disk exchange_disk;
BDrive exchange;bool b_settle(){return exchange.settle();}
bool exchange_active=false;
char exchange_cwd[1024]="B:\\";
bool bpath(const char*p){return p[0]&&p[1]==':'?jfs::fold(p[0])=='B':exchange_active;}
bool exchange_path(const char* p,char*out){
 char raw[1024];size_t n=0;if(p[0]&&p[1]==':')p+=2;
 if(*p=='/'||*p=='\\'){raw[n++]='B';raw[n++]=':';}else {n=jfs::length(exchange_cwd);jfs::copy(raw,exchange_cwd,n);if(n>3)raw[n++]='\\';}
 size_t m=jfs::length(p);if(n+m>=1024){say("PATH TOO LONG.\n");return false;}jfs::copy(raw+n,p,m+1);
 unsigned ends[64],depth=0;n=3;out[0]='B';out[1]=':';out[2]='\\';const char*q=raw+2;
 while(*q){while(*q=='/'||*q=='\\')++q;const char*begin=q;while(*q&&*q!='/'&&*q!='\\')++q;size_t len=size_t(q-begin);if(!len)break;
 if(len==1&&begin[0]=='.')continue;if(len==2&&begin[0]=='.'&&begin[1]=='.'){if(depth)n=ends[--depth];continue;}
 if(depth==63){say("PATH TOO DEEP.\n");return false;}ends[depth++]=unsigned(n);if(n>3)out[n++]='\\';jfs::copy(out+n,begin,len);n+=len;
 }out[n]=0;return true;
}
bool import_file(const fat32::Entry&e,const char*dest){auto&fs=filesystem;if(!fs.ready())return false;unsigned parent;char name[128];if(!fs.parent(dest,parent,name))return false;int dst=fs.child(parent,name);if(dst>=0){if(fs.entries()[dst].kind!=1)return fs.fail("DESTINATION IS A DIRECTORY.");if(!confirm("OVERWRITE DESTINATION FILE?"))return fs.fail("COPY CANCELLED; DESTINATION UNCHANGED.");}else {dst=fs.slot();if(dst<0)return false;}
 uint64_t blocks=(uint64_t(e.size)+4095)/4096,start=fs.allocate(blocks);if(start==UINT64_MAX)return false;uint8_t buf[4096];unsigned used=0;uint64_t written=0;bool write_failed=false;
 bool ok=exchange.file(e,[&](const uint8_t*p,unsigned n){for(unsigned i=0;i<n;++i){buf[used++]=p[i];if(used==4096){if(!fs.write(start+written++,buf)){write_failed=true;return false;}used=0;}}return true;});
 if(!ok){if(write_failed)return fs.io_fail();return fs.fail(exchange.error);}if(used){jfs::zero(buf+used,4096-used);if(!fs.write(start+written++,buf))return fs.io_fail();}if(!fs.flush())return fs.io_fail();
 // Verify staged data against a second source read before publishing metadata.
 uint8_t verify[4096];uint64_t pos=0;ok=exchange.file(e,[&](const uint8_t*p,unsigned n){if(pos%4096==0&&!fs.read(start+pos/4096,verify))return false;for(unsigned i=0;i<n;++i)if(p[i]!=verify[pos++%4096])return false;return true;});if(!ok)return fs.fail("IMPORT VERIFY FAILED; DESTINATION LEFT UNCHANGED.");
 fs.begin();auto&d=fs.work.entries[dst];jfs::zero(&d,sizeof d);d.kind=1;d.parent=parent;d.size=e.size;d.start=start;d.blocks=blocks;jfs::copy(d.name,name,jfs::length(name)+1);return fs.commit();}
// ---- 0.27.0: writing to B: ---------------------------------------------------------------
bool b_fail(){say(exchange.error);say("\n");return true;}
const char* path_leaf(const char* p){const char* l=p;for(const char* q=p;*q;++q)if(*q=='/'||*q=='\\'||*q==':')l=q+1;return l;}
bool exchange_exists(const char* full,fat32::Entry& e){const char* keep=exchange.error;bool hit=exchange.resolve(full,e);if(!hit)exchange.error=keep;return hit;}
// Copies C: file `source` (a C: path) to the full B: path `dest`.
bool export_file(const char* source,const char* dest){
 auto& fs=filesystem;const int id=fs.resolve(source);
 if(id<0)return exchange.fail("FILE NOT FOUND ON C:.");
 if(fs.entries()[id].kind!=1)return exchange.fail("ONLY FILES CAN BE COPIED TO B:.");
 const uint64_t size=fs.entries()[id].size;if(size>exchange.file_most())return exchange.fail("THIS DRIVE (FAT32) CANNOT HOLD A FILE OF 4 GB OR MORE.");
 jfs::File f;if(!fs.open(source,f))return exchange.fail(fs.error);
 bool ok=exchange.write_stream(dest,size,[&](uint8_t*b,unsigned n){return fs.read_file(f,b,n)?true:exchange.fail(fs.error);});
 fs.close(f);return ok;
}
// Where a copy or move to B: ends up: into the folder when `given` names one.
bool b_target(const char* given,const char* source,char* out){
 if(!exchange_path(given,out))return false;
 fat32::Entry d;if(exchange_exists(out,d)&&d.directory){size_t n=jfs::length(out),m=jfs::length(path_leaf(source));if(n+m+2>=1024){say("PATH TOO LONG.\n");return false;}if(n>3)out[n++]='\\';jfs::copy(out+n,path_leaf(source),m+1);}
 return true;
}
// COPY or MOVE of one file (or, for MOVE within B:, a folder) to B:.
bool b_put(const char* src,const char* dst,bool move){
 char to[1024];if(!b_target(dst,src,to))return true;
 const bool src_b=bpath(src);char from[1024];fat32::Entry e{};
 if(src_b){if(!exchange_path(src,from))return true;if(!exchange.resolve(from,e))return b_fail();if(e.directory&&!move){say("COPY COPIES FILES. USE MOVE TO MOVE A FOLDER.\n");return true;}}
 fat32::Entry there;
 if(exchange_exists(to,there)){
  if(src_b&&fat32::Fs::same(from,to)){if(move&&!fat32::Fs::same(path_leaf(from),path_leaf(to))){}else {say("SOURCE AND DESTINATION ARE THE SAME.\n");return true;}}
  else if(there.directory){say("CANNOT OVERWRITE A DIRECTORY.\n");return true;}
  else {if(!confirm("OVERWRITE DESTINATION FILE?"))return true;if(move&&src_b&&!exchange.remove(to))return b_fail();}
 }
 bool ok;
 if(src_b)ok=move?exchange.move(from,to):exchange.copy_file(from,to);
 else ok=export_file(src,to);
 if(!ok)return b_fail();
 if(move&&!src_b){uint64_t now=clock_now();if(!filesystem.cleanup(now)||!filesystem.protected_delete(src,now)){say("COPIED TO B:, BUT THE C: FILE COULD NOT BE DELETED: ");storage_error();return true;}}
 say(src_b?"OK.\n":"OK. COPIED TO B:.\n");return true;
}
bool exchange_command(int argc,char**a){const char*cmd=a[0];if(argc==1&&(jfs::same(cmd,"C:")||jfs::same(cmd,"B:"))){if(jfs::same(cmd,"B:")&&!exchange.mounted){say(exchange.error);say("\n");}else exchange_active=jfs::same(cmd,"B:");return true;}
 if(jfs::same(cmd,"DRIVE")){say("C: JOEFS 64\n");say("B: ");say(exchange.mounted?exchange.kind():"EMPTY");say(!exchange.mounted?"\n":exchange.writable?" (READ AND WRITE)\n":" (READ-ONLY)\n");return true;}
 const bool copy=jfs::same(cmd,"COPY"),move=jfs::same(cmd,"MOVE"),ren=jfs::same(cmd,"REN")||jfs::same(cmd,"RENAME"),del=jfs::same(cmd,"DELETE")||jfs::same(cmd,"ERASE");
 const bool md=jfs::same(cmd,"MD")||jfs::same(cmd,"MKDIR"),rd=jfs::same(cmd,"RD")||jfs::same(cmd,"RMDIR"),write=jfs::same(cmd,"WRITE"),append=jfs::same(cmd,"APPEND"),touch=jfs::same(cmd,"TOUCH");
 const bool read=jfs::same(cmd,"DIR")||jfs::same(cmd,"TYPE")||jfs::same(cmd,"CD")||jfs::same(cmd,"CHDIR")||jfs::same(cmd,"PWD")||jfs::same(cmd,"FREE");
 const bool changes=copy||move||ren||del||md||rd||write||append||touch;
 const bool to_b=(copy||move)&&argc==3&&bpath(a[2]);
 bool involves=to_b||(argc>1?bpath(a[1]):exchange_active);if(!involves)return false;
 if(!read&&!changes){if(jfs::same(cmd,"FORMAT")||jfs::same(cmd,"EJECT")||jfs::same(cmd,"BURN")||jfs::same(cmd,"PLAY")||jfs::same(cmd,"MP3")||jfs::same(cmd,"MASTER"))return false;if(jfs::same(cmd,"HELP")||jfs::same(cmd,"SHUTDOWN")||jfs::same(cmd,"CHECKDISK")||jfs::same(cmd,"ABOUT")||jfs::same(cmd,"VER")||jfs::same(cmd,"CLS")||jfs::same(cmd,"MEM"))return false;say("THAT COMMAND WORKS ON C: ONLY. SWITCH TO C: FIRST.\n");return true;}
 if(!exchange.mounted){say(exchange.error);say("\n");return true;}
 if(changes&&!exchange.writable){say("B: IS READ-ONLY ON THIS COMPUTER. START MOKI 64 WITH run.sh.\n");return true;}
 if(jfs::same(cmd,"FREE")){uint64_t bytes;if(!exchange.free_bytes(bytes))return b_fail();say("B: ");say(exchange.kind());say(": ");number(bytes);say(" BYTES FREE OF ");number(exchange.total_bytes());say(" BYTES.\n");return true;}
 if(copy||move){
  if(argc!=3){say("USE COMMAND SOURCE DESTINATION.\n");return true;}
  if(to_b)return b_put(a[1],a[2],move);
  // B: to C: (MOVE also deletes the B: copy afterwards).
  char path[1024];if(!exchange_path(a[1],path))return true;fat32::Entry e;if(!exchange.resolve(path,e))return b_fail();
  if(e.directory){say("ONLY FILES CAN BE COPIED FROM B: TO C:.\n");return true;}
  char dest[1024];const char*d=a[2];int id=filesystem.resolve(d);if(id>=0&&filesystem.entries()[id].kind==2){filesystem.path(unsigned(id),dest,sizeof dest);size_t n=jfs::length(dest),m=jfs::length(e.name);if(n+m+2>=sizeof dest){say("PATH TOO LONG.\n");return true;}if(n>3)dest[n++]='\\';jfs::copy(dest+n,e.name,m+1);d=dest;}
  if(!import_file(e,d)){storage_error();return true;}
  if(move&&!exchange.remove(path)){say("COPIED TO C:, BUT THE B: FILE COULD NOT BE DELETED: ");return b_fail();}
  say(move?"OK. MOVED TO C:.\n":"OK. COPIED AND CHECKED.\n");return true;
 }
 if(changes){
  if(write||append){
   if(argc!=3){say("USE WRITE/APPEND FILE \"TEXT\".\n");return true;}
   char path[1024];if(!exchange_path(a[1],path))return true;fat32::Entry e;const bool exists=exchange_exists(path,e);
   if(exists&&e.directory){say("NOT A FILE.\n");return true;}
   const char* text=a[2];const uint32_t tn=uint32_t(jfs::length(text));bool ok;
   if(write){if(exists&&!confirm("REPLACE FILE CONTENTS?"))return true;ok=exchange.write_file(path,text,tn);}
   else if(!exists)ok=exchange.write_file(path,text,tn);
   else {BDrive::Reader r;exchange.open_reader(e,r);const uint64_t old=e.size;uint64_t at=0;
    ok=exchange.write_stream(path,old+tn,[&](uint8_t*b,unsigned n){unsigned k=0;if(at<old){unsigned m=old-at<n?unsigned(old-at):n;if(!exchange.read_next(r,b,m))return false;k=m;}for(;k<n;++k)b[k]=uint8_t(text[at+k-old]);at+=n;return true;});}
   if(!ok)return b_fail();say("OK.\n");return true;
  }
  if(ren){
   if(argc!=3){say("USE REN SOURCE NEWNAME.\n");return true;}
   char from[1024],to[1024];if(!exchange_path(a[1],from))return true;
   const char* nn=a[2];bool has_path=false;for(const char*q=nn;*q;++q)if(*q=='\\'||*q=='/'||*q==':')has_path=true;
   if(has_path){if(!exchange_path(nn,to))return true;}
   else {size_t n=jfs::length(from);while(n&&from[n-1]!='\\')--n;if(n+jfs::length(nn)>=1023){say("PATH TOO LONG.\n");return true;}jfs::copy(to,from,n);jfs::copy(to+n,nn,jfs::length(nn)+1);}
   if(!exchange.move(from,to))return b_fail();say("OK.\n");return true;
  }
  if(argc<2||argc>3||(argc==3&&!(del&&jfs::same(a[2],"/P")))){say("THIS COMMAND REQUIRES ONE PATH.\n");return true;}
  char path[1024];if(!exchange_path(a[1],path))return true;
  bool ok=true;
  if(md)ok=exchange.make_dir(path);
  else if(touch){fat32::Entry e;if(!exchange_exists(path,e))ok=exchange.write_file(path,"",0);}
  else {
   fat32::Entry e;if(!exchange.resolve(path,e))return b_fail();
   if(rd&&!e.directory){say("NOT A DIRECTORY. USE DELETE FOR FILES.\n");return true;}
   if(del&&e.directory){say("THAT IS A FOLDER. USE RD.\n");return true;}
   if(del&&!confirm("B: HAS NO UNDELETE. DELETE PERMANENTLY?"))return true;
   ok=exchange.remove(path);
  }
  if(!ok)return b_fail();say("OK.\n");return true;
 }
 if((!copy&&argc>2)||(jfs::same(cmd,"TYPE")&&argc!=2)){say("INVALID ARGUMENTS. TYPE HELP.\n");return true;}if(jfs::same(cmd,"DIR")&&argc==2&&jfs::same(a[1],"/A")){say("DIR /A IS UNSUPPORTED. DIR LISTS ALL ENTRIES.\n");return true;}char path[1024];if(!exchange_path(argc>1?a[1]:"",path))return true;fat32::Entry e;bool ok=exchange.resolve(path,e);
 if(ok&&(jfs::same(cmd,"CD")||jfs::same(cmd,"CHDIR")||jfs::same(cmd,"PWD"))){if(!e.directory)ok=exchange.fail("NOT A DIRECTORY.");else {if(argc==2)jfs::copy(exchange_cwd,path,jfs::length(path)+1);if(argc==1){say(exchange_cwd);say("\n");}}}
 else if(ok&&jfs::same(cmd,"DIR")){if(!e.directory)ok=exchange.fail("NOT A DIRECTORY.");else {say(exchange.kind());say(" DIRECTORY ");say(path);say("\n");ok=exchange.list(e.cluster,[&](const fat32::Entry&f){if(f.directory)say("<DIR> ");else {number(f.size);say(" BYTES ");}display_name(f.name);say("\n");return true;});}}
 else if(ok&&jfs::same(cmd,"TYPE")){ok=exchange.file(e,[&](const uint8_t*p,unsigned n){char b[513];for(unsigned i=0;i<n;++i)b[i]=p[i]=='\n'||(p[i]>=32&&p[i]<127)?char(p[i]):'.';b[n]=0;say(b);return true;});say("\n");}
 if(!ok){say(exchange.error);say("\n");}return true;}
// ---- 0.27.0: helpers for programs that open and save on B: (Wordsmith, Bookkeeper, Ruth) ----
#include "zhooks.inc"
// 0.52.5: other drives offered as rows at the top of a drive's root in Open/Save dialogs.
inline unsigned drive_choices(const char* folder,char out[4][4]){
 unsigned n=0;const char me=folder&&folder[0]>='a'&&folder[0]<='z'?char(folder[0]-32):(folder?folder[0]:0);
 if(me!='C'){out[n][0]='C';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 if(me!='B'&&exchange.mounted){out[n][0]='B';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 if(me!='D'&&d_mounted()){out[n][0]='D';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 if(me!='Z'&&z_mounted()){out[n][0]='Z';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 return n;
}
// "Not on C:": B: (the exchange stick) or Z: (the Dell). The programs' Open and Save dialogs use these.
bool is_b_path(const char* p){return p&&p[0]&&p[1]==':'&&(jfs::fold(p[0])=='B'||is_z_path(p));}
// 0 nothing there, 1 file, 2 folder.
int b_kind(const char* path){
 if(is_z_path(path))return hook_up(path)&&hooks(path).kind?hooks(path).kind(path):0;
 fat32::Entry e;if(!exchange.mounted||!exchange_exists(path,e))return 0;return e.directory?2:1;
}
// Reads a whole B: or Z: file; returns nullptr or a message.
const char* b_read_all(const char* path,uint8_t* buffer,uint64_t cap,uint64_t& size){
 if(is_z_path(path)){if(!hook_up(path)||!hooks(path).read_all)return hook_off(path);return hooks(path).read_all(path,buffer,cap,size);}
 if(!exchange.mounted)return exchange.error;
 fat32::Entry e;if(!exchange.resolve(path,e))return exchange.error;
 if(e.directory)return "THAT IS A FOLDER, NOT A FILE.";
 if(e.size>cap)return "THE FILE IS TOO LARGE.";
 size=0;if(!exchange.file(e,[&](const uint8_t*p,unsigned n){for(unsigned i=0;i<n;++i)buffer[size++]=p[i];return true;}))return exchange.error;
 return nullptr;
}
const char* b_write_all(const char* path,const void* bytes,uint32_t n){
 if(is_z_path(path)){if(!hook_up(path)||!hooks(path).write_all)return hook_off(path);return hooks(path).write_all(path,bytes,n);}
 return exchange.write_file(path,bytes,n)?nullptr:exchange.error;
}
// Lists a B: or Z: folder for the Open and Save dialogs: fn(name,is_folder,size).
template<class F> bool b_list(const char* folder,F fn){
 if(is_z_path(folder)){
  if(!hook_up(folder)||!hooks(folder).list)return false;
  struct Box{F* f;} box{&fn};
  return hooks(folder).list(folder,&box,[](void* c,const char* name,bool dir,uint32_t size){return (*static_cast<Box*>(c)->f)(name,dir,size);});
 }
 if(!exchange.mounted)return false;fat32::Entry d;if(!exchange.resolve(folder,d)||!d.directory)return false;
 return exchange.list(d.cluster?d.cluster:exchange.root,[&](const fat32::Entry&e){return fn(e.name,e.directory,e.size>0xffffffffull?0xffffffffu:uint32_t(e.size));});
}
// True for an existing folder on either drive ("B:", "B:\\Letters", "C:\\DOCS").
bool any_folder(const char* p){if(is_b_path(p))return b_kind(p)==2;if(!filesystem.mounted)return false;const int id=filesystem.resolve(p);return id>=0&&filesystem.entries()[id].kind==2;}
