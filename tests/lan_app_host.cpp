// Host test of the My Network program: the window is drawn into a picture; the scanner behind calls 70 to 75 is pretended.
#define HOST_SHIM 1
#include "../apps/user/lan_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
Mail host_mail;char host_path[1024];CtxWire host_ctx_wire[32];
static std::vector<unsigned> pic;static int PW=1000,PH=640,blits=0;static std::vector<uint8_t> fonts;static uint64_t ticks=1000;
static bool running_=false,operator_ok=true,card=true;static int progress_=0;static std::vector<scan::Host> found_;static std::string web_opened,clip_;static int starts=0,stops=0;
static scan::Host mk(uint32_t ip,uint8_t kind,uint32_t open,const char* name,const char* title=""){scan::Host h;h.ip=ip;h.alive=true;h.kind=kind;h.open=open;strcpy(h.name,name);strcpy(h.title,title);return h;}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)d;(void)e;
 switch(n){
  case SYS_LOG:return 0;
  case SYS_TICKS:ticks+=3;return ticks;
  case SYS_BLIT:{UBlit* q=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)q->pixels;pic.assign(size_t(q->w)*size_t(q->h),0);PW=q->w;PH=q->h;
   for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=s[size_t(j)*q->stride+size_t(i)]&0xffffff;return 0;}
  case SYS_FONT_COPY:{if(b<fonts.size())return ~0ull;memcpy((void*)a,fonts.data(),fonts.size());return fonts.size();}
  case SYS_CLIP_GET:return 0;
  case SYS_CLIP_PUT:clip_.assign((const char*)a,size_t(b));return 0;
  case SYS_LAN_INFO:{uint32_t* o=(uint32_t*)a;o[0]=running_;o[1]=running_?scan::P_PING:(starts?scan::P_DONE:scan::P_IDLE);o[2]=progress_;o[3]=uint32_t(found_.size());o[4]=31000;o[5]=card;o[6]=1;o[7]=operator_ok;return 0;}
  case SYS_LAN_START:{std::string t=(const char*)a;if(!t.empty()&&t.find('.')==std::string::npos)return 1;if(!card)return 2;++starts;running_=true;progress_=10;return 0;}
  case SYS_LAN_STOP:++stops;running_=false;return 0;
  case SYS_LAN_HOSTS:{scan::Host* o=(scan::Host*)a;size_t k=0;for(auto& h:found_)if(k<b)o[k++]=h;return k;}
  case SYS_LAN_TEXT:{if(a==0)strcpy((char*)b,"192.168.1.0/24");else strcpy((char*)b,"Found 3 devices.");return 1;}
  case SYS_LAN_WEB:web_opened=(const char*)a;return 0;
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 FILE* f=fopen("assets/fonts/tuey-fonts.bin","rb");if(!f){std::printf("no fonts\n");return 1;}
 fseek(f,0,SEEK_END);fonts.resize(size_t(ftell(f)));fseek(f,0,SEEK_SET);if(fread(fonts.data(),1,fonts.size(),f)!=fonts.size())return 1;fclose(f);
 ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(blits>=1);CHECK(std::string(lan.field.text)=="192.168.1.0/24");CHECK(lan.n==0);
 shot("/tmp/pl/n0.ppm");
 // Scan button
 const LanView v=lan_view(windows[lan_window]);const TuRect sr=lan_scan_rect(v);
 ev(PE_CLICK,u64(sr.x+10),u64(sr.y+10));CHECK(starts==1&&::netscan.running());
 // devices appear while it scans
 found_={mk(0xc0a80101,scan::K_ROUTER,1,"router"),mk(0xc0a80105,scan::K_PRINTER,(1<<3)|(1<<0),"HP printer"),mk(0xc0a80120,scan::K_PHONE,0,"")};
 progress_=60;
 ev(PE_TICK);CHECK(host_mail.ret==1&&lan.n==3);
 running_=false;ev(PE_TICK);ev(PE_PAINT,u64(PW),u64(PH));CHECK(!::netscan.running());shot("/tmp/pl/n1.ppm");
 // select the printer and double-click it: the Browser is asked for its address
 const int y=v.ly+1*lan_row+10;
 ev(PE_CLICK,u64(v.lx+60),u64(y));CHECK(lan.sel==1);
 ev(PE_CLICK,u64(v.lx+60),u64(y));
 CHECK(web_opened=="http://192.168.1.5/");
 // a device with no web page
 web_opened.clear();ev(PE_CLICK,u64(v.lx+60),u64(v.ly+2*lan_row+10));ev(PE_KEY,'\n');CHECK(web_opened.empty());CHECK(strstr(lan.note,"no web page"));
 // keys: arrows
 ev(PE_KEY,1);CHECK(lan.sel==1);ev(PE_KEY,2);CHECK(lan.sel==2);
 // wheel
 ev(PE_WHEEL,u64(1));
 // right click: the menu is written to the mail page
 ev(PE_CONTEXT,u64(v.lx+60),u64(v.ly+10));CHECK(host_mail.ret>=3);CHECK(lan.sel==0);
 ev(PE_COMMAND,LC_COPY_ADDRESS);CHECK(clip_=="192.168.1.1");
 ev(PE_COMMAND,LC_COPY_LIST);CHECK(clip_.find("HP printer")!=std::string::npos);
 // the network box
 ev(PE_CLICK,u64(lan_field_rect(v).x+10),u64(lan_field_rect(v).y+10));CHECK(lan.editing);
 for(char ch:std::string("10.1.1.0"))ev(PE_KEY,u64(ch));ev(PE_KEY,'\n');CHECK(starts==2);running_=false;
 // a bad address
 lan.editing=false;lan.field.set("abc");lan_start();CHECK(strstr(lan.note,"not a network address"));
 // not allowed
 operator_ok=false;lan_sync(false);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/n2.ppm");const int before=starts;ev(PE_CLICK,u64(sr.x+10),u64(sr.y+10));CHECK(starts==before);
 ev(PE_CLOSE);
 std::printf(fails?"lan app: %d FAILED\n":"lan app: all passed\n",fails);return fails?1:0;
}
