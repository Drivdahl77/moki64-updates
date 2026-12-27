// The Dell Browser (0.99.0): a real browser that runs on the Dell and is seen and used in a window here. Included inside namespace gui by
// kernel/desktop.inc, after wbp.inc. How it goes:
//   SSH to the Dell (include/ssh2.hpp, a client of its own beside the Console's) -> there python3 gets tools/dell/moki_web.py from us and runs it ->
//   that keeps a hidden screen and a browser going and shares the screen (RFB) through the same encrypted link -> include/rfb.hpp draws it.
// The window's size is the browser's size. Nothing is open to the network on either side, and the password is not kept.
// The computer and the name typed last are in the person's own DELLWEB.TXT.
#include "../include/rfb.hpp"
extern "C" const uint8_t dell_web_start[],dell_web_end[];
enum class RwState:uint8_t{Form,Lookup,Connect,Trust,Login,Start,On};
rfb::Room rw_room;rfb::Client rw_c;rfb::Link rw_l;ssh2::Client rw_ssh;
struct RemoteWin{
 RwState state=RwState::Form;tcp_pcb* pcb=nullptr;bool connected=false,lost=false;pbuf* in=nullptr;uint32_t in_at=0;ip_addr_t to;
 tuey::Field f[3];int at=2;char note[220]={};bool bad=false,loaded=false;                    // f: the computer, the name, the password (as stars on the screen)
 char print[65]={},shown[48]={};uint32_t since=0,script=0;
 int w=0,h=0,said_w=0,said_h=0;uint32_t size_at=0;
 bool held=false,moved=false;int mx=-1,my=-1;uint32_t clip_known=0;bool pieces=false;
};
RemoteWin rw{};
bool rw_sizing();                                                                               // desktop.inc: the edge of a window is being dragged
int rw_cw(const Window& w){return w.w-8;}int rw_ch(const Window& w){return w.h-35;}
void rw_note(const char* t,bool bad){copystr(rw.note,t,sizeof rw.note);rw.bad=bad;dirty=true;}
// ---- the link
void rw_drop_input(){if(rw.in){pbuf_free(rw.in);rw.in=nullptr;}rw.in_at=0;}
void rw_drop(){
 if(rw.pcb){tcp_arg(rw.pcb,nullptr);tcp_recv(rw.pcb,nullptr);tcp_err(rw.pcb,nullptr);if(tcp_close(rw.pcb)!=ERR_OK)tcp_abort(rw.pcb);rw.pcb=nullptr;}
 rw_drop_input();rw.connected=rw.lost=false;}
err_t rw_on_connected(void*,tcp_pcb*,err_t e){if(e==ERR_OK)rw.connected=true;else rw.lost=true;return ERR_OK;}
void rw_on_error(void*,err_t){rw.pcb=nullptr;rw.lost=true;}
err_t rw_on_recv(void*,tcp_pcb*,pbuf* p,err_t){if(!p){rw.lost=true;return ERR_OK;}if(rw.in)pbuf_cat(rw.in,p);else{rw.in=p;rw.in_at=0;}return ERR_OK;}
void rw_send(){while(rw.pcb&&rw_ssh.out_n){size_t n=tcp_sndbuf(rw.pcb);if(n>rw_ssh.out_n)n=rw_ssh.out_n;if(n>0xffff)n=0xffff;if(!n||tcp_write(rw.pcb,rw_ssh.out,uint16_t(n),TCP_WRITE_FLAG_COPY)!=ERR_OK)break;rw_ssh.sent(n);}if(rw.pcb)tcp_output(rw.pcb);}
// Back to the form with a sentence.
void rw_end(const char* why,bool bad=true){
 if(rw_ssh.step_!=ssh2::Client::Idle&&rw_ssh.step_!=ssh2::Client::Ended){rw_ssh.hang_up();rw_send();}
 rw_ssh.forget();ssh2::wipe(&rw.f[2],sizeof rw.f[2]);rw_drop();rw.state=RwState::Form;rw.held=false;rw.at=2;rw_note(why,bad);log("DELL BROWSER: ");log(why);log("\n");
}
const char* rw_why(){
 switch(rw_ssh.error){
  case ssh2::E_LOGIN:return "The Dell did not accept that name and password.";
  case ssh2::E_NOT_SSH:case ssh2::E_VERSION:return "That computer answered, but not with SSH.";
  case ssh2::E_KEX:case ssh2::E_CIPHER:case ssh2::E_HOSTKEY:return "MOKI and that computer have no way to encrypt in common.";
  case ssh2::E_SIGNATURE:case ssh2::E_KEY:return "That computer could not prove who it is, so MOKI did not connect.";
  case ssh2::E_DAMAGED:case ssh2::E_ORDER:return "What arrived was changed on the way, so MOKI ended the connection.";
  case ssh2::E_CHANNEL:case ssh2::E_REQUEST:return "That computer refused to open a session.";
  default:return "The connection to the Dell ended. The browser there keeps running; connect again to go on.";
 }}
void rw_connect(){
 if(!rw.f[0].len||!rw.f[1].len){rw_note("Fill in the computer and your name there.",true);rw.at=rw.f[0].len?1:0;return;}
 if(!rw.f[2].len){rw_note("Type your password on the Dell.",true);rw.at=2;return;}
 if(!net::started||!net::has_address()){rw_note("MOKI is not on the network yet. Wait a little and try again.",true);return;}
 for(uint32_t i=0;i<rw.f[0].len;++i)if(rw.f[0].text[i]<=' '){rw_note("The computer is an address like 192.168.1.217.",true);rw.at=0;return;}
 for(uint32_t i=0;i<rw.f[1].len;++i)if(rw.f[1].text[i]<=' '){rw_note("The name has no spaces in it.",true);rw.at=1;return;}
 char t[540],file[64];copystr(t,rw.f[0].text,sizeof t);append(t,sizeof t,"\n");append(t,sizeof t,rw.f[1].text);append(t,sizeof t,"\n");
 accounts::personal_file(session.in?&session:nullptr,"DELLWEB.TXT",file,sizeof file);if(filesystem.mounted&&!filesystem.failed)filesystem.store_text(file,t,uint32_t(jfs::length(t)));
 rw_drop();rw_note("Looking for the Dell...",false);rw.since=sys_now();
 if(net::parse_ip(rw.f[0].text,rw.to)){rw.state=RwState::Connect;}
 else if(net::lookup_start(rw.f[0].text))rw.state=RwState::Lookup;
 else{rw_end("MOKI could not look up that name. Use the address, like 192.168.1.217.");return;}
}
void rw_dial(){
 rw.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!rw.pcb){rw_end("MOKI is out of network memory.");return;}
 tcp_arg(rw.pcb,nullptr);tcp_recv(rw.pcb,rw_on_recv);tcp_err(rw.pcb,rw_on_error);tcp_nagle_disable(rw.pcb);
 if(tcp_connect(rw.pcb,&rw.to,22,rw_on_connected)!=ERR_OK)rw_end("MOKI could not start the connection.");
}
void rw_keyprint(){                                                                             // the Dell's key, in the two ways it is written
 const uint8_t* h=rw_ssh.host_hash;for(unsigned i=0;i<32;++i){rw.print[2*i]="0123456789abcdef"[h[i]>>4];rw.print[2*i+1]="0123456789abcdef"[h[i]&15];}rw.print[64]=0;
 unsigned k=0;for(unsigned i=0;i<32;i+=3){const uint32_t v=uint32_t(h[i])<<16|(i+1<32?uint32_t(h[i+1])<<8:0)|(i+2<32?h[i+2]:0);for(unsigned j=0;j<4&&k<43;++j)rw.shown[k++]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[v>>(18-6*j)&63];}rw.shown[k]=0;}
void rw_trust(bool yes){
 if(rw.state!=RwState::Trust)return;
 if(!yes){rw_end("Not connected.",false);return;}
 sshk::known_add(rw.f[0].text,rw.print);rw_ssh.trust(true);rw.state=RwState::Login;rw_note("Logging in...",false);rw.since=sys_now();}
void rw_tick(){
 if(!rw.pcb&&rw.state==RwState::Form)return;
 const Window& w=windows[remote_window];
 if(rw.state==RwState::Lookup){
  const auto& l=net::lookup_state;if(l.done){if(!l.found){rw_end("Nothing on the network has that name. Use the address, like 192.168.1.217.");return;}rw.to=l.addr;rw.state=RwState::Connect;}
  else{if(sys_now()-rw.since>8000){net::lookup_abandon();rw_end("Nothing on the network has that name. Use the address, like 192.168.1.217.");}return;}}
 if(rw.state==RwState::Connect){
  if(!rw.pcb&&!rw.lost){rw_dial();if(rw.state!=RwState::Connect)return;}
  if(rw.lost||sys_now()-rw.since>12000){rw_end("The Dell did not answer. Is it on, and is SSH running there?");return;}
  if(!rw.connected)return;
  tls::Seed seed;tls::fill(seed);rw_ssh.start(&seed,sizeof seed);ssh2::wipe(&seed,sizeof seed);rw_l.start(&rw_c,&rw_room);rw.script=0;rw.pieces=false;rw.since=sys_now();rw.state=RwState::Login;rw_note("Connecting...",false);}
 // what arrived
 bool fine=true;const uint64_t begun=perf::ticks();
 const auto screen=[&](const uint8_t* p,size_t n){if(!fine)return;rw.pieces=true;if(!rw_l.take(p,uint32_t(n)))fine=false;};
 while(fine){
  if(rw.in){
   const pbuf* q=rw.in;uint32_t at=rw.in_at;while(q&&at>=q->len){at-=q->len;q=q->next;}
   if(!q)rw_drop_input();
   else{const size_t k=rw_ssh.feed(static_cast<const uint8_t*>(q->payload)+at,q->len-at);rw.in_at+=uint32_t(k);if(rw.pcb&&k)tcp_recved(rw.pcb,uint16_t(k));}}
  const uint32_t seq=rw_ssh.rx_seq;rw_ssh.step(screen);
  if(!rw.in&&rw_ssh.rx_seq==seq)break;
  if(perf::ticks()-begun>60000000ull)break;                                                     // some 20 ms: the rest next time round, so the pointer keeps moving
  rw_send();}
 if(!fine){char t[200];if(rw_l.over)copystr(t,rw_l.text,sizeof t);else copystr(t,rw_c.error?rw_c.error:"What came from the Dell was damaged.",sizeof t);rw_end(t);return;}
 if(rw_ssh.step_==ssh2::Client::Ended){
  if(rw_ssh.error)rw_end(rw_why());else if(!rw.pieces)rw_end("The Dell needs python3 for this. In the Console: SSH to it, then sudo apt install python3");
  else rw_end(rw.state==RwState::On?"The browser on the Dell was closed.":"The Dell stopped before the browser was there.",false);return;}
 if(rw.lost&&!rw.in){rw_end(rw_why());return;}
 switch(rw_ssh.step_){
  case ssh2::Client::Trust:
   if(rw.state==RwState::Login){rw_keyprint();const int r=sshk::known_look(rw.f[0].text,rw.print);
    if(r>0)rw_ssh.trust(true);
    else if(r<0){rw_end("STOP: this is not the key that computer had before. Was it reinstalled? See C:\\SSH\\KNOWN.TXT.");return;}
    else{rw.state=RwState::Trust;dirty=true;}}
   break;
  case ssh2::Client::Login:rw_note("Logging in...",false);rw_ssh.login(rw.f[1].text,rw.f[2].text);ssh2::wipe(&rw.f[2],sizeof rw.f[2]);rw.since=sys_now();break;
  case ssh2::Client::Ready:{
   const uint32_t n=uint32_t(dell_web_end-dell_web_start);char c[400];copystr(c,"exec python3 -c 'import os,sys\nb=b\"\"\nwhile len(b)<",sizeof c);char d[16];decimal(n,d);append(c,sizeof c,d);append(c,sizeof c,":b+=os.read(0,");append(c,sizeof c,d);
   append(c,sizeof c,"-len(b))\nsys.argv=[\"moki\",\"");rw.said_w=rw.w=rw_cw(w);rw.said_h=rw.h=rw_ch(w);decimal(unsigned(rw.w),d);append(c,sizeof c,d);append(c,sizeof c,"\",\"");decimal(unsigned(rw.h),d);append(c,sizeof c,d);append(c,sizeof c,"\"]\nexec(compile(b,\"moki_web\",\"exec\"))' 2>/dev/null");
   rw_ssh.run(c,80,25);rw.state=RwState::Start;rw_note("Starting the browser on the Dell...",false);rw.since=sys_now();break;}
  default:break;
 }
 if(rw_ssh.step_==ssh2::Client::Running){
  const uint32_t n=uint32_t(dell_web_end-dell_web_start);
  while(rw.script<n){const size_t k=rw_ssh.write(dell_web_start+rw.script,n-rw.script);if(!k)break;rw.script+=uint32_t(k);}
  if(rw_l.said){rw_l.said=false;if(rw.state==RwState::Start)rw_note(rw_l.text,false);}
  if(rw_c.state==rfb::Client::Running){
   if(rw.state==RwState::Start&&rw_c.updates){rw.state=RwState::On;dirty=true;log("DELL BROWSER: on\n");}
   if(rw_c.changed){rw_c.changed=false;if(!w.hidden)dirty=true;}
   if(rw_c.clip_new){rw_c.clip_new=false;if(rw_c.clip_n){clip_put(-1,rw_c.clip,rw_c.clip_n);rw.clip_known=clip_serial;}}
   if(rw.moved&&rw_c.out_n<2000){rw.moved=false;rw_c.pointer(uint32_t(rw.mx),uint32_t(rw.my),rw.held?1:0);}
   if(!rw_c.asked&&!w.hidden)rw_c.ask(rw_c.whole);}
  if(rw.script>=n){
   if(rw_l.sharings&&!rw_sizing()&&!w.hidden){                                              // the window has another size: once it stays that way, the browser gets it too
    const int a=rw_cw(w),b=rw_ch(w);if(a!=rw.w||b!=rw.h){rw.w=a;rw.h=b;rw.size_at=sys_now();}
    if((rw.w!=rw.said_w||rw.h!=rw.said_h)&&sys_now()-rw.size_at>250){rw.said_w=rw.w;rw.said_h=rw.h;rw_l.size(uint32_t(rw.w),uint32_t(rw.h));}}
   while(rw_c.out_n){const size_t k=rw_ssh.write(rw_c.out,rw_c.out_n);if(!k)break;rw_c.sent(uint32_t(k));}}
  if(rw.state==RwState::Start&&sys_now()-rw.since>60000){rw_end("The Dell took too long. Try once more.");return;}
 }else if(rw.state==RwState::Login&&sys_now()-rw.since>20000){rw_end("The Dell stopped answering.");return;}
 rw_send();
}
// ---- the window
void rw_launch(){
 menu=false;auto& w=windows[remote_window];
 if(!rw.loaded||(rw.state==RwState::Form&&!w.open)){
  rw.loaded=true;rw.f[0].set("");rw.f[1].set("");ssh2::wipe(&rw.f[2],sizeof rw.f[2]);rw.note[0]=0;
  char file[64];accounts::personal_file(session.in?&session:nullptr,"DELLWEB.TXT",file,sizeof file);const int id=filesystem.mounted?filesystem.resolve(file):-1;
  if(id>=0&&filesystem.entries()[id].kind==1&&filesystem.entries()[id].size<500){char t[512]={};const unsigned n=unsigned(filesystem.entries()[id].size);if(n&&filesystem.read_at(unsigned(id),0,t,n)){unsigned k=0;char l[256];for(int i=0;i<2;++i){unsigned o=0;while(k<n&&t[k]!='\n'){if(o<250)l[o++]=t[k];++k;}++k;l[o]=0;rw.f[i].set(l);}}}
  if(!rw.f[0].len){char a[32];unsigned n=0;for(;update_dell[n]&&update_dell[n]!=':'&&n+1<sizeof a;++n)a[n]=update_dell[n];a[n]=0;rw.f[0].set(a);}
  if(!rw.f[1].len)rw.f[1].set("drivdahl");
  rw.at=2;}
 if(!w.open){w.open=true;log("DELL BROWSER: opened\n");}
 w.hidden=false;fit(w);focus_window(remote_window);dirty=true;
}
void rw_close(){if(rw.state!=RwState::Form||rw.pcb)rw_end("",false);windows[remote_window].open=false;focus_visible_window();log("DELL BROWSER: closed\n");dirty=true;}
TuRect rw_field(const Window& w,int i){return {w.x+w.w/2-90,w.y+128+i*44,300,30};}
TuRect rw_button(const Window& w,int i){return {w.x+w.w/2-90+i*160,w.y+266,150,32};}
void paint_remote_frame(const Window& w){tu_paint_frame(w,remote_window,"Dell Browser",web_icon_16,-1);}
void paint_remote(const Window& w){
 const int x=w.x+4,y=w.y+31,cw=rw_cw(w),ch=rw_ch(w);
 if(rw.state==RwState::On){
  const int a=int(rw_c.w)<cw?int(rw_c.w):cw,b=int(rw_c.h)<ch?int(rw_c.h):ch;
  for(int j=0;j<b;++j){if(y+j<0||y+j>=height)continue;const uint32_t* s=rw_room.px+uint32_t(j)*rw_c.w;uint32_t* d=buffer+(y+j)*width;for(int i=0;i<a;++i)if(x+i>=0&&x+i<width)d[x+i]=s[i];}
  if(a<cw)box(x+a,y,cw-a,ch,0x202b34);
  if(b<ch)box(x,y+b,cw,ch-b,0x202b34);
  return;}
 const TuRect saved=tu_clip;tu_clip={x,y,cw,ch};
 box(x,y,cw,ch,0x22303c);const int mid=w.x+w.w/2;
 const tuey::Style big=tuey::with_size(tuey::Style(tuey::default_style|tuey::st_bold),4),text=tuey::with_size(tuey::default_style,3);
 const auto center=[&](int yy,tuey::Style s,const char* t,uint32_t c){tu_text(mid-tu_text_width(s,t)/2,yy,s,t,c);};
 center(w.y+76,big,"A real browser, running on the Dell",0xf3d283);
 if(rw.state==RwState::Trust){
  center(w.y+120,text,"This is the first time with this computer. Its key is:",0xe9eef2);
  char t[64];copystr(t,"SHA256:",sizeof t);append(t,sizeof t,rw.shown);center(w.y+150,text,t,0xffffff);
  center(w.y+184,text,"The Dell shows the same line with:",0xb7c7d1);center(w.y+206,text,"ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub",0xb7c7d1);
  center(w.y+240,text,"Trust this computer and remember its key?",0xe9eef2);
  const TuRect a=rw_button(w,0),b=rw_button(w,1);tu_button(a.x-70,a.y,a.w,"Yes, trust it");tu_button(b.x-70,b.y,b.w,"No");
 }else if(rw.state!=RwState::Form)center(w.y+150,text,rw.note,0xe9eef2);
 else{
  const char* names[3]={"Computer","Your name there","Password"};
  for(int i=0;i<3;++i){
   const TuRect r=rw_field(w,i);tu_text(r.x-14-tu_text_width(text,names[i]),r.y+20,text,names[i],0xd5e6ee);
   box(r.x,r.y,r.w,r.h,rw.at==i?0x6f9bb3:0x4b606d);box(r.x+1,r.y+1,r.w-2,r.h-2,0x0f1820);
   char t[300];if(i==2){uint32_t k=0;for(;k<rw.f[2].len&&k<sizeof t-1;++k)t[k]='*';t[k]=0;}else copystr(t,rw.f[i].text,sizeof t);
   tu_clip={r.x+6,r.y,r.w-12,r.h};char before[300];copystr(before,t,sizeof before);before[rw.f[i].cursor]=0;const int cx=tu_text_width(text,before),off=cx>r.w-20?cx-(r.w-20):0;
   tu_text(r.x+8-off,r.y+20,text,t,0xffffff);if(rw.at==i&&focus==remote_window)tu_clip_box(r.x+8-off+cx,r.y+6,2,18,0xf3d283);tu_clip={x,y,cw,ch};}
  const TuRect b=rw_button(w,0);tu_button(b.x,b.y,b.w,"Connect");
  if(rw.note[0]){                                                                               // on two lines when it is long
   if(tu_text_width(text,rw.note)<=cw-30)center(w.y+330,text,rw.note,rw.bad?0xff9c8a:0xb7c7d1);
   else{char a[220];unsigned k=unsigned(jfs::length(rw.note))/2;while(rw.note[k]&&rw.note[k]!=' ')++k;copystr(a,rw.note,k+1);center(w.y+326,text,a,rw.bad?0xff9c8a:0xb7c7d1);if(rw.note[k])center(w.y+350,text,rw.note+k+1,rw.bad?0xff9c8a:0xb7c7d1);}}
  else center(w.y+330,text,"The password is the one for the Dell itself. MOKI does not keep it.",0xb7c7d1);
 }
 tu_clip=saved;
}
bool rw_place(){const Window& w=windows[remote_window];int x=pointer_x-w.x-4,y=pointer_y-w.y-31;const bool in=x>=0&&y>=0&&x<int(rw_c.w)&&y<int(rw_c.h);if(x<0)x=0;if(y<0)y=0;if(x>=int(rw_c.w))x=int(rw_c.w)-1;if(y>=int(rw_c.h))y=int(rw_c.h)-1;const bool other=x!=rw.mx||y!=rw.my;rw.mx=x;rw.my=y;rw.moved=rw.moved||other;return in;}
void rw_buttons(unsigned b){rw.moved=false;rw_c.pointer(uint32_t(rw.mx),uint32_t(rw.my),b);}
void remote_press(const Window& w){
 dirty=true;
 if(rw.state==RwState::On){if(rw_place()){rw_buttons(0);rw_buttons(1);rw.held=true;}return;}
 const auto on=[&](const TuRect& r,int dx){return hit(r.x+dx,r.y,r.w,r.h);};
 if(rw.state==RwState::Trust){if(on(rw_button(w,0),-70))rw_trust(true);else if(on(rw_button(w,1),-70))rw_trust(false);return;}
 if(rw.state!=RwState::Form)return;
 for(int i=0;i<3;++i)if(on(rw_field(w,i),0)){rw.at=i;rw.f[i].cursor=rw.f[i].len;}
 if(on(rw_button(w,0),0))rw_connect();
}
bool remote_mouse_active(){return rw.held;}
void remote_mouse(bool held){rw_place();if(!held){rw.held=false;rw_buttons(0);}}
void remote_hover(){if(rw.state==RwState::On&&focus==remote_window&&window_at_pointer()==remote_window)rw_place();}
bool remote_context(){if(rw.state!=RwState::On)return false;if(rw_place()){rw_buttons(0);rw_buttons(4);rw_buttons(0);}return true;}
void remote_wheel(int ticks){
 if(!ticks||rw.state!=RwState::On||menu||ctx_open()||window_at_pointer()!=remote_window||!rw_place())return;
 for(int i=0;i<(ticks<0?-ticks:ticks)&&i<8;++i){rw_buttons(ticks>0?8:16);rw_buttons(0);}}
void remote_key(char c){
 if(rw.state!=RwState::On){
  dirty=true;
  if(rw.state==RwState::Trust){if(c=='\n'||c=='y'||c=='Y')rw_trust(true);else if(c==27||c=='n'||c=='N')rw_trust(false);return;}
  if(rw.state!=RwState::Form){if(c==27)rw_end("Stopped.",false);return;}
  auto& f=rw.f[rw.at];
  switch(c){
   case '\t':rw.at=(rw.at+(key_shift?2:1))%3;rw.f[rw.at].cursor=rw.f[rw.at].len;break;case 2:rw.at=(rw.at+1)%3;break;case 1:rw.at=(rw.at+2)%3;break;
   case '\n':rw_connect();break;case 8:f.backspace();break;case 7:f.del();break;case 3:f.left();break;case 4:f.right();break;case 5:f.cursor=0;break;case 6:f.cursor=f.len;break;
   default:if(!key_ctrl&&uint8_t(c)>=32&&uint8_t(c)<127&&f.len<(rw.at==2?120u:rw.at?90u:120u))f.insert(c);break;}
  return;}
 uint32_t k=0;
 switch(c){
  case 1:k=0xff52;break;case 2:k=0xff54;break;case 3:k=0xff51;break;case 4:k=0xff53;break;case 5:k=0xff50;break;case 6:k=0xff57;break;case 7:k=0xffff;break;case 8:k=0xff08;break;case '\t':k=0xff09;break;case '\n':k=0xff0d;break;
  case 27:k=0xff1b;break;case 12:k=0xff55;break;case 13:k=0xff56;break;case 17:k=0xffc2;break;case 18:k=0xffbf;break;case 19:k=0xffc0;break;
  default:if(uint8_t(c)>=32&&uint8_t(c)<127)k=uint8_t(c);break;}
 if(!k)return;
 const bool ctrl=key_ctrl,shift=key_shift&&(k>=0xff00||ctrl);
 if(ctrl&&(c=='v'||c=='V')&&clip_serial!=rw.clip_known&&clip_text_len){rw.clip_known=clip_serial;rw_c.clipboard(clip_text,clip_text_len<16000?clip_text_len:16000);}
 if(ctrl){if(k>='A'&&k<='Z')k+=32;rw_c.key(0xffe3,true);}
 if(shift)rw_c.key(0xffe1,true);
 rw_c.key(k,true);rw_c.key(k,false);
 if(shift)rw_c.key(0xffe1,false);
 if(ctrl)rw_c.key(0xffe3,false);
}
