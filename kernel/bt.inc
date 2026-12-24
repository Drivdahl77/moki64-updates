// Bluetooth (0.66.79): the laptop's Realtek RTL8821C Bluetooth radio (USB 0BDA:C024).
// Stage 2: start the radio (send its firmware), then list nearby Bluetooth devices. No pairing yet.
// Included inside namespace usbx. Everything has time-outs. UNVERIFIED on real hardware until Joe tries it.
#include "bt_fw_data.inc"      // the firmware from the builder's Linux (empty if none was found)
inline unsigned bt_le16(const uint8_t* p){return p[0]|(p[1]<<8);}
inline unsigned bt_le32(const uint8_t* p){return p[0]|(p[1]<<8)|(p[2]<<16)|(unsigned(p[3])<<24);}
struct BtEv{uint8_t n;uint8_t d[259];};
struct BtFound{uint8_t addr[6];unsigned cod;int rssi;uint8_t psrm;unsigned clk;char name[34];bool named;};
struct BtIo{
 bool ready=false,patched=false,up=false;Ring ri,rbi,rbo;uint64_t buf=0,bibuf=0,bobuf=0;bool pending=false,bi_pending=false,bo_done=false;unsigned bo_code=0;
 unsigned acl_max=0,credits=0;
 uint8_t as[300];unsigned an=0;
 BtEv q[24];unsigned qh=0,qt=0;unsigned long long events=0,lost=0,errs=0;unsigned last_code=0;
 // what the command in flight is waiting for
 unsigned want=0;bool got=false;uint8_t status=0;uint8_t ret[256];unsigned rlen=0;
 bool inq_done=false,name_done=false;
 BtFound f[16];unsigned nf=0;
 unsigned hist[64]={};unsigned le_n=0;uint8_t le_addr[8][7];int le_rssi[8];char le_name[8][20];unsigned le_total=0;
};
BtIo bio;
uint8_t bt_blob[65536+512];
void bt_arm(){
 if(bio.pending)return;
 bio.pending=true;
 bio.ri.push(bio.buf,bt.mps,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*bt.dev.slot,bt.dci);
}
void l2_acl_in(const uint8_t* p,unsigned n);
void bt_arm_bulk(){
 if(bio.bi_pending||!bt.bi_dci)return;
 bio.bi_pending=true;
 bio.rbi.push(bio.bibuf,1024,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*bt.dev.slot,bt.bi_dci);
}
bool bt_event(const Trb& t){
 const unsigned slot=t.control>>24,dci=(t.control>>16)&31,code=t.status>>24;
 if(!bt.ok||!bio.ready||slot!=bt.dev.slot)return false;
 if(bt.bi_dci&&dci==bt.bi_dci){
  bio.bi_pending=false;
  if(code==1||code==13){const unsigned resid=t.status&0xFFFFFF;if(1024>resid)l2_acl_in(virt(bio.bibuf),1024-resid);}
  else ++bio.errs;
  bt_arm_bulk();return true;
 }
 if(bt.bo_dci&&dci==bt.bo_dci){bio.bo_done=true;bio.bo_code=code;return true;}
 if(dci!=bt.dci)return false;
 bio.pending=false;
 if(code==1||code==13){
  const unsigned resid=t.status&0xFFFFFF;
  const unsigned n=bt.mps>resid?bt.mps-resid:0;
  const uint8_t* b=virt(bio.buf);
  for(unsigned i=0;i<n;++i){if(bio.an<sizeof(bio.as))bio.as[bio.an++]=b[i];else bio.an=0;}
  while(bio.an>=2&&bio.an>=2u+bio.as[1]){
   const unsigned len=2u+bio.as[1];
   if(bio.qt-bio.qh>=24){++bio.lost;++bio.qh;}
   BtEv& e=bio.q[bio.qt%24];e.n=uint8_t(len);for(unsigned i=0;i<len;++i)e.d[i]=bio.as[i];
   ++bio.qt;++bio.events;
   for(unsigned i=len;i<bio.an;++i)bio.as[i-len]=bio.as[i];
   bio.an-=len;
  }
  bt_arm();
 }else{
  ++bio.errs;bio.last_code=code;
  if(bio.errs<20)bt_arm();
 }
 return true;
}
bool bt_open(){
 Device& d=bt.dev;
 if(bio.ready)return true;
 unsigned code=control(d,0x00,9,bt.cfgvalue,0,0);
 if(code!=1){say("SET CONFIGURATION FAILED (");number(code);say(").\n");return false;}
 if(!bio.ri.init(16)){say("OUT OF MEMORY.\n");return false;}
 bio.buf=page();if(!bio.buf){say("OUT OF MEMORY.\n");return false;}
 uint32_t* ic=ctx_at(d.in_ctx,0);for(unsigned i=0;i<X.ctx/4*33;++i)ic[i]=0;
  const bool bulk=bt.bi_dci&&bt.bo_dci;
 if(bulk){
  if(!bio.rbi.init(16)||!bio.rbo.init(16)){say("OUT OF MEMORY.\n");return false;}
  bio.bibuf=page();bio.bobuf=page();if(!bio.bibuf||!bio.bobuf){say("OUT OF MEMORY.\n");return false;}
 }
 unsigned top=bt.dci;if(bulk){if(bt.bi_dci>top)top=bt.bi_dci;if(bt.bo_dci>top)top=bt.bo_dci;}
 ic[1]=1u|(1u<<bt.dci);
 if(bulk)ic[1]|=(1u<<bt.bi_dci)|(1u<<bt.bo_dci);
 uint32_t* sl=ctx_at(d.in_ctx,1);
 const uint32_t* cur=reinterpret_cast<const uint32_t*>(virt(d.out_ctx));
 for(unsigned i=0;i<8;++i)sl[i]=cur[i];
 sl[0]=(sl[0]&~(31u<<27))|(top<<27);
 if(bulk){
  uint32_t* bi=ctx_at(d.in_ctx,bt.bi_dci+1);bi[0]=0;bi[1]=(3u<<1)|(6u<<3)|(bt.bi_mps<<16);bi[2]=uint32_t(bio.rbi.phys)|1u;bi[3]=uint32_t(bio.rbi.phys>>32);bi[4]=bt.bi_mps;
  uint32_t* bo=ctx_at(d.in_ctx,bt.bo_dci+1);bo[0]=0;bo[1]=(3u<<1)|(2u<<3)|(bt.bo_mps<<16);bo[2]=uint32_t(bio.rbo.phys)|1u;bo[3]=uint32_t(bio.rbo.phys>>32);bo[4]=bt.bo_mps;
 }
 unsigned e;
 if(d.speed==1||d.speed==2){e=fls(bt.interval?bt.interval:1)-1+3;if(e<3)e=3;if(e>10)e=10;}
 else{e=bt.interval?bt.interval-1:0;if(e>15)e=15;}
 uint32_t* ep=ctx_at(d.in_ctx,bt.dci+1);
 ep[0]=e<<16;
 ep[1]=(3u<<1)|(7u<<3)|(bt.mps<<16);
 ep[2]=uint32_t(bio.ri.phys)|1u;ep[3]=uint32_t(bio.ri.phys>>32);
 ep[4]=bt.mps|(bt.mps<<16);
 code=command(d.in_ctx,(12u<<10)|(d.slot<<24));
 if(code!=1&&bulk){bt.bi_dci=bt.bo_dci=0;return bt_open();}              // the radio would not take the data channels: events only
 if(code!=1){say("CONFIGURE ENDPOINT FAILED (");number(code);say(").\n");return false;}
 bio.ready=true;bt_hook=bt_event;bt_arm();bt_arm_bulk();return true;
}
void bt_add(const uint8_t* addr,unsigned cod,int rssi,unsigned psrm,unsigned clk,const uint8_t* eir,unsigned eirlen){
 unsigned k=bio.nf;
 for(unsigned i=0;i<bio.nf;++i){bool same=true;for(unsigned j=0;j<6;++j)if(bio.f[i].addr[j]!=addr[j])same=false;if(same){k=i;break;}}
 if(k==bio.nf){if(bio.nf>=16)return;++bio.nf;BtFound& n=bio.f[k];for(unsigned j=0;j<6;++j)n.addr[j]=addr[j];n.name[0]=0;n.named=false;}
 BtFound& x=bio.f[k];x.cod=cod;x.rssi=rssi;x.psrm=uint8_t(psrm);x.clk=clk;
 for(unsigned i=0;i+1<eirlen;){
  const unsigned l=eir[i];if(!l||i+1+l>eirlen)break;
  const unsigned ty=eir[i+1];
  if((ty==8||ty==9)&&l>=2&&(ty==9||!x.named)){
   unsigned n=l-1;if(n>32)n=32;
   for(unsigned j=0;j<n;++j)x.name[j]=(eir[i+2+j]>=32&&eir[i+2+j]<127)?char(eir[i+2+j]):'.';
   x.name[n]=0;x.named=true;
  }
  i+=1+l;
 }
}
void bt_le_report(const uint8_t* p,unsigned plen){
 if(plen<2||p[0]!=1)return;
 unsigned off=2;
 for(unsigned r=0;r<p[1]&&off+10<=plen;++r){
  const uint8_t* a=p+off;const unsigned dl=a[8];
  if(off+10+dl>plen)break;
  ++bio.le_total;
  unsigned k=bio.le_n;
  for(unsigned i=0;i<bio.le_n;++i){bool same=true;for(unsigned j=0;j<6;++j)if(bio.le_addr[i][j]!=a[2+j])same=false;if(same){k=i;break;}}
  if(k==bio.le_n&&bio.le_n<8){for(unsigned j=0;j<6;++j)bio.le_addr[k][j]=a[2+j];bio.le_name[k][0]=0;++bio.le_n;}
  if(k<8){
   bio.le_rssi[k]=int(int8_t(a[9+dl]));
   for(unsigned i=0;i+1<dl;){const unsigned l=a[9+i];if(!l||i+1+l>dl)break;const unsigned ty=a[10+i];
    if((ty==8||ty==9)&&l>=2){unsigned n=l-1;if(n>18)n=18;for(unsigned j=0;j<n;++j){const uint8_t c=a[11+i+j];bio.le_name[k][j]=(c>=32&&c<127)?char(c):'.';}bio.le_name[k][n]=0;}
    i+=1+l;}
  }
  off+=10+dl;
 }
}
void bt_link_event(const uint8_t* p,unsigned plen,unsigned code);
void bt_dispatch(const BtEv& ev){
 const unsigned code=ev.d[0],plen=ev.d[1];const uint8_t* p=ev.d+2;
 if(code<64)++bio.hist[code];
 if(code==0x3E){bt_le_report(p,plen);return;}
 if(code==0x13&&plen>=1){for(unsigned i=0;i<p[0]&&1+4*(i+1)<=plen+0u;++i)bio.credits+=bt_le16(p+1+2*p[0]+2*i);return;}
 if(code==0x0E&&plen>=4){
  if(bt_le16(p+1)==bio.want){bio.got=true;bio.status=p[3];bio.rlen=plen-3;for(unsigned i=0;i<bio.rlen&&i<sizeof(bio.ret);++i)bio.ret[i]=p[3+i];}
 }else if(code==0x0F&&plen>=4){
  if(bt_le16(p+2)==bio.want){bio.got=true;bio.status=p[0];bio.rlen=0;}
 }else if(code==0x01){bio.inq_done=true;
 }else if(code==0x02&&plen>=1){
  for(unsigned i=0;i<p[0]&&2+14*(i+1)<=plen+1;++i){const uint8_t* r=p+1+14*i;bt_add(r,r[9]|(r[10]<<8)|(r[11]<<16),0,r[6],bt_le16(r+12),nullptr,0);}
 }else if(code==0x22&&plen>=1){
  for(unsigned i=0;i<p[0]&&2+14*(i+1)<=plen+1;++i){const uint8_t* r=p+1+14*i;bt_add(r,r[8]|(r[9]<<8)|(r[10]<<16),int(int8_t(r[13])),r[6],bt_le16(r+11),nullptr,0);}
 }else if(code==0x2F&&plen>=15){
  const uint8_t* r=p+1;bt_add(r,r[8]|(r[9]<<8)|(r[10]<<16),int(int8_t(r[13])),r[6],bt_le16(r+11),p+15,plen-15);
 }else if(code==0x07&&plen>=7){
  bio.name_done=true;
  if(p[0]==0)for(unsigned i=0;i<bio.nf;++i){
   bool same=true;for(unsigned j=0;j<6;++j)if(bio.f[i].addr[j]!=p[1+j])same=false;
   if(same){unsigned n=0;for(;n<32&&7+n<plen&&p[7+n];++n)bio.f[i].name[n]=(p[7+n]>=32&&p[7+n]<127)?char(p[7+n]):'.';bio.f[i].name[n]=0;bio.f[i].named=n>0;}
  }
 }else bt_link_event(p,plen,code);
}
void bt_drain(){while(bio.qh!=bio.qt){const BtEv e=bio.q[bio.qh%24];++bio.qh;bt_dispatch(e);}}
template<class F> bool bt_pump(unsigned ms,F stop){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  Trb t;
  while(next_event(t)){
   if(((t.control>>10)&63)!=32)continue;
   handle_transfer(t);
  }
  bt_drain();
  if(stop())return true;
  if(perf::ticks()-start>per*ms)return false;
  asm volatile("pause");
 }
}
// Sends one HCI command and waits for its answer (Command Complete or Command Status).
bool bt_cmd(unsigned op,const uint8_t* par,unsigned n,unsigned ms=1000){
 uint8_t* b=virt(X.buf);b[0]=uint8_t(op);b[1]=uint8_t(op>>8);b[2]=uint8_t(n);
 for(unsigned i=0;i<n;++i)b[3+i]=par[i];
 bio.want=op;bio.got=false;bio.rlen=0;bio.status=0xFF;
 const unsigned code=control(bt.dev,0x20,0,0,0,uint16_t(3+n));
 if(code!=1&&code!=13){say("   COMMAND ");say_hex(op,4);say(" NOT SENT (");number(code);say(").\n");return false;}
 if(!bt_pump(ms,[]{return bio.got;})){say("   COMMAND ");say_hex(op,4);say(" GOT NO ANSWER.\n");return false;}
 return true;
}
void bt_addr_text(const uint8_t* a){for(unsigned i=0;i<6;++i){if(i)say(":");aic_hex2(a[5-i]);}}
bool bt_version(unsigned& hv,unsigned& hr,unsigned& lv,unsigned& ls){
 if(!bt_cmd(0x1001,nullptr,0)||bio.status!=0||bio.rlen<9)return false;
 hv=bio.ret[1];hr=bt_le16(bio.ret+2);lv=bio.ret[4];ls=bt_le16(bio.ret+7);return true;
}
// Realtek: choose the right patch from the file, add the settings, send it in pieces.
bool bt_firmware(unsigned rom){
 if(bt_fw_len<64){say("THIS BUILD HAS NO BLUETOOTH FIRMWARE. BUILD ON THE LAPTOP'S LINUX (FILES rtl8821c_fw.bin AND rtl8821c_config.bin IN /lib/firmware/rtl_bt).\n");return false;}
 const uint8_t* f=bt_fw_data;
 static const char sig[9]="Realtech";
 for(unsigned i=0;i<8;++i)if(f[i]!=uint8_t(sig[i])){say("THE FIRMWARE FILE HAS AN UNKNOWN FORMAT.\n");return false;}
 const unsigned fwver=bt_le32(f+8),np=bt_le16(f+12);
 if(np==0||np>64||14+np*8>bt_fw_len){say("THE FIRMWARE FILE LOOKS WRONG.\n");return false;}
 const uint8_t* chip=f+14;const uint8_t* plen=chip+np*2;const uint8_t* poff=plen+np*2;
 unsigned pick=np;
 for(unsigned i=0;i<np;++i)if(bt_le16(chip+2*i)==rom+1)pick=i;
 if(pick==np){say("THE FIRMWARE FILE HAS NO PATCH FOR ROM VERSION ");number(rom);say(".\n");return false;}
 const unsigned off=bt_le32(poff+4*pick),len=bt_le16(plen+2*pick);
 if(len<4||off+len>bt_fw_len){say("THE FIRMWARE PATCH LOOKS WRONG.\n");return false;}
 for(unsigned i=0;i<len;++i)bt_blob[i]=f[off+i];
 for(unsigned i=0;i<4;++i)bt_blob[len-4+i]=uint8_t(fwver>>(8*i));
 unsigned total=len;
 for(unsigned i=0;i<bt_cfg_len&&total<sizeof(bt_blob);++i)bt_blob[total++]=bt_cfg_data[i];
 say("   SENDING THE FIRMWARE (");number(total);say(" BYTES, VERSION ");say_hex(fwver,8);say(")");
 const unsigned frags=(total+251)/252;
 for(unsigned i=0;i<frags;++i){
  unsigned idx=i<=0x7f?i:((i&0x7f)+1);
  const unsigned n=(i+1==frags)?total-i*252:252;
  if(i+1==frags)idx|=0x80;
  uint8_t par[253];par[0]=uint8_t(idx);
  for(unsigned j=0;j<n;++j)par[1+j]=bt_blob[i*252+j];
  if(!bt_cmd(0xFC20,par,n+1,2000)){say("\n   STOPPED AT PIECE ");number(i+1);say(" OF ");number(frags);say(".\n");return false;}
  if(bio.status!=0){say("\n   THE RADIO REFUSED PIECE ");number(i+1);say(" (STATUS ");say_hex(bio.status,2);say(").\n");return false;}
  if(i%20==19)say(".");
 }
 say("\n");return true;
}
void bt_show_found(){
 for(unsigned i=0;i<bio.nf;++i){
  const BtFound& x=bio.f[i];
  say("   ");number(i+1);say(". ");bt_addr_text(x.addr);say("  CLASS ");say_hex(x.cod,6);
  const unsigned major=(x.cod>>8)&31;
  say(major==4?" (AUDIO)":major==2?" (PHONE)":major==1?" (COMPUTER)":major==5?" (INPUT)":"");
  if(x.rssi){say("  SIGNAL -");number(unsigned(-x.rssi));}
  say("  \"");say(x.named?x.name:"?");say("\"\n");
 }
}
bool bt_inquiry(){
 bio.nf=0;bio.inq_done=false;
 const uint8_t par[5]={0x33,0x8B,0x9E,10,0};
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 say("LOOKING FOR BLUETOOTH DEVICES (ABOUT 10 SECONDS). PUT THE SPEAKER IN PAIRING MODE.\n");
 if(!bt_cmd(0x0401,par,5,2000))return false;
 if(bio.status!=0){say("   THE RADIO REFUSED TO SEARCH (STATUS ");say_hex(bio.status,2);say(").\n");return false;}
 if(!bt_pump(20000,[]{return bio.inq_done;}))say("   THE SEARCH DID NOT REPORT AN END.\n");
 say("   THE SEARCH TOOK ");number(unsigned((perf::ticks()-t0)/per/100));say(" TENTHS OF A SECOND.\n");
 // ask for the names of the devices that did not tell us
 unsigned asked=0;
 for(unsigned i=0;i<bio.nf&&asked<8;++i){
  if(bio.f[i].named)continue;
  ++asked;
  uint8_t p[10];for(unsigned j=0;j<6;++j)p[j]=bio.f[i].addr[j];
  p[6]=bio.f[i].psrm;p[7]=0;p[8]=uint8_t(bio.f[i].clk);p[9]=uint8_t((bio.f[i].clk>>8)|0x80);
  bio.name_done=false;
  if(!bt_cmd(0x0419,p,10,1000)||bio.status!=0)continue;
  bt_pump(4000,[]{return bio.name_done;});
 }
 say("FOUND ");number(bio.nf);say(" BLUETOOTH DEVICE(S):\n");
 bt_show_found();
 return true;
}

// ---- connect and pair (stage 3) ----
struct BtKey{bool have=false;uint8_t addr[6];uint8_t key[16];};
BtKey bt_keys[4];
struct BtLink{bool conn_done=false,auth_done=false,enc_done=false,need_key=false,need_io=false,need_conf=false,disc=false;
 unsigned conn_status=0xFF,auth_status=0xFF,enc_status=0xFF,handle=0xFFFF;bool enc_on=false;uint8_t pa[6];uint8_t gotkey[16];bool gotkey_ok=false;};
BtLink bl;
bool bt_same_addr(const uint8_t* a,const uint8_t* b){for(unsigned i=0;i<6;++i)if(a[i]!=b[i])return false;return true;}
void bt_link_event(const uint8_t* p,unsigned plen,unsigned code){
 if(code==0x03&&plen>=11){bl.conn_done=true;bl.conn_status=p[0];bl.handle=bt_le16(p+1)&0xFFF;}
 else if(code==0x05&&plen>=4){if((bt_le16(p+1)&0xFFF)==bl.handle)bl.disc=true;}
 else if(code==0x06&&plen>=3){bl.auth_done=true;bl.auth_status=p[0];}
 else if(code==0x08&&plen>=4){bl.enc_done=true;bl.enc_status=p[0];bl.enc_on=p[3]!=0;}
 else if(code==0x17&&plen>=6){for(unsigned i=0;i<6;++i)bl.pa[i]=p[i];bl.need_key=true;}
 else if(code==0x31&&plen>=6){for(unsigned i=0;i<6;++i)bl.pa[i]=p[i];bl.need_io=true;}
 else if(code==0x33&&plen>=6){for(unsigned i=0;i<6;++i)bl.pa[i]=p[i];bl.need_conf=true;}
 else if(code==0x18&&plen>=22){
  for(unsigned i=0;i<4;++i){
   if(!bt_keys[i].have||bt_same_addr(bt_keys[i].addr,p)){bt_keys[i].have=true;for(unsigned j=0;j<6;++j)bt_keys[i].addr[j]=p[j];for(unsigned j=0;j<16;++j)bt_keys[i].key[j]=p[6+j];bl.gotkey_ok=true;break;}
  }
 }
}
void bt_service(){
 if(bl.need_key){
  bl.need_key=false;
  const BtKey* k=nullptr;for(unsigned i=0;i<4;++i)if(bt_keys[i].have&&bt_same_addr(bt_keys[i].addr,bl.pa))k=&bt_keys[i];
  uint8_t par[22];for(unsigned i=0;i<6;++i)par[i]=bl.pa[i];
  if(k){for(unsigned i=0;i<16;++i)par[6+i]=k->key[i];say("   USING THE SAVED LINK KEY.\n");bt_cmd(0x040B,par,22);}
  else bt_cmd(0x040C,par,6);
 }
 if(bl.need_io){
  bl.need_io=false;
  uint8_t par[9];for(unsigned i=0;i<6;++i)par[i]=bl.pa[i];par[6]=3;par[7]=0;par[8]=4;     // no screen, no keyboard; no out-of-band data; general bonding
  say("   SPEAKER ASKED HOW WE PAIR: JUST WORKS.\n");bt_cmd(0x042B,par,9);
 }
 if(bl.need_conf){
  bl.need_conf=false;
  say("   CONFIRMING THE PAIRING.\n");bt_cmd(0x042C,bl.pa,6);
 }
}
// Connects to one device and pairs with it (secure simple pairing, "just works"), then turns on encryption.
bool bt_pair(const BtFound& x){
 bl=BtLink();
 say("CONNECTING TO ");bt_addr_text(x.addr);say(" \"");say(x.named?x.name:"?");say("\"...\n");
 uint8_t par[13];for(unsigned i=0;i<6;++i)par[i]=x.addr[i];
 par[6]=0x18;par[7]=0xCC;par[8]=x.psrm;par[9]=0;par[10]=uint8_t(x.clk);par[11]=uint8_t((x.clk>>8)|0x80);par[12]=1;
 if(!bt_cmd(0x0405,par,13,2000))return false;
 if(bio.status!=0){say("   THE RADIO REFUSED TO CONNECT (STATUS ");say_hex(bio.status,2);say(").\n");return false;}
 if(!bt_pump(20000,[]{return bl.conn_done;})){say("   NO ANSWER FROM THE SPEAKER IN 20 SECONDS. IS IT STILL IN PAIRING MODE AND CLOSE?\n");
  uint8_t c[6];for(unsigned i=0;i<6;++i)c[i]=x.addr[i];bt_cmd(0x0408,c,6);return false;}
 if(bl.conn_status!=0){say("   CONNECTION FAILED (STATUS ");say_hex(bl.conn_status,2);say(").\n");return false;}
 say("   CONNECTED (LINK ");number(bl.handle);say(").\n");
 uint8_t h[2]={uint8_t(bl.handle),uint8_t(bl.handle>>8)};
 say("   PAIRING...\n");
 if(!bt_cmd(0x0411,h,2,2000))return false;
 if(bio.status!=0){say("   PAIRING REFUSED (STATUS ");say_hex(bio.status,2);say(").\n");return false;}
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 while(!bl.auth_done&&!bl.disc&&perf::ticks()-t0<per*30000){
  bt_pump(20,[]{return bl.need_key||bl.need_io||bl.need_conf||bl.auth_done||bl.disc;});
  bt_service();
 }
 if(bl.disc&&!bl.auth_done){say("   THE SPEAKER HUNG UP DURING PAIRING.\n");return false;}
 if(!bl.auth_done){say("   PAIRING DID NOT FINISH IN 30 SECONDS.\n");return false;}
 if(bl.auth_status!=0){say("   PAIRING FAILED (STATUS ");say_hex(bl.auth_status,2);say(").\n");return false;}
 say("   PAIRED.");say(bl.gotkey_ok?" LINK KEY KEPT IN MEMORY.\n":"\n");
 const uint8_t en[3]={h[0],h[1],1};
 if(!bt_cmd(0x0413,en,3,2000)||bio.status!=0){say("   COULD NOT TURN ON ENCRYPTION.\n");return false;}
 bt_pump(5000,[]{return bl.enc_done;});
 say(bl.enc_done&&bl.enc_status==0&&bl.enc_on?"   LINK IS ENCRYPTED.\n":"   ENCRYPTION DID NOT CONFIRM.\n");
 return true;
}

// ---- sound (stage 4): ACL data, L2CAP channels, AVDTP, and a test tone encoded as SBC ----
#include "../include/sbc.hpp"
struct L2Pdu{uint16_t cid;uint16_t n;uint8_t d[700];};
struct L2Ch{bool used=false,connected=false,failed=false,cfg_in=false,cfg_out=false,closed=false;unsigned local=0,remote=0,psm=0,mtu=672;};
struct L2State{
 L2Pdu q[10];unsigned qh=0,qt=0;unsigned dropped=0;
 uint8_t asm_buf[1100];unsigned asm_n=0,asm_expect=0;
 L2Ch ch[3];unsigned id=1;
};
L2State l2;
unsigned l2_dbg=0;
void l2_trace(const char* dir,unsigned code,unsigned id,const uint8_t* p,unsigned n){
 if(l2_dbg>=14)return;++l2_dbg;
 say("   L2CAP ");say(dir);say(" ");say_hex(code,2);say(" ID ");number(id);say(":");
 for(unsigned i=0;i<n&&i<10;++i){say(" ");say_hex(p[i],2);}say("\n");
}
static const int16_t bt_sin[256]={0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,0,-804,-1608,-2410,-3212,-4011,-4808,-5602,-6393,-7179,-7962,-8739,-9512,-10278,-11039,-11793,-12539,-13279,-14010,-14732,-15446,-16151,-16846,-17530,-18204,-18868,-19519,-20159,-20787,-21403,-22005,-22594,-23170,-23731,-24279,-24811,-25329,-25832,-26319,-26790,-27245,-27683,-28105,-28510,-28898,-29268,-29621,-29956,-30273,-30571,-30852,-31113,-31356,-31580,-31785,-31971,-32137,-32285,-32412,-32521,-32609,-32678,-32728,-32757,-32767,-32757,-32728,-32678,-32609,-32521,-32412,-32285,-32137,-31971,-31785,-31580,-31356,-31113,-30852,-30571,-30273,-29956,-29621,-29268,-28898,-28510,-28105,-27683,-27245,-26790,-26319,-25832,-25329,-24811,-24279,-23731,-23170,-22594,-22005,-21403,-20787,-20159,-19519,-18868,-18204,-17530,-16846,-16151,-15446,-14732,-14010,-13279,-12539,-11793,-11039,-10278,-9512,-8739,-7962,-7179,-6393,-5602,-4808,-4011,-3212,-2410,-1608,-804};
bool l2_queued(){return l2.qh!=l2.qt;}
// One ACL packet from the radio: put the pieces of an L2CAP packet together and queue it.
void l2_acl_in(const uint8_t* p,unsigned n){
 if(n<4)return;
 const unsigned pb=(bt_le16(p)>>12)&3,len=bt_le16(p+2);
 if(len+4>n)return;
 const uint8_t* d=p+4;
 if(pb==1){
  if(!l2.asm_expect)return;
  for(unsigned i=0;i<len&&l2.asm_n<sizeof(l2.asm_buf);++i)l2.asm_buf[l2.asm_n++]=d[i];
 }else{
  l2.asm_n=0;for(unsigned i=0;i<len&&l2.asm_n<sizeof(l2.asm_buf);++i)l2.asm_buf[l2.asm_n++]=d[i];
  l2.asm_expect=l2.asm_n>=4?4+bt_le16(l2.asm_buf):0;
 }
 if(l2.asm_expect&&l2.asm_n>=l2.asm_expect){
  const unsigned pl=l2.asm_expect-4;
  if(l2.qt-l2.qh>=10||pl>sizeof(l2.q[0].d))++l2.dropped;
  else{L2Pdu& q=l2.q[l2.qt%10];q.cid=uint16_t(bt_le16(l2.asm_buf+2));q.n=uint16_t(pl);for(unsigned i=0;i<pl;++i)q.d[i]=l2.asm_buf[4+i];++l2.qt;}
  l2.asm_expect=0;l2.asm_n=0;
 }
}
// Sends bytes to the radio as ACL packets (split to the radio's packet size), one packet at a time, waiting for room.
bool bt_acl_send(unsigned handle,const uint8_t* d,unsigned n){
 unsigned off=0;bool first=true;
 const unsigned maxp=bio.acl_max&&bio.acl_max<2000?bio.acl_max:339;
 while(off<n||first){
  unsigned part=n-off;if(part>maxp)part=maxp;
  if(bio.credits==0){if(!bt_pump(1000,[]{return bio.credits>0;})){say("   THE RADIO STOPPED TAKING DATA.\n");return false;}}
  --bio.credits;
  uint8_t* b=virt(bio.bobuf);
  const unsigned hv=(handle&0xFFF)|((first?2u:1u)<<12);
  b[0]=uint8_t(hv);b[1]=uint8_t(hv>>8);b[2]=uint8_t(part);b[3]=uint8_t(part>>8);
  for(unsigned i=0;i<part;++i)b[4+i]=d[off+i];
  bio.bo_done=false;
  bio.rbo.push(bio.bobuf,4+part,(1u<<10)|(1u<<5));
  wr(X.db,4*bt.dev.slot,bt.bo_dci);
  if(!bt_pump(1000,[]{return bio.bo_done;})){say("   THE RADIO DID NOT TAKE A DATA PACKET.\n");return false;}
  if(bio.bo_code!=1&&bio.bo_code!=13){say("   DATA PACKET ERROR ");number(bio.bo_code);say(".\n");return false;}
  off+=part;first=false;
 }
 return true;
}
bool l2_send(unsigned cid,const uint8_t* d,unsigned n){
 static uint8_t b[720];if(n>700)return false;
 b[0]=uint8_t(n);b[1]=uint8_t(n>>8);b[2]=uint8_t(cid);b[3]=uint8_t(cid>>8);
 for(unsigned i=0;i<n;++i)b[4+i]=d[i];
 return bt_acl_send(bl.handle,b,4+n);
}
bool l2_sig(unsigned code,unsigned id,const uint8_t* d,unsigned n){
 uint8_t b[64];if(n>60)return false;
 l2_trace("SENT",code,id,d,n);
 b[0]=uint8_t(code);b[1]=uint8_t(id);b[2]=uint8_t(n);b[3]=0;
 for(unsigned i=0;i<n;++i)b[4+i]=d[i];
 return l2_send(1,b,4+n);
}
L2Ch* l2_by_local(unsigned c){for(auto& x:l2.ch)if(x.used&&x.local==c)return &x;return nullptr;}
// Something arrived on the signalling channel: answer what the speaker asks.
void l2_signal(const L2Pdu& q){
 if(q.n<4)return;
 const unsigned code=q.d[0],id=q.d[1],len=bt_le16(q.d+2);const uint8_t* p=q.d+4;
 if(len+4>q.n)return;
 l2_trace("GOT ",code,id,p,len);
 if(code==0x03&&len>=8){
  L2Ch* c=l2_by_local(bt_le16(p+2));
  if(c){const unsigned res=bt_le16(p+4);if(res==0){c->remote=bt_le16(p);c->connected=true;}else if(res!=1)c->failed=true;}
 }else if(code==0x04&&len>=4){
  L2Ch* c=l2_by_local(bt_le16(p));
  if(c){
   for(unsigned i=4;i+2<=len;){const unsigned ty=p[i]&0x7F,l=p[i+1];if(i+2+l>len)break;if(ty==1&&l==2)c->mtu=bt_le16(p+i+2);i+=2+l;}
   uint8_t r[6]={uint8_t(c->remote),uint8_t(c->remote>>8),0,0,0,0};l2_sig(0x05,id,r,6);c->cfg_in=true;
  }else{uint8_t r[6]={p[0],p[1],0,0,2,0};l2_sig(0x05,id,r,6);}
 }else if(code==0x05&&len>=6){
  L2Ch* c=l2_by_local(bt_le16(p));
  if(c){if(bt_le16(p+4)==0)c->cfg_out=true;else c->failed=true;}
 }else if(code==0x06&&len>=4){
  uint8_t r[4]={p[0],p[1],p[2],p[3]};l2_sig(0x07,id,r,4);
  L2Ch* c=l2_by_local(bt_le16(p+2));if(c)c->closed=true;
 }else if(code==0x07&&len>=4){
  L2Ch* c=l2_by_local(bt_le16(p+2));if(c)c->closed=true;
 }else if(code==0x08){
  l2_sig(0x09,id,p,len>40?40:len);
 }else if(code==0x0A&&len>=2){
  uint8_t r[4]={p[0],p[1],1,0};l2_sig(0x0B,id,r,4);
 }else if(code==0x02&&len>=4){                                     // the speaker wants to open a channel of its own: not now
  uint8_t r[8]={0,0,p[2],p[3],2,0,0,0};l2_sig(0x03,id,r,8);
 }
}
// Waits for the next packet on channel `cid` (answering signalling packets on the way).
bool l2_next(unsigned cid,unsigned ms,L2Pdu& out){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 for(;;){
  while(l2_queued()){
   L2Pdu q=l2.q[l2.qh%10];++l2.qh;
   if(q.cid==1){l2_signal(q);continue;}
   if(q.cid==cid){out=q;return true;}
  }
  if(perf::ticks()-t0>per*ms)return false;
  bt_pump(5,[]{return l2_queued();});
 }
}
bool l2_open(unsigned psm,unsigned local,unsigned idx){
 L2Ch& c=l2.ch[idx];c=L2Ch();c.used=true;c.local=local;c.psm=psm;
 uint8_t r[4]={uint8_t(psm),uint8_t(psm>>8),uint8_t(local),uint8_t(local>>8)};
 if(!l2_sig(0x02,l2.id++,r,4))return false;
 L2Pdu none;
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 while(!c.connected&&!c.failed&&perf::ticks()-t0<per*5000)l2_next(0xFFFF,50,none);
 if(!c.connected){say("   THE SPEAKER REFUSED THE AUDIO CHANNEL.\n");return false;}
 uint8_t q[4]={uint8_t(c.remote),uint8_t(c.remote>>8),0,0};
 if(!l2_sig(0x04,l2.id++,q,4))return false;
 const uint64_t t1=perf::ticks();
 while(!(c.cfg_in&&c.cfg_out)&&!c.failed&&perf::ticks()-t1<per*5000)l2_next(0xFFFF,50,none);
 if(!(c.cfg_in&&c.cfg_out)){say("   THE AUDIO CHANNEL SET-UP DID NOT FINISH (THEIR SIDE ");say(c.cfg_in?"DONE":"MISSING");say(", OURS ");say(c.cfg_out?"DONE":"MISSING");say(", DROPPED ");number(l2.dropped);say(").\n");return false;}
 return true;
}
// ---- AVDTP (the audio streaming protocol) ----
unsigned av_label=0;
// Sends one command and waits for the answer. Returns 2 (accepted), 3 (rejected) or 0 (no answer). The answer's parameters go to `rsp`.
unsigned av_tx(unsigned sig,const uint8_t* par,unsigned n,uint8_t* rsp,unsigned& rlen){
 uint8_t b[40];if(n>36)return 0;
 const unsigned label=av_label++&15;
 b[0]=uint8_t(label<<4);b[1]=uint8_t(sig);for(unsigned i=0;i<n;++i)b[2+i]=par[i];
 if(!l2_send(l2.ch[0].remote,b,2+n))return 0;
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 while(perf::ticks()-t0<per*4000){
  L2Pdu q;if(!l2_next(l2.ch[0].local,200,q))continue;
  if(q.n<2)continue;
  const unsigned msg=q.d[0]&3,lbl=q.d[0]>>4;
  if(msg==0){                                                         // the speaker asks us something
   uint8_t r[3]={uint8_t((lbl<<4)|(q.d[1]==0x0D?2:3)),q.d[1],1};
   l2_send(l2.ch[0].remote,r,q.d[1]==0x0D?2:3);continue;
  }
  if(lbl==label&&q.d[1]==sig){rlen=q.n-2;if(rlen>60)rlen=60;for(unsigned i=0;i<rlen;++i)rsp[i]=q.d[2+i];return msg;}
 }
 return 0;
}
unsigned bt_tone_ms=5000;
bool bt_a2dp_tone(){
 say("OPENING THE AUDIO CONTROL CHANNEL...\n");
 if(!l2_open(0x19,0x40,0)){return false;}
 uint8_t rsp[64];unsigned rl=0,res;
 res=av_tx(0x01,nullptr,0,rsp,rl);
 if(res!=2){say("   THE SPEAKER DID NOT ANSWER THE AUDIO DISCOVERY.\n");return false;}
 unsigned seid=0;
 for(unsigned i=0;i+1<rl;i+=2)if(((rsp[i]>>1)&1)==0&&(rsp[i+1]>>4)==0&&((rsp[i+1]>>3)&1)==1){seid=rsp[i]>>2;break;}
 if(!seid){say("   THE SPEAKER HAS NO FREE AUDIO INPUT.\n");return false;}
 say("   SPEAKER AUDIO INPUT ");number(seid);say(".\n");
 uint8_t sp=uint8_t(seid<<2);
 res=av_tx(0x02,&sp,1,rsp,rl);
 if(res!=2){say("   COULD NOT ASK WHAT THE SPEAKER CAN DO.\n");return false;}
 unsigned f0=0,f1=0,minb=2,maxb=35;bool got=false;
 for(unsigned i=0;i+2<=rl;){const unsigned cat=rsp[i],l=rsp[i+1];if(i+2+l>rl)break;
  if(cat==7&&l>=6&&rsp[i+3]==0){f0=rsp[i+4];f1=rsp[i+5];minb=rsp[i+6];maxb=rsp[i+7];got=true;}
  i+=2+l;}
 if(!got){say("   THE SPEAKER DOES NOT PLAY SBC AUDIO.\n");return false;}
 unsigned freq=0xFF;
 if(f0&0x20)freq=2;else if(f0&0x10)freq=3;
 if(freq==0xFF||!(f0&0x02)||!(f1&0x10)||!(f1&0x04)||!(f1&0x01)){say("   THE SPEAKER'S SBC SETTINGS DO NOT MATCH WHAT I CAN SEND (");say_hex(f0,2);say(" ");say_hex(f1,2);say(").\n");return false;}
 unsigned pool=35;if(pool>maxb)pool=maxb;if(pool<minb)pool=minb;
 {
  uint8_t c[14]={sp,uint8_t(1<<2),1,0,7,6,0,0,uint8_t((freq==2?0x20:0x10)|0x02),uint8_t(0x10|0x04|0x01),uint8_t(pool),uint8_t(pool)};
  res=av_tx(0x03,c,12,rsp,rl);
  if(res!=2){say("   THE SPEAKER REFUSED THE AUDIO SETTINGS");if(res==3&&rl>=2){say(" (CODE ");say_hex(rsp[1],2);say(")");}say(".\n");return false;}
 }
 say("   AUDIO SETTINGS: ");say(freq==2?"44.1":"48");say(" KHZ STEREO, BITPOOL ");number(pool);say(".\n");
 res=av_tx(0x06,&sp,1,rsp,rl);
 if(res!=2){say("   THE SPEAKER WOULD NOT OPEN THE STREAM.\n");return false;}
 if(!l2_open(0x19,0x41,1)){return false;}
 res=av_tx(0x07,&sp,1,rsp,rl);
 if(res!=2){say("   THE SPEAKER WOULD NOT START THE STREAM.\n");return false;}
 say("PLAYING A TEST TONE...\n");
 sbc::Encoder enc;enc.freq=freq;enc.bitpool=pool;
 const unsigned rate=freq==2?44100:48000;
 const unsigned per_pkt=5;                                           // SBC frames per packet
 const unsigned frame_len=enc.frame_bytes();
 uint8_t pk[720];uint16_t seq=1;uint32_t ts=0;uint32_t phase=0;
 const uint32_t step=uint32_t((uint64_t(440)<<32)/rate);
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 const unsigned total_pk=unsigned((uint64_t(bt_tone_ms)*rate/1000)/(128*per_pkt))+1;
 unsigned sent=0;
 int16_t pcm[256];
 while(sent<total_pk&&!bl.disc){
  const uint64_t elapsed_us=(perf::ticks()-t0)*1000/per;
  const uint64_t due_us=uint64_t(sent)*per_pkt*128*1000000/rate;
  if(elapsed_us+80000<due_us){bt_pump(2,[]{return false;});continue;}
  pk[0]=0x80;pk[1]=0x60;pk[2]=uint8_t(seq>>8);pk[3]=uint8_t(seq);
  pk[4]=uint8_t(ts>>24);pk[5]=uint8_t(ts>>16);pk[6]=uint8_t(ts>>8);pk[7]=uint8_t(ts);
  pk[8]=0;pk[9]=0;pk[10]=0;pk[11]=1;pk[12]=uint8_t(per_pkt);
  for(unsigned f=0;f<per_pkt;++f){
   for(unsigned i=0;i<128;++i){
    const unsigned pos=(sent*per_pkt+f)*128+i;                       // sample number, for the fade in and out
    int32_t a=8000;
    const unsigned fade=rate/20;
    const unsigned all=total_pk*per_pkt*128;
    if(pos<fade)a=int32_t(int64_t(a)*pos/fade);else if(pos+fade>all)a=int32_t(int64_t(a)*(all>pos?all-pos:0)/fade);
    const int16_t v=int16_t((int32_t(bt_sin[phase>>24])*a)>>15);
    phase+=step;pcm[2*i]=v;pcm[2*i+1]=v;
   }
   enc.encode(pcm,pk+13+f*frame_len);
  }
  if(!l2_send(l2.ch[1].remote,pk,13+per_pkt*frame_len)){say("   COULD NOT SEND SOUND.\n");break;}
  ++seq;ts+=128*per_pkt;++sent;
  bt_pump(0,[]{return true;});
 }
 say("   SENT ");number(sent);say(" SOUND PACKETS.\n");
 res=av_tx(0x08,&sp,1,rsp,rl);
 uint8_t h[3]={uint8_t(bl.handle),uint8_t(bl.handle>>8),0x13};
 bt_cmd(0x0406,h,3,2000);
 bt_pump(2000,[]{return bl.disc;});
 return true;
}
bool bt_start(){
 quiet=false;
 if(!X.running){say("THE USB DRIVER IS NOT RUNNING.\n");return false;}
 if(!bt.ok){say("NO BLUETOOTH RADIO (0BDA:C024) WAS FOUND ON USB. TYPE USB AND SEND A PHOTO.\n");return false;}
 say("STARTING THE BLUETOOTH RADIO...\n");
 if(!bt_open())return false;
 say("   RADIO CHANNEL OPEN.\n");
 unsigned hv=0,hr=0,lv=0,ls=0;
 if(!bio.up){
  if(!bt_version(hv,hr,lv,ls)){
   say("   NO ANSWER TO THE VERSION QUESTION. TRYING A RESET FIRST.\n");
   if(!bt_cmd(0x0C03,nullptr,0,2000))return false;
   pause_ms(100);
   if(!bt_version(hv,hr,lv,ls)){say("   STILL NO VERSION. STOPPING.\n");return false;}
  }
  say("   VERSION: HCI ");number(hv);say(" REVISION ");say_hex(hr,4);say(", LMP ");number(lv);say(" SUBVERSION ");say_hex(ls,4);say("\n");
  if(ls==0x8821){
   if(bt_cmd(0xFC6D,nullptr,0)&&bio.status==0&&bio.rlen>=2){
    const unsigned rom=bio.ret[1];
    say("   RADIO ROM VERSION ");number(rom);say("\n");
    if(!bt_firmware(rom))return false;
    pause_ms(300);
    if(bt_cmd(0x0C03,nullptr,0,3000)&&bio.status==0)say("   RADIO RESET AFTER THE FIRMWARE: OK\n");
    else{say("   RADIO DID NOT ANSWER AFTER THE FIRMWARE. STOPPING.\n");return false;}
    if(bt_version(hv,hr,lv,ls)){say("   NEW VERSION: HCI ");number(hv);say(" REVISION ");say_hex(hr,4);say(", LMP SUBVERSION ");say_hex(ls,4);say("\n");}
   }else{say("   COULD NOT READ THE ROM VERSION.\n");return false;}
  }else{
   if(!bt_cmd(0x0C03,nullptr,0,3000)||bio.status!=0){say("   RESET FAILED.\n");return false;}
  }
  if(bt_cmd(0x1009,nullptr,0)&&bio.status==0&&bio.rlen>=7){say("   RADIO ADDRESS: ");bt_addr_text(bio.ret+1);say("\n");}
  const uint8_t mask[8]={0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x3F};
  say("   EVENT MASK: ");if(bt_cmd(0x0C01,mask,8)){say_hex(bio.status,2);}say("\n");
  const uint8_t mode[1]={2};
  say("   INQUIRY MODE: ");if(bt_cmd(0x0C45,mode,1)){say_hex(bio.status,2);}say("\n");
  if(bt_cmd(0x1005,nullptr,0)&&bio.status==0&&bio.rlen>=8){bio.acl_max=bt_le16(bio.ret+1);bio.credits=bt_le16(bio.ret+4);say("   RADIO TAKES ");number(bio.credits);say(" DATA PACKETS OF ");number(bio.acl_max);say(" BYTES.\n");}
  const uint8_t ssp[1]={1};
  say("   SECURE PAIRING MODE: ");if(bt_cmd(0x0C56,ssp,1))say_hex(bio.status,2);say("\n");
  bio.up=true;
 }
 say("   RADIO IS UP.\n");
 return true;
}
void bt_command(unsigned mode){
 if(!bt_start())return;
 bt_inquiry();
 if(mode){
  int best=-1;
  for(unsigned i=0;i<bio.nf;++i)if(((bio.f[i].cod>>8)&31)==4&&(best<0||bio.f[i].rssi>bio.f[best].rssi))best=int(i);
  if(best<0){say("NO AUDIO DEVICE WAS FOUND TO PAIR WITH. PUT THE SPEAKER IN PAIRING MODE, CLOSE TO THE LAPTOP, AND TRY AGAIN.\n");return;}
  if(!bt_pair(bio.f[best])){say("PAIRING DID NOT WORK. SEND A PHOTO OF THIS SCREEN.\n");return;}
  if(mode==1){say("DONE: THE SPEAKER IS PAIRED. TYPE BT TONE TO HEAR A TEST TONE.\n");return;}
  if(!bio.acl_max&&!bt.bi_dci){say("THE RADIO'S DATA CHANNELS ARE NOT AVAILABLE.\n");return;}
  l2.qh=l2.qt=0;l2.asm_n=0;l2.asm_expect=0;l2.dropped=0;l2_dbg=0;
  if(bt_a2dp_tone())say("DONE. DID YOU HEAR A TONE? SEND A PHOTO OF THIS SCREEN.\n");
  else say("THE SOUND SET-UP STOPPED. SEND A PHOTO OF THIS SCREEN.\n");
  return;
 }
 say("EVENT TYPES SEEN:");for(unsigned i=0;i<64;++i)if(bio.hist[i]){say(" ");say_hex(i,2);say("x");number(bio.hist[i]);}say("\n");
 say("EVENTS SEEN: ");number(bio.events);say(", LOST: ");number(bio.lost);say(", ERRORS: ");number(bio.errs);say("\nDONE. SEND A PHOTO OF THIS SCREEN.\n");
}
