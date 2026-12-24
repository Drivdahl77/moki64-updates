// Host test of the Settings program: the window is drawn into a picture; the kernel behind calls 76 to 81 is pretended.
#define HOST_SHIM 1
#include "../apps/user/settings_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
Mail host_mail;char host_path[1024];CtxWire host_ctx_wire[32];
static std::vector<unsigned> pic;static int PW=1000,PH=640,blits=0;static std::vector<uint8_t> fonts;static uint64_t ticks=1000;
static int kpage=0,sets=0,pages=0;static uint8_t kv[8]={5,0,2,0,0,1,0,0};static bool in_=true,admin_=false;
static bool rv=true,rw=true;static unsigned rr=115,rp=500;static std::string rn="Joe",ra1="",ra2="";
static std::vector<std::string> pdirs={"C:\\USERS\\JOE\\DOCUMENTS","C:\\DOCS","C:\\"};static int pops=0;static unsigned sv_min=5,sv_lk=0;static int sv_tries=0,sv_sets=0;
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)d;(void)e;
 switch(n){
  case SYS_LOG:return 0;
  case SYS_CP_RUTH:{std::string t=std::string("V")+(rv?"1":"0")+"\nW"+(rw?"1":"0")+"\nR"+std::to_string(rr)+"\nP"+std::to_string(rp)+"\nN"+rn+"\nA"+ra1+"\nB"+ra2+"\n";strcpy((char*)a,t.c_str());return 0;}
  case SYS_CP_RUTH_DO:{std::string t=d?std::string((const char*)c,d):std::string();
   if(a==0)rv=!rv;else if(a==1)rw=!rw;else if(a==2){static const unsigned R[4]={90,100,115,130};rr=R[b];}else if(a==3){static const unsigned P[4]={350,500,800,1200};rp=P[b];}
   else if(a==4){(b==0?rn:b==1?ra1:ra2)=t;}return 0;}
  case SYS_CP_PATH:{std::string t;for(size_t i=0;i<pdirs.size();++i)t+=std::string(i==1?"0":"1")+"\t"+pdirs[i]+"\n";strcpy((char*)a,t.c_str());return 0;}
  case SYS_CP_PATH_DO:{++pops;std::string t=d?std::string((const char*)c,d):std::string();char* note=(char*)e;note[0]=0;int i=int(int64_t(b));
   if(a==0){if(t.empty()){strcpy(note,"Type a folder first.");return 2;}if(t[0]!='C'){strcpy(note,"Only drives C: and B:.");return 2;}pdirs.push_back(t);strcpy(note,"Added.");return 5;}
   if(a==4){pdirs={"C:\\DOCS","C:\\"};strcpy(note,"Back.");return 5;}
   if(i<0||i>=int(pdirs.size())){strcpy(note,"Click a folder in the list first.");return 2;}
   if(a==1){if(i>0){std::swap(pdirs[i],pdirs[i-1]);return 4;}return 0;}
   if(a==2){if(i+1<int(pdirs.size())){std::swap(pdirs[i],pdirs[i+1]);return 4;}return 0;}
   if(a==3){pdirs.erase(pdirs.begin()+i);strcpy(note,"Removed.");return 5;}return 0;}
  case SYS_SAVER_GET:return sv_min|(u64(sv_lk)<<16);
  case SYS_SAVER_SET:sv_min=unsigned(a);sv_lk=unsigned(b);++sv_sets;return 0;
  case SYS_SAVER_TRY:++sv_tries;return 0;
  case SYS_TICKS:ticks+=3;return ticks;
  case SYS_BLIT:{UBlit* q=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)q->pixels;pic.assign(size_t(q->w)*size_t(q->h),0);PW=q->w;PH=q->h;
   for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=s[size_t(j)*q->stride+size_t(i)]&0xffffff;return 0;}
  case SYS_FONT_COPY:{if(b<fonts.size())return ~0ull;memcpy((void*)a,fonts.data(),fonts.size());return fonts.size();}
  case SYS_CP_INFO:{CpInfo* o=(CpInfo*)a;o->page=uint32_t(kpage);memcpy(o->v,kv,8);o->utc=1795000000;strcpy(o->problem,"");return 0;}
  case SYS_CP_SET:memcpy(kv,(void*)a,8);++sets;return 0;
  case SYS_CP_PAGE:kpage=int(a);++pages;return 0;
  case SYS_CP_ABOUT:strcpy((char*)a,"0.66.31\nProcessor\tTest CPU\nMemory\t8000 MB usable\nScreen\t1366 x 768 pixels\nDrive C:\t100 MB free of 200 MB\nDrive B:\tnot attached\nNetwork\tnone\nSettings file\tC:\\SYSTEM\\SETTINGS.TXT\n");return 1;
  case SYS_CP_ACCOUNTS:{if(!in_){strcpy((char*)a,"N\n");return 2;}std::string t=std::string("Y\t")+(admin_?"1":"0")+"\nR\tLogged in as\tjoe\nR\tLevel\tADMIN\nR\tYour folder\tC:\\USERS\\JOE\nR\tShared folder\tC:\\SHARED\nU\tjoe  -  ADMIN\nU\truth  -  USER\n";strcpy((char*)a,t.c_str());return t.size();}
  case SYS_CP_ICON:memset((void*)a,0x80,48*48*4);return 0;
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
 CHECK(blits==1);shot("/tmp/pl/s0.ppm");
 const CpView v=cp_view(windows[settings_window]);
 // the Time page: tick boxes
 const CpTime t=cp_time_layout(v);
 ev(PE_CLICK,u64(v.px+5),u64(t.checks_y+8));CHECK(sets==1&&kv[4]==1);
 ev(PE_CLICK,u64(v.px+5),u64(t.checks_y+32+8));CHECK(sets==2&&kv[5]==0);
 // a zone in the list
 ev(PE_CLICK,u64(t.zone_x+20),u64(t.zone_y+26*2+5));CHECK(sets==3&&kv[0]==cp.zone_top+2);
 // keys: Up/Down now pick zones (the list was clicked)
 const int z=kv[0];ev(PE_KEY,2);CHECK(kv[0]==z+1);
 ev(PE_KEY,27);CHECK(!(host_mail.ret&2));ev(PE_KEY,2);CHECK(kv[0]==z+1);   // Esc only left the list; the arrows now move pages
 CHECK(kpage==1);
 // the Desktop page: pick Sky
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s1.ppm");
 ev(PE_CLICK,u64(v.px+118*2+10),u64(v.y+60+10));CHECK(kv[1]==2);
 ev(PE_KEY,4);CHECK(kv[1]==3);
 // the sidebar: Mouse
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+2*34+8));CHECK(kpage==2);
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s2.ppm");
 ev(PE_CLICK,u64(v.px+112*3+10),u64(v.y+52+8));CHECK(kv[2]==4);
 ev(PE_CLICK,u64(v.px+150*2+10),u64(v.y+148+8));CHECK(kv[3]==2);
 ev(PE_CLICK,u64(v.px+5),u64(v.y+354+8));CHECK(kv[7]==1);
 ev(PE_CLICK,u64(v.px+20),u64(v.y+230));ev(PE_CLICK,u64(v.px+20),u64(v.y+230));CHECK(cp.test_hits==1);
 // Accounts and About
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+6*34+8));CHECK(kpage==6);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s5.ppm");
 admin_=true;ev(PE_PAINT,u64(PW),u64(PH));
 in_=false;ev(PE_PAINT,u64(PW),u64(PH));in_=true;
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+7*34+8));CHECK(kpage==7);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s7.ppm");
 // 0.66.39: the Ruth page
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+4*34+8));CHECK(kpage==4);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s3.ppm");
 {const CpRuthLayout l=cp_ruth_layout(v);
  ev(PE_CLICK,u64(v.px+4),u64(l.check_y+4));CHECK(!rv);
  ev(PE_CLICK,u64(v.px+4),u64(l.check_y+36));CHECK(!rw);
  ev(PE_CLICK,u64(v.px+3*112+4),u64(l.rate_y+4));CHECK(rr==130);
  ev(PE_CLICK,u64(v.px+0*112+4),u64(l.pause_y+4));CHECK(rp==350);
  ev(PE_CLICK,u64(v.px+4),u64(cp_ruth_field_y(l,0)+4));CHECK(cpr.edit==0);
  for(int i=0;i<3;++i)ev(PE_KEY,'!');   // typed into the name (kept as you type)
  CHECK(rn=="Joe!!!");
  ev(PE_KEY,'\t');CHECK(cpr.edit==1);for(const char* q="1 Main St";*q;++q)ev(PE_KEY,u64(*q));CHECK(ra1=="1 Main St");
  ev(PE_KEY,27);CHECK(cpr.edit==-1&&!(host_mail.ret&2));   // Esc leaves the box, not the window
  ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s3b.ppm");
 }
 // 0.66.39: the Search Path page
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+5*34+8));CHECK(kpage==5);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s4.ppm");
 {const CpPathLayout l=cp_path_layout(v);
  CHECK(cpp.n==3&&!cpp.there[1]);
  ev(PE_CLICK,u64(v.px+8),u64(l.list_y+2*28+4));CHECK(cpp.sel==2);
  ev(PE_CLICK,u64(v.px+4),u64(l.btn_y+4));CHECK(cpp.sel==1&&pdirs[1]=="C:\\");   // Move Up
  ev(PE_CLICK,u64(v.px+112+4),u64(l.btn_y+4));CHECK(cpp.sel==2&&pdirs[2]=="C:\\");  // Move Down
  ev(PE_CLICK,u64(v.px+2*112+4),u64(l.btn_y+4));CHECK(pdirs.size()==2&&cpp.sel==1);   // Remove
  ev(PE_CLICK,u64(v.px+4),u64(l.add_y+4));CHECK(cpp.edit);
  for(const char* q="C:\\GUITARS";*q;++q)ev(PE_KEY,u64(*q));
  ev(PE_KEY,'\n');CHECK(pdirs.size()==3&&pdirs[2]=="C:\\GUITARS"&&cpp.sel==2&&!cpp.f.len);
  ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s4b.ppm");
  ev(PE_KEY,27);CHECK(!cpp.edit&&!(host_mail.ret&2));
  ev(PE_CLICK,u64(v.px+8),u64(l.add_y+4));ev(PE_KEY,'Z');ev(PE_KEY,'\n');CHECK(pdirs.size()==3&&cpp.bad);   // refused: the note shows
  ev(PE_CLICK,u64(v.px+3*112+4),u64(l.btn_y+4));CHECK(pdirs.size()==2&&cpp.sel==-1);   // Defaults
  ev(PE_CLICK,u64(v.px+4),u64(l.btn_y+4));CHECK(cpp.bad);   // Move Up with nothing picked
 }
 // 0.66.50: the Screensaver page
 ev(PE_CLICK,u64(v.x+30),u64(v.y+12+3*34+8));CHECK(kpage==3);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s3s.ppm");
 CHECK(sv_min==5&&sv_lk==0);
 ev(PE_CLICK,u64(v.px+150*2+10),u64(v.y+52+38+8));CHECK(sv_min==60&&sv_sets==1);            // second row, third: 1 hour
 ev(PE_CLICK,u64(v.px+10),u64(v.y+52+8));CHECK(sv_min==0);                                     // Never
 ev(PE_CLICK,u64(v.px+150+10),u64(v.y+52+8));CHECK(sv_min==1);                                 // 1 minute
 ev(PE_CLICK,u64(v.px+112*2+10),u64(v.y+184+8));CHECK(sv_lk==2&&sv_min==1);                    // the Clock look
 ev(PE_CLICK,u64(v.px+112*3+10),u64(v.y+184+8));CHECK(sv_lk==3);
 ev(PE_CLICK,u64(v.px+10),u64(v.y+184+8));CHECK(sv_lk==0);
 ev(PE_CLICK,u64(v.px+10),u64(v.y+272+8));CHECK(sv_tries==1);ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/s3t.ppm");
 // Tab goes round; Esc closes
 kpage=0;ev(PE_KEY,'\t');CHECK(kpage==1);
 ev(PE_KEY,27);CHECK(host_mail.ret&2);
 // wheel in the zone list
 kpage=0;ev(PE_WHEEL,u64(-3));CHECK(cp.zone_top>0);ev(PE_WHEEL,u64(100));CHECK(cp.zone_top==0);
 // a small window still paints
 PW=640;PH=480;ev(PE_PAINT,u64(PW),u64(PH));
 std::printf(fails?"settings host test FAILED\n":"settings host test passed\n");return fails?1:0;
}
