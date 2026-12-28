// The Dell Browser (0.99.0): a real browser that runs on the Dell and is seen and used in a window here. Included inside namespace gui by
// kernel/desktop.inc, after wbp.inc. How it goes:
//   SSH to the Dell (include/ssh2.hpp, a client of its own beside the Console's) -> there python3 gets tools/dell/moki_web.py from us and runs it ->
//   that keeps a hidden screen and a browser going and shares the screen (RFB) through the same encrypted link -> include/rfb.hpp draws it.
// The window's size is the browser's size. Nothing is open to the network on either side.
// 0.99.1: when the link breaks, the window connects again by itself. For that the password stays in memory (rw.pass, never on the disk) until the
// window is closed, the browser over there is closed, or something says no.
// The computer and the name typed last are in the person's own DELLWEB.TXT.
#include "../include/rfb.hpp"
#include "../include/waits.hpp"
#include "../include/nudge.hpp"
#include "../include/witness_net.hpp"
#include "lwip/priv/tcp_priv.h"
extern "C" const uint8_t dell_web_start[],dell_web_end[];
enum class RwState:uint8_t{Form,Lookup,Connect,Trust,Login,Start,On,Again};      // Again: the link broke, and it waits a little before the next try
rfb::Room rw_room;rfb::Client rw_c;rfb::Link rw_l;ssh2::Client rw_ssh;
struct RemoteWin{
 RwState state=RwState::Form;tcp_pcb* pcb=nullptr;bool connected=false,lost=false;pbuf* in=nullptr;uint32_t in_at=0;ip_addr_t to;
 tuey::Field f[3];int at=2;char note[220]={};bool bad=false,loaded=false;                    // f: the computer, the name, the password (as stars on the screen)
 char print[65]={},shown[48]={};uint32_t since=0,script=0;
 int w=0,h=0,said_w=0,said_h=0;uint32_t size_at=0;
 char pass[128]={};bool back=false;unsigned tries=0;uint32_t again_at=0,heard=0,pinged=0,heard_seq=0;int pic_w=0,pic_h=0;      // back: this is not the first time; pic: the last picture is still there
 bool held=false,moved=false;int mx=-1,my=-1;uint32_t clip_known=0;bool pieces=false,fresh=false;      // fresh (0.102.0): only the picture is new; rw_show() draws that part
};
RemoteWin rw{};
waits::Waits rw_waits;nudge::Nudge rw_nudge;uint32_t rw_counted=0;                                                     // 0.103.0: why a video stood still, for LAG
rwcall::Calls rw_calls;uint32_t rw_round=0;                                                 // 0.106.0: calls to the router and the Dell while a video stands still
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
void rw_cut(){
 if(rw_ssh.step_!=ssh2::Client::Idle&&rw_ssh.step_!=ssh2::Client::Ended){rw_ssh.hang_up();rw_send();}
 rw_ssh.forget();rw_drop();rw.held=false;}
// Back to the form with a sentence.
void rw_end(const char* why,bool bad=true){
 rw_cut();ssh2::wipe(&rw.f[2],sizeof rw.f[2]);ssh2::wipe(rw.pass,sizeof rw.pass);rw.back=false;rw.pic_w=rw.pic_h=0;rw.state=RwState::Form;rw.at=2;rw_note(why,bad);log("DELL BROWSER: ");log(why);log("\n");
}
// The link broke. When it had worked before, it is tried again until it works or the person has had enough.
void rw_broke(const char* why){
 if(rw.state==RwState::On){rw.back=true;rw.tries=0;rw.pic_w=int(rw_c.w);rw.pic_h=int(rw_c.h);}
 if(!rw.back){rw_end(why);return;}
 log("DELL BROWSER: the link broke: ");log(why);log("\n");
 rw_cut();++rw.tries;rw.state=RwState::Again;rw.again_at=sys_now()+(rw.tries<4?1500u:5000u);rw_note("The connection to the Dell dropped. Getting it back...",false);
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
void rw_find(){
 rw_drop();rw.since=sys_now();
 if(net::parse_ip(rw.f[0].text,rw.to))rw.state=RwState::Connect;
 else if(net::lookup_start(rw.f[0].text))rw.state=RwState::Lookup;
 else rw_broke("MOKI could not look up that name. Use the address, like 192.168.1.217.");
}
void rw_connect(){
 if(!rw.f[0].len||!rw.f[1].len){rw_note("Fill in the computer and your name there.",true);rw.at=rw.f[0].len?1:0;return;}
 if(!rw.f[2].len){rw_note("Type your password on the Dell.",true);rw.at=2;return;}
 if(!net::started||!net::has_address()){rw_note("MOKI is not on the network yet. Wait a little and try again.",true);return;}
 for(uint32_t i=0;i<rw.f[0].len;++i)if(rw.f[0].text[i]<=' '){rw_note("The computer is an address like 192.168.1.217.",true);rw.at=0;return;}
 for(uint32_t i=0;i<rw.f[1].len;++i)if(rw.f[1].text[i]<=' '){rw_note("The name has no spaces in it.",true);rw.at=1;return;}
 char t[540],file[64];copystr(t,rw.f[0].text,sizeof t);append(t,sizeof t,"\n");append(t,sizeof t,rw.f[1].text);append(t,sizeof t,"\n");
 accounts::personal_file(session.in?&session:nullptr,"DELLWEB.TXT",file,sizeof file);if(filesystem.mounted&&!filesystem.failed)filesystem.store_text(file,t,uint32_t(jfs::length(t)));
 copystr(rw.pass,rw.f[2].text,sizeof rw.pass);ssh2::wipe(&rw.f[2],sizeof rw.f[2]);rw.back=false;rw.pic_w=rw.pic_h=0;
 rw_note("Looking for the Dell...",false);rw_find();
}
void rw_dial(){
 rw.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!rw.pcb){rw_broke("MOKI is out of network memory.");return;}
 tcp_arg(rw.pcb,nullptr);tcp_recv(rw.pcb,rw_on_recv);tcp_err(rw.pcb,rw_on_error);tcp_nagle_disable(rw.pcb);
 if(tcp_connect(rw.pcb,&rw.to,22,rw_on_connected)!=ERR_OK)rw_broke("MOKI could not start the connection.");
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
 if(rw.state==RwState::Again){
  if(!net::link_up()||!net::has_address()){if(!jfs::same(rw.note,"MOKI is off the network. Waiting for it to come back..."))rw_note("MOKI is off the network. Waiting for it to come back...",false);rw.again_at=sys_now()+500;return;}
  if(int32_t(sys_now()-rw.again_at)<0)return;
  rw_note(rw.tries<4?"The connection to the Dell dropped. Getting it back...":"The Dell does not answer. Still trying...",false);rw_find();return;}
 if(rw.state==RwState::Lookup){
  const auto& l=net::lookup_state;if(l.done){if(!l.found){rw_broke("Nothing on the network has that name. Use the address, like 192.168.1.217.");return;}rw.to=l.addr;rw.state=RwState::Connect;}
  else{if(sys_now()-rw.since>8000){net::lookup_abandon();rw_broke("Nothing on the network has that name. Use the address, like 192.168.1.217.");}return;}}
 if(rw.state==RwState::Connect){
  if(!rw.pcb&&!rw.lost){rw_dial();if(rw.state!=RwState::Connect)return;}
  if(rw.lost||sys_now()-rw.since>(rw.back?5000u:12000u)){rw_broke("The Dell did not answer. Is it on, and is SSH running there?");return;}
  if(!rw.connected)return;
  tls::Seed seed;tls::fill(seed);rw_ssh.start(&seed,sizeof seed);ssh2::wipe(&seed,sizeof seed);rw_l.start(&rw_c,&rw_room);rw.script=0;rw.pieces=false;rw.since=sys_now();rw.state=RwState::Login;rw.heard=rw.pinged=sys_now();rw.heard_seq=0;if(!rw.back)rw_note("Connecting...",false);}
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
 if(!fine){char t[200];if(rw_l.over)copystr(t,rw_l.text,sizeof t);else copystr(t,rw_c.error?rw_c.error:"What came from the Dell was damaged.",sizeof t);
  if(rw_l.over)rw_end(t,rw.state!=RwState::On);else rw_broke(t);return;}
 if(rw_ssh.step_==ssh2::Client::Ended){
  if(rw_ssh.error==ssh2::E_LOGIN||rw_ssh.error==ssh2::E_SIGNATURE||rw_ssh.error==ssh2::E_KEY)rw_end(rw_why());
  else if(rw_ssh.error)rw_broke(rw_why());else if(!rw.pieces)rw_end("The Dell needs python3 for this. In the Console: SSH to it, then sudo apt install python3");
  else rw_broke("The Dell stopped before the browser was there.");return;}
 if(rw.lost&&!rw.in){rw_broke(rw_why());return;}
 if(rw_ssh.rx_seq!=rw.heard_seq){rw.heard_seq=rw_ssh.rx_seq;rw.heard=sys_now();}
 if(rw.state==RwState::On&&rw_ssh.step_==ssh2::Client::Running){                                // a quiet line: ask whether anybody is there
  const uint32_t quiet=sys_now()-rw.heard;
  if(quiet>4000&&sys_now()-rw.pinged>2500){rw.pinged=sys_now();rw_ssh.ping();}
  if(quiet>14000){rw_broke("The Dell stopped answering.");return;}}
 switch(rw_ssh.step_){
  case ssh2::Client::Trust:
   if(rw.state==RwState::Login){rw_keyprint();const int r=sshk::known_look(rw.f[0].text,rw.print);
    if(r>0)rw_ssh.trust(true);
    else if(r<0){rw_end("STOP: this is not the key that computer had before. Was it reinstalled? See C:\\SSH\\KNOWN.TXT.");return;}
    else{rw.state=RwState::Trust;dirty=true;}}
   break;
  case ssh2::Client::Login:if(!rw.back)rw_note("Logging in...",false);rw_ssh.login(rw.f[1].text,rw.pass);rw.since=sys_now();break;
  case ssh2::Client::Ready:{
   const uint32_t n=uint32_t(dell_web_end-dell_web_start);char c[400];copystr(c,"exec python3 -c 'import os,sys\nb=b\"\"\nwhile len(b)<",sizeof c);char d[16];decimal(n,d);append(c,sizeof c,d);append(c,sizeof c,":b+=os.read(0,");append(c,sizeof c,d);
   append(c,sizeof c,"-len(b))\nsys.argv=[\"moki\",\"");rw.said_w=rw.w=rw_cw(w);rw.said_h=rw.h=rw_ch(w);decimal(unsigned(rw.w),d);append(c,sizeof c,d);append(c,sizeof c,"\",\"");decimal(unsigned(rw.h),d);append(c,sizeof c,d);append(c,sizeof c,"\"]\nexec(compile(b,\"moki_web\",\"exec\"))' 2>/dev/null");
   rw_ssh.run(c,80,25);rw.state=RwState::Start;if(!rw.back)rw_note("Starting the browser on the Dell...",false);rw.since=sys_now();break;}
  default:break;
 }
 if(rw_ssh.step_==ssh2::Client::Running){
  const uint32_t n=uint32_t(dell_web_end-dell_web_start);
  while(rw.script<n){const size_t k=rw_ssh.write(dell_web_start+rw.script,n-rw.script);if(!k)break;rw.script+=uint32_t(k);}
  if(rw_l.said){rw_l.said=false;if(rw.state==RwState::Start)rw_note(rw_l.text,false);}
  if(rw_c.state==rfb::Client::Running){
   if(rw.state==RwState::Start&&rw_c.updates){rw.state=RwState::On;rw.back=false;rw.pic_w=rw.pic_h=0;dirty=true;log("DELL BROWSER: on\n");}
   if(rw.pic_w)rw.pic_w=rw.pic_h=0,dirty=true;                                                  // the new picture is being drawn over the old one
   if(rw_c.changed){rw_c.changed=false;if(w.hidden)rw_c.fresh();else if(rw_c.resized||rw.state!=RwState::On){rw_c.resized=false;dirty=true;}else rw.fresh=true;}
   if(rw_c.clip_new){rw_c.clip_new=false;if(rw_c.clip_n){clip_put(-1,rw_c.clip,rw_c.clip_n);rw.clip_known=clip_serial;}}
   if(rw.moved&&rw_c.out_n<2000){rw.moved=false;rw_c.pointer(uint32_t(rw.mx),uint32_t(rw.my),rw.held?1:0);}
   const uint32_t round=sys_now(),since=round-rw_round;rw_round=round;                          // 0.106.0: SSH in the Console keeps this from running at all: not a wait of the video
   if(rw.state!=RwState::On||w.hidden||since>1000){rw_waits.skip();rw_calls.wit.drop();rw_counted=rw_c.updates;}
   else if(rw_c.updates!=rw_counted){rw_counted=rw_c.updates;const uint32_t gap=round-rw_waits.last;rw_calls.wit.end(round,gap,rw_waits.mostly(),rw_waits.video()&&gap>=waits::slow_ms);rw_waits.picture(round);}
   else{if(rw_waits.video()&&rw.pcb&&rw_calls.wit.look(round,rw_waits.last,!rw.pcb->unacked&&!rw.pcb->unsent)){
     rw_calls.call(rw.to);}
    rw_waits.waiting(round,!rw.pcb||rw.pcb->ooseq?waits::Missing:rw.pcb->unacked||rw.pcb->unsent||rw_ssh.out_n?waits::Asked:rw_c.rects||rw_c.n!=rw_c.at||rw_l.left||rw_l.head_n?waits::Half:waits::Nothing);}
   if(!rw_c.asked&&!w.hidden)rw_c.ask(rw_c.whole);}
  if(rw.script>=n){
   if(rw_l.sharings&&!rw_sizing()&&!w.hidden){                                              // the window has another size: once it stays that way, the browser gets it too
    const int a=rw_cw(w),b=rw_ch(w);if(a!=rw.w||b!=rw.h){rw.w=a;rw.h=b;rw.size_at=sys_now();}
    if((rw.w!=rw.said_w||rw.h!=rw.said_h)&&sys_now()-rw.size_at>250){rw.said_w=rw.w;rw.said_h=rw.h;rw_l.size(uint32_t(rw.w),uint32_t(rw.h));}}
   while(rw_c.out_n){const size_t k=rw_ssh.write(rw_c.out,rw_c.out_n);if(!k)break;rw_c.sent(uint32_t(k));}}
  if(rw.state==RwState::Start&&sys_now()-rw.since>60000){rw_broke("The Dell took too long. Try once more.");return;}
  // 0.104.0: the question for the next picture is not confirmed: say it again soon
  if(rw.pcb&&rw_nudge.look(sys_now(),rw.pcb->unacked!=nullptr)&&tcp_rexmit(rw.pcb)==ERR_OK)tcp_output(rw.pcb);
 }else if(rw.state==RwState::Login&&sys_now()-rw.since>20000){rw_broke("The Dell stopped answering.");return;}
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
void rw_close(){if(rw.state!=RwState::Form||rw.pcb)rw_end("",false);ssh2::wipe(&rw.f[2],sizeof rw.f[2]);ssh2::wipe(rw.pass,sizeof rw.pass);windows[remote_window].open=false;focus_visible_window();log("DELL BROWSER: closed\n");dirty=true;}
TuRect rw_field(const Window& w,int i){return {w.x+w.w/2-90,w.y+128+i*44,300,30};}
TuRect rw_button(const Window& w,int i){return {w.x+w.w/2-90+i*160,w.y+266,150,32};}
TuRect rw_stop(const Window& w){return {w.x+w.w/2-60,w.y+194,120,32};}
void paint_remote_frame(const Window& w){tu_paint_frame(w,remote_window,"Dell Browser",web_icon_16,-1);}
void paint_remote(const Window& w){
 const int x=w.x+4,y=w.y+31,cw=rw_cw(w),ch=rw_ch(w);
 if(rw.state==RwState::On){
  const int a=int(rw_c.w)<cw?int(rw_c.w):cw,b=int(rw_c.h)<ch?int(rw_c.h):ch;
  rw.fresh=false;rw_c.fresh();
  for(int j=0;j<b;++j){if(y+j<0||y+j>=height)continue;const uint32_t* s=rw_room.px+uint32_t(j)*rw_c.w;uint32_t* d=buffer+(y+j)*width;for(int i=0;i<a;++i)if(x+i>=0&&x+i<width)d[x+i]=s[i];}
  if(a<cw)box(x+a,y,cw-a,ch,0x202b34);
  if(b<ch)box(x,y+b,cw,ch-b,0x202b34);
  return;}
 const TuRect saved=tu_clip;tu_clip={x,y,cw,ch};
 box(x,y,cw,ch,0x22303c);const int mid=w.x+w.w/2;
 if(rw.back){                                                                                   // the last picture, darker, with what is going on
  const int a=rw.pic_w<cw?rw.pic_w:cw,b=rw.pic_h<ch?rw.pic_h:ch;
  for(int j=0;j<b;++j){if(y+j<0||y+j>=height)continue;const uint32_t* s=rw_room.px+uint32_t(j)*uint32_t(rw.pic_w);uint32_t* d=buffer+(y+j)*width;for(int i=0;i<a;++i)if(x+i>=0&&x+i<width)d[x+i]=(s[i]>>1&0x7f7f7f)+0x101418;}
  if(rw.state!=RwState::Trust){
   const tuey::Style text=tuey::with_size(tuey::default_style,3);const int bw=460;box(mid-bw/2-2,w.y+138,bw+4,104,0x6f9bb3);box(mid-bw/2,w.y+140,bw,100,0x22303c);
   tu_text(mid-tu_text_width(text,rw.note)/2,w.y+172,text,rw.note,0xffffff);const TuRect k=rw_stop(w);tu_button(k.x,k.y,k.w,"Stop");tu_clip=saved;return;}}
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
  else center(w.y+330,text,"The password is the one for the Dell itself. MOKI never saves it.",0xb7c7d1);
 }
 tu_clip=saved;
}
// 0.102.0: only the part of the picture that is new, and of that only what no other window hides. During a video everything on the desktop was
// drawn again for every picture. What the windows in front leave behind on it (their shadows, the soft pixels at their round corners) is put back
// the way tu_paint_frame does it. False: something is open that this does not know about, so all has to be drawn.
extern int drawn_x,drawn_y;void restore_pointer();void present_pointer();
bool rw_show(){
 const Window& w=windows[remote_window];rw.fresh=false;
 if(dirty||!w.open||w.hidden||rw.state!=RwState::On)return false;
 if(menu||file_menu||ctx_open()||gauge.open||press_active||drag>=0||rw_sizing()||file_dialog!=FileDialog::None||start_dragging||desk_drag>=0)return false;
 if(rw_c.hx1<=rw_c.hx0||rw_c.hy1<=rw_c.hy0)return true;
 const int left=w.x+4,top=w.y+31;const auto least=[](int a,int b){return a<b?a:b;};const auto most=[](int a,int b){return a>b?a:b;};
 const int x0=most(0,left+int(rw_c.hx0)),x1=least(least(width,left+rw_cw(w)),left+int(rw_c.hx1)),y0=most(0,top+int(rw_c.hy0)),y1=least(least(height-panel,top+rw_ch(w)),top+int(rw_c.hy1));
 rw_c.fresh();if(x0>=x1||y0>=y1)return true;
 int front[window_count],n=0;bool above=false;
 for(int k=0;k<window_count;++k){const int id=order[k];if(id==remote_window){above=true;continue;}const Window& f=windows[id];
  if(above&&f.open&&!f.hidden&&f.x<x1&&f.y<y1&&f.x+f.w+6>x0&&f.y+f.h+6>y0)front[n++]=id;}
 const TuRect saved=tu_clip;static uint8_t hidden[maxw];const bool point=drawn_x>=0&&drawn_x-40<x1&&drawn_x+64>x0&&drawn_y-40<y1&&drawn_y+64>y0;
 fb=&canvas;tu_clip={x0,y0,x1-x0,y1-y0};
 for(int y=y0;y<y1;++y){
  for(int x=x0;x<x1;++x)hidden[x]=0;
  const auto inset=[&](const Window& f,unsigned& edge){edge=0;if(f.max)return 0;const int yy=y-f.y,k=yy<tu_corner_rows?yy:f.h-1-yy<tu_corner_rows?f.h-1-yy:-1;if(k<0)return 0;edge=tu_corner_edge[k];return tu_corner_inset[k];};
  for(int k=0;k<n;++k){const Window& f=windows[front[k]];if(y<f.y||y>=f.y+f.h)continue;unsigned e;const int i=inset(f,e);for(int x=most(x0,f.x+i),end=least(x1,f.x+f.w-i);x<end;++x)hidden[x]=1;}
  const uint32_t* s=rw_room.px+uint32_t(y-top)*rw_c.w-left;uint32_t* d=buffer+y*width;for(int x=x0;x<x1;++x)if(!hidden[x])d[x]=s[x];
  for(int k=0;k<n;++k){const Window& f=windows[front[k]];if(f.max)continue;
   TuShadow r[tu_shadow_n];tu_shadow(f,r);for(const auto& q:r)if(y>=q.y&&y<q.y+q.h)for(int x=most(x0,q.x),end=least(x1,q.x+q.w);x<end;++x)if(!hidden[x])tu_mix(x,y,0x0a1218,q.a);
   if(y<f.y||y>=f.y+f.h)continue;unsigned e;const int i=inset(f,e);if(!e)continue;const uint32_t c=tu_frame_color(y-f.y,focus==front[k]);
   for(int j=0;j<2;++j){const int x=j?f.x+f.w-i:f.x+i-1;if(x>=x0&&x<x1&&!hidden[x])tu_mix(x,y,c,e);}}
  auto* to=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+uint64_t(y)*screen->pitch);for(int x=x0;x<x1;++x)if(!hidden[x])to[x]=d[x];
 }
 tu_clip=saved;fb=screen;if(point){restore_pointer();present_pointer();}return true;
}
bool rw_place(){const Window& w=windows[remote_window];int x=pointer_x-w.x-4,y=pointer_y-w.y-31;const bool in=x>=0&&y>=0&&x<int(rw_c.w)&&y<int(rw_c.h);if(x<0)x=0;if(y<0)y=0;if(x>=int(rw_c.w))x=int(rw_c.w)-1;if(y>=int(rw_c.h))y=int(rw_c.h)-1;const bool other=x!=rw.mx||y!=rw.my;rw.mx=x;rw.my=y;rw.moved=rw.moved||other;return in;}
void rw_buttons(unsigned b){rw.moved=false;rw_c.pointer(uint32_t(rw.mx),uint32_t(rw.my),b);}
void remote_press(const Window& w){
 dirty=true;
 if(rw.state==RwState::On){if(rw_place()){rw_buttons(0);rw_buttons(1);rw.held=true;}return;}
 const auto on=[&](const TuRect& r,int dx){return hit(r.x+dx,r.y,r.w,r.h);};
 if(rw.state==RwState::Trust){if(on(rw_button(w,0),-70))rw_trust(true);else if(on(rw_button(w,1),-70))rw_trust(false);return;}
 if(rw.back){if(on(rw_stop(w),0))rw_end("Stopped. The browser is still running on the Dell.",false);return;}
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
// ---- 0.99.1: what the desktop shows of the network: the sign above the clock, and Z: in Files when it came back
int net_kept=0;
void net_keep_tick(){
 if(usbx::wifi_state!=net_kept){net_kept=usbx::wifi_state;dirty=true;}
 if(fc.on)return;                                                                               // copying looks after its own link
 const bool was=smbk::up;
 if(::smb_keep_tick()||was!=smbk::up){if(windows[0].open)refresh();dirty=true;}
}
