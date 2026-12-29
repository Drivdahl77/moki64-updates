// SMB commands (0.48.0): reach the files the Dell (or any Samba or Windows computer) shares.
// SMB CONNECT host share [user]   SMB DIR [path]   SMB CD path   SMB GET remote [local]   SMB PUT local [remote]
// SMB TYPE remote   SMB DEL remote   SMB MD remote   SMB DISCONNECT   SMB (status).  The password is typed on this screen (stars)
// and is never kept. Up to 4 MB per file for now. UNVERIFIED on real hardware until Joe tries it.
#include "smb.hpp"
#include "smbkey.inc"
namespace smbk{
constexpr unsigned ring_size=200*1024;
struct Link:smb::Transport{
 tcp_pcb* pcb=nullptr;bool connected=false,failed=false,closed=false;
 unsigned head=0,count=0;
 uint32_t seed=1;
 bool send(const uint8_t* d,unsigned n) override;
 int recv(uint8_t* out,unsigned cap,unsigned ms) override;
 uint64_t now100ns() override{return (clock_now()+11644473600ull)*10000000ull;}
 void random(uint8_t* o,unsigned n) override{for(unsigned i=0;i<n;++i){seed=seed*1664525u+1013904223u+uint32_t(perf::ticks())+sys_now();o[i]=uint8_t(seed>>13);}}
};
// 0.89.0: while the desktop copies files, waiting for the Dell must not freeze the pointer, and Esc must not cut the connection: the copying looks at `esc` itself.
void (*while_waiting)()=nullptr;bool esc=false;
bool leave_keys=false;unsigned drops=0;   // 0.109.0: the nightly backup leaves the keys to the desktop, and wants to know when the link was a new one
bool idle(){if(leave_keys)return false;if(!while_waiting)return net_cancel_key();if(key()==27)esc=true;while_waiting();return false;}
Link link;uint8_t ring[ring_size];
uint8_t work[70000];
smb::Client cl;
bool have_login=false;   // a login was typed or loaded, so SMB SAVE can keep it
bool z_active=false;   // Z: is the current drive
bool up=false;char host[96],share[96],user[96],cwd[256];
// 0.99.1: Z: comes back by itself (smb_keep_tick). The login that worked, as the fingerprint SMB SAVE would keep, stays here until SMB DISCONNECT.
struct Keep{bool want=false,answered=false,no=false;unsigned bad=0;tcp_pcb* pcb=nullptr;uint32_t next=0,since=0;char host[96],share[96],user[96];uint8_t hash[16];};
Keep keep;
void drop(){
 ++drops;
 if(link.pcb){tcp_arg(link.pcb,nullptr);tcp_recv(link.pcb,nullptr);tcp_sent(link.pcb,nullptr);tcp_err(link.pcb,nullptr);if(tcp_close(link.pcb)!=ERR_OK)tcp_abort(link.pcb);link.pcb=nullptr;}
 link.connected=link.failed=link.closed=false;link.head=link.count=0;up=false;
}
err_t on_recv(void*,tcp_pcb* p,pbuf* q,err_t){
 if(!q){link.closed=true;return ERR_OK;}
 if(link.count+q->tot_len>ring_size){link.failed=true;tcp_recved(p,q->tot_len);pbuf_free(q);return ERR_OK;}
 for(pbuf* b=q;b;b=b->next){const uint8_t* s=static_cast<const uint8_t*>(b->payload);for(unsigned i=0;i<b->len;++i)ring[(link.head+link.count++)%ring_size]=s[i];}
 tcp_recved(p,q->tot_len);pbuf_free(q);return ERR_OK;
}
err_t on_connected(void*,tcp_pcb*,err_t e){if(e!=ERR_OK){link.failed=true;return e;}link.connected=true;return ERR_OK;}
void on_error(void*,err_t){link.pcb=nullptr;link.failed=true;}
err_t on_sent(void*,tcp_pcb*,u16_t){return ERR_OK;}
bool Link::send(const uint8_t* d,unsigned n){
 unsigned o=0;
 while(o<n){
  if(!pcb||failed||closed)return false;
  unsigned room=tcp_sndbuf(pcb);
  if(!room){tcp_output(pcb);if(net::wait([&]{return !pcb||failed||tcp_sndbuf(pcb)>=2*TCP_MSS;},8000,idle)!=net::W_DONE)return false;continue;}   // 0.66.6: push what is queued first; wait for real room, not one byte
  unsigned k=n-o;if(k>room)k=room;if(k>0xffff)k=0xffff;
  if(tcp_write(pcb,d+o,uint16_t(k),TCP_WRITE_FLAG_COPY)!=ERR_OK){if(net::wait([&]{return false;},50,idle)==net::W_CANCEL)return false;continue;}
  o+=k;tcp_output(pcb);   // 0.66.6: send right away, not when a timer happens to fire
 }
 return true;
}
int Link::recv(uint8_t* out,unsigned cap,unsigned ms){
 auto need=[&](unsigned n){return net::wait([&]{return count>=n||failed||closed;},ms,idle)==net::W_DONE&&count>=n;};
 if(!need(4))return -1;
 uint8_t h[4];for(unsigned i=0;i<4;++i)h[i]=ring[(head+i)%ring_size];
 const unsigned n=(unsigned(h[1])<<16)|(unsigned(h[2])<<8)|h[3];
 if(n>cap||n+4>ring_size){failed=true;return -1;}
 if(!need(4+n))return -1;
 head=(head+4)%ring_size;count-=4;
 for(unsigned i=0;i<n;++i)out[i]=ring[(head+i)%ring_size];
 head=(head+n)%ring_size;count-=n;return int(n);
}
void hex32(uint32_t v){const char* d="0123456789ABCDEF";char t[11]={'0','x'};for(unsigned i=0;i<8;++i)t[2+i]=d[(v>>(28-4*i))&15];t[10]=0;say(t);}
void why(const char* what){
 say(what);say(" (");
 const uint32_t s=cl.status;
 if(s==smb::ST_LOGON_FAILURE)say("WRONG USER NAME OR PASSWORD");
 else if(s==smb::ST_BAD_SHARE)say("NO SUCH SHARE ON THAT COMPUTER");
 else if(s==smb::ST_ACCESS_DENIED)say("ACCESS DENIED");
 else if(s==smb::ST_NOT_FOUND||s==smb::ST_PATH_NOT_FOUND)say("NOT FOUND");
 else if(s==smb::ST_EXISTS)say("ALREADY EXISTS");else if(s==smb::ST_NO_ROOM)say("THE DISK THERE IS FULL");else if(s==smb::ST_BAD_NAME)say("THAT NAME IS NOT ALLOWED OR TOO LONG");
 else if(s==0xffffffffu)say("NO ANSWER OR AN UNEXPECTED ANSWER FROM THE SERVER");
 else say("SERVER ANSWER");
 say(", CODE ");hex32(s);say(")\n");
}
unsigned ask(const char* label,char* out,unsigned max,bool secret){
 unsigned n=0;say(label);
 for(;;){
  const char k=::key();
  if(!k){asm volatile("pause");continue;}
  if(k=='\n'||k=='\r'){say("\n");out[n]=0;return n;}
  if(k==27){say("\n");out[0]=0;return 0;}
  if(k==8||k==127){if(n){--n;say("\n");say(label);for(unsigned i=0;i<n;++i){char t[2]={secret?'*':out[i],0};say(t);}}continue;}
  if(k>=32&&k<127&&n+1<max){out[n++]=k;char t[2]={secret?'*':k,0};say(t);}
 }
}
void copy(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
// remote path from the current folder and an argument. Understands "Z:" at the front, \ and /, "." and "..".
void join(const char* arg,char* out,unsigned cap){
 if(arg&&(arg[0]=='Z'||arg[0]=='z')&&arg[1]==':')arg+=2;
 const bool abs=arg&&(arg[0]=='\\'||arg[0]=='/');
 char raw[512];unsigned n=0;
 if(!abs){for(const char* p=cwd;*p&&n+2<sizeof raw;++p)raw[n++]=*p;if(n)raw[n++]='\\';}
 if(arg)for(const char* p=arg;*p&&n+1<sizeof raw;++p)raw[n++]=*p=='/'?'\\':*p;
 raw[n]=0;
 // walk the parts, dropping "." and letting ".." step back
 unsigned o=0;const char* q=raw;
 while(*q){
  while(*q=='\\')++q;if(!*q)break;
  const char* b=q;while(*q&&*q!='\\')++q;const unsigned len=unsigned(q-b);
  if(len==1&&b[0]=='.')continue;
  if(len==2&&b[0]=='.'&&b[1]=='.'){while(o&&out[o-1]!='\\')--o;if(o)--o;continue;}
  if(o+len+2>=cap)break;
  if(o)out[o++]='\\';
  for(unsigned i=0;i<len;++i)out[o++]=b[i];
 }
 out[o]=0;
}
bool need_up(){if(!up){say("NOT CONNECTED. TYPE SMB CONNECT HOST SHARE [USER].\n");return false;}return true;}
unsigned connect_wait_ms=8000;   // 0.61.0: shorter when it is tried at startup
void connect(const char* h,const char* s,const char* u,const uint8_t* nth=nullptr){   // nth: a saved login's password hash (nothing is asked)
 if(up)drop();
 if(!net_need_address())return;
 ip_addr_t to;if(!net_resolve(h,to))return;
 link.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!link.pcb){say("OUT OF MEMORY.\n");return;}
 tcp_arg(link.pcb,nullptr);tcp_recv(link.pcb,on_recv);tcp_sent(link.pcb,on_sent);tcp_err(link.pcb,on_error);
 say("CONNECTING TO ");say(h);say(" (SMB, PORT 445)...\n");
 if(tcp_connect(link.pcb,&to,445,on_connected)!=ERR_OK){drop();say("COULD NOT START THE CONNECTION.\n");return;}
 if(net::wait([]{return link.connected||link.failed;},connect_wait_ms,net_cancel_key)!=net::W_DONE||!link.connected){drop();say("THE COMPUTER DID NOT ANSWER ON PORT 445. IS FILE SHARING ON, AND IS A FIREWALL IN THE WAY?\n");return;}
 cl.tp=&link;cl.buf=work;cl.cap=sizeof work;cl.timeout_ms=8000;
 if(!cl.negotiate()){why("THE SERVER DID NOT AGREE ON A SMB VERSION (MOKI 64 SPEAKS SMB 2.0.2 AND 2.1; THE SERVER MAY REQUIRE 3.x)");drop();return;}
 say("   SMB ");say(cl.dialect==0x210?"2.1":"2.0.2");say(cl.sign?(cl.sign?", SERVER ASKS FOR SIGNING":""):"");say("\n");
 char name[96],pass[96];copy(name,u,sizeof name);
 if(!name[0]){ask("USER NAME: ",name,sizeof name,false);if(!name[0]){drop();say("CANCELLED.\n");return;}}
 pass[0]=0;
 if(!nth)ask("PASSWORD (SHOWS AS STARS, NOT KEPT): ",pass,sizeof pass,true);
 const bool ok=cl.logon(name,pass,nth);for(unsigned i=0;i<sizeof pass;++i)pass[i]=0;
 if(!ok){why("COULD NOT LOG IN");drop();return;}
 if(!cl.tree_connect(h,s)){why("COULD NOT OPEN THE SHARE");cl.logoff();drop();return;}
 copy(host,h,sizeof host);copy(share,s,sizeof share);copy(user,name,sizeof user);cwd[0]=0;up=true;
 say("CONNECTED: \\\\");say(host);say("\\");say(share);say(" AS ");say(user);say(". IT IS DRIVE Z:. TYPE DIR Z: OR Z: .\n");
 have_login=true;
 keep.want=true;keep.bad=0;copy(keep.host,host,sizeof keep.host);copy(keep.share,share,sizeof keep.share);copy(keep.user,user,sizeof keep.user);for(unsigned i=0;i<16;++i)keep.hash[i]=cl.nt_hash_used[i];
}
struct Row{char name[200];uint64_t size;bool dir;};
Row rows[300];
void dir(const char* arg){
 if(!need_up())return;
 char p[256];join(arg,p,sizeof p);unsigned n=0;bool more=false;
 // a wildcard in the last part (DIR Z:*.TXT) lists the folder before it and keeps the matching names
 char pattern[128];pattern[0]=0;
 {unsigned leaf=0;for(unsigned i=0;p[i];++i)if(p[i]=='\\')leaf=i+1;
  if(mokie::has_pattern(p+leaf)){copy(pattern,p+leaf,sizeof pattern);if(leaf)p[leaf-1]=0;else p[0]=0;}}
 const bool ok=cl.list(p,[&](const smb::DirEntry& d){if(pattern[0]&&!mokie::filename_match(pattern,d.name))return true;if(n==300){more=true;return false;}copy(rows[n].name,d.name,sizeof rows[n].name);rows[n].size=d.size;rows[n].dir=d.dir;++n;return true;});
 if(!ok){why("COULD NOT LIST THAT FOLDER");return;}
 for(unsigned i=1;i<n;++i){Row t=rows[i];unsigned j=i;while(j){const Row& a=rows[j-1];bool before=t.dir!=a.dir?t.dir:false;if(t.dir==a.dir){unsigned k=0;while(t.name[k]&&jfs::fold(t.name[k])==jfs::fold(a.name[k]))++k;before=uint8_t(jfs::fold(t.name[k]))<uint8_t(jfs::fold(a.name[k]));}if(!before)break;rows[j]=rows[j-1];--j;}rows[j]=t;}
 say("\\\\");say(host);say("\\");say(share);say("\\");say(p);say("\n");
 unsigned files=0,dirs=0;uint64_t bytes=0;
 for(unsigned i=0;i<n;++i){if(rows[i].dir){say("<DIR>\t\t");++dirs;}else{number(rows[i].size);say(" BYTES\t");++files;bytes+=rows[i].size;}display_name(rows[i].name);say("\n");}
 number(files);say(" FILES, ");number(dirs);say(" FOLDERS, ");number(bytes);say(more?" BYTES (ONLY THE FIRST 300 SHOWN)\n":" BYTES\n");
}
void cd(const char* arg){
 if(!need_up())return;
 char p[256];join(arg,p,sizeof p);
 if(p[0]){smb::FileId id;if(!cl.create(p,0x00100081u,1,1,0,id)){why("NO SUCH FOLDER");return;}cl.close(id);}
 copy(cwd,p,sizeof cwd);say("\\\\");say(host);say("\\");say(share);say("\\");say(cwd);say("\n");
}
const char* leaf_of(const char* p){const char* l=p;for(const char* q=p;*q;++q)if(*q=='/'||*q=='\\'||*q==':')l=q+1;return l;}
// The C: name for a downloaded file: `local`, or inside it when it names a folder, or the remote name when empty.
bool local_name(const char* local,const char* leaf,char* out,unsigned cap){
 if(!local||!local[0])local=".";
 const int id=filesystem.resolve(local);
 unsigned n=0;for(const char* q=local;*q&&n+1<cap;++q)out[n++]=*q;out[n]=0;
 const bool is_dir=(id>=0&&filesystem.entries()[id].kind==2)||(n&&(out[n-1]=='\\'||out[n-1]=='/'||out[n-1]==':'));
 if(is_dir){if(n&&out[n-1]!='\\'&&out[n-1]!='/'&&out[n-1]!=':'&&n+1<cap)out[n++]='\\';for(const char* q=leaf;*q&&n+1<cap;++q)out[n++]=*q;out[n]=0;}
 return out[0]!=0;
}
// Copies the remote file `p` (full remote path) to C: file `local`, a piece at a time (no size limit but the disk).
bool download(const char* p,const char* local){
 smb::FileId id;uint64_t size=0;
 if(!cl.create(p,0x00120089u,1,0x40,0,id,&size)){why("COULD NOT OPEN THE FILE");return false;}
 uint64_t at=0,have_from=0;unsigned have=0;bool cancelled=false,broke=false;   // a 64 KB window of the remote file
 const bool ok=filesystem.store_stream(local,size,[&](uint8_t* out,unsigned n){
  unsigned done=0;
  while(done<n){
   if(at<have_from||at>=have_from+have){
    const uint64_t left=size-at;const unsigned ask=left>65536?65536:unsigned(left);
    const int r=cl.read(id,at,fetch_buffer,ask);
    if(r<=0){broke=true;return false;}
    have_from=at;have=unsigned(r);
    if(net_cancel_key()){cancelled=true;return false;}
   }
   unsigned k=unsigned(have_from+have-at);if(k>n-done)k=n-done;
   for(unsigned i=0;i<k;++i)out[done+i]=fetch_buffer[at-have_from+i];
   done+=k;at+=k;
  }
  return true;});
 cl.close(id);
 if(!ok){if(cancelled)say("CANCELLED. THE C: FILE IS UNCHANGED.\n");else if(broke)why("THE TRANSFER BROKE OFF; THE C: FILE IS UNCHANGED");else storage_error();return false;}
 say("SAVED ");number(size);say(" BYTES TO ");say(local);say(".\n");return true;
}
// Copies C: file `local` to the remote path `p`, a piece at a time.
bool upload(const char* local,const char* p){
 const int lid=filesystem.resolve(local);if(lid<0){storage_error();return false;}
 if(filesystem.entries()[lid].kind!=1){say("THAT IS NOT A FILE.\n");return false;}
 const uint64_t size=filesystem.entries()[lid].size;
 smb::FileId id;
 if(!cl.create(p,0x00120116u,5,0x40,0x80,id)){why("COULD NOT CREATE THE FILE");return false;}
 uint64_t off=0;
 while(off<size){
  const unsigned chunk=size-off>65536?65536:unsigned(size-off);
  if(!filesystem.read_at(unsigned(lid),off,fetch_buffer,chunk)){cl.close(id);storage_error();return false;}
  unsigned sent=0;
  while(sent<chunk){const int n=cl.write(id,off+sent,fetch_buffer+sent,chunk-sent);if(n<=0){why("THE TRANSFER BROKE OFF");cl.close(id);return false;}sent+=unsigned(n);}
  off+=chunk;
  if(net_cancel_key()){cl.close(id);say("CANCELLED (THE REMOTE FILE IS INCOMPLETE).\n");return false;}
 }
 cl.close(id);say("SENT ");number(size);say(" BYTES TO ");say(p);say(".\n");return true;
}
bool remote_is_folder(const char* p){if(!p[0])return true;smb::FileId id;if(!cl.create(p,0x00100081u,1,1,0,id))return false;cl.close(id);return true;}
void get(const char* remote,const char* local){
 if(!need_up())return;
 char p[256];join(remote,p,sizeof p);
 char to[256];if(!local_name(local,leaf_of(p),to,sizeof to)){say("USE SMB GET REMOTE [LOCAL].\n");return;}
 if(filesystem.resolve(to)>=0&&!confirm("REPLACE THE EXISTING FILE?"))return;
 download(p,to);
}
void put(const char* local,const char* remote){
 if(!need_up())return;
 char p[256];
 if(remote&&*remote){join(remote,p,sizeof p);
  const char* r=remote;const unsigned rl=unsigned(jfs::length(r));
  if((rl&&(r[rl-1]=='\\'||r[rl-1]=='/'||r[rl-1]==':'))||remote_is_folder(p)){   // into a folder
   unsigned n=unsigned(jfs::length(p));if(n&&n+2<sizeof p)p[n++]='\\';for(const char* q=leaf_of(local);*q&&n+1<sizeof p;++q)p[n++]=*q;p[n]=0;}
 }else join(leaf_of(local),p,sizeof p);
 upload(local,p);
}
// 0.89.0: COPY and MOVE between two places on Z:. The Dell does the work itself when it can.
void within(const char* a,const char* b,bool move){
 char from[256],to[256];join(a,from,sizeof from);join(b,to,sizeof to);if(!from[0]){say("NAME A FILE.\n");return;}
 const unsigned bl=unsigned(jfs::length(b));
 if((bl&&(b[bl-1]=='\\'||b[bl-1]=='/'||b[bl-1]==':'))||remote_is_folder(to)){
  unsigned n=unsigned(jfs::length(to));if(n+jfs::length(leaf_of(from))>250){say("THAT NAME IS TOO LONG.\n");return;}
  if(n)to[n++]='\\';copy(to+n,leaf_of(from),unsigned(sizeof to-n));}
 if(jfs::same(from,to)){say("THAT IS THE SAME PLACE.\n");return;}
 if(move){if(!cl.rename(from,to))why("COULD NOT MOVE IT");else say("OK.\n");return;}
 smb::FileId s,d;uint64_t size=0,at=0;
 if(!cl.create(from,0x00120089u,1,0x40,0,s,&size)){why("COULD NOT OPEN THE FILE");return;}
 if(!cl.create(to,0x0012019Fu,2,0x40,0x80,d)){why("COULD NOT CREATE THE COPY");cl.close(s);return;}
 uint8_t key24[24];bool there=cl.copy_key(s,key24),ok=true,stop=false;
 while(at<size&&ok&&!stop){
  if(there){const int64_t k=cl.copy_chunks(key24,d,at,size-at);if(k>0)at+=uint64_t(k);else if(cl.status==0xffffffffu||cl.status==smb::ST_NO_ROOM)ok=false;else there=false;}
  else{const int r=cl.read(s,at,fetch_buffer,size-at>65536?65536u:unsigned(size-at));ok=r>0;for(int w=0;ok&&w<r;){const int k=cl.write(d,at+unsigned(w),fetch_buffer+w,unsigned(r-w));ok=k>0;w+=k;}if(ok)at+=unsigned(r);}
  if(ok&&net_cancel_key())stop=true;}
 if(!ok)why("THE COPY BROKE OFF");
 if(cl.status!=0xffffffffu||stop){cl.close(s);cl.close(d);if(!ok||stop)cl.remove(to,false);}
 if(stop)say("STOPPED. NO COPY WAS KEPT.\n");else if(ok){number(size);say(there?" BYTES COPIED (THE DELL DID IT ITSELF).\n":" BYTES COPIED.\n");}
}
void type(const char* remote){
 if(!need_up())return;
 char p[256];join(remote,p,sizeof p);
 smb::FileId id;uint64_t size=0;
 if(!cl.create(p,0x00120089u,1,0x40,0,id,&size)){why("COULD NOT OPEN THE FILE");return;}
 const int n=cl.read(id,0,fetch_buffer,size>4096?4096:unsigned(size));cl.close(id);
 if(n<0){why("COULD NOT READ THE FILE");return;}
 say_body(fetch_buffer,uint32_t(n));if(uint64_t(n)<size)say("\n(ONLY THE FIRST 4096 BYTES. USE SMB GET FOR THE WHOLE FILE.)\n");
}
void del(const char* remote,bool folder){
 if(!need_up())return;
 char p[256];join(remote,p,sizeof p);
 if(!confirm(folder?"REMOVE THAT FOLDER ON THE SERVER?":"DELETE THAT FILE ON THE SERVER? THERE IS NO UNDELETE."))return;
 if(!cl.remove(p,folder)){why("COULD NOT DELETE IT");return;}say("OK.\n");
}
void md(const char* remote){if(!need_up())return;char p[256];join(remote,p,sizeof p);if(!cl.make_folder(p)){why("COULD NOT MAKE THE FOLDER");return;}say("OK.\n");}
void disconnect(){
 const bool waiting=keep.want&&!up;keep.want=false;for(auto& b:keep.hash)b=0;
 if(!up){say(waiting?"NOT CONNECTED, AND MOKI NO LONGER TRIES.\n":"NOT CONNECTED.\n");return;}
 cl.tree_disconnect();cl.logoff();drop();z_active=false;say("DISCONNECTED. Z: IS GONE.\n");
}
void help(){
 say("SMB - FILES ON THE DELL (OR ANY SAMBA / WINDOWS SHARE). SMB 2.0.2 AND 2.1, NTLMv2 LOGIN.\n");
 say("  SMB MOUNT Z: HOST SHARE [USER]  LOG IN; THE SHARE BECOMES DRIVE Z: (SMB CONNECT IS THE SAME)\n");
 say("  SMB SAVE KEEPS THE LOGIN (SCRAMBLED, NO PASSWORD); THEN SMB MOUNT ALONE LOGS IN. SMB FORGET ERASES IT.\n");
 say("  PASSWORD IS TYPED AS STARS, NEVER KEPT. THEN: DIR Z:  Z:  TYPE Z:F  COPY Z:F C:  COPY C:F Z:  COPY Z:F Z:G\n");
 say("  DELETE Z:F  MD Z:FOLDER  RD Z:FOLDER  CD Z:FOLDER  (CD .. WORKS).  REN Z:F NEWNAME  MOVE Z:F Z:FOLDER\n");
 say("  SMB DIR [PATH]    SMB CD PATH    SMB TYPE FILE (FIRST 4 KB)    SMB UNMOUNT\n");
 say("  SMB GET REMOTE [LOCAL]   COPY A FILE FROM THE SERVER TO C:\n");
 say("  SMB PUT LOCAL [REMOTE]   COPY A FILE FROM C: TO THE SERVER\n");
 say("  SMB MD FOLDER    SMB DEL FILE    SMB RD FOLDER    SMB DISCONNECT    SMB (STATUS)\n");
 say("EXAMPLE: SMB MOUNT Z: 192.168.1.50 \"Moki Studio\" joe\n");
}
}
// ---- 0.52.0: a saved Dell login: /SMB.KEY (hidden, system), scrambled with this computer's key; the password is never kept ----
namespace smbk{
const char key_file[]="/SMB.KEY";
void machine_key(uint8_t out[20]){
 char brand[49];uint32_t r[4];
 for(unsigned i=0;i<3;++i){
  asm volatile("cpuid":"=a"(r[0]),"=b"(r[1]),"=c"(r[2]),"=d"(r[3]):"a"(0x80000002u+i),"c"(0));
  for(unsigned j=0;j<16;++j)brand[i*16+j]=char(r[j/4]>>(8*(j%4)));
 }
 brand[48]=0;
 uint32_t a,b,c,d;asm volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1u),"c"(0));
 smbkey::machine_key(::ahci_model(),brand,a,out);
}
bool store_save(const uint8_t* b,unsigned n){
 if(!filesystem.mounted)return false;
 int id=filesystem.resolve(key_file);
 if(id<0){if(!filesystem.create(key_file))return false;id=filesystem.resolve(key_file);}
 else filesystem.set_attr(unsigned(id),0,jfs::attr_system|jfs::attr_readonly);
 const bool ok=id>=0&&filesystem.rewrite(unsigned(id),n,0,b,n);
 if(ok)filesystem.set_attr(unsigned(id),jfs::attr_hidden|jfs::attr_system,0);
 return ok;
}
unsigned store_load(uint8_t* b,unsigned max){
 if(!filesystem.mounted)return 0;
 const int id=filesystem.resolve(key_file);if(id<0)return 0;
 const unsigned sz=unsigned(filesystem.entries()[id].size);
 if(sz==0||sz>max||!filesystem.read_at(unsigned(id),0,b,sz))return 0;
 return sz;
}
bool saved_exists(){return filesystem.mounted&&filesystem.resolve(key_file)>=0;}
void save_login(){
 if(!up||!have_login){say("NOT CONNECTED. MOUNT Z: FIRST, THEN TYPE SMB SAVE.\n");return;}
 uint8_t key[20],salt[8],blob[smbkey::SIZE];machine_key(key);link.random(salt,8);
 if(!smbkey::seal(key,host,share,user,cl.nt_hash_used,salt,blob)){say("THE HOST, SHARE OR USER NAME IS TOO LONG TO SAVE.\n");return;}
 for(unsigned i=0;i<sizeof key;++i)key[i]=0;
 if(store_save(blob,sizeof blob)){say("SAVED: \\\\");say(host);say("\\");say(share);say(" AS ");say(user);say(".\nSMB MOUNT BY ITSELF NOW LOGS IN WITH IT. THE PASSWORD IS NOT KEPT, ONLY A SCRAMBLED FINGERPRINT OF IT.\nSMB FORGET ERASES IT.\n");}
 else storage_error();
}
void forget_login(){
 if(!saved_exists()){say("NO DELL LOGIN IS SAVED.\n");return;}
 {const int fid=filesystem.resolve(key_file);if(fid>=0)filesystem.set_attr(unsigned(fid),0,jfs::attr_system|jfs::attr_readonly);}
 if(filesystem.remove(key_file,false))say("THE SAVED DELL LOGIN IS ERASED.\n");else storage_error();
}
void mount_saved(){
 uint8_t blob[smbkey::SIZE+8];const unsigned n=store_load(blob,sizeof blob);
 if(!n){say("NO DELL LOGIN IS SAVED. TYPE SMB MOUNT Z: HOST SHARE USER, THEN SMB SAVE.\n");return;}
 uint8_t key[20],nth[16];char h[96],s[64],u[64];machine_key(key);
 const unsigned r=smbkey::open(key,blob,n,h,s,u,nth);
 for(unsigned i=0;i<sizeof key;++i)key[i]=0;
 if(r==1){say("THE SAVED LOGIN FILE IS NOT IN THE RIGHT FORMAT. SMB FORGET ERASES IT.\n");return;}
 if(r==2){say("THE SAVED LOGIN DOES NOT BELONG TO THIS COMPUTER (OR IS DAMAGED). SMB FORGET ERASES IT.\n");return;}
 say("USING THE SAVED LOGIN FOR ");say(u);say(" ON \\\\");say(h);say("\\");say(s);say("\n");
 connect(h,s,u,nth);
 for(unsigned i=0;i<sizeof nth;++i)nth[i]=0;
 if(up)z_active=true;
}
}
// ---- 0.52.0: what the Navigator and the Open/Save dialogs of Wordsmith and Bookkeeper use for Z: (silent: no printing) ----
namespace smbk{
char z_text[120];
const char* z_fail(const char* what){   // a plain sentence for a dialog; a dead link drops the mount so the next try is quick
 const uint32_t st=cl.status;unsigned n=0;
 auto put=[&](const char* t){while(*t&&n+1<sizeof z_text)z_text[n++]=*t++;};
 put(what);put(" (");
 if(st==smb::ST_ACCESS_DENIED)put("access denied");
 else if(st==smb::ST_NOT_FOUND||st==smb::ST_PATH_NOT_FOUND)put("not found");
 else if(st==smb::ST_EXISTS)put("already exists");
 else if(st==smb::ST_NO_ROOM)put("the Dell's disk is full");
 else if(st==smb::ST_BAD_NAME)put("the name is not allowed there, or too long");
 else if(st==smb::ST_IN_USE)put("another program is using it");
 else if(st==0xffffffffu){put("the Dell did not answer; Z: is disconnected");drop();z_active=false;}
 else{put("code 0x");for(int sh=28;sh>=0;sh-=4){const unsigned v=(st>>sh)&15;if(n+1<sizeof z_text)z_text[n++]=char(v<10?'0'+v:'A'+v-10);}}
 put(").");z_text[n]=0;return z_text;
}
bool z_remote(const char* path,char* out){   // "Z:\\DOCS\\a.txt" -> "DOCS\\a.txt"
 if(!up)return false;
 const char* r=path+2;char full[260];unsigned n=0;full[n++]='\\';
 while((*r=='\\'||*r=='/'))++r;
 while(*r&&n+1<sizeof full)full[n++]=*r++;
 full[n]=0;join(full,out,256);return true;
}
bool z_mounted_now(){return up;}
int z_kind(const char* path){
 char p[256];if(!z_remote(path,p))return 0;
 if(!p[0])return 2;
 smb::FileId id;
 if(cl.create(p,0x00100081u,1,1,0,id)){cl.close(id);return 2;}
 if(cl.create(p,0x00120089u,1,0x40,0,id)){cl.close(id);return 1;}
 if(cl.status==0xffffffffu)z_fail("Z:");
 return 0;
}
bool z_list(const char* folder,void* ctx,bool(*cb)(void*,const char*,bool,uint32_t)){
 char p[256];if(!z_remote(folder,p))return false;
 return cl.list(p,[&](const smb::DirEntry& d){
  if((d.name[0]=='.'&&!d.name[1])||(d.name[0]=='.'&&d.name[1]=='.'&&!d.name[2]))return true;
  return cb(ctx,d.name,d.dir,d.size>0xffffffffull?0xffffffffu:uint32_t(d.size));});
}
const char* z_read_all(const char* path,uint8_t* buffer,uint64_t cap,uint64_t& size){
 char p[256];if(!z_remote(path,p))return "Z: IS NOT CONNECTED.";
 smb::FileId id;uint64_t total=0;
 if(!cl.create(p,0x00120089u,1,0x40,0,id,&total))return z_fail("Could not open that file on Z:");
 if(total>cap){cl.close(id);return "THE FILE IS TOO LARGE.";}
 size=0;
 while(size<total){
  const uint64_t left=total-size;const int r=cl.read(id,size,buffer+size,left>65536?65536u:unsigned(left));
  if(r<=0){cl.close(id);return z_fail("The transfer from Z: broke off");}
  size+=unsigned(r);
 }
 cl.close(id);return nullptr;
}
const char* z_write_all(const char* path,const void* bytes,uint32_t n){
 char p[256];if(!z_remote(path,p))return "Z: IS NOT CONNECTED.";
 smb::FileId id;
 if(!cl.create(p,0x00120116u,5,0x40,0x80,id))return z_fail("Could not create that file on Z:");
 const uint8_t* b=static_cast<const uint8_t*>(bytes);uint32_t off=0;
 while(off<n){
  const uint32_t left=n-off;const int w=cl.write(id,off,b+off,left>65536?65536u:left);
  if(w<=0){cl.close(id);return z_fail("The transfer to Z: broke off");}
  off+=uint32_t(w);
 }
 cl.close(id);return nullptr;
}
// 0.66.41: the same file written in pieces, one call each (so the desktop gets turns between them)
smb::FileId zw_id{};bool zw_open=false;uint32_t zw_off=0;
const char* z_wbegin(const char* path){
 if(zw_open){cl.close(zw_id);zw_open=false;}
 char p[256];if(!z_remote(path,p))return "Z: IS NOT CONNECTED.";
 if(!cl.create(p,0x00120116u,5,0x40,0x80,zw_id))return z_fail("Could not create that file on Z:");
 zw_open=true;zw_off=0;return nullptr;
}
const char* z_wchunk(const void* bytes,uint32_t n){
 if(!zw_open)return "NO FILE IS OPEN ON Z:.";
 const uint8_t* b=static_cast<const uint8_t*>(bytes);uint32_t off=0;
 while(off<n){
  const uint32_t left=n-off;const int w=cl.write(zw_id,zw_off+off,b+off,left>65536?65536u:left);
  if(w<=0){cl.close(zw_id);zw_open=false;return z_fail("The transfer to Z: broke off");}
  off+=uint32_t(w);
 }
 zw_off+=n;return nullptr;
}
const char* z_wend(){if(zw_open){cl.close(zw_id);zw_open=false;}return nullptr;}
uint64_t z_size(const char* path){
 char p[256];if(!z_remote(path,p)||!p[0])return 0;
 smb::FileId id;uint64_t total=0;
 if(!cl.create(p,0x00120089u,1,0x40,0,id,&total))return 0;
 cl.close(id);return total;
}
// 0.66.45: a file read in pieces, one call each
smb::FileId zr_id{};bool zr_open=false;uint64_t zr_total=0,zr_off=0;
const char* z_rbegin(const char* path,uint64_t& size){
 if(zr_open){cl.close(zr_id);zr_open=false;}
 char p[256];if(!z_remote(path,p)||!p[0])return "Z: IS NOT CONNECTED.";
 uint64_t total=0;
 if(!cl.create(p,0x00120089u,1,0x40,0,zr_id,&total))return z_fail("Could not open that file on Z:");
 zr_open=true;zr_total=total;zr_off=0;size=total;return nullptr;
}
const char* z_rchunk(uint8_t* buf,uint32_t cap,uint32_t& got){
 got=0;if(!zr_open)return "NO FILE IS OPEN ON Z:.";
 if(zr_off>=zr_total)return nullptr;
 uint32_t want=cap>65536u?65536u:cap;if(zr_total-zr_off<want)want=uint32_t(zr_total-zr_off);
 const int r=cl.read(zr_id,zr_off,buf,want);
 if(r<=0){cl.close(zr_id);zr_open=false;return z_fail("The transfer from Z: broke off");}
 got=uint32_t(r);zr_off+=got;return nullptr;
}
const char* z_rend(){if(zr_open){cl.close(zr_id);zr_open=false;}return nullptr;}
const char* z_remove(const char* path,bool folder){char p[256];if(!z_remote(path,p)||!p[0])return "Z: IS NOT CONNECTED.";return cl.remove(p,folder)?nullptr:z_fail("Could not delete that on Z:");}
const char* z_make_dir(const char* path){char p[256];if(!z_remote(path,p)||!p[0])return "Z: IS NOT CONNECTED.";return cl.make_folder(p)?nullptr:z_fail("Could not make that folder on Z:");}
// 0.89.0: a new name or another folder on Z:, for a file or a whole folder. The Dell does it itself: nothing crosses the network.
const char* z_rename(const char* from,const char* to){
 char p[256],q[256];if(jfs::length(from)>240||jfs::length(to)>240)return "The name with its folders is too long for Z:.";
 if(!z_remote(from,p)||!p[0]||!z_remote(to,q)||!q[0])return "Z: is not connected.";
 return cl.rename(p,q)?nullptr:z_fail("Z: could not do that");}
// A file on Z: copied to another place on Z:, a piece at a time. The Dell copies; if it cannot, the bytes come here and go back.
struct ZFile{
 smb::FileId id{};bool on=false;uint8_t key[24]{};
 void close(){if(on&&up)cl.close(id);on=false;}
 const char* make(const char* path){                                       // a new file: never over one that is there
  char p[256];if(jfs::length(path)>240)return "The name with its folders is too long for Z:.";
  if(!z_remote(path,p)||!p[0])return "Z: is not connected.";
  if(!cl.create(p,0x0012019Fu,2,0x40,0x80,id))return z_fail("Could not create that file on Z:");
  on=true;return nullptr;}
};
void install_hooks(){zhooks.mounted=&z_mounted_now;zhooks.kind=&z_kind;zhooks.list=&z_list;zhooks.read_all=&z_read_all;zhooks.write_all=&z_write_all;zhooks.remove=&z_remove;zhooks.make_dir=&z_make_dir;zhooks.rbegin=&z_rbegin;zhooks.rchunk=&z_rchunk;zhooks.rend=&z_rend;zhooks.size=&z_size;zhooks.wbegin=&z_wbegin;zhooks.wchunk=&z_wchunk;zhooks.wend=&z_wend;}
}
void smb_sync_prompt(){smbk::install_hooks();z_drive_current=smbk::z_active&&smbk::up;if(z_drive_current)smbk::copy(z_drive_cwd,smbk::cwd,sizeof z_drive_cwd);}
void cmd_smb_run(int argc,char** a){
 using namespace smbk;
 if(argc==1){if(up){say("CONNECTED: \\\\");say(host);say("\\");say(share);say("\\");say(cwd);say(" AS ");say(user);say("\n");}else{say("NOT CONNECTED.\n");}help();return;}
 const char* c=a[1];
 if(jfs::same(c,"CONNECT")){if(argc<4||argc>5){say("USE SMB CONNECT HOST SHARE [USER]. EXAMPLE: SMB CONNECT 192.168.1.50 files joe\n");return;}connect(a[2],a[3],argc==5?a[4]:"");}
 else if(jfs::same(c,"MOUNT")){   // SMB MOUNT Z: HOST SHARE [USER]  (the Z: is optional; Z: is the only letter)
  int k=2;
  if(argc>2&&a[2][1]==':'&&!a[2][2]){   // a drive letter was typed
   if(a[2][0]!='Z'&&a[2][0]!='z'){say("ONLY Z: IS FOR THE DELL. TYPE SMB MOUNT Z: HOST SHARE [USER].\n");return;}
   k=3;
  }
  if(argc==k){mount_saved();return;}   // SMB MOUNT or SMB MOUNT Z: alone: the saved login
  if(argc-k<2||argc-k>3){say("USE SMB MOUNT Z: HOST SHARE [USER]. EXAMPLE: SMB MOUNT Z: 192.168.1.50 \"Moki Studio\" joe\n");return;}
  connect(a[k],a[k+1],argc-k==3?a[k+2]:"");if(up){z_active=true;if(!saved_exists())say("TYPE SMB SAVE TO KEEP THIS LOGIN, SO SMB MOUNT NEEDS NOTHING TYPED NEXT TIME.\n");}}
 else if(jfs::same(c,"UNMOUNT")){disconnect();}
 else if(jfs::same(c,"SAVE")){save_login();}
 else if(jfs::same(c,"FORGET")){forget_login();}
 else if(jfs::same(c,"DIR")||jfs::same(c,"LS")){if(argc>3){say("USE SMB DIR [PATH].\n");return;}dir(argc==3?a[2]:"");}
 else if(jfs::same(c,"CD")){if(argc!=3){say("USE SMB CD PATH. SMB CD \\ GOES TO THE TOP.\n");return;}cd(jfs::same(a[2],"\\")||jfs::same(a[2],"/")?"\\":a[2]);}
 else if(jfs::same(c,"GET")){if(argc<3||argc>4){say("USE SMB GET REMOTE [LOCAL].\n");return;}get(a[2],argc==4?a[3]:nullptr);}
 else if(jfs::same(c,"PUT")){if(argc<3||argc>4){say("USE SMB PUT LOCAL [REMOTE].\n");return;}put(a[2],argc==4?a[3]:"");}
 else if(jfs::same(c,"TYPE")){if(argc!=3){say("USE SMB TYPE FILE.\n");return;}type(a[2]);}
 else if(jfs::same(c,"DEL")||jfs::same(c,"DELETE")){if(argc!=3){say("USE SMB DEL FILE.\n");return;}del(a[2],false);}
 else if(jfs::same(c,"RD")||jfs::same(c,"RMDIR")){if(argc!=3){say("USE SMB RD FOLDER.\n");return;}del(a[2],true);}
 else if(jfs::same(c,"MD")||jfs::same(c,"MKDIR")){if(argc!=3){say("USE SMB MD FOLDER.\n");return;}md(a[2]);}
 else if(jfs::same(c,"DISCONNECT")||jfs::same(c,"QUIT")){disconnect();}
 else help();
}
void cmd_smb(int argc,char** a){cmd_smb_run(argc,a);smb_sync_prompt();}

// ---- 0.61.0: Z: connects by itself at startup ----
// After login, if a Dell login was saved (SMB SAVE) the Dell is connected as Z:. The current drive stays C:.
// It waits a few seconds for the network, and only a few seconds for the Dell, so a missing Dell never holds the start up.
void smb_keep_saved(){                                                      // it did not work at startup: the saved login is tried again later
 using namespace smbk;uint8_t blob[smbkey::SIZE+8],key[20];const unsigned n=store_load(blob,sizeof blob);if(!n)return;machine_key(key);
 if(smbkey::open(key,blob,n,keep.host,keep.share,keep.user,keep.hash)==0){keep.want=true;keep.bad=0;keep.next=sys_now()+5000;}
 for(auto& b:key)b=0;}
void smb_autostart(){
 using namespace smbk;
 if(!saved_exists())return;
 if(!net::has_address()){
  say("WAITING A FEW SECONDS FOR THE NETWORK, TO CONNECT Z: (ANY KEY SKIPS)...\n");
  if(net::wait([]{return net::has_address();},6000,net_cancel_key)!=net::W_DONE){say("Z: IS NOT CONNECTED (NO NETWORK YET). TYPE SMB MOUNT WHEN IT IS UP.\n");smb_keep_saved();return;}
 }
 connect_wait_ms=3000;mount_saved();connect_wait_ms=8000;if(!up)smb_keep_saved();
 z_active=false;smb_sync_prompt();
 if(up)say("Z: IS THE DELL. THE CURRENT DRIVE IS STILL C:.\n");
}

// ---- 0.99.1: Z: comes back by itself ----
// Called from the desktop loop. When the Dell was connected and is not any more (the Wi-Fi dropped, the Dell was restarted), port 445 is tried
// every few seconds without waiting for it; as soon as somebody answers, the login takes only a moment. True: Z: was connected again just now.
void smb_keep_stop(){using namespace smbk;if(keep.pcb){tcp_arg(keep.pcb,nullptr);tcp_err(keep.pcb,nullptr);tcp_abort(keep.pcb);keep.pcb=nullptr;}keep.answered=keep.no=false;}
bool smb_keep_tick(){
 using namespace smbk;
 if(!keep.want){if(keep.pcb)smb_keep_stop();return false;}
 if(up){if(!link.failed&&!link.closed&&link.pcb)return false;log("Z: the link is gone; it will be connected again\n");drop();keep.next=sys_now()+1000;}
 if(!net::link_up()||!net::has_address()){if(keep.pcb)smb_keep_stop();return false;}
 if(!keep.pcb&&!keep.answered&&!keep.no){
  if(int32_t(sys_now()-keep.next)<0)return false;
  ip_addr_t to;if(!net::parse_ip(keep.host,to))keep.answered=true;                         // a name instead of an address: the login looks it up
  if(!keep.answered){
   keep.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!keep.pcb){keep.next=sys_now()+5000;return false;}
   tcp_arg(keep.pcb,nullptr);tcp_err(keep.pcb,[](void*,err_t){smbk::keep.pcb=nullptr;smbk::keep.no=true;});keep.since=sys_now();
   if(tcp_connect(keep.pcb,&to,445,[](void*,tcp_pcb*,err_t e)->err_t{(e==ERR_OK?smbk::keep.answered:smbk::keep.no)=true;return ERR_OK;})!=ERR_OK)keep.no=true;
   return false;}}
 if(keep.pcb&&!keep.answered&&!keep.no&&sys_now()-keep.since>4000)keep.no=true;
 if(keep.no){smb_keep_stop();keep.next=sys_now()+6000;return false;}
 if(!keep.answered)return false;
 smb_keep_stop();
 char folder[256];copy(folder,cwd,sizeof folder);const bool active=z_active;uint8_t hash[16];for(unsigned i=0;i<16;++i)hash[i]=keep.hash[i];
 char h[96],s[96],u[96];copy(h,keep.host,sizeof h);copy(s,keep.share,sizeof s);copy(u,keep.user,sizeof u);
 connect_wait_ms=1500;connect(h,s,u,hash);connect_wait_ms=8000;
 for(auto& b:hash)b=0;
 if(!up){keep.next=sys_now()+15000;if(cl.status==smb::ST_LOGON_FAILURE&&++keep.bad>=2){keep.want=false;log("Z: the Dell no longer takes this login; not trying again\n");}return false;}
 copy(cwd,folder,sizeof cwd);z_active=active;smb_sync_prompt();log("Z: is connected again\n");return true;
}
// ---- 0.51.0: Z: is the Dell. The ordinary commands work on it: DIR, TYPE, CD, COPY, DELETE, MD, RD. ----
bool zdrive_run(int argc,char** a){
 using namespace smbk;
 const char* c=a[0];
 auto drive_of=[](const char* p)->char{return p&&p[0]&&p[1]==':'?char(jfs::fold(p[0])):0;};
 if(argc==1&&(jfs::same(c,"C:")||jfs::same(c,"B:"))){z_active=false;return false;}
 if(argc==1&&jfs::same(c,"Z:")){
  if(!up){say("Z: IS NOT CONNECTED. TYPE SMB MOUNT Z: HOST SHARE [USER].\n");return true;}
  z_active=true;say("Z:\\");say(cwd);say("\n");return true;
 }
 if(argc==1&&jfs::same(c,"DRIVE")&&up){
  say("C: JOEFS 64\n");say("B: ");say(exchange.mounted?exchange.kind():"EMPTY");say(!exchange.mounted?"\n":exchange.writable?" (READ AND WRITE)\n":" (READ-ONLY)\n");
  say("Z: \\\\");say(host);say("\\");say(share);say(" (SMB)\n");return true;
 }
 // which arguments are on Z: (named Z:, or no drive named and Z: is the current drive)
 auto on_z=[&](const char* p){const char d=drive_of(p);return d=='Z'||(!d&&z_active&&up);};
 const bool dir=jfs::same(c,"DIR")||jfs::same(c,"LS"),type=jfs::same(c,"TYPE")||jfs::same(c,"MORE"),cd=jfs::same(c,"CD")||jfs::same(c,"CHDIR"),pwd=jfs::same(c,"PWD");
 const bool copy=jfs::same(c,"COPY"),move=jfs::same(c,"MOVE"),del=jfs::same(c,"DELETE")||jfs::same(c,"ERASE")||jfs::same(c,"DEL");
 const bool md=jfs::same(c,"MD")||jfs::same(c,"MKDIR"),rd=jfs::same(c,"RD")||jfs::same(c,"RMDIR"),ren=jfs::same(c,"REN")||jfs::same(c,"RENAME");
 const bool known=dir||type||cd||pwd||copy||move||del||md||rd||ren||jfs::same(c,"WRITE")||jfs::same(c,"APPEND")||jfs::same(c,"TOUCH");
 if(!known)return false;
 bool named=false;for(int i=1;i<argc;++i)if(drive_of(a[i])=='Z')named=true;
 if(!named&&!(z_active&&up))return false;
 if(!up){say("Z: IS NOT CONNECTED. TYPE SMB MOUNT Z: HOST SHARE [USER].\n");return true;}
 // DIR with switches: the first argument that is not a switch is the path
 if(dir){
  const char* path="";int paths=0;
  for(int i=1;i<argc;++i){if(a[i][0]=='/'&&a[i][1]&&drive_of(a[i])!='Z'&&!a[i][2])continue;if(a[i][0]=='-')continue;path=a[i];++paths;}
  if(paths>1){say("USE DIR [PATH].\n");return true;}
  if(paths==1&&!on_z(path))return false;
  if(paths==0&&!(z_active&&up))return false;
  smbk::dir(path);return true;
 }
 if(cd||pwd){
  if(argc==1||pwd){say("Z:\\");say(cwd);say("\n");return true;}
  if(argc!=2){say("USE CD FOLDER.\n");return true;}
  if(!on_z(a[1]))return false;
  smbk::cd(jfs::same(a[1],"Z:")?"\\":a[1]);return true;
 }
 if(type){if(argc!=2){say("USE TYPE FILE.\n");return true;}if(!on_z(a[1]))return false;smbk::type(a[1]);return true;}
 if(copy||move){
  if(argc!=3){say("USE COMMAND SOURCE DESTINATION.\n");return true;}
  const bool from_z=on_z(a[1]),to_z=on_z(a[2]);
  if(!from_z&&!to_z)return false;
  if(from_z&&to_z){smbk::within(a[1],a[2],move);return true;}
  if(move){say("MOVE BETWEEN Z: AND ANOTHER DRIVE: USE FILES (CUT AND PASTE), OR COPY, THEN DELETE.\n");return true;}
  if(drive_of(from_z?a[2]:a[1])&&drive_of(from_z?a[2]:a[1])!='C'){say("Z: CAN COPY TO AND FROM C: ONLY.\n");return true;}
  if(from_z){const char* dst=a[2];if(drive_of(dst)=='C')dst+=2;smbk::get(a[1],dst);return true;}
  const char* src=a[1];smbk::put(src,a[2]);return true;
 }
 if(del||rd||md){
  if(argc!=2){say("USE COMMAND PATH.\n");return true;}
  if(!on_z(a[1]))return false;
  if(md)smbk::md(a[1]);else smbk::del(a[1],rd);return true;
 }
 if(ren){                                                                    // 0.89.0
  if(argc!=3){say("USE REN Z:FILE NEWNAME.\n");return true;}
  if(!on_z(a[1]))return false;
  for(const char* q=a[2];*q;++q)if(*q=='\\'||*q=='/'||*q==':'){say("REN GIVES A NEW NAME IN THE SAME FOLDER. MOVE PUTS IT IN ANOTHER ONE.\n");return true;}
  char from[256],to[256];smbk::join(a[1],from,sizeof from);unsigned cut=0;for(unsigned i=0;from[i];++i)if(from[i]=='\\')cut=i+1;
  smbk::copy(to,from,sizeof to);to[cut]=0;if(cut+jfs::length(a[2])>250){say("THAT NAME IS TOO LONG.\n");return true;}smbk::copy(to+cut,a[2],unsigned(sizeof to-cut));
  if(!from[0]||!smbk::cl.rename(from,to))smbk::why("COULD NOT RENAME IT");else say("OK.\n");
  return true;
 }
 // WRITE, APPEND, TOUCH
 for(int i=1;i<argc;++i)if(on_z(a[i])){say(c);say(" DOES NOT WORK ON Z: YET.\n");return true;}
 return false;
}
bool zdrive_command(int argc,char** a){const bool r=zdrive_run(argc,a);smb_sync_prompt();return r;}
