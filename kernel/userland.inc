// MOKI 64 0.64.0: programs that run outside the kernel (ring 3). Included inside the anonymous namespace after
// storage_shell.inc. A program is a small fixed-address ELF file. It gets its own memory (pages marked "user"),
// can ask the kernel for a few things with "int 0x80", and is stopped by the processor if it touches anything else.
// The kernel calls the program (user_enter) and the program hands control back (exit, or a fault stops it).
// All interrupts are off, so a program that never returns cannot be stopped yet: a timer is the next step.
#include "elf64.hpp"
#include "../include/permissions.hpp"
extern "C" const uint8_t app_bg_start[],app_bg_end[],app_bg2_start[],app_bg2_end[],app_game_start[],app_game_end[],app_hearts_start[],app_hearts_end[],app_blackjack_start[],app_blackjack_end[],app_bowling_start[],app_bowling_end[],app_flight_start[],app_flight_end[],app_browser_start[],app_browser_end[],app_browser2_dif_start[],app_browser2_dif_end[],app_dell_start[],app_dell_end[],app_test_start[],app_test_end[],app_calc_start[],app_calc_end[],app_edit_start[],app_edit_end[],app_ws_start[],app_ws_end[],app_bk_start[],app_bk_end[],app_player_start[],app_player_end[],app_studio_start[],app_studio_end[],app_web_start[],app_web_end[],app_files_start[],app_files_end[],app_lan_start[],app_lan_end[],app_settings_start[],app_settings_end[],app_console_start[],app_console_end[],app_saver_start[],app_saver_end[];
extern "C" uint64_t user_enter(uint64_t entry,uint64_t stack,uint64_t arg,void* ctx);
extern "C" [[noreturn]] void user_resume(void* ctx,uint64_t value);
extern "C" uint64_t user_continue(void* ctx,const uint64_t* frame);
extern "C" void isr_syscall();
namespace gui{void cp_launch(int page);void lan_launch();void web_launch();void studio_launch();void player_launch();void calc_launch_program();void solitaire_launch();void hearts_launch();void blackjack_launch();void bowling_launch();void flight_launch();bool edit_launch(const char* path);bool ws_launch(const char* path);bool bkp_launch(const char* path);bool my_open_console(const char* path);}

namespace smp{bool ready();void fetch(unsigned i,bool keep);int core_of(unsigned i);uint64_t so_far(unsigned i);uint64_t fine_so_far(unsigned i);void tick();bool command(int argc,char** a);}   // 0.73.0: cores.inc
namespace userland{
struct Ctx{uint64_t rsp,rbx,rbp,r12,r13,r14,r15,flags;};
constexpr uint64_t budget_ticks=300;
bool running=false;
constexpr uint64_t stack_pages=16,worker_stack_pages=32,worker_slice_ticks=4;
constexpr unsigned max_owned=16384;                // 0.66.11: 64 MB per program (was 3 MB until 0.66.9)
// 0.66.11: where the message page sits above the start of a program's 1 GiB part. It used to be 1 MB up, which meant a program could be
// no bigger than 1 MB. Now it is 256 MB up. Programs built for the old place still work while they are smaller than 1 MB (the page is also shown there).
constexpr uint64_t high_mail_off=0x3f000000ull,lazy_least=8ull<<20;
constexpr uint64_t mail_off=0x10000000ull,old_mail_off=0x100000ull;
uint64_t root=0;bool nx=false;
// 0.115.0: every program runs on a map of the memory of its own, and only it and MOKI are in there. `root` (kernel_root) is MOKI's own map, in which all programs are:
// what is given to a program goes in there, and as a program's whole part hangs on one entry of the top table, its own map only needs that entry too.
//   enter_map  before a program runs on the first core; cores.inc does the same for the others. user_resume goes back to MOKI's map.
//   A call (int 0x80) is answered on the program's map, which is quick. When MOKI then needs something that is not in it (another program, a device that was added
//   later), the processor says so, page_fault in main.cpp changes to MOKI's map, and it goes on. The way back to the program (start.S, user.S) changes again.
// 0.64.5: two programs can be loaded at once, each in its own 1 GiB part of the address space (PML4 slot 1, 2 and 3; slot 3 is the background program).
// select(0) is the Calculator's part (link base 0x8000001000), select(1) is the games' part (link base 0x10000001000).
struct Proc{
 Ctx ctx{};uint64_t own_small[max_owned]{};uint64_t* owned=own_small;unsigned owned_cap=max_owned,owned_n=0;
 uint64_t map=0;bool misled=false;                                  // 0.115.0: its map (physical address); misled: it gave MOKI an address that is not good
 bool resident=false,terminated=false;uint64_t entry_point=0,exit_code=0;   // resident: stays loaded between calls
 bool background=false,has_saved=false;uint64_t saved[22]{};
 bool worker_active=false,worker_stack_ready=false,asleep=false,nap=false;uint64_t worker_entry=0,worker_arg=0,worker_stack=0;uint64_t slice=1;   // 0.66.41: a worker is a second thread of this program (see syscalls 88 to 90)      // 0.65.3: a background program is paused by the timer and its registers kept here
 uint64_t lazy_from=0,lazy_to=0;bool high_mail=false;            // 0.75.0: zero memory between these is given page by page when the program first touches it; high_mail: a program of over 256 MB has its mail page near the top
 uint32_t extra_allowed=0;                                      // 0.74.0: kinds of calls the program in this part may make beyond its list (Flight keeps a pilot's log)
 uint64_t budget=budget_ticks;                                  // 0.66.27: how long one call may take (the Studio program is given a minute: a mixdown is one long call)
 bool (*gui_call)(uint64_t* r)=nullptr;                                     // the desktop's own calls (drawing, clipboard), set by the desktop
 // 0.72.0: a call that takes too long is paused by the timer (its registers go in psaved) and finished a slice at a time by the desktop loop,
 // so one slow program no longer stops the others. What happens to it meanwhile (keys, clicks) waits in evq.
 alignas(16) uint8_t pfx[512]{},wfx[512]{};                       // 0.73.0: the math unit's registers of the paused call and of the worker
 bool pending=false;uint64_t psaved[22]{},psince=0,cpu=0,fine=0;      // 0.101.0: fine: the same time as cpu, in the processor's own fast ticks (Task Manager)
 struct Ev{uint64_t type,a,b,c,d;}evq[32]{};unsigned evn=0;
 unsigned slot=1;uint64_t base=1ull<<39,limit=(1ull<<39)+(1ull<<30),stack_top=(1ull<<39)+0x40000000ull-0x1000,mail_addr=(1ull<<39)+0x10000000ull;
};
constexpr unsigned parts_n=19;Proc procs[parts_n];Proc* cur=&procs[0];   // 0.66.40: 14 parts; part 13 (index 12) is the second background program; 0.66.48: part 14 (index 13) is the Console
constexpr unsigned bg_slots[2]={2,12};unsigned bg_turn=0;
// 0.66.27: the Studio program (slot 7, the last) may hold far more memory: one page at a time (call 44/45),
// and runs of consecutive pages for whole WAV files (46/47). Everything it has is still freed when it is unloaded.
// 0.110.1: up to 3 GB instead of 256 MB (twelve tracks of a five-minute song did not fit). 32 tracks of ten minutes are 1.8 GB. These pages lie above the
// first 1 GiB of its part, from 4 GiB up to heap_end; the program, its stack, its mail and the runs stay where they were.
constexpr unsigned heap_slot=7,heap_pages=786432,run_pages=61440,big_owned_cap=heap_pages+run_pages+16384,max_runs=16;
constexpr uint64_t heap_off=0x100000000ull,heap_end=heap_off+uint64_t(heap_pages)*4096,run_off=0x30000000ull;
uint64_t big_owned[big_owned_cap];uint32_t heap_idx[heap_pages],heap_freev[heap_pages],run_idx[run_pages],ofree[big_owned_cap];
uint8_t heap_used[heap_pages];
constexpr unsigned web_slot=8,web_owned_cap=131072,web2_slot=15;uint64_t web_owned[web_owned_cap],web_owned2[web_owned_cap];   // 0.75.0: the Browser may use up to 512 MB
unsigned heap_next=0,heap_nfree=0,ofree_n=0,run_n=0;
struct RunRec{uint64_t first;uint32_t pages;};RunRec runs_[max_runs];
void select(unsigned i){cur=&procs[i];
 if(!cur->owned||!cur->owned_cap){cur->owned=cur->own_small;cur->owned_cap=max_owned;cur->budget=budget_ticks;}   // 0.66.30: the kernel runs no start-up code, so a program part that was never set up is set up here (it said HAS 0 OF 0 PAGES)
 if(i==heap_slot){cur->owned=big_owned;cur->owned_cap=big_owned_cap;cur->budget=6000;}cur->slot=i+1;cur->base=uint64_t(i+1)<<39;cur->limit=cur->base+(i==heap_slot?heap_end:1ull<<30);cur->stack_top=cur->base+0x40000000ull-0x1000;cur->mail_addr=cur->base+(cur->high_mail?high_mail_off:mail_off);if(i==web_slot||i==web2_slot){cur->owned=i==web_slot?web_owned:web_owned2;cur->owned_cap=web_owned_cap;}}
// 0.72.0: calls that must be finished on the spot: while a window is being painted, and where the kernel needs the answer at once (Whole).
constexpr uint64_t first_slice=5,pend_slice=2;
bool* drawing_flag=nullptr;void (*finished_hook)(unsigned slot)=nullptr;void (*waiting_paint)()=nullptr;void (*paused_hook)(unsigned slot)=nullptr;
unsigned whole=0;struct Whole{Whole(){++whole;}~Whole(){--whole;}};
bool can_pause=false;uint64_t pause_at=0,ran_from=0;
// 0.101.0: the fine count for the Task Manager. first_core: what all programs together used of the first core, which MOKI shares with them.
uint64_t fine_from=0,first_core=0;
void fine_done(){const uint64_t t=perf::ticks()-fine_from;cur->fine+=t;first_core+=t;}
void (*before_release)()=nullptr;                                  // 0.101.0: Studio is about to lose its memory: the sound chip must let go of it first (kernel/stp.inc)
bool drawing(){return drawing_flag&&*drawing_flag;}
struct Mail{uint64_t type,a,b,c,d,ret;};
Mail* mail(){return reinterpret_cast<Mail*>(cur->mail_addr);}
uint64_t fault_rip=0,fault_addr=0,fault_vector=0;
uint64_t deadline=0,slice_end=0,next_bg=0;constexpr uint64_t slice_ticks=1;      // 0.65.2: a program that does not answer within 3 seconds is stopped
constexpr uint64_t P=1,RW=2,US=4,NX=1ull<<63,ADDR=0x000ffffffffff000ull;

// 0.82.0: a page for a program: from above 1 GiB while there is any, so the memory below stays free for MOKI itself and the devices.
uint64_t program_page(){
 const uint64_t p=high_pages.alloc();if(!p)return zeroed_page();
 uint64_t* t=table_at(p);for(unsigned i=0;i<512;++i)t[i]=0;
 return p;
}
void give_back(uint64_t p){if(!high_pages.free(p))pages.free(p);}
bool room_for(uint64_t n,uint64_t keep){return high_pages.available>=n||high_pages.available+pages.available>n+keep;}      // keep: pages below 1 GiB that must stay free
uint64_t take_page(){if(cur->owned_n>=cur->owned_cap)return 0;const uint64_t p=program_page();if(!p)return 0;cur->owned[cur->owned_n++]=p;return p;}
bool map_page(uint64_t vaddr,uint64_t phys,bool write,bool exec){
 uint64_t* t=table_at(root);
 for(int level=3;level>=1;--level){
  const unsigned i=unsigned(vaddr>>(12+9*level))&511;
  if(!(t[i]&P)){const uint64_t n=take_page();if(!n)return false;t[i]=n|P|RW|US;}
  t=table_at(t[i]&ADDR);
 }
 t[unsigned(vaddr>>12)&511]=phys|P|US|(write?RW:0)|((!exec&&nx)?NX:0);
 return true;
}
// 0.75.0: the program touched memory it has but never used: give it (and the next few pages) now. False: it is not its memory.
bool lazy_fault(Proc& p,uint64_t addr){
 if(!p.resident||addr<p.lazy_from||addr>=p.lazy_to)return false;
 Proc* was=cur;cur=&p;bool ok=false;
 const uint64_t first=addr&~0xfffull;
 for(uint64_t v=first;v<first+16*4096&&v<p.lazy_to;v+=4096){
  uint64_t* t=table_at(root);bool there=true;
  for(int level=3;level>=1;--level){const unsigned i=unsigned(v>>(12+9*level))&511;if(!(t[i]&P)){there=false;break;}t=table_at(t[i]&ADDR);}
  if(there&&(t[unsigned(v>>12)&511]&P)){if(v==first)ok=true;continue;}
  if(!room_for(1,2048))break;                                // 8 MB always stay for MOKI itself
  const uint64_t q=take_page();if(!q||!map_page(v,q,true,false))break;
  if(v==first)ok=true;
 }
 cur=was;return ok;
}
uint64_t* pte_of(uint64_t vaddr);
void flush_tlb(){uint64_t c;asm volatile("mov %%cr3,%0":"=r"(c));asm volatile("mov %0,%%cr3"::"r"(c):"memory");}
uint64_t efer(){uint32_t lo,hi;asm volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(0xC0000080u));return (uint64_t(hi)<<32)|lo;}
// The program's own map, brought up to date: what belongs to MOKI, and its own part. The other programs' parts stay empty.
bool fresh_map(Proc& p){
 if(!p.map&&!(p.map=zeroed_page()))return false;
 const uint64_t* all=table_at(root);uint64_t* t=table_at(p.map);
 for(unsigned k=0;k<512;++k)t[k]=k>=1&&k<=parts_n&&k!=p.slot?0:all[k];
 return true;
}
Proc* inside=nullptr;                                                      // whose program the first core runs, or whose call it answers
void enter_map(){inside=cur;fresh_map(*cur);user_root=cur->map;asm volatile("mov %0,%%cr3"::"r"(user_root):"memory");}   // cannot fail: load() made the map
// MOKI itself (not the program) touched an address the program gave it, where the program has nothing or may only read. Stopping here could leave a file half
// written, so the address is made good with an empty page of the program's own, MOKI finishes what it is doing, and then the program is stopped.
bool take_page_for(uint64_t addr){
 if(!running||!inside||!inside->resident||addr<inside->base||addr>=inside->base+(1ull<<39))return false;
 Proc* was=cur;cur=inside;const uint64_t v=addr&~0xfffull;bool ok=false;
 if(uint64_t* e=pte_of(v);e&&(*e&P)){if(!(*e&RW)){*e|=RW;ok=true;}}
 else if(const uint64_t q=take_page())ok=map_page(v,q,true,false);
 if(ok){if(!cur->misled){log("APP: a program gave a wrong address, ");hex(addr);log("\n");}cur->misled=true;asm volatile("invlpg (%0)"::"r"(v):"memory");}
 cur=was;return ok;
}
// Gives back everything the program had.
void release(){
 if(cur==&procs[heap_slot]&&before_release)before_release();
 table_at(root)[cur->slot]=0;if(cur->map)table_at(cur->map)[cur->slot]=0;
 for(unsigned i=0;i<cur->owned_n;++i)if(cur->owned[i])give_back(cur->owned[i]);
 cur->owned_n=0;flush_tlb();
 if(cur==&procs[heap_slot]){heap_next=heap_nfree=ofree_n=run_n=0;for(unsigned i=0;i<heap_pages;++i)heap_used[i]=0;}
}
bool in_program(uint64_t a,uint64_t n){return a>=cur->base&&a<cur->limit&&n<=cur->limit-a;}
// 0.108.0: is all of this really the program's memory (not only its address), and may it be written? A gap in it would stop MOKI, not the program.
bool lazy_fault(Proc& p,uint64_t addr);uint64_t* pte_of(uint64_t vaddr);
bool there(uint64_t a,uint64_t n,bool write){
 if(!n)return true;if(!in_program(a,n))return false;
 for(uint64_t v=a&~0xfffull;v<a+n;v+=4096){
  uint64_t* e=pte_of(v);if(!e||!(*e&P)){if(!lazy_fault(*cur,v))return false;e=pte_of(v);if(!e)return false;}
  if(!(*e&US)||(write&&!(*e&RW)))return false;}
 return true;}
// Copies a program's memory into the kernel, only if every byte is inside its own part of the address space.
bool from_user(void* out,uint64_t user,uint64_t n){if(!in_program(user,n))return false;const uint8_t* s=reinterpret_cast<const uint8_t*>(user);uint8_t* d=static_cast<uint8_t*>(out);for(uint64_t i=0;i<n;++i)d[i]=s[i];return true;}

// The same for a text: only up to its end. (0.100.0: a short text just below the top of a program's stack was read past it, and that stopped MOKI.)
bool text_from_user(char* out,uint64_t user,uint64_t cap){
 for(uint64_t i=0;i<cap;++i){if(!in_program(user+i,1))return false;out[i]=*reinterpret_cast<const char*>(user+i);if(!out[i])return true;}
 out[cap-1]=0;return true;
}

// Called for "int 0x80". r is the saved register block (see isr_syscall): r[14]=rax r[9]=rdi r[10]=rsi r[11]=rdx.
bool perm_enforce=true;unsigned perm_refused=0;char perm_last[96]{};
void perm_note(unsigned slot,uint64_t n){
 ++perm_refused;
 char t[96];t[0]=0;const char* nm=perm::slot_names[slot<parts_n?slot:0];
 jfs::copy(t,slot<parts_n&&nm[0]?nm:"PROGRAM",jfs::length(slot<parts_n&&nm[0]?nm:"PROGRAM")+1);
 const char* mid=" ASKED FOR ";const char* what=perm::kind_name(perm::for_call(unsigned(n<1000?n:999)));
 char num[12];unsigned v=unsigned(n<1000?n:999),k=0;char tmp[12];do{tmp[k++]=char('0'+v%10);v/=10;}while(v);for(unsigned i=0;i<k;++i)num[i]=tmp[k-1-i];num[k]=0;
 auto cat=[&](const char* x){unsigned l=jfs::length(t);unsigned i=0;while(x[i]&&l+1<sizeof t){t[l++]=x[i++];}t[l]=0;};
 cat(mid);cat(what);cat(" (CALL ");cat(num);cat(") AND WAS REFUSED");
 jfs::copy(perm_last,t,jfs::length(t)+1);
 if(perm_refused<=8){log("PERMISSION: ");log(t);log("\n");}
}
void (*on_log)(uint64_t at,uint64_t length,const char* text)=nullptr;      // kernel/wbp.inc: what the Browser is about to open
void syscall_answer(uint64_t* r){
 const uint64_t n=r[14],a=r[9],b=r[10];
 if(!running){r[14]=~0ull;return;}
 if(perm_enforce&&!perm::allows(unsigned(cur-procs),n)&&!(n<1000&&perm::for_call(unsigned(n))!=perm::unknown&&(perm::for_call(unsigned(n))&~cur->extra_allowed)==0)){perm_note(unsigned(cur-procs),n);r[14]=~0ull;return;}   // 0.66.53: not on this program's list
 if(n==0){cur->exit_code=a;cur->terminated=true;user_resume(&cur->ctx,0);}                   // exit(code): the program is finished
 else if(n==2){user_resume(&cur->ctx,0);}                                          // return: this call is finished, the program stays loaded
 else if(n==1){                                                                // log(text,length)
  char text[200];uint64_t len=b>sizeof text-1?sizeof text-1:b;
  if(!from_user(text,a,len)){r[14]=~0ull;return;}
  text[len]=0;for(uint64_t i=0;i<len;++i)if(text[i]<32||text[i]>126)text[i]='?';
  say("[PROGRAM] ");say(text);say("\n");log("APP: ");log(text);log("\n");r[14]=0;
  if(on_log)on_log(a,b,text);
 }else if(n==88){                                                                // worker_start(entry,arg): run entry(arg) as a second thread, paused by the timer and given turns by the desktop
  if(cur->worker_active||!in_program(a,1)){r[14]=~0ull;return;}
  if(!cur->worker_stack_ready){
   const uint64_t top=cur->stack_top-(stack_pages+1)*4096;bool ok=true;
   for(uint64_t i=0;i<worker_stack_pages&&ok;++i){const uint64_t p=take_page();if(!p||!map_page(top-4096*(i+1),p,true,false))ok=false;}
   if(!ok){r[14]=~0ull;return;}
   flush_tlb();cur->worker_stack=top;cur->worker_stack_ready=true;
  }
  cur->worker_entry=a;cur->worker_arg=b;cur->has_saved=cur->asleep=false;cur->slice=worker_slice_ticks;cur->worker_active=true;next_bg=0;r[14]=0;
 }else if(n==89){r[14]=cur->worker_active?1:0;                                     // worker_state(): 1 while it is still running
 }else if(n==90){cur->worker_active=false;cur->has_saved=false;user_resume(&cur->ctx,0);   // worker_done(): the worker's function returned
 }else if(n==83){                                                                // docs_folder(buf,cap): the logged-in person's own DOCUMENTS folder (empty if none)
  const uint64_t cap=b;if(cap<8||cap>1024||!in_program(a,cap)){r[14]=~0ull;return;}
  char* d=reinterpret_cast<char*>(a);if(r[11]==1)user_studio_folder(d,unsigned(cap));else user_docs_folder(d,unsigned(cap));uint64_t k=0;while(d[k])++k;r[14]=k;
 }else if(cur->gui_call&&cur->gui_call(r)){                                               // drawing, clipboard...
  if(cur->nap){                                                                 // 0.108.0: nothing to do for this worker: it sleeps here until the desktop sets asleep to false
   cur->nap=false;
   if(cur->worker_active&&!cur->pending){cur->asleep=true;for(unsigned i=0;i<22;++i)cur->saved[i]=r[i];cur->has_saved=true;user_resume(&cur->ctx,6);}}
 }
 else r[14]=~0ull;                                                            // unknown call
}
// 0.115.0: a program that gave a wrong address is stopped once its call is over.
void syscall(uint64_t* r){
 Proc* me=cur;inside=me;syscall_answer(r);
 if(!me->misled)return;
 cur=me;say("A PROGRAM GAVE MOKI A WRONG ADDRESS AND WAS STOPPED. THE SYSTEM IS FINE.\n");cur->terminated=true;user_resume(&cur->ctx,0);
}
// A fault while a program was running (vector, error code, rip, flags): stop the program, keep the system.
[[noreturn]] void fault(const uint64_t* r){
 uint64_t cr2;asm volatile("mov %%cr2,%0":"=r"(cr2));
 fault_vector=r[15];fault_rip=r[17];fault_addr=cr2;
 log("APP: program stopped by the processor, vector=");hex(r[15]);log(" rip=");hex(r[17]);log(" cr2=");hex(cr2);log("\n");
 user_resume(&cur->ctx,1);
}
void say_number(uint64_t v){char d[24];int n=0;if(!v)d[n++]='0';while(v){d[n++]=char('0'+v%10);v/=10;}char o[24];int k=0;while(n)o[k++]=d[--n];o[k]=0;say(o);}

// Loads a program image (an ELF file in memory) and leaves it ready to be called. False (with a message) if it cannot.
void perm_load_once();   // 0.66.54: reads C:\\APPS\\PERMS.TXT the first time any program starts
bool load(const uint8_t* image,size_t size){
 perm_load_once();
 if(running||cur->resident){say("A PROGRAM IS ALREADY LOADED.\n");return false;}
 elf::Plan plan;cur->high_mail=false;cur->mail_addr=cur->base+mail_off;cur->lazy_from=cur->lazy_to=0;
 if(const char* e=elf::plan(image,size,cur->base+0x1000,cur->base+high_mail_off,16000,plan,true)){say(e);say("\n");return false;}
 if(plan.end>cur->base+mail_off){cur->high_mail=true;cur->mail_addr=cur->base+high_mail_off;}
 uint64_t cr3;asm volatile("mov %%cr3,%0":"=r"(cr3));root=kernel_root?kernel_root:cr3&ADDR;kernel_root=root;cur->misled=false;
 uint64_t cr4;asm volatile("mov %%cr4,%0":"=r"(cr4));
 if(cr4&(1ull<<12)){say("THIS COMPUTER USES 5-LEVEL MEMORY; PROGRAMS ARE NOT READY FOR THAT.\n");return false;}
 if(cr4&(1ull<<21)){cr4&=~(1ull<<21);asm volatile("mov %0,%%cr4"::"r"(cr4));log("APP: SMAP was on; turned off so the kernel can read program memory\n");}
 if(table_at(root)[cur->slot]&P){say("THE MEMORY FOR PROGRAMS IS ALREADY TAKEN.\n");return false;}
 nx=(efer()&(1ull<<11))!=0;cur->owned_n=0;
 if(!fresh_map(*cur)){say("NOT ENOUGH MEMORY TO START THE PROGRAM.\n");return false;}
 bool ok=true;
 for(unsigned s=0;s<plan.count&&ok;++s){
  const auto& g=plan.seg[s];
  const uint64_t first=g.vaddr&~0xfffull;uint64_t last=(g.vaddr+g.memsz+0xfff)&~0xfffull;
  if(g.write&&!cur->lazy_to&&g.memsz-g.filesz>lazy_least){cur->lazy_to=last;last=(g.vaddr+g.filesz+0xfff)&~0xfffull;cur->lazy_from=last;}
  for(uint64_t v=first;v<last&&ok;v+=4096){
   const uint64_t p=take_page();if(!p||!map_page(v,p,g.write,g.exec)){ok=false;break;}
   uint8_t* dst=reinterpret_cast<uint8_t*>(table_at(p));                                   // the page through the kernel's own mapping
   for(uint64_t i=0;i<4096;++i){const uint64_t at=v+i;if(at<g.vaddr||at>=g.vaddr+g.filesz)continue;dst[i]=image[g.offset+(at-g.vaddr)];}
  }
 }
 for(uint64_t i=0;i<stack_pages&&ok;++i){const uint64_t p=take_page();if(!p||!map_page(cur->stack_top-4096*(i+1),p,true,false))ok=false;}
 {const uint64_t p=ok?take_page():0;if(!p||!map_page(cur->mail_addr,p,true,false))ok=false;
  if(ok){                                                    // a program built for the old place (1 MB up) must still find its mail
   uint64_t top=0;for(unsigned s=0;s<plan.count;++s){const uint64_t e=plan.seg[s].vaddr+plan.seg[s].memsz;if(e>top)top=e;}
   if(top<=cur->base+old_mail_off&&!map_page(cur->base+old_mail_off,p,true,false))ok=false;
  }}
 if(!ok){say("NOT ENOUGH MEMORY TO START THE PROGRAM.\n");say("(PROGRAM PART ");say_number(cur->slot);say(": HAS ");say_number(cur->owned_n);say(" OF ");say_number(cur->owned_cap);say(" PAGES; THE KERNEL HAS ");say_number(pages.available);say(" FREE)\n");release();return false;}
 flush_tlb();
 cur->entry_point=plan.entry;cur->has_saved=false;cur->resident=true;cur->terminated=false;cur->exit_code=0;cur->pending=false;cur->evn=0;cur->cpu=cur->fine=0;
 return true;
}
void unload(){if(!cur->resident)return;smp::fetch(unsigned(cur-procs),false);cur->worker_active=false;cur->worker_stack_ready=false;cur->asleep=cur->nap=false;cur->has_saved=false;cur->pending=false;cur->evn=0;cur->lazy_from=cur->lazy_to=0;release();cur->resident=false;}
// ---- 0.66.27: pages for the Studio program, handed out and taken back while it runs --------------------------------------
constexpr uint64_t heap_reserve_pages=8192;                    // 32 MB always stay free for the rest of MOKI 64
bool heap_ok(){return cur==&procs[heap_slot]&&cur->resident;}
bool own_slot(uint32_t& idx){if(ofree_n){idx=ofree[--ofree_n];return true;}if(cur->owned_n>=cur->owned_cap)return false;idx=cur->owned_n++;cur->owned[idx]=0;return true;}
uint64_t* pte_of(uint64_t vaddr){
 uint64_t* t=table_at(root);
 for(int level=3;level>=1;--level){const unsigned i=unsigned(vaddr>>(12+9*level))&511;if(!(t[i]&P))return nullptr;t=table_at(t[i]&ADDR);}
 return &t[unsigned(vaddr>>12)&511];
}
// Maps one fresh zeroed page at `v`; returns its physical address (0 when there is none to give).
uint64_t heap_map(uint64_t v,uint32_t& idx,bool low=false){       // low: below 1 GiB, for the sound chip, which cannot reach everywhere
 if(!room_for(1,heap_reserve_pages))return 0;
 const uint64_t p=low?zeroed_page():program_page();if(!p)return 0;
 if(!map_page(v,p,true,false)){give_back(p);return 0;}
 if(!own_slot(idx)){if(uint64_t* e=pte_of(v))*e=0;asm volatile("invlpg (%0)"::"r"(v):"memory");give_back(p);return 0;}
 cur->owned[idx]=p;return p;
}
void heap_unmap(uint64_t v,uint32_t idx){
 if(uint64_t* e=pte_of(v))*e=0;
 asm volatile("invlpg (%0)"::"r"(v):"memory");
 if(cur->owned[idx])give_back(cur->owned[idx]);
 cur->owned[idx]=0;ofree[ofree_n++]=idx;
}
// One page (call 44). Returns its address in the program, or 0. phys (if given) gets the physical address.
// How much sound still fits.
uint64_t heap_room(){
 const uint64_t mine=uint64_t(heap_pages)-heap_next+heap_nfree,low=pages.available>heap_reserve_pages?pages.available-heap_reserve_pages:0,all=high_pages.available+low;
 return (mine<all?mine:all)*4096;
}
uint64_t heap_page(uint64_t* phys=nullptr){
 if(!heap_ok())return 0;
 unsigned v;bool reuse=heap_nfree!=0;
 if(reuse)v=heap_freev[heap_nfree-1];else{if(heap_next>=heap_pages)return 0;v=heap_next;}
 uint32_t idx=0;const uint64_t p=heap_map(cur->base+heap_off+uint64_t(v)*4096,idx,phys!=nullptr);if(!p)return 0;
 if(reuse)--heap_nfree;else ++heap_next;
 heap_idx[v]=idx;heap_used[v]=1;if(phys)*phys=p;
 return cur->base+heap_off+uint64_t(v)*4096;
}
bool heap_free_page(uint64_t vaddr){
 if(!heap_ok()||vaddr<cur->base+heap_off||(vaddr&4095))return false;
 const uint64_t v=(vaddr-cur->base-heap_off)/4096;if(v>=heap_next||!heap_used[v])return false;
 heap_unmap(vaddr,heap_idx[v]);heap_used[v]=0;heap_freev[heap_nfree++]=uint32_t(v);return true;
}
// A run of `n` pages one after the other in the program's memory (call 46), for a whole WAV file. Freed with run_free (47).
uint64_t run_alloc(uint64_t bytes){
 if(!heap_ok()||run_n>=max_runs)return 0;
 const uint64_t n=(bytes+4095)/4096;if(!n||n>run_pages)return 0;
 if(!room_for(n,heap_reserve_pages))return 0;
 uint64_t top=0;for(unsigned i=0;i<run_n;++i){const uint64_t e=runs_[i].first+runs_[i].pages;if(e>top)top=e;}
 if(top+n>run_pages)return 0;
 const uint64_t base=cur->base+run_off;
 for(uint64_t k=0;k<n;++k){
  uint32_t idx=0;
  if(!heap_map(base+(top+k)*4096,idx)){for(uint64_t j=0;j<k;++j)heap_unmap(base+(top+j)*4096,run_idx[top+j]);return 0;}
  run_idx[top+k]=idx;
 }
 runs_[run_n++]={top,uint32_t(n)};
 return base+top*4096;
}
bool run_free(uint64_t vaddr){
 if(!heap_ok())return false;
 const uint64_t base=cur->base+run_off;if(vaddr<base||(vaddr&4095))return false;
 const uint64_t first=(vaddr-base)/4096;
 for(unsigned i=0;i<run_n;++i)if(runs_[i].first==first){
  for(uint64_t k=0;k<runs_[i].pages;++k)heap_unmap(base+(first+k)*4096,run_idx[first+k]);
  runs_[i]=runs_[--run_n];return true;
 }
 return false;
}
// The timer tick found a program running past its deadline: stop it the same way a fault does.
[[noreturn]] void timeout(const uint64_t* r){
 fault_vector=0x20;fault_rip=r[17];fault_addr=0;
 log("APP: program stopped by the timer, rip=");hex(r[17]);log("\n");
 user_resume(&cur->ctx,1);
}
// 0.65.3: the timer's slice for the background program ran out: keep its registers and go back to the kernel.
[[noreturn]] void preempt(const uint64_t* r){
 for(unsigned i=0;i<22;++i)cur->saved[i]=r[i];
 cur->has_saved=true;user_resume(&cur->ctx,2);
}
// 0.73.0: the math unit (x87 and SSE). Every call starts with it clean; a paused program gets its own registers back.
alignas(16) uint8_t clean_fx[512];
void fpu_start(){
 calc::fpu_init_kernel();
 uint64_t cr4;asm volatile("mov %%cr4,%0":"=r"(cr4));cr4|=(1ull<<9)|(1ull<<10);asm volatile("mov %0,%%cr4"::"r"(cr4));   // programs may use SSE
 asm volatile("fxsave64 %0":"=m"(clean_fx));
 for(unsigned i=32;i<512;++i)clean_fx[i]=0;
 clean_fx[24]=0x80;clean_fx[25]=0x1f;clean_fx[26]=clean_fx[27]=0;
}
void fpu_load(const uint8_t* x){asm volatile("fxrstor64 (%0)"::"r"(x):"memory");}
void fpu_store(uint8_t* x){asm volatile("fxsave64 (%0)"::"r"(x):"memory");}
// 0.72.0: a call that ran past its slice: keep its registers; the desktop loop carries on with it (pend_run).
[[noreturn]] void pause_call(const uint64_t* r){
 for(unsigned i=0;i<22;++i)cur->psaved[i]=r[i];
 user_resume(&cur->ctx,3);
}
// What is left to do when a program stops running for whatever reason. True while the program is still there.
bool after_run(uint64_t result){
 running=false;can_pause=false;cur->cpu+=timer_ticks-ran_from;fine_done();
 if(result==3){fpu_store(cur->pfx);if(!cur->pending){cur->psince=timer_ticks;if(paused_hook)paused_hook(unsigned(cur-procs));}cur->pending=true;return true;}
 cur->pending=false;
 if(result!=0){
  if(fault_vector==0x20)say("A PROGRAM DID NOT ANSWER WITHIN 3 SECONDS AND WAS STOPPED. THE SYSTEM IS FINE.\n");
  else{say("A PROGRAM CRASHED AND WAS STOPPED. THE SYSTEM IS FINE. (PROCESSOR EXCEPTION ");say_number(fault_vector);say(", ADDRESS ");say_number(fault_addr);say(", AT ");say_number(fault_rip);say(")\n");}
  unload();return false;
 }
 if(cur->terminated){unload();return false;}
 return true;
}
bool busy(){return cur->resident&&cur->pending;}
// Carries on with a paused call for `ticks` ticks.
bool pend_step(uint64_t ticks){
 cur->background=false;cur->terminated=false;can_pause=true;ran_from=timer_ticks;fine_from=perf::ticks();pause_at=timer_ticks+ticks;deadline=timer_ticks+cur->budget;running=true;
 fpu_load(cur->pfx);enter_map();
 return after_run(user_continue(&cur->ctx,cur->psaved));
}
void queue_event(uint64_t type,uint64_t a,uint64_t b,uint64_t c,uint64_t d){
 Proc& p=*cur;
 if(type==11||type==4)return;                                       // ticks and hovers do not keep
 if(p.evn&&p.evq[p.evn-1].type==type&&type==6){p.evq[p.evn-1]={type,a,b,c,d};return;}   // only the last place of a drag matters
 if(p.evn<32)p.evq[p.evn++]={type,a,b,c,d};
}
// Calls the loaded program once. It sees `type` and four numbers in its mail page and may leave an answer in mail()->ret.
// False if the program is gone afterwards (it finished, or the processor stopped it).
bool call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0,uint64_t d=0){
 if(!cur->resident||running)return false;
 if(cur->pending){
  if(drawing()){if(waiting_paint)waiting_paint();}                  // still busy with the last call: it cannot paint now
  else queue_event(type,a,b,c,d);                                   // never hurried and never stopped for this: whoever needs an answer at once checks busy() first
  return true;
 }
 if(smp::core_of(unsigned(cur-procs))>=0){smp::fetch(unsigned(cur-procs),true);if(!cur->resident)return false;}   // its worker is on another core: the two never run at once
 Mail* m=mail();m->type=type;m->a=a;m->b=b;m->c=c;m->d=d;m->ret=0;
 cur->background=false;cur->terminated=false;fpu_load(clean_fx);deadline=timer_ticks+cur->budget;
 can_pause=!whole&&!drawing()&&finished_hook;pause_at=timer_ticks+first_slice;ran_from=timer_ticks;fine_from=perf::ticks();running=true;enter_map();
 return after_run(user_enter(cur->entry_point,cur->stack_top,0,&cur->ctx));
}
// A paused call is over: what waited for the program is handed over, and its window is told.
void deliver(unsigned i,bool alive){
 while(alive&&!cur->pending&&cur->evn){
  const Proc::Ev e=cur->evq[0];for(unsigned k=1;k<cur->evn;++k)cur->evq[k-1]=cur->evq[k];--cur->evn;
  alive=call(e.type,e.a,e.b,e.c,e.d);
 }
 if((!alive||!cur->pending)&&finished_hook)finished_hook(i);
}
// The same, when it ended on another core (result 0: it answered or finished, 1: it crashed).
void pend_done(unsigned i,uint64_t result){select(i);ran_from=timer_ticks;fine_from=perf::ticks();deliver(i,after_run(result));}
// One slice for a program with a paused call. When the call is done, what waited for it is handed over.
void pend_run(unsigned i){
 if(running||!procs[i].pending)return;
 select(i);const bool alive=pend_step(pend_slice);
 if(!alive||!cur->pending)deliver(i,alive);
}
// Runs one background program (part i) for one short slice. False if it is gone afterwards.
// 0.66.40: any part can be the one; the timer pauses it after a slice and the next slice carries on where it stopped.
bool bg_slice(unsigned i=2){
 if(!procs[i].resident||running)return false;
 select(i);cur->background=true;
 const bool worker=cur->worker_active;
 slice_end=timer_ticks+(worker?cur->slice:slice_ticks);cur->terminated=false;ran_from=timer_ticks;fine_from=perf::ticks();running=true;
 fpu_load(cur->has_saved?cur->wfx:clean_fx);enter_map();
 const uint64_t result=cur->has_saved?user_continue(&cur->ctx,cur->saved):worker?user_enter(cur->worker_entry,cur->worker_stack,cur->worker_arg,&cur->ctx):user_enter(cur->entry_point,cur->stack_top,0,&cur->ctx);
 running=false;cur->cpu+=timer_ticks-ran_from;fine_done();
 if(worker)cur->background=false;
 if(result==2||result==6){fpu_store(cur->wfx);return true;}                                // paused by the timer; it carries on next slice
 if(result!=0){say("A BACKGROUND PROGRAM CRASHED AND WAS STOPPED. THE SYSTEM IS FINE.\n");unload();return false;}
 if(cur->terminated){unload();return false;}
 cur->has_saved=false;return true;
}
// 0.66.41: who gets the next slice: the background test programs, and any program whose worker is running. Taking turns.
bool bg_wants(unsigned i){return procs[i].resident&&(procs[i].pending||(procs[i].worker_active&&!procs[i].asleep)||i==bg_slots[0]||i==bg_slots[1]);}
int bg_next(){for(unsigned k=1;k<=parts_n;++k){const unsigned j=(bg_turn+k)%parts_n;if(bg_wants(j)){bg_turn=j;return int(j);}}return -1;}
bool any_bg(){for(unsigned j=0;j<parts_n;++j)if(bg_wants(j))return true;return false;}
// Called by the desktop loop: gives a background program a slice, at most every second tick (so at most half the time), taking turns.
void background_tick(){
 if(!running&&smp::ready()){smp::tick();return;}                   // 0.73.0: the other cores do this work
 if(running||timer_ticks<next_bg)return;
 const int i=bg_next();if(i<0)return;
 if(procs[i].pending){pend_run(unsigned(i));next_bg=timer_ticks+1;return;}      // its worker waits meanwhile: programs count on not being interrupted by it
 bg_slice(unsigned(i));next_bg=timer_ticks+(procs[i].asleep?0:procs[i].worker_active?procs[i].slice+1:2);
}
// The desktop was busy this round. If the background programs have been kept waiting half a second, give one a slice anyway.
void background_starved(){if(smp::ready()){if(!running)smp::tick();return;}if(any_bg()&&!running&&timer_ticks>next_bg+50){const int i=bg_next();if(i>=0){if(procs[i].pending)pend_run(unsigned(i));else bg_slice(unsigned(i));}next_bg=timer_ticks+2;}}
// Runs a program image once with one number as its argument (the APP command's test programs).
// word: something for the program to read at 0x800 of its mail page (JS: the file to run). seconds: how long it may take.
void run(const uint8_t* image,size_t size,uint64_t arg,const char* word=nullptr,unsigned seconds=3){
 select(0);
 if(!load(image,size))return;
 if(word){cur->extra_allowed=perm::Files;char* m=reinterpret_cast<char*>(cur->mail_addr)+0x800;unsigned i=0;for(;word[i]&&i<511;++i)m[i]=word[i];m[i]=0;}
 cur->exit_code=0;deadline=timer_ticks+seconds*100;running=true;enter_map();
 const uint64_t result=user_enter(cur->entry_point,cur->stack_top,arg,&cur->ctx);
 running=false;
 const bool misled=cur->misled;cur->extra_allowed=0;unload();
 if(misled)return;                                            // said already
 if(result==0){say("PROGRAM FINISHED. IT RETURNED ");say_number(cur->exit_code);say(".\n");}
 else if(fault_vector==0x20){say("THE PROGRAM RAN FOR OVER ");say_number(seconds);say(" SECONDS AND THE TIMER STOPPED IT. THE SYSTEM IS FINE.\n");}
 else{say("THE PROGRAM CRASHED AND WAS STOPPED. THE SYSTEM IS FINE. (PROCESSOR EXCEPTION ");say_number(fault_vector);say(" AT ");
  char h[20];int k=0;for(int i=60;i>=0;i-=4)h[k++]="0123456789ABCDEF"[(fault_rip>>i)&15];h[k]=0;say(h);say(")\n");}
}
// 0.65.0: programs live in folders on drive C: (C:\\APPS\\CALC.APP). Reads one into a shared buffer; null if the file is not there.
// 0.83.0: the programs that belong to MOKI are only taken from C:\\APPS and C:\\GAMES when they end with this mark. Copies from before 0.72 do not
// have it: they were made for another kernel, so the built-in program runs, and the old file stays for the old version of MOKI (the previous
// version in the boot menu needs it). own=false: any program will do (JS).
constexpr char image_mark[]="MOKI64 PROGRAM 2";constexpr size_t image_mark_n=sizeof image_mark-1;
const uint8_t* file_image(const char* path,size_t& size,bool own=true){
 static uint8_t image[4<<20];
 if(!filesystem.mounted)return nullptr;
 const int id=filesystem.resolve(path);if(id<0||filesystem.entries()[id].kind!=1)return nullptr;
 const uint64_t n=filesystem.entries()[id].size;if(n==0||n>sizeof image)return nullptr;
 for(uint64_t at=0;at<n;){const unsigned c=unsigned(n-at<4096?n-at:4096);if(!filesystem.read_at(unsigned(id),at,image+at,c))return nullptr;at+=c;}
 if(own){
  bool marked=n>image_mark_n;for(size_t i=0;i<image_mark_n&&marked;++i)if(image[n-image_mark_n+i]!=uint8_t(image_mark[i]))marked=false;
  if(!marked){log("APP: older copy left alone, using the built-in program: ");log(path);log("\n");return nullptr;}
 }
 size=size_t(n);return image;
}
// 0.66.54: C:\\APPS\\PERMS.TXT (see include/permissions.hpp). Missing or empty means the built-in list. Returns the number of lines that took effect.
bool perm_loaded=false,perm_old=false;                                  // perm_old: the file is there, but an older MOKI wrote it
unsigned perm_load(){
 static char text[4096];unsigned n=0;
 perm::forget_file();
 if(filesystem.mounted){const int id=filesystem.resolve("C:\\APPS\\PERMS.TXT");
  if(id>=0&&filesystem.entries()[id].kind==1){const uint64_t sz=filesystem.entries()[id].size;
   if(sz>0&&sz<=sizeof text&&filesystem.read_at(unsigned(id),0,text,unsigned(sz)))n=unsigned(sz);}}
 if(n&&!perm::current(text,n)){log("APP: C:\\APPS\\PERMS.TXT is from an older MOKI: left alone, using the built-in lists\n");perm_old=true;n=0;}else perm_old=false;
 perm::parse(text,n);perm_loaded=true;return perm::file_programs;
}
void perm_load_once(){if(!perm_loaded)perm_load();}
// Writes the built-in list as C:\\APPS\\PERMS.TXT (only when asked, or when there is none yet).
bool perm_write_default(bool only_if_missing){
 if(!filesystem.mounted)return false;
 if(only_if_missing){const int id=filesystem.resolve("C:\\APPS\\PERMS.TXT");if(id>=0)return true;}
 static char out[2048];const unsigned l=perm::render(out,sizeof out);
 if(!filesystem.make_dirs("C:\\APPS")||!filesystem.store_text("C:\\APPS\\PERMS.TXT",out,l))return false;
 say("WROTE C:\\APPS\\PERMS.TXT\n");return true;
}
// Writes one built-in program out to a folder on C: (creating the folder).
bool install_one(const char* folder,const char* path,const uint8_t* from,const uint8_t* to){
 if(!filesystem.mounted){say("DRIVE C IS NOT MOUNTED.\n");return false;}
 {const int old=filesystem.resolve(path);                                                                          // an older MOKI's copy stays: the previous version in the boot menu runs it
  if(old>=0&&filesystem.entries()[old].kind==1&&filesystem.entries()[old].size>=image_mark_n){
   uint8_t end[image_mark_n];bool marked=filesystem.read_at(unsigned(old),filesystem.entries()[old].size-image_mark_n,end,unsigned(image_mark_n));
   for(size_t i=0;i<image_mark_n&&marked;++i)if(end[i]!=uint8_t(image_mark[i]))marked=false;
   if(!marked){say("LEFT ALONE: ");say(path);say(" (THE PREVIOUS VERSION OF MOKI USES IT; THIS ONE HAS ITS OWN COPY INSIDE)\n");return true;}}}
 const size_t n=size_t(to-from),all=n+image_mark_n;size_t at=0;
 const bool ok=filesystem.make_dirs(folder)&&filesystem.store_stream(path,all,[&](uint8_t* out,unsigned k){          // the program, and the mark after it
  for(unsigned i=0;i<k;++i,++at)out[i]=at<n?from[at]:uint8_t(image_mark[at-n]);
  return true;});
 if(!ok){say(filesystem.error);say("\n");return false;}
 say("WROTE ");say(path);say("\n");return true;
}
}  // namespace userland

const char* tasks_name(unsigned i){return i==2?"TEST1":i==12?"TEST2":perm::slot_names[i];}
// 0.72.0: TASKS lists the programs that are loaded and what they are doing; TASKS STOP NAME ends one.
bool tasks_command(int argc,char** a){
 auto name=[](unsigned i){return tasks_name(i);};
 if(argc==3&&jfs::same(a[1],"STOP")){
  for(unsigned i=0;i<userland::parts_n;++i)if(userland::procs[i].resident&&jfs::same(a[2],name(i))){
   if(i==13){say("THAT IS THE CONSOLE YOU ARE TYPING IN.\n");return true;}
   userland::select(i);userland::unload();if(userland::finished_hook)userland::finished_hook(i);say(name(i));say(" WAS STOPPED. ANYTHING NOT SAVED IN IT IS GONE.\n");return true;}
  say("NO PROGRAM CALLED ");say(a[2]);say(" IS LOADED.\n");return true;}
 if(argc!=1){say("USE TASKS, OR TASKS STOP NAME.\n");return true;}
 say("PROGRAM       DOING        PROCESSOR TIME (SECONDS)\n");unsigned n=0;
 for(unsigned i=0;i<userland::parts_n;++i){const auto& p=userland::procs[i];if(!p.resident)continue;++n;
  const char* w=p.pending?"WORKING":p.worker_active||p.background?"BACKGROUND":"WAITING";
  say(name(i));for(size_t k=jfs::length(name(i));k<14;++k)say(" ");say(w);for(size_t k=jfs::length(w);k<13;++k)say(" ");
  const uint64_t used=p.cpu+smp::so_far(i);userland::say_number(used/100);say(".");const char h[3]={char('0'+used/10%10),char('0'+used%10),0};say(h);if(const int k=smp::core_of(i);k>=0){say("   ON CORE ");userland::say_number(unsigned(k)+2);}say("\n");}
 if(!n)say("NO PROGRAMS ARE LOADED.\n");
 return true;
}
// JS FILE.JS (0.81.0): runs a JavaScript file with C:\\APPS\\QJS.APP.
namespace gui{bool progfs_syscall(uint64_t*);}
bool js_command(int argc,char** a){
 if(argc!=2){say("USE JS FILE.JS (RUNS A JAVASCRIPT FILE).\n");return true;}
 if(!filesystem.mounted){say("DRIVE C IS NOT MOUNTED.\n");return true;}
 const int id=filesystem.resolve(a[1]);if(id<0||filesystem.entries()[id].kind!=1){say("THERE IS NO FILE ");say(a[1]);say(".\n");return true;}
 static char path[512];if(!filesystem.path(unsigned(id),path,sizeof path)){say("CANNOT WORK OUT THAT FILE'S PATH.\n");return true;}
 size_t size=0;const uint8_t* image=userland::file_image("C:\\APPS\\QJS.APP",size,false);
 if(!image){say("THAT NEEDS C:\\APPS\\QJS.APP..\n");return true;}
 auto& p=userland::procs[0];const auto before=p.gui_call;p.gui_call=gui::progfs_syscall;           // it may use files, but not draw
 userland::run(image,size,3,path,30);p.gui_call=before;return true;
}
// APP TEST [0-4]   OR   APP BG START: run the built-in test program. APP C:\PATH\FILE.APP [number]: run a program file from drive C:.
bool app_command(int argc,char** a){
 if(argc<2||argc>4){say("USE: APP INSTALL   OR   APP CALC   OR   APP SOLITAIRE   OR   APP HEARTS   OR   APP BLACKJACK   OR   APP BOWLING   OR   APP FLIGHT   OR   APP TEST [0-8]   OR   APP C:\\FOLDER\\NAME.APP [NUMBER]\n");return true;}
 uint64_t arg=0;if(argc==3){const char* s=a[2];while(*s>='0'&&*s<='9'){arg=arg*10+uint64_t(*s-'0');++s;}}
 if(jfs::same(a[1],"CALC")){gui::calc_launch_program();return true;}
 if(jfs::same(a[1],"INSTALL")){
  userland::install_one("C:\\APPS","C:\\APPS\\CALC.APP",app_calc_start,app_calc_end);
  userland::install_one("C:\\GAMES","C:\\GAMES\\SOLITAIRE.APP",app_game_start,app_game_end);
  userland::install_one("C:\\GAMES","C:\\GAMES\\HEARTS.APP",app_hearts_start,app_hearts_end);
  userland::install_one("C:\\GAMES","C:\\GAMES\\BLACKJACK.APP",app_blackjack_start,app_blackjack_end);
  userland::install_one("C:\\GAMES","C:\\GAMES\\BOWLING.APP",app_bowling_start,app_bowling_end);
  userland::install_one("C:\\APPS","C:\\APPS\\FLIGHT.APP",app_flight_start,app_flight_end);
  userland::install_one("C:\\APPS","C:\\APPS\\EDIT.APP",app_edit_start,app_edit_end);
  userland::install_one("C:\\APPS","C:\\APPS\\WORDSMITH.APP",app_ws_start,app_ws_end);
  userland::install_one("C:\\APPS","C:\\APPS\\BOOKKEEPER.APP",app_bk_start,app_bk_end);
  userland::install_one("C:\\APPS","C:\\APPS\\PLAYER.APP",app_player_start,app_player_end);
  userland::install_one("C:\\APPS","C:\\APPS\\STUDIO.APP",app_studio_start,app_studio_end);
  userland::install_one("C:\\APPS","C:\\APPS\\BROWSER.APP",app_browser_start,app_browser_end);
  userland::install_one("C:\\APPS","C:\\APPS\\FILES.APP",app_files_start,app_files_end);
  userland::install_one("C:\\APPS","C:\\APPS\\NETWORK.APP",app_lan_start,app_lan_end);
  userland::install_one("C:\\APPS","C:\\APPS\\SETTINGS.APP",app_settings_start,app_settings_end);
  userland::install_one("C:\\APPS","C:\\APPS\\CONSOLE.APP",app_console_start,app_console_end);
  userland::install_one("C:\\APPS","C:\\APPS\\SAVER.APP",app_saver_start,app_saver_end);userland::perm_write_default(true);return true;}
 if(jfs::same(a[1],"PERMISSIONS")){   // 0.66.53: APP PERMISSIONS shows what was refused; APP PERMISSIONS OFF or ON switches the checking
  if(argc==3&&jfs::same(a[2],"RESET")){if(userland::perm_write_default(false))userland::perm_load();else say("COULD NOT WRITE THE FILE.\n");}
  else if(argc==3&&jfs::same(a[2],"RELOAD"))userland::perm_load();
  else if(argc==3&&jfs::same(a[2],"OFF"))userland::perm_enforce=false;
  else if(argc==3&&jfs::same(a[2],"ON"))userland::perm_enforce=true;
  say("PERMISSIONS ARE ");say(userland::perm_enforce?"ON":"OFF");say(". CALLS REFUSED SINCE START: ");char n[16];int k=0;unsigned v=userland::perm_refused;char t[16];do{t[k++]=char('0'+v%10);v/=10;}while(v);for(int i=0;i<k;++i)n[i]=t[k-1-i];n[k]=0;say(n);say("\n");
  if(userland::perm_last[0]){say("LAST: ");say(userland::perm_last);say("\n");}
  userland::perm_load_once();
  if(perm::file_programs){say("THE LISTS COME FROM C:\\APPS\\PERMS.TXT FOR ");char c[8];unsigned x=perm::file_programs;int m=0;char u[8];do{u[m++]=char('0'+x%10);x/=10;}while(x);for(int i=0;i<m;++i)c[i]=u[m-1-i];c[m]=0;say(c);say(" PROGRAMS.\n");}
  else if(userland::perm_old)say("C:\\APPS\\PERMS.TXT IS FROM AN OLDER MOKI, SO THE BUILT-IN LISTS ARE IN USE. (APP PERMISSIONS RESET WRITES A NEW FILE.)\n");
  else say("NO C:\\APPS\\PERMS.TXT: THE BUILT-IN LISTS ARE IN USE. (APP PERMISSIONS RESET WRITES THE FILE.)\n");
  if(perm::file_bad){say("LINES NOT UNDERSTOOD (LEFT OUT): ");char c[8];unsigned x=perm::file_bad;int m=0;char u[8];do{u[m++]=char('0'+x%10);x/=10;}while(x);for(int i=0;i<m;++i)c[i]=u[m-1-i];c[m]=0;say(c);say(". FIRST: ");say(perm::file_first_bad);say("\n");}
  say("TYPE APP PERMISSIONS OFF IF A PROGRAM MISBEHAVES, AND TELL CLAUDE WHAT THE LAST LINE SAID.\n");return true;}
 if(jfs::same(a[1],"SOLITAIRE")){gui::solitaire_launch();return true;}
 if(jfs::same(a[1],"HEARTS")){gui::hearts_launch();return true;}
 if(jfs::same(a[1],"BLACKJACK")){gui::blackjack_launch();return true;}
 if(jfs::same(a[1],"BOWLING")){gui::bowling_launch();return true;}
 if(jfs::same(a[1],"FLIGHT")){gui::flight_launch();return true;}
 if(jfs::same(a[1],"EDIT")){gui::edit_launch(nullptr);return true;}
 if(jfs::same(a[1],"WORDSMITH")){gui::ws_launch(argc==3?a[2]:nullptr);return true;}   // 0.66.14: the Wordsmith program, beside the built-in one
 if(jfs::same(a[1],"SETTINGS")){gui::cp_launch(-1);return true;}   // 0.66.31: Settings (the Control Panel)
 if(jfs::same(a[1],"NETWORK")){gui::lan_launch();return true;}   // 0.66.30: My Network
 if(jfs::same(a[1],"BROWSER")){gui::web_launch();return true;}   // 0.66.28: the Browser (the program, else the built-in one)
 if(jfs::same(a[1],"STUDIO")){gui::studio_launch();return true;}   // 0.66.27: Moki Studio (the program, else the built-in one)
 if(jfs::same(a[1],"PLAYER")){gui::player_launch();return true;}   // 0.66.26: the Player program (or the built-in one)
 if(jfs::same(a[1],"BOOKKEEPER")){gui::bkp_launch(argc==3?a[2]:nullptr);return true;}   // 0.66.19: the Bookkeeper program, beside the built-in one
 if(jfs::same(a[1],"BG")){                                           // 0.65.3: a program that keeps working in the background; 0.66.40: two at once (APP BG START 2, STOP 2, STATUS 2)
  const char* w=argc>=3?a[2]:"";const bool second=argc==4&&a[3][0]=='2';const unsigned part=second?12u:2u;
  if(jfs::same(w,"START")){userland::select(part);userland::unload();userland::procs[part].background=true;
   const uint8_t* s=second?app_bg2_start:app_bg_start;const uint8_t* e=second?app_bg2_end:app_bg_end;
   if(userland::load(s,size_t(e-s))){userland::procs[part].background=true;userland::next_bg=0;say(second?"SECOND BACKGROUND PROGRAM STARTED. APP BG STATUS 2 SHOWS HOW FAR IT HAS GOT.\n":"BACKGROUND PROGRAM STARTED. APP BG STATUS SHOWS HOW FAR IT HAS GOT.\n");}}
  else if(jfs::same(w,"STOP")){userland::select(part);if(userland::procs[part].resident){userland::unload();say("BACKGROUND PROGRAM STOPPED.\n");}else say("THAT BACKGROUND PROGRAM IS NOT RUNNING.\n");}
  else if(jfs::same(w,"STATUS")){userland::select(part);
   if(!userland::procs[part].resident){say("THAT BACKGROUND PROGRAM IS NOT RUNNING.\n");return true;}
   say("NUMBERS CHECKED ");userland::say_number(userland::mail()->a);say("\nPRIMES FOUND ");userland::say_number(userland::mail()->b);
   say("\nTIMER TICKS ");userland::say_number(timer_ticks);say("\n");if(userland::mail()->c==99)say("IT DID WHAT IT SHOULD NOT BE ABLE TO DO.\n");}
  else if(jfs::same(w,"PEEK")||jfs::same(w,"POKE")){userland::select(part);if(userland::procs[part].resident)userland::mail()->c=jfs::same(w,"PEEK")?1:2;else say("THAT BACKGROUND PROGRAM IS NOT RUNNING.\n");}
  else say("USE: APP BG START [2]   OR   APP BG STATUS [2]   OR   APP BG STOP [2]\n");
  return true;}
 if(jfs::same(a[1],"TEST")){userland::run(app_test_start,size_t(app_test_end-app_test_start),arg,arg==8?"8":nullptr);return true;}
 if(!filesystem.mounted){say("DRIVE C IS NOT MOUNTED.\n");return true;}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="CALC.APP";size_t t=8;           // CALC.APP opens the Calculator window
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::calc_launch_program();return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="SOLITAIRE.APP";size_t t=13;      // SOLITAIRE.APP opens the game window
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::solitaire_launch();return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="EDIT.APP";size_t t=8;               // EDIT.APP opens the editor
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::edit_launch(argc==3?a[2]:nullptr);return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="BOOKKEEPER.APP";size_t t=14;        // BOOKKEEPER.APP opens the Bookkeeper program
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::bkp_launch(argc==3?a[2]:nullptr);return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="PLAYER.APP";size_t t=10;           // PLAYER.APP opens the Player
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::player_launch();return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="STUDIO.APP";size_t t=10;           // STUDIO.APP opens Moki Studio
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::studio_launch();return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="BROWSER.APP";size_t t=11;           // BROWSER.APP opens the Browser
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::web_launch();return true;}}}
 {const char* nm=a[1];size_t n=0;while(nm[n])++n;const char* tail="WORDSMITH.APP";size_t t=13;        // WORDSMITH.APP opens the Wordsmith program
  if(n>=t&&(n==t||nm[n-t-1]=='\\'||nm[n-t-1]==':')){bool same=true;for(size_t i=0;i<t;++i)if(jfs::fold(nm[n-t+i])!=tail[i])same=false;
   if(same&&filesystem.resolve(nm)>=0){gui::ws_launch(argc==3?a[2]:nullptr);return true;}}}
 if(a[1][0]&&a[1][1]==':'&&jfs::fold(a[1][0])!='C'){                       // 0.93.0: from the thumb drive, a disc or the Dell: only programs made with the toolkit
  if(!gui::my_open_console(a[1]))say("PROGRAMS WITH A WINDOW NEED THE DESKTOP.\n");return true;}
 const int id=filesystem.resolve(a[1]);if(id<0||filesystem.entries()[id].kind!=1){say("NO SUCH PROGRAM FILE.\n");return true;}
 static uint8_t image[1<<20];const uint64_t size=filesystem.entries()[id].size;
 if(size>sizeof image){say("THE PROGRAM FILE IS TOO BIG.\n");return true;}
 for(uint64_t at=0;at<size;){const unsigned n=unsigned(size-at<4096?size-at:4096);if(!filesystem.read_at(unsigned(id),at,image+at,n)){say(filesystem.error);say("\n");return true;}at+=n;}
 if(size>=64&&elf::u64(image+24)>>39==17){                              // 0.93.0: made with the toolkit: it has a window
  static char full[512];if(!filesystem.path(unsigned(id),full,sizeof full)||!gui::my_open_console(full))say("PROGRAMS WITH A WINDOW NEED THE DESKTOP.\n");return true;}
 userland::run(image,size_t(size),arg);return true;
}
