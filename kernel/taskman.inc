// The Task Manager (0.101.0): what is running, how much of the processor and the memory it uses, and End Task.
// Ctrl+Shift+Esc, Start menu, or a right-click on the taskbar. The kernel draws it itself, so that it still opens when a program hangs.
// Included inside namespace gui by kernel/desktop.inc, after stp.inc (it reaches into every program's host). The sums are in include/taskview.hpp.
// Once a second tm_second() takes the measurements, whether the window is open or not: the graphs then already have their minute when it opens.
constexpr int tm_tabs=36,tm_row=26,tm_head=26,tm_foot=46;
// ---- where the time goes on the first core -------------------------------------------------------------------------------------------------
// MOKI's own work and the windows of the programs share that core. tm_round() is told after every round of the desktop whether something was done
// for the person; a TmPart around a piece of work says whose it was. What a program does meanwhile (it paints its own window) is on the program's account.
constexpr unsigned tmk_parts=3;enum TmkPart:unsigned{TK_SCREEN,TK_NET,TK_DELL};
constexpr const char* tmk_names[tmk_parts]={"Drawing the screen","Network, Wi-Fi, drive Z:","Dell Browser's window"};
struct TmkState{taskview::Rounds rounds;uint64_t last=0,second=0,part_time[tmk_parts]{},round_time[tmk_parts]{};unsigned slot[userland::parts_n]{},part[tmk_parts]{},moki=0,rest=0;}tmk;
struct TmPart{unsigned k;uint64_t t,p;TmPart(unsigned part):k(part),t(perf::ticks()),p(userland::first_core){}
 ~TmPart(){const uint64_t a=perf::ticks()-t,b=userland::first_core-p;tmk.round_time[k]+=a>b?a-b:0;}};
void tm_round(bool worked){
 const uint64_t t=perf::ticks();const bool counts=tmk.rounds.add(t-tmk.last,worked);tmk.last=t;
 for(unsigned k=0;k<tmk_parts;++k){if(counts)tmk.part_time[k]+=tmk.round_time[k];tmk.round_time[k]=0;}
}
constexpr unsigned tm_max=userland::parts_n+tmk_parts+2;
struct TmRow{int slot=-1;char name[64]{};const char* doing="";unsigned cpu=0;uint64_t pages=0;};      // slot -1: MOKI itself, -2: a part of it
struct TaskMan{
 bool graphs=false,ask=false;int sel=-1,top=0,hover=-1;char note[100]{};
 TmRow row[tm_max];unsigned rows=0;
 taskview::Ring core[smp::max_cores+1],memory,all;unsigned cores=1;
 uint64_t fine[userland::parts_n]{},core_fine[smp::max_cores]{},first=0;
 uint64_t pages_all=0,pages_free=0,pages_programs=0;
}tm;
int slot_window(unsigned s);                                              // desktop.inc
// The little picture: a screen with a line that goes up and down.
const uint8_t* taskman_icon(){
 static uint8_t p[1024];if(p[3])return p;
 constexpr uint8_t line[16]={0,0,10,10,9,10,7,4,6,11,12,9,8,9,0,0};
 for(int y=0;y<16;++y)for(int x=0;x<16;++x){const bool edge=!x||!y||x==15||y==15;const int l=line[x];uint32_t c=edge?0xb8c4cc:0x16222c;if(!edge&&l){if(y==l||y==l+1)c=0x7ce0a0;else if(y>l)c=0x24563a;}
  uint8_t* q=p+(y*16+x)*4;q[0]=uint8_t(c>>16);q[1]=uint8_t(c>>8);q[2]=uint8_t(c);q[3]=255;}
 return p;
}
// Before the desktop's first round (and again after the full-screen Console).
void tm_begin(){const uint64_t t=perf::ticks(),per=tsc_per_ms?tsc_per_ms:1000000;tmk.rounds.begin(per/5);tmk.last=tmk.second=t;for(auto& v:tmk.part_time)v=0;for(auto& v:tmk.round_time)v=0;
 tm.first=userland::first_core;for(unsigned i=0;i<userland::parts_n;++i)tm.fine[i]=userland::procs[i].resident?userland::procs[i].fine+smp::fine_so_far(i):0;for(unsigned k=0;k<smp::count;++k)tm.core_fine[k]=smp::fine_total(smp::cores[k]);}
void tm_name(unsigned i,char* o,unsigned cap){
 const char* n="";
 switch(i){case 0:n="Calculator";break;case 1:n=gms.title;break;case 2:case 12:n="Test program";break;case 3:n="Edit";break;case ws_slot:n="Wordsmith";break;case bkp_slot:n="Bookkeeper";break;
  case plp_slot:n="Player";break;case stp_slot:n="Moki Studio";break;case wbp_slot:n="Browser";break;case userland::web2_slot:n="Browser (second window)";break;case fmp_slot:n="Files";break;
  case lanp_slot:n="My Network";break;case spp_slot:n="Control Panel";break;case conp_slot:n="Console";break;case saver_slot:n="Screen saver";break;case my_slot:n=myhs[0].title;break;case code_slot:n="Moki Code";break;case dl::slot:n="Dell Browser";break;default:break;}
 copystr(o,n[0]?n:"Program",cap);
}
const char* tm_doing(unsigned i){
 const auto& p=userland::procs[i];if(p.pending)return "Busy";if(p.asleep)return "Waiting";if(p.worker_active||p.background)return "Working";
 const int id=slot_window(i);if(id<0||!windows[id].open)return "Closed, kept ready";return windows[id].hidden?"Minimized":"Open";
}
void tm_list(){                                                           // the programs that use the processor most come first
 tm.rows=0;const auto add=[&](const TmRow& r){unsigned at=tm.rows;while(at>0&&(tm.row[at-1].cpu<r.cpu||(tm.row[at-1].cpu==r.cpu&&tm.row[at-1].pages<r.pages))){tm.row[at]=tm.row[at-1];--at;}tm.row[at]=r;++tm.rows;};
 for(unsigned i=0;i<userland::parts_n;++i){if(!userland::procs[i].resident)continue;TmRow r;r.slot=int(i);tm_name(i,r.name,sizeof r.name);r.doing=tm_doing(i);r.cpu=tmk.slot[i];r.pages=userland::procs[i].owned_n;add(r);}
 const auto end=[&](int slot,const char* n,unsigned cpu,uint64_t pages){TmRow& r=tm.row[tm.rows++];r=TmRow{};r.slot=slot;copystr(r.name,n,sizeof r.name);r.cpu=cpu;r.pages=pages;};
 const uint64_t used=tm.pages_all-tm.pages_free;end(-1,"MOKI itself",tmk.moki,used>tm.pages_programs?used-tm.pages_programs:0);
 for(unsigned k=0;k<tmk_parts;++k)end(-2,tmk_names[k],tmk.part[k],0);
 end(-2,"Everything else",tmk.rest,0);
 bool there=false;for(unsigned k=0;k<tm.rows;++k)if(tm.row[k].slot>=0&&tm.row[k].slot==tm.sel)there=true;
 if(!there){tm.sel=-1;tm.ask=false;}
}
// The measurements, once a second. `t` is how long that second really was.
void tm_measure(uint64_t t){
 const uint64_t busy=tmk.rounds.second();unsigned n=1;uint64_t work=busy;
 for(unsigned k=0;k<smp::count;++k){const uint64_t now=smp::fine_total(smp::cores[k]),d=taskview::since(now,tm.core_fine[k]);tm.core_fine[k]=now;if(!smp::cores[k].alive)continue;work+=d<t?d:t;tm.core[n++].push(taskview::share(d,t));}
 tm.cores=n;const uint64_t whole=t*n;tm.core[0].push(taskview::share(busy,t));tm.all.push(taskview::share(work,whole));
 tm.pages_programs=0;
 for(unsigned i=0;i<userland::parts_n;++i){const auto& p=userland::procs[i];const uint64_t now=p.resident?p.fine+smp::fine_so_far(i):0,d=p.resident?taskview::since(now,tm.fine[i]):0;tm.fine[i]=now;tmk.slot[i]=taskview::share(d,whole);if(p.resident)tm.pages_programs+=p.owned_n;}
 const uint64_t shared=taskview::since(userland::first_core,tm.first);tm.first=userland::first_core;
 const uint64_t own=busy>shared?busy-shared:0;uint64_t told=0;tmk.moki=taskview::share(own,whole);
 for(unsigned k=0;k<tmk_parts;++k){tmk.part[k]=taskview::share(tmk.part_time[k],whole);told+=tmk.part_time[k];tmk.part_time[k]=0;}
 tmk.rest=taskview::share(own>told?own-told:0,whole);
 tm.pages_all=(total_usable+(reinterpret_cast<uintptr_t>(kernel_end)-0xffffffff80000000ull))/4096;tm.pages_free=pages.available+high_pages.available;if(tm.pages_free>tm.pages_all)tm.pages_all=tm.pages_free;
 tm.memory.push(taskview::share(tm.pages_all-tm.pages_free,tm.pages_all));
}
bool tm_shown(){return windows[taskman_window].open&&!windows[taskman_window].hidden;}
void paint_taskman(const Window& w);
// New numbers, and nothing in front of the window: only what is inside it is drawn again. Drawing everything once a second would
// be more work than most of what the Task Manager is there to show. False: the whole screen has to be drawn.
bool tm_alone(){
 const Window& w=windows[taskman_window];
 if(dirty||menu||file_menu||ctx_open()||gauge.open||press_active||drag>=0||rw_sizing()||file_dialog!=FileDialog::None||start_dragging||desk_drag>=0||order[window_count-1]!=taskman_window)return false;
 TmPart part(TK_SCREEN);unsigned n=0;for(unsigned i=0;i<press_drawn_n;++i)if(press_drawn[i].window!=taskman_window)press_drawn[n++]=press_drawn[i];press_drawn_n=n;
 fb=&canvas;press_window=taskman_window;paint_taskman(w);fb=screen;restore_pointer();
 for(int y=w.y+31;y<w.y+w.h-4&&y<height;++y){auto dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);for(int x=w.x+4;x<w.x+w.w-4&&x<width;++x)dst[x]=buffer[y*width+x];}
 present_pointer();return true;
}
void tm_tick(){                                                           // at the end of every round of the desktop
 const uint64_t t=perf::ticks(),per=tsc_per_ms?tsc_per_ms:1000000;if(t-tmk.second<per*1000)return;
 tm_measure(t-tmk.second);tmk.second=t;if(tm_shown()&&!sv_on()){tm_list();if(!tm_alone())dirty=true;}
}
void tm_launch(){
 menu=false;auto& w=windows[taskman_window];
 tm.ask=false;tm.note[0]=0;if(!w.open){w.open=true;tm.top=0;log("TASK MANAGER: opened\n");}
 w.hidden=false;fit(w);tm_list();focus_window(taskman_window);dirty=true;
}
// Ends a program now, without asking it anything. Its window closes, its memory comes back.
void tm_end(int slot){
 if(slot<0||slot>=int(userland::parts_n)||!userland::procs[slot].resident)return;
 char name[64];tm_name(unsigned(slot),name,sizeof name);log("TASK MANAGER: ended ");log(name);log("\n");
 switch(slot){
  case 0:calc_request_close();break;case 1:game_request_close();break;case 3:edit_close_now();break;case ws_slot:ws_close_now();break;case bkp_slot:bkp_close_now();break;
  case my_slot:myhs[0].next[0]=0;my_close_now(0);break;case code_slot:myhs[1].next[0]=0;my_close_now(1);break;
  case plp_slot:hdax::pl_stop();plp_unload();break;
  case stp_slot:sth.program=sth.capture=sth.fast=false;break;
  case wbp_slot:case userland::web2_slot:{const int k=slot==int(wbp_slot)?0:1;wbs[k].program=wbs[k].capture=wbs[k].fast=false;wbp_goes[k]=false;wbp_net_leave(k);break;}
  case fmp_slot:cancel_address();fmh.program=fmh.failed=fmh.editing=fmh.open_wanted=fmh.folder_wanted=false;fmh.op=0;break;
  case lanp_slot:lph.program=lph.failed=lph.web_wanted=false;break;
  case spp_slot:settings_flush();spph.program=spph.failed=false;break;
  case conp_slot:conh.program=conh.failed=conh.capture=false;break;
  case saver_slot:sv.program=sv.failed=sv.on=false;break;
  case dl::slot:rw_close();break;
  default:break;
 }
 userland::select(unsigned(slot));userland::unload();                      // those whose own code has not done it yet
 const int id=slot_window(unsigned(slot));if(id>=0){windows[id].open=false;windows[id].hidden=false;}
 copystr(tm.note,name,sizeof tm.note);append(tm.note,sizeof tm.note," was ended.");tm.sel=-1;tm.ask=false;
 if(tm_shown())focus_window(taskman_window);else focus_visible_window();
 tm_list();dirty=true;
}
struct TmView{int x,y,w,h,rows;};                                          // the part between the tabs and the bar at the bottom
TmView tm_view(const Window& w){TmView v{w.x+4,w.y+31+tm_tabs,w.w-8,w.h-35-tm_tabs-tm_foot,0};v.rows=(v.h-tm_head)/tm_row;return v;}
void tm_keep_top(const TmView& v){const int most=int(tm.rows)-v.rows;if(tm.top>most)tm.top=most;if(tm.top<0)tm.top=0;}
void tm_graph(int x,int y,int w,int h,const taskview::Ring& r,const char* name,const char* say_,uint32_t line,uint32_t fill){
 box(x,y,w,h,0x3a4c58);box(x+1,y+1,w-2,h-2,0x16222c);
 const int gx=x+1,gw=w-2,gy=y+26,gh=h-27;if(gw<10||gh<8)return;
 for(int k=1;k<4;++k)box(gx,gy+gh*k/4,gw,1,0x243540);for(int k=1;k<6;++k)box(gx+gw*k/6,gy,1,gh,0x243540);box(gx,gy-1,gw,1,0x3a4c58);
 int last=-1;
 for(int i=0;i<gw;++i){                                                   // right: now; left: a minute ago
  const int64_t back=int64_t(gw-1-i)*(taskview::history-1)*256/(gw-1);const unsigned a=unsigned(back>>8),f=unsigned(back&255);if(a>=r.n){last=-1;continue;}
  const unsigned p=(r.get(a)*(256-f)+(a+1<r.n?r.get(a+1):r.get(a))*f)>>8;const int top=gy+gh-1-int(p)*(gh-1)/1000;
  box(gx+i,top,1,gy+gh-top,fill);int from=top,to=top+1;if(last>=0){if(last<from)from=last;if(last>to)to=last;}box(gx+i,from,1,to-from+1>gy+gh-from?gy+gh-from:to-from+1,line);last=top;}
 label(x+8,y+3,name,0xd5e6ee,(w-90)/10);label(x+w-8-int(jfs::length(say_))*10,y+3,say_,0xffffff);
}
void tm_paint_graphs(const TmView& v){
 box(v.x,v.y,v.w,v.h,0x23303b);char t[40],n[24];
 const int mem_h=v.h>330?120:88,area=v.h-mem_h-24,cols=int(taskview::columns(tm.cores)),lines=(int(tm.cores)+cols-1)/cols,cw=(v.w-8-8*cols)/cols,ch=(area-8*lines)/lines;
 for(unsigned k=0;k<tm.cores;++k){copystr(n,"Core ",sizeof n);tu_cat_num(n,sizeof n,k+1);taskview::percent_text(t,sizeof t,tm.core[k].get(0));
  tm_graph(v.x+8+int(k)%cols*(cw+8),v.y+8+int(k)/cols*(ch+8),cw,ch,tm.core[k],n,t,0x7cc4e4,0x2c637e);}
 char a[24],b[24];taskview::memory_text(a,sizeof a,tm.pages_all-tm.pages_free);taskview::memory_text(b,sizeof b,tm.pages_all);copystr(t,a,sizeof t);tu_cat(t,sizeof t," of ");tu_cat(t,sizeof t,b);
 tm_graph(v.x+8,v.y+v.h-mem_h-8,v.w-16,mem_h,tm.memory,"Memory in use",t,0xf3d283,0x7a6430);
}
void tm_paint_list(const TmView& v){
 const int cpu=v.x+v.w-200,mem=v.x+v.w-92,doing=v.w>600?cpu-210:cpu;const tuey::Style st=tuey::with_size(tuey::default_style,3),bold=tuey::Style(st|tuey::st_bold);
 box(v.x,v.y,v.w,v.h,0xf4f6f8);box(v.x,v.y,v.w,tm_head,0xdde3e8);const TuRect saved=tu_clip;tu_clip={v.x,v.y,v.w,v.h};
 const auto right=[&](int x,int y,tuey::Style s,const char* t,uint32_t c){tu_text(x-tu_text_width(s,t),y,s,t,c);};
 tu_text(v.x+12,v.y+18,bold,"Program",0x3d5566);if(doing<cpu)tu_text(doing,v.y+18,bold,"Now",0x3d5566);right(cpu+84,v.y+18,bold,"Processor",0x3d5566);right(mem+80,v.y+18,bold,"Memory",0x3d5566);
 tm_keep_top(v);char t[24];
 for(int k=0;k<v.rows&&tm.top+k<int(tm.rows);++k){
  const TmRow& r=tm.row[tm.top+k];const int y=v.y+tm_head+k*tm_row;const bool sel=r.slot>=0&&r.slot==tm.sel;const bool sub=r.slot==-2;
  box(v.x,y,v.w,tm_row-1,sel?0x3d718a:r.slot<0?0xe9eef2:0xffffff);box(v.x,y+tm_row-1,v.w,1,0xdde3e8);const uint32_t ink=sel?0xffffff:sub?0x6b7680:0x1b1f23;
  tu_text(v.x+(sub?32:12),y+18,r.slot==-1?bold:st,r.name,ink,(doing<cpu&&r.slot>=0?doing:cpu+20)-v.x-(sub?40:20));
  if(doing<cpu)tu_text(doing,y+18,st,r.doing,sel?0xd5e6ee:0x6b7680,cpu-doing);
  if(r.cpu&&!sel&&r.slot!=-2){const int wide=int(r.cpu)*72/1000+2;box(cpu+88-wide,y+21,wide,3,0x5fa8c8);}
  taskview::percent_text(t,sizeof t,r.cpu);right(cpu+84,y+18,st,t,ink);
  if(!sub){taskview::memory_text(t,sizeof t,r.pages);right(mem+80,y+18,st,t,ink);}
 }
 if(int(tm.rows)>v.rows&&v.rows>0){const int h=v.h-tm_head,b=h*v.rows/int(tm.rows);box(v.x+v.w-6,v.y+tm_head,6,h,0xdde3e8);box(v.x+v.w-6,v.y+tm_head+(h-b)*tm.top/(int(tm.rows)-v.rows),6,b,0x8a97a1);}
 tu_clip=saved;
}
int tm_index(){for(unsigned k=0;k<tm.rows;++k)if(tm.row[k].slot>=0&&tm.row[k].slot==tm.sel)return int(k);return -1;}
void paint_taskman_frame(const Window& w){tu_paint_frame(w,taskman_window,"Task Manager",taskman_icon(),tm.hover);}
void paint_taskman(const Window& w){
 const TmView v=tm_view(w);char t[140],n[24];
 box(v.x,w.y+31,v.w,tm_tabs,0x29353f);
 button(v.x+6,w.y+34,110,"Programs",!tm.graphs);button(v.x+122,w.y+34,140,"Performance",tm.graphs);
 if(tm.graphs)tm_paint_graphs(v);else tm_paint_list(v);
 const int y=v.y+v.h;box(v.x,y,v.w,tm_foot,tm.ask?0x5a3a2e:0x29353f);const int at=tm_index();
 if(tm.ask&&at>=0){
  copystr(t,"End ",sizeof t);append(t,sizeof t,tm.row[at].name);append(t,sizeof t,"? Unsaved work will be lost.");
  tu_text(v.x+12,y+28,tuey::with_size(tuey::default_style,3),t,0xffffff,v.w-254);button(v.x+v.w-230,y+8,120,"End Task",true);button(v.x+v.w-104,y+8,96,"Cancel");return;}
 if(tm.note[0])copystr(t,tm.note,sizeof t);
 else{copystr(t,"Processor ",sizeof t);taskview::percent_text(n,sizeof n,tm.all.get(0));append(t,sizeof t,n);append(t,sizeof t,"   Memory ");taskview::percent_text(n,sizeof n,tm.memory.get(0));append(t,sizeof t,n);}
 label(v.x+10,y+13,t,0xd5dde3,(v.w-150)/10);
 if(!tm.graphs){if(at>=0)button(v.x+v.w-128,y+8,120,"End Task",true);else{box(v.x+v.w-128,y+8,120,30,0x2f3c47);label(v.x+v.w-120,y+13,"End Task",0x6b7a86);}}
}
void taskman_click(const Window& w){
 const TmView v=tm_view(w);dirty=true;tm.note[0]=0;const int y=v.y+v.h;
 if(pointer_y>=y){
  if(tm.ask){if(hit(v.x+v.w-230,y+8,120,30))tm_end(tm.sel);else if(hit(v.x+v.w-104,y+8,96,30))tm.ask=false;return;}
  if(!tm.graphs&&tm_index()>=0&&hit(v.x+v.w-128,y+8,120,30))tm.ask=true;
  return;}
 tm.ask=false;
 if(hit(v.x+6,w.y+34,110,30)){tm.graphs=false;return;}if(hit(v.x+122,w.y+34,140,30)){tm.graphs=true;return;}
 if(tm.graphs||pointer_y<v.y+tm_head)return;
 const int k=tm.top+(pointer_y-v.y-tm_head)/tm_row;tm.sel=(pointer_y-v.y-tm_head)/tm_row<v.rows&&k<int(tm.rows)&&tm.row[k].slot>=0?tm.row[k].slot:-1;
}
void taskman_key(char c){
 const TmView v=tm_view(windows[taskman_window]);dirty=true;tm.note[0]=0;
 if(tm.ask){if(c=='\n')tm_end(tm.sel);else tm.ask=false;return;}
 if(c=='\t'){tm.graphs=!tm.graphs;return;}if(tm.graphs)return;
 int at=tm_index();
 if(c==1||c==2){for(int k=(at<0?(c==2?-1:int(tm.rows)):at)+(c==2?1:-1);k>=0&&k<int(tm.rows);k+=c==2?1:-1)if(tm.row[k].slot>=0){at=k;tm.sel=tm.row[k].slot;break;}
  if(at>=0){if(at<tm.top)tm.top=at;if(at>=tm.top+v.rows)tm.top=at-v.rows+1;}}
 else if(c==7&&at>=0)tm.ask=true;
}
void taskman_wheel(int ticks){if(focus!=taskman_window||!tm_shown()||tm.graphs||menu||window_at_pointer()!=taskman_window)return;tm.top+=ticks*3;tm_keep_top(tm_view(windows[taskman_window]));dirty=true;}
bool taskman_hover(){const int c=tu_control_under_pointer(taskman_window);if(c==tm.hover)return false;tm.hover=c;return true;}
