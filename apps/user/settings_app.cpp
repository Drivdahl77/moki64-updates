// MOKI 64 0.66.31: Settings (the Control Panel) as a program outside the kernel (installed as C:\APPS\SETTINGS.APP; the twelfth program slot).
// This program draws and runs the pages Date & Time, Desktop, Mouse, Accounts and About This PC. The Ruth and Search Path pages are still
// drawn by the kernel (kernel/ruth.inc, kernel/search_path.inc); the kernel hands the window back and forth by the page that is showing.
// The values themselves (the clock zone, the background, the mouse) stay in the kernel, because other parts of the system read them:
//   76 cp_info(out CpInfo)       the page showing, the values, the clock (UTC seconds) and any problem saving
//   77 cp_set(u8[8])             zone, background, pointer speed, double-click, 24 hour, show date, clock in local time, reverse wheel
//   78 cp_page(n)                show another page (the kernel leaves the Ruth or Search Path page properly)
//   79 cp_about(buf,cap)         "Name<TAB>Value" lines for About This PC
//   80 cp_accounts(buf,cap)      who is logged in (see kernel/spp.inc for the lines)
//   81 cp_icon(buf,cap)          the 48 x 48 Control Panel picture (RGBA)
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(12ull<<39)+0x10000000ull,"Settings lives in slot 12: its mail page is 256 MB above 12<<39");
#endif
#include "../../include/clock.hpp"
enum {SYS_CP_INFO=76,SYS_CP_SET=77,SYS_CP_PAGE=78,SYS_CP_ABOUT=79,SYS_CP_ACCOUNTS=80,SYS_CP_ICON=81,SYS_CP_RUTH=84,SYS_CP_RUTH_DO=85,SYS_CP_PATH=86,SYS_CP_PATH_DO=87,SYS_SAVER_GET=102,SYS_SAVER_SET=103,SYS_SAVER_TRY=104};
constexpr int settings_window=8;
bool print_busy(){return false;}bool print_room(){return !print_busy();}
void print_start(){}void print_preview(){}
bool tu_update_hover_control(){return false;}
int tu_control_under_pointer(int){return -1;}
static void fit(Window&){}
static uint32_t sys_now(){return uint32_t(sys3(SYS_TICKS,0,0,0)*10);}
static void ws_rich_push(uint32_t){}
static void ws_rich_pull(){}
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
#include "../../kernel/tuey.inc"
void tu_paint_frame(const Window&,int,const char*,const uint8_t*,int,bool=false){}

// ---- what the kernel keeps ----------------------------------------------------------------------------------
struct Settings{uint8_t zone,background,pointer_speed,double_click;bool h24,show_date,rtc_local,reverse_wheel;};
static Settings settings{};
struct Swatch{const char* name;uint32_t rgb;};
constexpr Swatch backgrounds[]={{"White",0xffffff},{"Mist",0xe9eef2},{"Sky",0xdcebf7},{"Sage",0xe1eedf},
 {"Sand",0xf3ecdc},{"Lilac",0xebe4f2},{"Rose",0xf6e3e3},{"Stone",0xdfe2e5}};
constexpr unsigned background_count=sizeof backgrounds/sizeof backgrounds[0];
constexpr const char* speed_names[5]={"","Slow","Normal","Fast","Faster"};
constexpr const char* click_names[3]={"Relaxed","Normal","Quick"};
struct CpInfo{uint32_t page;uint8_t v[8];int64_t utc;char problem[160];};
static int64_t utc_value=0;static char problem[160]="";static uint8_t icon_px[48*48*4];static bool have_icon=false;
static const clk::Zone& clock_zone(){return clk::zones[settings.zone<clk::zone_count?settings.zone:clk::default_zone];}
static int64_t utc_now(){return utc_value;}
static bool local_now(clk::Civil& c){const int64_t u=utc_now();if(!u)return false;c=clk::civil(clk::to_local(clock_zone(),u));return true;}

// ---- the window ---------------------------------------------------------------------------------------------
enum CpPage{CP_TIME,CP_DESKTOP,CP_MOUSE,CP_SAVER,CP_RUTH,CP_PATH,CP_ACCOUNTS,CP_ABOUT,CP_COUNT};
constexpr const char* cp_page_names[CP_COUNT]={"Date & Time","Desktop","Mouse","Screensaver","Ruth","Search Path","Accounts","About This PC"};
struct CpState{int page,zone_top;TuClick test_click;int test_hits;bool zone_keys;};
static CpState cp{0,0,{},0,false};
constexpr int cp_side=190,cp_row=34,cp_zone_rows_most=8;
struct CpView{int x,y,w,h,px,pw,zone_rows;};
static CpView cp_view(const Window& w){CpView v{};v.x=w.x+4;v.y=w.y+30;v.w=w.w-8;v.h=w.h-34;v.px=v.x+cp_side+18;v.pw=v.x+v.w-18-v.px;
 v.zone_rows=(v.h-160-150)/26;if(v.zone_rows>cp_zone_rows_most)v.zone_rows=cp_zone_rows_most;if(v.zone_rows<3)v.zone_rows=3;return v;}
static int cp_zone_rows=cp_zone_rows_most;
static void cp_reveal_zone(){
 if(int(settings.zone)<cp.zone_top)cp.zone_top=settings.zone;
 if(int(settings.zone)>=cp.zone_top+cp_zone_rows)cp.zone_top=settings.zone-cp_zone_rows+1;
}
static void cp_check(int x,int y,bool on,const char* text,int limit){
 box(x,y+2,20,20,0xffffff);box(x,y+2,20,1,0x7d8b96);box(x,y+21,20,1,0x7d8b96);box(x,y+2,1,20,0x7d8b96);box(x+19,y+2,1,20,0x7d8b96);
 if(on)for(int k=0;k<5;++k){box(x+4+k,y+11+k,2,2,0x1e8449);box(x+9+k,y+15-2*k,2,2,0x1e8449);box(x+10+k,y+14-2*k,2,2,0x1e8449);}
 tu_label(x+30,y,text,0xe9eef2,limit);
}
static void cp_choice(int x,int y,int w,const char* text,bool on){
 box(x,y,w,30,on?0x3d718a:0x34424d);if(on)box(x,y+28,w,2,0xf3d283);
 tu_label(x+(w-int(jfs::length(text))*10)/2,y+5,text,0xffffff,(w-8)/10);
}
static void cp_heading(int x,int y,const char* text){tu_text(x,y+18,tuey::with_size(tuey::default_style|tuey::st_bold,3),text,0xffffff);}
struct CpTime{int zone_x,zone_y,zone_w,checks_y;};
static CpTime cp_time_layout(const CpView& v){cp_zone_rows=v.zone_rows;return {v.px,v.y+160,v.pw,v.y+160+v.zone_rows*26+16};}
static void cp_paint_time(const CpView& v){
 clk::Civil c;const bool ok=local_now(c);
 const tuey::Style big=tuey::with_size(tuey::default_style|tuey::st_bold,7),mid=tuey::with_size(tuey::default_style,4);
 if(ok){
  tu_text(v.px,v.y+62,big,clk::time_text(c,settings.h24).s,0xffffff);
  tu_text(v.px,v.y+94,mid,clk::long_date(c).s,0xd5dde3);
  const clk::Zone& z=clock_zone();const int64_t u=utc_now();const int64_t off=clk::offset_seconds(z,u)/60;
  char line[120];copystr(line,clk::abbreviation(z,u),sizeof line);tu_cat(line,sizeof line,", UTC");
  tu_cat(line,sizeof line,off<0?"-":"+");const int64_t a=off<0?-off:off;tu_cat_num(line,sizeof line,uint64_t(a/60));
  if(a%60){tu_cat(line,sizeof line,":");tu_cat_num(line,sizeof line,uint64_t(a%60));}
  if(z.rule!=clk::NO_DST)tu_cat(line,sizeof line,clk::dst(z,u)?"  (daylight saving time)":"  (standard time)");
  tu_label(v.px,v.y+104,line,0xb7c7d1,v.pw/10);
 }else tu_label(v.px,v.y+30,"The PC's clock cannot be read.",0xff9d8f,v.pw/10);
 const CpTime t=cp_time_layout(v);cp_reveal_zone();
 tu_label(t.zone_x,t.zone_y-24,"Time zone",0xf3d283);
 box(t.zone_x,t.zone_y,t.zone_w,cp_zone_rows*26,0x16202a);
 if(cp.zone_keys){box(t.zone_x-2,t.zone_y-2,t.zone_w+4,2,0xf3d283);box(t.zone_x-2,t.zone_y+cp_zone_rows*26,t.zone_w+4,2,0xf3d283);box(t.zone_x-2,t.zone_y,2,cp_zone_rows*26,0xf3d283);box(t.zone_x+t.zone_w,t.zone_y,2,cp_zone_rows*26,0xf3d283);}
 for(int k=0;k<cp_zone_rows;++k){
  const int i=cp.zone_top+k;if(i>=int(clk::zone_count))break;
  const int y=t.zone_y+k*26;
  if(i==settings.zone)box(t.zone_x,y,t.zone_w-8,26,0x426f87);
  tu_label(t.zone_x+8,y+2,clk::zones[i].name,0xe9eef2,(t.zone_w-24)/10);
 }
 const int n=int(clk::zone_count);const int th=cp_zone_rows*26*cp_zone_rows/n;
 box(t.zone_x+t.zone_w-6,t.zone_y+(cp_zone_rows*26-th)*cp.zone_top/(n-cp_zone_rows),4,th,0x7d8b96);
 const int lim=(v.pw-30)/10;
 cp_check(v.px,t.checks_y,settings.h24,"24-hour clock",lim);
 cp_check(v.px,t.checks_y+32,settings.show_date,"Show the date on the taskbar",lim);
 cp_check(v.px,t.checks_y+64,settings.rtc_local,"This PC's clock is kept in local time",lim);
 tu_text(v.px+30,t.checks_y+104,tuey::with_size(tuey::default_style,3),"Tick it only if Windows also runs on this PC.",0x9fb1bd,v.pw-30);
}
static void cp_paint_desktop(const CpView& v){
 cp_heading(v.px,v.y+14,"Desktop background");
 for(unsigned i=0;i<background_count;++i){
  const int x=v.px+int(i%4)*118,y=v.y+60+int(i/4)*104;
  if(i==settings.background)box(x-4,y-4,108,92,0xf3d283);
  box(x,y,100,64,backgrounds[i].rgb);box(x,y+64,100,20,0x2d3d49);
  tu_label(x+(100-int(jfs::length(backgrounds[i].name))*10)/2,y+62,backgrounds[i].name,0xe9eef2);
 }
 tu_label(v.px,v.y+290,"The change shows at once and is kept for next time.",0xb7c7d1,v.pw/10);
}
static void cp_paint_mouse(const CpView& v){
 cp_heading(v.px,v.y+14,"Pointer speed");
 for(int i=1;i<=4;++i)cp_choice(v.px+(i-1)*112,v.y+52,104,speed_names[i],settings.pointer_speed==i);
 cp_heading(v.px,v.y+110,"Double-click speed");
 for(int i=0;i<3;++i)cp_choice(v.px+i*150,v.y+148,142,click_names[i],settings.double_click==i);
 tu_text(v.px,v.y+200,tuey::with_size(tuey::default_style,3),"Time allowed between the two clicks: 1.2, 0.8 or 0.5 seconds",0xb7c7d1,v.pw);
 box(v.px,v.y+220,300,80,cp.test_hits%2?0x1e8449:0x34424d);
 tu_label(v.px+14,v.y+236,"Double-click here to try it",0xffffff,28);
 char n[40];copystr(n,"Double-clicks: ",sizeof n);tu_cat_num(n,sizeof n,unsigned(cp.test_hits));tu_label(v.px+14,v.y+264,n,0xd5dde3);
 cp_heading(v.px,v.y+316,"Scroll wheel");
 cp_check(v.px,v.y+354,settings.reverse_wheel,"Reverse the scroll wheel",(v.pw-30)/10);
 tu_text(v.px+30,v.y+394,tuey::with_size(tuey::default_style,3),"Normally turning the wheel up moves the page up.",0x9fb1bd,v.pw-30);
}
// ---- the Ruth page (moved here from kernel/ruth.inc in 0.66.39) ----------------------------------------------
// Voice on or off, how fast she speaks, how long she waits for the end of a sentence, and your name and return
// address for letters. The kernel keeps the values (C:\SYSTEM\RUTH.TXT); every change is sent at once.
constexpr uint16_t ruth_rates[4]={90,100,115,130};constexpr const char* ruth_rate_names[4]={"Relaxed","Normal","Brisk","Quick"};
constexpr uint16_t ruth_pauses[4]={350,500,800,1200};constexpr const char* ruth_pause_names[4]={"Short","Normal","Long","Longer"};
struct CpRuth{int edit=-1;tuey::Field f{};bool voice=false,wake=true;unsigned rate=115,pause=500;char v[3][96]{};};
static CpRuth cpr{};
static void cpr_sync(){
 static char t[600];t[0]=0;if(sys3(SYS_CP_RUTH,(u64)t,sizeof t,0)!=0)return;
 for(const char* p=t;*p;){
  const char k=*p++;char val[100];unsigned n=0;while(*p&&*p!='\n'){if(n+1<sizeof val)val[n++]=*p;++p;}val[n]=0;if(*p=='\n')++p;
  unsigned num=0;for(unsigned i=0;val[i]>='0'&&val[i]<='9';++i)num=num*10+unsigned(val[i]-'0');
  if(k=='V')cpr.voice=num!=0;else if(k=='W')cpr.wake=num!=0;else if(k=='R')cpr.rate=num;else if(k=='P')cpr.pause=num;
  else if(k=='N'){if(cpr.edit!=0)copystr(cpr.v[0],val,64);}else if(k=='A'){if(cpr.edit!=1)copystr(cpr.v[1],val,sizeof cpr.v[1]);}else if(k=='B'){if(cpr.edit!=2)copystr(cpr.v[2],val,sizeof cpr.v[2]);}
 }
}
static void cpr_do(u64 op,u64 idx,const char* text=nullptr){sys5(SYS_CP_RUTH_DO,op,idx,(u64)(text?text:""),text?jfs::length(text):0,0);}
static unsigned cpr_cap(int i){return i==0?64u:96u;}
struct CpRuthLayout{int check_y,rate_y,pause_y,name_y,addr_y,hint_y,field_w;};
static CpRuthLayout cp_ruth_layout(const CpView& v){
 CpRuthLayout l;l.check_y=v.y+46;l.rate_y=v.y+136;l.pause_y=v.y+198;l.name_y=v.y+260;l.addr_y=v.y+318;l.hint_y=v.y+400;
 l.field_w=v.pw<440?v.pw:440;return l;
}
static int cp_ruth_field_y(const CpRuthLayout& l,int i){return i==0?l.name_y:l.addr_y+(i-1)*32;}
static void cp_leave_ruth(){cpr.edit=-1;dirty=true;}
static void cp_ruth_field(const CpRuthLayout& l,int x,int i,const char* empty){
 const int y=cp_ruth_field_y(l,i);const bool on=cpr.edit==i;
 box(x,y,l.field_w,28,0xffffff);box(x,y+26,l.field_w,2,on?0x3d8fd1:0xc5cdd4);
 const char* t=on?cpr.f.text:cpr.v[i];const int cols=(l.field_w-14)/10;
 if(t[0])tu_label(x+6,y+4,t,0x1b1f23,cols);else if(!on)tu_label(x+6,y+4,empty,0x9aa5ad,cols);
 if(on){const int c=int(cpr.f.cursor)<cols?int(cpr.f.cursor):cols;box(x+6+c*10,y+4,2,20,0x1b1f23);}
}
static uint8_t ruth_px[48*48*4];static bool have_ruth_icon=false;
static void cp_rgba(int x,int y,const uint8_t* px,int size);
static void cp_paint_ruth(const CpView& v){
 cpr_sync();
 const CpRuthLayout l=cp_ruth_layout(v);const int lim=(v.pw-30)/10;
 if(!have_ruth_icon){have_ruth_icon=true;sys3(SYS_CP_ICON,(u64)ruth_px,sizeof ruth_px,1);}
 cp_rgba(v.px+v.pw-52,v.y+8,ruth_px,48);
 cp_heading(v.px,v.y+10,"Ruth, your assistant");
 cp_check(v.px,l.check_y,cpr.voice,"Listen and speak (the Voice button)",lim);
 cp_check(v.px,l.check_y+32,cpr.wake,"Wait for \"Ruth\" before acting",lim);
 tu_label(v.px,l.rate_y-26,"How fast she speaks",0xf3d283);
 for(int i=0;i<4;++i)cp_choice(v.px+i*112,l.rate_y,104,ruth_rate_names[i],cpr.rate==ruth_rates[i]);
 tu_label(v.px,l.pause_y-26,"How long she waits for you to finish",0xf3d283,lim+3);
 for(int i=0;i<4;++i)cp_choice(v.px+i*112,l.pause_y,104,ruth_pause_names[i],cpr.pause==ruth_pauses[i]);
 tu_label(v.px,l.name_y-22,"Your name (she signs letters with it)",0xf3d283,lim+3);
 cp_ruth_field(l,v.px,0,"Click to type your name");
 tu_label(v.px,l.addr_y-22,"Your return address (top of letters)",0xf3d283,lim+3);
 cp_ruth_field(l,v.px,1,"Street");
 cp_ruth_field(l,v.px,2,"City, state and ZIP code");
 tu_text(v.px,l.hint_y,tuey::with_size(tuey::default_style,3),"Short = quicker answers. Long = if she cuts you off.",0x9fb1bd,v.pw);
 tu_text(v.px,l.hint_y+22,tuey::with_size(tuey::default_style,3),"After she answers, a reply needs no \"Ruth\" for a few seconds.",0x9fb1bd,v.pw);
}
static void cp_click_ruth(const CpView& v){
 const CpRuthLayout l=cp_ruth_layout(v);
 for(int i=0;i<3;++i){const int y=cp_ruth_field_y(l,i);if(hit(v.px,y,l.field_w,28)){if(cpr.edit==i)return;cpr.edit=i;cpr.f.set(cpr.v[i]);dirty=true;return;}}
 cp_leave_ruth();
 if(hit(v.px,l.check_y,v.pw,26)){cpr_do(0,0);return;}
 if(hit(v.px,l.check_y+32,v.pw,26)){cpr_do(1,0);return;}
 for(int i=0;i<4;++i){
  if(hit(v.px+i*112,l.rate_y,104,30)){cpr_do(2,u64(i));return;}
  if(hit(v.px+i*112,l.pause_y,104,30)){cpr_do(3,u64(i));return;}
 }
}
static bool cp_key_ruth(char c){
 if(cpr.edit<0)return false;
 dirty=true;
 if(c=='\n'||c==27){cp_leave_ruth();return true;}
 if(c=='\t'){const int next=key_shift?cpr.edit-1:cpr.edit+1;cp_leave_ruth();if(next>=0&&next<3){cpr.edit=next;cpr.f.set(cpr.v[next]);}return true;}
 switch(c){
  case 8:cpr.f.backspace();break;case 7:cpr.f.del();break;
  case 3:cpr.f.left();break;case 4:cpr.f.right();break;case 5:cpr.f.home();break;case 6:cpr.f.end();break;
  default:if(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&cpr.f.len+1<cpr_cap(cpr.edit))cpr.f.insert(c);break;
 }
 copystr(cpr.v[cpr.edit],cpr.f.text,cpr_cap(cpr.edit));cpr_do(4,u64(cpr.edit),cpr.v[cpr.edit]);   // kept as you type
 return true;
}
// ---- the Search Path page (moved here from kernel/settings.inc in 0.66.39) --------------------------------------
// The folders Ruth and the Open boxes search, in order. Click a folder to pick it, then Move Up, Move Down or
// Remove (or Delete); type a folder in the box and press Enter or Add. The kernel keeps C:\SYSTEM\PATH.TXT.
struct CpPath{int sel=-1;bool edit=false;tuey::Field f{};char note[120]{};bool bad=false;int n=0;char dir[8][260]{};bool there[8]{};};
static CpPath cpp{};
static void cpp_sync(){
 static char t[2400];t[0]=0;cpp.n=0;if(sys3(SYS_CP_PATH,(u64)t,sizeof t,0)!=0)return;
 for(const char* p=t;*p&&cpp.n<8;){
  cpp.there[cpp.n]=*p=='1';while(*p&&*p!='\t'&&*p!='\n')++p;if(*p=='\t')++p;
  unsigned k=0;while(*p&&*p!='\n'){if(k+1<sizeof cpp.dir[0])cpp.dir[cpp.n][k++]=*p;++p;}cpp.dir[cpp.n][k]=0;if(*p=='\n')++p;++cpp.n;
 }
 if(cpp.sel>=cpp.n)cpp.sel=cpp.n-1;
}
struct CpPathLayout{int list_y,row_h,btn_y,add_y,field_w,note_y;};
static CpPathLayout cp_path_layout(const CpView& v){CpPathLayout l;l.list_y=v.y+96;l.row_h=28;l.btn_y=l.list_y+8*28+10;l.add_y=l.btn_y+76;l.field_w=(v.pw<450?v.pw:450)-112;l.note_y=l.add_y+40;return l;}
static void cp_leave_path(){cpp.edit=false;dirty=true;}
// returns what the kernel said: 4 done, 1 good note, 2 bad note
static unsigned cp_path_ask(u64 op,int idx,const char* text){
 char note[120];note[0]=0;const u64 r=sys5(SYS_CP_PATH_DO,op,u64(int64_t(idx)),(u64)(text?text:""),text?jfs::length(text):0,(u64)note);
 if(r==~0ull)return 0;
 if(r&3){copystr(cpp.note,note,sizeof cpp.note);cpp.bad=(r&3)==2;}else cpp.note[0]=0;
 dirty=true;return unsigned(r);
}
static void cp_path_add(){
 if(cp_path_ask(0,-1,cpp.f.text)&4){cpp_sync();cpp.sel=cpp.n-1;cpp.f.set("");}
}
static void cp_path_button(int i){
 if(i==3){cp_path_ask(4,-1,nullptr);cpp.sel=-1;cpp_sync();return;}
 const unsigned r=cp_path_ask(u64(i+1),cpp.sel,nullptr);
 if(r&4){if(i==0)--cpp.sel;else if(i==1)++cpp.sel;cpp_sync();}
}
static constexpr const char* cp_path_buttons[4]={"Move Up","Move Down","Remove","Defaults"};
static void cp_paint_path(const CpView& v){
 cpp_sync();
 const CpPathLayout l=cp_path_layout(v);const int lim=(v.pw-10)/10;
 cp_heading(v.px,v.y+10,"Search path");
 tu_label(v.px,v.y+42,"When you name a file without its folder, Ruth",0xc9d6df,lim);
 tu_label(v.px,v.y+64,"and the Open boxes look in these, in this order:",0xc9d6df,lim);
 const int lw=l.field_w+112;
 box(v.px,l.list_y,lw,8*l.row_h,0x16202a);
 for(int i=0;i<cpp.n;++i){
  const int y=l.list_y+i*l.row_h;
  if(i==cpp.sel)box(v.px,y,lw,l.row_h,0x426f87);
  char t[300];char k[4]={char('1'+i),' ',' ',0};copystr(t,k,sizeof t);tu_cat(t,sizeof t,cpp.dir[i]);
  const bool there=cpp.there[i];
  tu_label(v.px+8,y+3,t,0xffffff,there?(lw-16)/10:(lw-136)/10);
  if(!there)tu_label(v.px+lw-120,y+3,"(not there)",0xff9d8f);
 }
 if(!cpp.n)tu_label(v.px+8,l.list_y+3,"(empty: Ruth looks everywhere on C: and B:)",0x7d8b96,(lw-16)/10);
 for(int i=0;i<4;++i)tu_button(v.px+i*112,l.btn_y,104,cp_path_buttons[i],false);
 tu_label(v.px,l.add_y-26,"Add a folder (like C:\\GUITARS or B:\\):",0xf3d283,lim);
 box(v.px,l.add_y,l.field_w,28,0xffffff);box(v.px,l.add_y+26,l.field_w,2,cpp.edit?0x3d8fd1:0xc5cdd4);
 const int cols=(l.field_w-14)/10;
 if(cpp.f.len){const int start=int(cpp.f.cursor)>=cols?int(cpp.f.cursor)-cols+1:0;tu_label(v.px+6,l.add_y+4,cpp.f.text+start,0x1b1f23,cols);if(cpp.edit)box(v.px+6+(int(cpp.f.cursor)-start)*10,l.add_y+4,2,20,0x1b1f23);}
 else if(cpp.edit)box(v.px+6,l.add_y+4,2,20,0x1b1f23);
 else tu_label(v.px+6,l.add_y+4,"Click to type a folder",0x9aa5ad,cols);
 tu_button(v.px+l.field_w+8,l.add_y-1,104,"Add",false);
 if(cpp.note[0])tu_label(v.px,l.note_y,cpp.note,cpp.bad?0xff9d8f:0x9fd8a8,lim);
 else tu_label(v.px,l.note_y,"After these, Ruth looks anywhere on C: and B:.",0x8fa1ad,lim);
}
static void cp_click_path(const CpView& v){
 const CpPathLayout l=cp_path_layout(v);
 if(hit(v.px,l.add_y,l.field_w,28)){cpp.edit=true;dirty=true;return;}
 if(hit(v.px+l.field_w+8,l.add_y-1,104,30)){cp_path_add();return;}
 cpp.edit=false;
 const int lw=l.field_w+112;
 if(hit(v.px,l.list_y,lw,8*l.row_h)){const int i=(pointer_y-l.list_y)/l.row_h;cpp.sel=i<cpp.n?i:-1;cpp.note[0]=0;dirty=true;return;}
 for(int i=0;i<4;++i)if(hit(v.px+i*112,l.btn_y,104,30)){cp_path_button(i);return;}
}
static bool cp_key_path(char c){
 if(!cpp.edit){
  if(c==7&&cpp.sel>=0){cp_path_button(2);return true;}
  if(c=='\n'&&cpp.sel<0){cpp.edit=true;dirty=true;return true;}
  return false;
 }
 dirty=true;
 if(c==27||c=='\t'){cpp.edit=false;return c==27;}
 if(c=='\n'){cp_path_add();return true;}
 cpp.note[0]=0;
 switch(c){
  case 8:cpp.f.backspace();break;case 7:cpp.f.del();break;
  case 3:cpp.f.left();break;case 4:cpp.f.right();break;case 5:cpp.f.home();break;case 6:cpp.f.end();break;
  default:if(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&!key_alt&&cpp.f.len<200)cpp.f.insert(c);break;
 }
 return true;
}
// "Name<TAB>Value" lines from the kernel, drawn as rows.
static void cp_rows(const CpView& v,int& y,const char* text){
 const tuey::Style vs=tuey::with_size(tuey::default_style,3);
 for(const char* p=text;*p;){
  char k[40],val[160];unsigned a=0,b=0;
  while(*p&&*p!='\t'&&*p!='\n'){if(a+1<sizeof k)k[a++]=*p;++p;}k[a]=0;
  if(*p=='\t')++p;
  while(*p&&*p!='\n'){if(b+1<sizeof val)val[b++]=*p;++p;}val[b]=0;
  if(*p=='\n')++p;
  tu_label(v.px,y,k,0xf3d283,14);tu_text(v.px+150,y+17,vs,val,0xe9eef2,v.pw-150);y+=30;
 }
}
static void cp_rgba(int x,int y,const uint8_t* px,int size){
 for(int yy=0;yy<size;++yy)for(int xx=0;xx<size;++xx){const uint8_t* q=px+4*(yy*size+xx);tu_mix(x+xx,y+yy,uint32_t(q[0])<<16|uint32_t(q[1])<<8|q[2],q[3]);}
}
static void cp_paint_about(const CpView& v){
 if(!have_icon){have_icon=true;sys3(SYS_CP_ICON,(u64)icon_px,sizeof icon_px,0);}
 cp_rgba(v.px,v.y+18,icon_px,48);
 char title[48];copystr(title,"MOKI 64 ",sizeof title);
 static char about[900];about[0]=0;sys3(SYS_CP_ABOUT,(u64)about,sizeof about,0);
 // the first line is the version
 const char* body=about;char ver[24];unsigned n=0;while(*body&&*body!='\n'){if(n+1<sizeof ver)ver[n++]=*body;++body;}ver[n]=0;if(*body=='\n')++body;
 tu_cat(title,sizeof title,ver);
 cp_heading(v.px+64,v.y+18,title);
 tu_label(v.px+64,v.y+44,"No Windows. No Gates. No Problems.",0xb7c7d1,(v.pw-64)/10);
 tu_label(v.px+64,v.y+68,"Dedicated to my friend Ruth, who designed this logo.",0xb7c7d1,(v.pw-64)/10);
 int y=v.y+96;cp_rows(v,y,body);
}
static void cp_paint_accounts(const CpView& v){
 static char t[1800];t[0]=0;sys3(SYS_CP_ACCOUNTS,(u64)t,sizeof t,0);
 tu_label(v.px,v.y+12,"Accounts",0xf3d283,(v.pw)/10);
 const bool in=t[0]=='Y';
 tu_label(v.px,v.y+44,in?"Who is logged in on this computer, and what each person may do.":"Nobody is logged in.",0xb7c7d1,(v.pw)/10);
 if(!in)return;
 const tuey::Style vs=tuey::with_size(tuey::default_style,3);
 int y=v.y+96;
 // line 1: Y<TAB>admin(0/1); then "R<TAB>key<TAB>value" rows, then "U<TAB>text" people
 const char* p=t;while(*p&&*p!='\n')++p;const bool admin=t[2]=='1';if(*p=='\n')++p;
 bool heading_done=false;
 while(*p){
  const char kind=*p;const char* s=p+2;char a[100],b[160];unsigned i=0,j=0;
  if(kind=='R'){
   while(*s&&*s!='\t'&&*s!='\n'){if(i+1<sizeof a)a[i++]=*s;++s;}a[i]=0;if(*s=='\t')++s;
   while(*s&&*s!='\n'){if(j+1<sizeof b)b[j++]=*s;++s;}b[j]=0;
   tu_label(v.px,y,a,0xf3d283,14);tu_text(v.px+150,y+17,vs,b,0xe9eef2,v.pw-150);y+=30;
  }else if(kind=='U'){
   if(!heading_done){heading_done=true;y+=10;tu_label(v.px,y,admin?"Everyone with an account":"Your account",0xf3d283,14);y+=24;}
   while(*s&&*s!='\n'){if(j+1<sizeof b)b[j++]=*s;++s;}b[j]=0;
   tu_text(v.px,y+17,vs,b,0xe9eef2,v.pw);y+=26;
  }else while(*s&&*s!='\n')++s;
  p=s;if(*p=='\n')++p;
 }
 y+=14;
 tu_text(v.px,y+17,vs,"To add or remove people, change a level or a password, open the Console and type ACCOUNT.",0xb7c7d1,v.pw);
}
// ---- the Screensaver page (0.66.50): minutes of quiet, which look, and a try button -----------------------------------------
constexpr unsigned saver_minutes[6]={0,1,5,10,30,60};
constexpr const char* saver_minute_names[6]={"Never","1 minute","5 minutes","10 minutes","30 minutes","1 hour"};
constexpr const char* saver_look_names[4]={"Waves","Stars","Clock","Logo"};
constexpr const char* saver_look_notes[4]={"Slow, dark colors drifting across the screen.","Stars flying toward you out of the dark.","A big clock that drifts around the screen.","The MOKI 64 name, bouncing from edge to edge."};
static unsigned sv_minutes=5,sv_look=0;static bool sv_trying=false;
static void sv_sync(){const u64 r=sys3(SYS_SAVER_GET,0,0,0);if(r!=~0ul){sv_minutes=unsigned(r&0xffff);sv_look=unsigned((r>>16)&0xffff);if(sv_look>3)sv_look=0;}}
static bool changed=false;
static void sv_apply(){sys3(SYS_SAVER_SET,sv_minutes,sv_look,0);changed=true;}
static void cp_paint_saver(const CpView& v){
 cp_heading(v.px,v.y+14,"Screensaver starts after");
 for(int i=0;i<6;++i)cp_choice(v.px+(i%3)*150,v.y+52+(i/3)*38,142,saver_minute_names[i],sv_minutes==saver_minutes[i]);
 cp_heading(v.px,v.y+146,"Look");
 for(int i=0;i<4;++i)cp_choice(v.px+i*112,v.y+184,104,saver_look_names[i],sv_look==unsigned(i));
 tu_text(v.px,v.y+234,tuey::with_size(tuey::default_style,3),saver_look_notes[sv_look<4?sv_look:0],0xb7c7d1,v.pw);
 cp_choice(v.px,v.y+272,200,sv_trying?"Starting...":"Try it now",false);
 tu_text(v.px,v.y+316,tuey::with_size(tuey::default_style,3),"It starts in two seconds, so keep the mouse still.",0x9fb1bd,v.pw);
 tu_text(v.px,v.y+338,tuey::with_size(tuey::default_style,3),"Press any key or move the mouse to come back.",0x9fb1bd,v.pw);
 tu_text(v.px,v.y+360,tuey::with_size(tuey::default_style,3),"The minutes count time with no keyboard or mouse use.",0x9fb1bd,v.pw);
}
static void paint_settings(const Window& w){
 const CpView v=cp_view(w);
 box(v.x,v.y,v.w,v.h,0x23303b);box(v.x,v.y,cp_side,v.h,0x1b2731);
 for(int i=0;i<CP_COUNT;++i){
  const int y=v.y+12+i*cp_row;
  if(i==cp.page){box(v.x+6,y,cp_side-12,cp_row-4,0x3d718a);box(v.x+6,y,4,cp_row-4,0xf3d283);}
  tu_label(v.x+20,y+4,cp_page_names[i],i==cp.page?0xffffff:0xc9d6df,(cp_side-28)/10);
 }
 const TuRect saved=tu_clip;tu_clip={v.px-4,v.y,v.x+v.w-(v.px-4),v.h};
 if(cp.page==CP_TIME)cp_paint_time(v);else if(cp.page==CP_DESKTOP)cp_paint_desktop(v);
 else if(cp.page==CP_MOUSE)cp_paint_mouse(v);else if(cp.page==CP_SAVER)cp_paint_saver(v);else if(cp.page==CP_RUTH)cp_paint_ruth(v);else if(cp.page==CP_PATH)cp_paint_path(v);else if(cp.page==CP_ACCOUNTS)cp_paint_accounts(v);else if(cp.page==CP_ABOUT)cp_paint_about(v);
 tu_clip=saved;
 if(problem[0]){box(v.x,v.y+v.h-28,v.w,28,0x5a2a2a);tu_label(v.x+10,v.y+v.h-26,problem,0xffd7d0,(v.w-20)/10);}
}
// ---- the calls ----------------------------------------------------------------------------------------------
static void cp_sync(){
 CpInfo in{};
 if(sys3(SYS_CP_INFO,(u64)&in,sizeof in,0)!=0)return;
 cp.page=int(in.page<CP_COUNT?in.page:0);
 settings.zone=in.v[0];settings.background=in.v[1];settings.pointer_speed=in.v[2];settings.double_click=in.v[3];
 settings.h24=in.v[4]!=0;settings.show_date=in.v[5]!=0;settings.rtc_local=in.v[6]!=0;settings.reverse_wheel=in.v[7]!=0;
 sv_sync();
 utc_value=in.utc;in.problem[sizeof in.problem-1]=0;copystr(problem,in.problem,sizeof problem);
}
static void cp_changed(){
 uint8_t v[8]={settings.zone,settings.background,settings.pointer_speed,settings.double_click,uint8_t(settings.h24),uint8_t(settings.show_date),uint8_t(settings.rtc_local),uint8_t(settings.reverse_wheel)};
 sys3(SYS_CP_SET,(u64)v,0,0);changed=true;
}
static void cp_go(int page){if(cp.page==CP_RUTH)cp_leave_ruth();cp_leave_path();sys3(SYS_CP_PAGE,u64(page),0,0);cp.page=page;cp.zone_keys=false;cp_reveal_zone();}
static bool close_wanted=false;
static void settings_click(const Window& w){
 const CpView v=cp_view(w);dirty=true;sv_trying=false;
 if(pointer_x<v.x+cp_side){cp.zone_keys=false;const int i=(pointer_y-v.y-12)/cp_row;if(pointer_y>=v.y+12&&i>=0&&i<CP_COUNT)cp_go(i);return;}
 if(cp.page==CP_RUTH){cp_click_ruth(v);return;}
 if(cp.page==CP_PATH){cp_click_path(v);return;}
 if(cp.page==CP_TIME){
  const CpTime t=cp_time_layout(v);
  if(hit(t.zone_x,t.zone_y,t.zone_w,cp_zone_rows*26)){cp.zone_keys=true;const int i=cp.zone_top+(pointer_y-t.zone_y)/26;if(i>=0&&i<int(clk::zone_count)&&i!=settings.zone){settings.zone=uint8_t(i);cp_changed();}return;}
  for(int k=0;k<3;++k)if(hit(v.px,t.checks_y+32*k,v.pw,26)){
   if(k==0)settings.h24=!settings.h24;else if(k==1)settings.show_date=!settings.show_date;else settings.rtc_local=!settings.rtc_local;
   cp_changed();return;
  }
 }else if(cp.page==CP_DESKTOP){
  for(unsigned i=0;i<background_count;++i){const int x=v.px+int(i%4)*118,y=v.y+60+int(i/4)*104;if(hit(x,y,100,84)&&settings.background!=i){settings.background=uint8_t(i);cp_changed();return;}}
 }else if(cp.page==CP_SAVER){
  for(int i=0;i<6;++i)if(hit(v.px+(i%3)*150,v.y+52+(i/3)*38,142,30)){sv_minutes=saver_minutes[i];sv_apply();return;}
  for(int i=0;i<4;++i)if(hit(v.px+i*112,v.y+184,104,30)){sv_look=unsigned(i);sv_apply();return;}
  if(hit(v.px,v.y+272,200,30)){sys3(SYS_SAVER_TRY,0,0,0);sv_trying=true;return;}
 }else if(cp.page==CP_MOUSE){
  for(int i=1;i<=4;++i)if(hit(v.px+(i-1)*112,v.y+52,104,30)){settings.pointer_speed=uint8_t(i);cp_changed();return;}
  for(int i=0;i<3;++i)if(hit(v.px+i*150,v.y+148,142,30)){settings.double_click=uint8_t(i);cp_changed();return;}
  if(hit(v.px,v.y+220,300,80)){if(tu_click_count(cp.test_click,1)>=2){cp.test_click.count=0;++cp.test_hits;}return;}
  if(hit(v.px,v.y+354,v.pw,26)){settings.reverse_wheel=!settings.reverse_wheel;cp_changed();return;}
 }
}
static void settings_key(char c){
 sv_trying=false;
 dirty=true;
 if(cp.page==CP_RUTH&&cp_key_ruth(c))return;   // typing into the Ruth page's boxes
 if(cp.page==CP_PATH&&cp_key_path(c))return;   // typing a folder for the search path
 if(c==27){if(cp.zone_keys){cp.zone_keys=false;return;}close_wanted=true;return;}
 if(c=='\t'){cp_go((cp.page+(key_shift?CP_COUNT-1:1))%CP_COUNT);return;}
 if((c==1||c==2)&&!(cp.page==CP_TIME&&cp.zone_keys)){
  if(c==1&&cp.page>0)cp_go(cp.page-1);
  else if(c==2&&cp.page<CP_COUNT-1)cp_go(cp.page+1);
  return;
 }
 if(cp.page==CP_TIME&&(c==1||c==2)){
  const int z=int(settings.zone)+(c==1?-1:1);
  if(z>=0&&z<int(clk::zone_count)){settings.zone=uint8_t(z);cp_reveal_zone();cp_changed();}
  return;
 }
 if(cp.page==CP_DESKTOP&&(c==3||c==4)){
  const int b=int(settings.background)+(c==3?-1:1);
  if(b>=0&&b<int(background_count)){settings.background=uint8_t(b);cp_changed();}
 }
}
static void settings_wheel(int ticks){
 if(cp.page!=CP_TIME)return;
 cp.zone_top-=2*ticks;const int limit=int(clk::zone_count)-cp_zone_rows;
 if(cp.zone_top>limit)cp.zone_top=limit;if(cp.zone_top<0)cp.zone_top=0;dirty=true;
}
// ---- events -------------------------------------------------------------------------------------------------
static bool started=false;
static void prepare(){windows[settings_window]=Window{0,0,width,height,true,false,false};focus=settings_window;}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 cp_sync();
 const Window& w=windows[settings_window];
 cp_time_layout(cp_view(w));cp_reveal_zone();
 paint_settings(w);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("SETTINGS: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 prepare();
}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 close_wanted=false;
 switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;prepare();cp_sync();settings_key(char(m->a));break;
  case PE_CLICK:set_pointer(m->a,m->b);prepare();cp_sync();settings_click(windows[settings_window]);break;
  case PE_WHEEL:prepare();cp_sync();settings_wheel(int(int64_t(m->a)));break;
  case PE_OPEN:prepare();cp_sync();cp.zone_keys=false;cp_reveal_zone();break;
  case PE_CLOSE:cp.zone_keys=false;break;
  default:break;
 }
 m->ret=(dirty?1u:0u)|(close_wanted?2u:0u);dirty=false;
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
