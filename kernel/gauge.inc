// The battery gauge in the taskbar, and what opens when it is clicked: how long the battery lasts and a slider for the brightness (0.92.0).
// kernel/battery.inc does the reading and setting. Included inside namespace gui by kernel/desktop.inc, after settings.inc.
// Without a battery and without a screen that listens, there is no gauge and the taskbar looks as before.
struct GaugeState{bool open,drag,warn;unsigned warned;uint64_t close_at;};
GaugeState gauge;
constexpr int gauge_pop_w=344,gauge_bar_x=20;
bool gauge_on(){return power_watch::has_battery||power_watch::has_bright;}
int gauge_w(){return !gauge_on()?0:power_watch::has_battery?82:40;}
int panel_clock_x();
int gauge_x(){return panel_clock_x()-6-gauge_w();}                        // its left edge; the clock's own light patch starts 6 before the clock
int panel_apps_x(){return panel_clock_x()-gauge_w();}                       // what the buttons to the left count from
bool gauge_two(){return power_watch::has_battery&&power_watch::has_bright;}
TuRect gauge_rect(){const int h=gauge_two()?204:power_watch::has_battery?122:98;int x=width-gauge_pop_w-8;if(x<0)x=0;return{x,height-panel-h-8,gauge_pop_w,h};}
int gauge_bar_y(){const TuRect r=gauge_rect();return r.y+r.h-34;}
uint32_t gauge_color(){const auto& b=power_watch::now;if(!b.ok||!b.present)return 0x7d8b96;if(b.plugged)return 0x5fbf77;return b.percent<=10?0xe05a46:b.percent<=20?0xe8b23c:0xe9eef2;}
void gauge_battery(int x,int y,int w,int h,uint32_t rgb){                    // the little picture, any size
 const auto& b=power_watch::now;box(x,y,w,h,0xb8c4cc);box(x+2,y+2,w-4,h-4,0x29353f);box(x+w,y+h/4,3,h-h/4*2,0xb8c4cc);
 if(!b.ok||!b.present)return;const int in=w-6;int f=int(b.percent)*in/100;if(!f&&b.percent)f=1;box(x+3,y+3,f,h-6,rgb);
 if(b.plugged){const int cx=x+w/2,cy=y+h/2;const uint32_t c=b.percent<60?0xffffff:0x14202a;for(int i=0;i<5;++i){box(cx+2-i/2-1,cy-5+i,3,1,c);box(cx+1-i/2-1,cy+i,3,1,c);}box(cx-3,cy-1,7,2,c);}}      // the lightning: plugged in
void gauge_sun(int x,int y,uint32_t c){box(x+5,y+5,8,8,c);box(x+6,y+4,6,10,c);box(x+4,y+6,10,6,c);box(x+8,y,2,3,c);box(x+8,y+15,2,3,c);box(x,y+8,3,2,c);box(x+15,y+8,3,2,c);box(x+2,y+2,2,2,c);box(x+14,y+2,2,2,c);box(x+2,y+14,2,2,c);box(x+14,y+14,2,2,c);}
void gauge_paint_bar(int y,bool lit){                                        // in the taskbar
 if(!gauge_on())return;const int x=gauge_x();if(lit||gauge.open)box(x,y+6,gauge_w()-2,32,0x3a4a56);
 if(!power_watch::has_battery){gauge_sun(x+10,y+13,0xf3d283);return;}
 const auto& b=power_watch::now;gauge_battery(x+5,y+15,24,14,gauge_color());char t[8];if(b.ok&&b.present){decimal(b.percent,t);unsigned n=0;while(t[n])++n;t[n]='%';t[n+1]=0;}else copystr(t,"--",sizeof t);
 label(x+36,y+12,t,b.ok&&b.present&&!b.plugged&&b.percent<=10?0xff9a86:0xe9eef2);}
void gauge_text(char* o,unsigned cap){
 const auto& b=power_watch::now;const int m=power_watch::minutes;char t[32];
 if(!b.ok){copystr(o,"The battery does not answer",cap);return;}if(!b.present){copystr(o,"No battery in",cap);return;}
 if(gauge.warn&&!b.plugged){copystr(o,"Almost empty. Plug it in now.",cap);return;}
 if(b.charging){copystr(o,"Charging",cap);if(m>=0){power_watch::hours(t,sizeof t,m);tu_cat(o,cap,", full in ");tu_cat(o,cap,t);}return;}
 if(b.plugged){copystr(o,b.percent>=95?"Plugged in, charged":"Plugged in, not charging",cap);return;}
 if(m>=0){power_watch::hours(t,sizeof t,m);copystr(o,"About ",cap);tu_cat(o,cap,t);tu_cat(o,cap," left");}else copystr(o,"On battery",cap);}
void gauge_paint(){                                                         // the box above the taskbar
 if(!gauge.open||!gauge_on())return;const TuRect r=gauge_rect();char t[64];
 box(r.x+4,r.y+4,r.w,r.h,0x101820);box(r.x,r.y,r.w,r.h,0x4b606d);box(r.x+1,r.y+1,r.w-2,r.h-2,0x2d3d49);int y=r.y+14;
 if(power_watch::has_battery){
  const auto& b=power_watch::now;gauge_battery(r.x+gauge_bar_x,y+2,44,22,gauge_color());
  copystr(t,"Battery ",sizeof t);if(b.ok&&b.present){tu_cat_num(t,sizeof t,b.percent);tu_cat(t,sizeof t,"%");}label(r.x+80,y+3,t,0xffffff);y+=36;
  gauge_text(t,sizeof t);label(r.x+gauge_bar_x,y,t,gauge.warn&&!b.plugged?0xff9a86:0xe9eef2,(r.w-2*gauge_bar_x)/10);y+=26;
  if(b.ok&&b.present&&b.design){t[0]=0;unsigned h=unsigned(uint64_t(b.full)*100/b.design);if(h>100)h=100;tu_cat(t,sizeof t,"Holds ");tu_cat_num(t,sizeof t,h);tu_cat(t,sizeof t,"% of what it did new");label(r.x+gauge_bar_x,y,t,0x9fb1bd,(r.w-2*gauge_bar_x)/10);}y+=30;
  if(power_watch::has_bright){box(r.x+12,y,r.w-24,1,0x4b606d);y+=12;}}
 if(power_watch::has_bright){
  const unsigned p=power_watch::bright();gauge_sun(r.x+gauge_bar_x,y+1,0xf3d283);label(r.x+gauge_bar_x+28,y,"Brightness",0xffffff);t[0]=0;tu_cat_num(t,sizeof t,p);tu_cat(t,sizeof t,"%");label(r.x+r.w-gauge_bar_x-int(jfs::length(t))*10,y,t,0xffffff);
  const int bw=r.w-2*gauge_bar_x,by=gauge_bar_y(),f=int(p>batt::dimmest?p-batt::dimmest:0)*(bw-14)/int(100-batt::dimmest);
  box(r.x+gauge_bar_x,by+6,bw,6,0x16222c);box(r.x+gauge_bar_x,by+6,f+7,6,0x5fa8c8);box(r.x+gauge_bar_x+f,by,14,18,0x101820);box(r.x+gauge_bar_x+f+1,by+1,12,16,gauge.drag?0xffffff:0xd5e6ee);}}
void gauge_keep(unsigned p){settings.bright=uint8_t(p);settings_changed();}
void gauge_slide(){const TuRect r=gauge_rect();const int bw=r.w-2*gauge_bar_x-14;int f=pointer_x-r.x-gauge_bar_x-7;if(f<0)f=0;if(f>bw)f=bw;
 const unsigned p=batt::dimmest+unsigned(f)*(100-batt::dimmest)/unsigned(bw);if(p!=power_watch::bright()){power_watch::bright_set(p);dirty=true;}}
void gauge_close(){gauge.open=gauge.drag=gauge.warn=false;gauge.close_at=0;dirty=true;}
void gauge_open(){power_watch::sample();gauge.open=true;gauge.close_at=0;dirty=true;}
// The mouse: true when it was for the gauge. While the box is open it is in front of everything.
bool gauge_pointer(bool press,bool held,bool right){
 if(gauge.drag){if(held)gauge_slide();else{gauge.drag=false;gauge_keep(power_watch::bright());dirty=true;}return true;}
 if(!gauge.open||!(press||right))return false;gauge.close_at=0;
 const TuRect r=gauge_rect();if(!hit(r.x,r.y,r.w,r.h)){gauge_close();return true;}
 if(press&&power_watch::has_bright&&pointer_y>=gauge_bar_y()-8){gauge.drag=true;gauge_slide();dirty=true;}
 return true;}
void gauge_step(int d){                                                      // ten more or less, on the tens
 const int p=int(power_watch::bright());int n=d>0?(p/10+1)*10:(p+9)/10*10-10;if(n<int(batt::dimmest))n=int(batt::dimmest);if(n>100)n=100;
 if(power_watch::bright_set(unsigned(n)))gauge_keep(unsigned(n));dirty=true;}
bool gauge_key(char c){                                                      // while the box is open: arrows and Esc; any other key closes it and does what it always does
 if(!gauge.open)return false;if(c==27){gauge_close();return true;}
 if(power_watch::has_bright&&(c==3||c==4)){gauge.close_at=0;gauge_step(c==4?1:-1);return true;}
 gauge_close();return false;}
void gauge_tick(){
 if(!gauge_on())return;const uint64_t t=perf::ticks();
 if(t-power_watch::polled>power_watch::ms(60)){power_watch::polled=t;
  if(const int k=power_watch::keys()){gauge_step(k);if(!gauge.open||gauge.close_at){gauge.open=true;gauge.close_at=t+power_watch::ms(2500);}}}     // shows itself for a moment
 if(gauge.close_at&&t>gauge.close_at)gauge_close();
 if(t-power_watch::sampled<power_watch::ms(3000))return;power_watch::sampled=t;if(power_watch::sample())dirty=true;
 const auto& b=power_watch::now;if(!b.ok||!b.present||b.plugged||!b.draining||b.percent>12){if(b.ok)gauge.warned=0;if(gauge.warn){gauge.warn=false;dirty=true;}return;}
 const unsigned want=b.percent<=5?2:b.percent<=10?1:0;if(want>gauge.warned){gauge.warned=want;gauge.warn=true;gauge.open=true;gauge.close_at=0;saver_touch();dirty=true;log("BATTERY: low\n");}}
