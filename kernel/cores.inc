// MOKI 64 0.73.0: the other processor cores.
// The kernel itself still runs on the first core only. The others run PROGRAMS: a call that takes long, a program's worker
// or a background program is handed to an idle core, which runs it until it asks the kernel for something, crashes, or is
// called back. What it asked for is answered by the first core (smp::tick, from the desktop loop), and it carries on.
// So the kernel needs no locks, and the desktop never waits for a busy program.
extern "C" void ap_entry(limine_smp_info*);
extern "C" uint64_t kcall(void* ctx,void (*fn)(uint64_t*),uint64_t* arg);
extern "C" const uintptr_t ap_isr_table[36];
namespace smp{
enum State:uint32_t{Idle=0,Run=1,Done=2};
enum Why:uint64_t{Finished=0,Crashed=1,CalledBack=2,Asked=5,JobDone=6,Died=9};
constexpr unsigned max_cores=15,block=65536;constexpr uint8_t kick_vector=0x21;
struct alignas(64) Core{
 uint64_t stack_top=0;                                          // first: cores.S reads it
 volatile uint32_t state=Idle,sleeping=0,alive=0,stop=0;volatile uint64_t why=0;
 uint32_t lapic=0;int proc=-1;bool pend=false;uint64_t map=0;                       // 0.115.0: the program's own map of the memory
 void (*volatile job)(uint64_t)=nullptr;uint64_t job_arg=0;
 userland::Ctx ctx{};uint64_t frame[22]{};uint64_t vec=0,cr2=0,since=0,used=0;volatile uint64_t from=0,began=0,to=0;uint64_t fine=0;      // 0.101.0: fine: the same in the processor's own fast ticks (Task Manager). from: this core's clock when it was given its program; 0.108.1: began, to: ITS clock when it began and stopped
 alignas(16) uint8_t fx[512]{};
 Tss t{};uint64_t g[7]{};
};
Core cores[max_cores];unsigned count=0;bool on=true;unsigned turn=0,called_back=0,answered=0;
alignas(4096) uint8_t stacks[max_cores][block];                 // per core: 8 KB for the worst faults, 16 KB for interrupts, the rest is its own
Gate gates[256]{};
uint64_t cr0_=0,cr4_=0,efer_=0,cr3_=0,apic=0;bool x2=false;
uint64_t msr(uint32_t n){uint32_t lo,hi;asm volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(n));return (uint64_t(hi)<<32)|lo;}
void set_msr(uint32_t n,uint64_t v){asm volatile("wrmsr"::"c"(n),"a"(uint32_t(v)),"d"(uint32_t(v>>32)));}
void apic_w(uint32_t reg,uint32_t v){if(x2)set_msr(0x800+(reg>>4),v);else *reinterpret_cast<volatile uint32_t*>(apic+reg)=v;}
uint32_t apic_r(uint32_t reg){return *reinterpret_cast<volatile uint32_t*>(apic+reg);}
void send(uint32_t to,uint8_t vector){
 if(x2){asm volatile("mfence");set_msr(0x830,(uint64_t(to)<<32)|0x4000u|vector);return;}
 for(unsigned n=0;n<100000&&(apic_r(0x300)&0x1000);++n)asm volatile("pause");
 apic_w(0x310,to<<24);apic_w(0x300,0x4000u|vector);
}
void barrier(){asm volatile("mfence":::"memory");}
bool wait_state(Core& c,uint32_t want,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,s=perf::ticks();
 while(c.state!=want){if(perf::ticks()-s>per*ms)return false;asm volatile("pause");}
 barrier();return true;
}
void kick(Core& c){barrier();if(c.sleeping)send(c.lapic,kick_vector);}
void release(Core& c){c.since=timer_ticks;c.to=0;c.from=perf::ticks();c.stop=0;asm volatile("":::"memory");c.state=Run;kick(c);}

int core_of(unsigned proc){for(unsigned k=0;k<count;++k)if(cores[k].proc==int(proc))return int(k);return -1;}
uint64_t so_far(unsigned proc){const int k=core_of(proc);return k<0?0:timer_ticks-cores[k].since;}   // time not yet on the program's account
bool ready(){if(!on)return false;for(unsigned k=0;k<count;++k)if(cores[k].alive)return true;return false;}
// What the core has done since it was given its program. The time it then waits for the first core to answer is not counted.
// 0.108.1: never one core's clock minus another's: on Joe's laptop they do not go alike, and every little thing a program did looked like a second of work.
uint64_t fine_now(const Core& c){if(!c.from)return 0;const uint64_t f=c.to?uint64_t(c.began):uint64_t(c.from),t=c.to?uint64_t(c.to):perf::ticks();return t>f?t-f:0;}
uint64_t fine_so_far(unsigned proc){const int k=core_of(proc);return k<0?0:fine_now(cores[k]);}
uint64_t fine_total(const Core& c){return c.fine+(c.proc>=0?fine_now(c):0);}
void account(Core& c){const uint64_t d=timer_ticks-c.since;c.used+=d;if(c.proc>=0)userland::procs[c.proc].cpu+=d;c.since=timer_ticks;const uint64_t f=fine_now(c);c.fine+=f;if(c.proc>=0)userland::procs[c.proc].fine+=f;c.from=0;}
// The program's registers go back to where the kernel keeps them; the core is free again.
void put_back(Core& c){
 auto& p=userland::procs[c.proc];
 uint64_t* f=c.pend?p.psaved:p.saved;uint8_t* x=c.pend?p.pfx:p.wfx;
 for(unsigned i=0;i<22;++i)f[i]=c.frame[i];
 __builtin_memcpy(x,c.fx,512);if(!c.pend)p.has_saved=true;
 c.proc=-1;c.stop=0;c.state=Idle;
}
void dispatch(Core& c,unsigned i){
 auto& p=userland::procs[i];c.pend=p.pending;c.proc=int(i);c.job=nullptr;
 userland::fresh_map(p);c.map=p.map;
 if(p.pending||p.has_saved){
  const uint64_t* f=p.pending?p.psaved:p.saved;for(unsigned k=0;k<22;++k)c.frame[k]=f[k];
  __builtin_memcpy(c.fx,p.pending?p.pfx:p.wfx,512);
 }else{                                                         // a worker or a background program that has not started yet
  for(auto& v:c.frame)v=0;
  __builtin_memcpy(c.fx,userland::clean_fx,512);
  c.frame[9]=p.worker_active?p.worker_arg:0;c.frame[17]=p.worker_active?p.worker_entry:p.entry_point;
  c.frame[18]=0x33;c.frame[19]=0x202;c.frame[20]=p.worker_active?p.worker_stack:p.stack_top;c.frame[21]=0x2b;
 }
 release(c);
}
// A core has stopped running its program: find out why and do what is needed. The core is idle or running again afterwards.
void service(Core& c){
 account(c);
 if(c.proc<0){c.state=Idle;return;}
 const unsigned i=unsigned(c.proc);auto& p=userland::procs[i];
 if(c.why==Asked){                                              // it wants something from the kernel
  ++answered;userland::select(i);p.terminated=false;userland::running=true;
  asm volatile("cli");
  const uint64_t r=kcall(&p.ctx,&userland::syscall,c.frame);
  userland::running=false;asm volatile("sti");
  if(r==4){if(c.stop)put_back(c);else release(c);return;}
  if(r==6){put_back(c);return;}                                  // 0.108.0: it sleeps
  const bool pend=c.pend;c.proc=-1;c.stop=0;c.state=Idle;       // that call is finished
  if(pend)userland::pend_done(i,0);
  else if(p.terminated){userland::select(i);userland::unload();}
  else p.has_saved=false;
  return;
 }
 if(c.why==CalledBack){++called_back;put_back(c);return;}
 if(c.why==Crashed&&c.vec==14&&userland::lazy_fault(p,c.cr2)){if(c.stop)put_back(c);else release(c);return;}   // not a crash: it needed more of its memory
 if(c.why==Died)c.alive=0;
 userland::fault_vector=c.vec;userland::fault_rip=c.frame[17];userland::fault_addr=c.cr2;
 log("CORES: a program stopped by the processor, vector=");hex(c.vec);log(" rip=");hex(c.frame[17]);log(" cr2=");hex(c.cr2);log("\n");
 const bool pend=c.pend;c.proc=-1;c.stop=0;c.state=Idle;
 if(pend)userland::pend_done(i,1);
 else{say("A BACKGROUND PROGRAM CRASHED AND WAS STOPPED. THE SYSTEM IS FINE.\n");userland::select(i);userland::unload();}
}
// Gets a program back from its core now (keep: its registers are kept, so that it can go on later). Leaves userland::cur alone.
void fetch(unsigned i,bool keep){
 const int k=core_of(i);if(k<0)return;
 Core& c=cores[k];userland::Proc* was=userland::cur;
 c.stop=1;barrier();if(c.state==Run)send(c.lapic,kick_vector);
 if(!wait_state(c,Done,200)){                                   // should not happen: that core is lost, and the program with it
  log("CORES: a core did not give its program back\n");say("A PROCESSOR CORE DID NOT ANSWER AND IS NOT USED ANY MORE.\n");
  c.alive=0;c.proc=-1;userland::procs[i].has_saved=false;return;}
 if(keep)service(c);else{account(c);c.proc=-1;c.stop=0;c.state=Idle;}
 userland::cur=was;
}
// From the desktop loop (and the Console's): answers the programs that asked for something, and hands work to idle cores.
void tick(){
 const uint64_t per=(tsc_per_ms?tsc_per_ms:1000000),start=perf::ticks();uint64_t last=0;
 do{                                                            // a program that asks many small things gets them quickly
  for(unsigned k=0;k<count;++k)if(cores[k].state==Done){barrier();service(cores[k]);last=perf::ticks();}
 }while(last&&perf::ticks()-last<per/20&&perf::ticks()-start<per*2);
 bool waiting=false;
 for(unsigned n=0;n<userland::parts_n;++n){
  const unsigned i=(turn+n)%userland::parts_n;if(!userland::bg_wants(i)||core_of(i)>=0)continue;
  Core* idle=nullptr;for(unsigned k=0;k<count&&!idle;++k)if(cores[k].alive&&cores[k].state==Idle&&cores[k].proc<0)idle=&cores[k];
  if(!idle){waiting=true;break;}
  dispatch(*idle,i);turn=(i+1)%userland::parts_n;
 }
 if(waiting){                                                   // more programs than cores: the one that has run longest makes room
  Core* o=nullptr;for(unsigned k=0;k<count;++k){Core& c=cores[k];if(c.proc>=0&&c.state==Run&&timer_ticks-c.since>=3&&(!o||c.since<o->since))o=&c;}
  if(o)fetch(unsigned(o->proc),true);
 }
}
// ---- what the other cores do ------------------------------------------------------------------------------------------------
Core* mine(){uint64_t sp;asm volatile("mov %%rsp,%0":"=r"(sp));return &cores[(sp-reinterpret_cast<uintptr_t>(stacks))/block];}
[[noreturn]] void run_forever(Core& c){
 for(;;){
  if(c.state!=Run){
   for(unsigned n=0;n<3000&&c.state!=Run;++n)asm volatile("pause");
   if(c.state!=Run){c.sleeping=1;barrier();if(c.state!=Run)asm volatile("sti; hlt; cli");c.sleeping=0;}
   continue;
  }
  barrier();
  asm volatile("mov %0,%%cr3"::"r"(c.job?cr3_:c.map):"memory");  // the program's own map (0.115.0); also forgets old addresses: the kernel may have moved the program's memory
  c.began=perf::ticks();
  if(c.job){c.job(c.job_arg);c.why=JobDone;}
  else{
   asm volatile("fxrstor64 %0"::"m"(c.fx));
   const uint64_t r=user_continue(&c.ctx,c.frame);
   asm volatile("fxsave64 %0":"=m"(c.fx));
   c.why=r;
  }
  c.to=perf::ticks();barrier();c.state=Done;
 }
}
void set_gate(unsigned v,uintptr_t h,uint8_t ist,uint8_t attr){gates[v]={uint16_t(h),8,ist,attr,uint16_t(h>>16),uint32_t(h>>32),0};}
void start(){
 auto r=smp_req.response;
 if(!r||r->cpu_count<2||!r->cpus){log("CORES: only one\n");return;}
 const uint64_t base=msr(0x1b);x2=(base&0x400)!=0;
 if(!x2){apic=map_mmio(base&0xffffff000ull,0x1000);if(!apic){log("CORES: no way to reach them\n");return;}}
 asm volatile("mov %%cr0,%0":"=r"(cr0_));asm volatile("mov %%cr4,%0":"=r"(cr4_));asm volatile("mov %%cr3,%0":"=r"(cr3_));efer_=msr(0xC0000080u);
 for(unsigned v=0;v<256;++v)set_gate(v,ap_isr_table[v<34?v:35],(v==2||v==8||v==18)?1:0,0x8e);
 set_gate(0x80,ap_isr_table[34],0,0xee);
 for(uint64_t i=0;i<r->cpu_count&&count<max_cores;++i){
  auto info=r->cpus[i];if(info->lapic_id==r->bsp_lapic_id)continue;
  Core& c=cores[count];const uint64_t b=reinterpret_cast<uintptr_t>(stacks[count]);
  c.lapic=info->lapic_id;c.stack_top=b+block-64;c.t.ist[0]=b+8192;c.t.rsp[0]=b+24576;c.t.iomap=sizeof(Tss);
  const uint64_t a=reinterpret_cast<uintptr_t>(&c.t),lim=sizeof(Tss)-1;
  c.g[1]=gdt[1];c.g[2]=gdt[2];c.g[5]=gdt[5];c.g[6]=gdt[6];
  c.g[3]=(lim&65535)|((a&0xffffff)<<16)|(uint64_t(0x89)<<40)|((lim&0xf0000)<<32)|((a&0xff000000)<<32);c.g[4]=a>>32;
  ++count;info->extra_argument=reinterpret_cast<uintptr_t>(&c);barrier();
  __atomic_store_n(&info->goto_address,&ap_entry,__ATOMIC_SEQ_CST);
 }
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,s=perf::ticks();unsigned up=0;
 do{up=0;for(unsigned k=0;k<count;++k)up+=cores[k].alive;}while(up<count&&perf::ticks()-s<per*200);
 log("CORES: ");hex(up+1);log(" running\n");
}
// 0.83.1: starting the other cores is the one step that can restart the whole computer when something is wrong. So a note is left on drive C:
// just before it and taken away right after. If the note is still there at the next start, the cores are left alone and MOKI runs on the first one.
constexpr const char* try_note="C:\\SYSTEM\\CORES.TRY";
bool drop_note(){const bool was=filesystem.bypass;filesystem.bypass=true;const bool ok=filesystem.remove(try_note,false);filesystem.bypass=was;return ok;}
void start_carefully(){
 if(!filesystem.mounted){log("CORES: drive C is not mounted; only the first core is used\n");return;}
 if(filesystem.resolve(try_note)>=0){
  log("CORES: the last start did not get past this; only the first core is used\n");
  say("THE OTHER PROCESSOR CORES GAVE TROUBLE AT THE LAST START, SO ONLY THE FIRST IS USED. EVERYTHING WORKS, A LITTLE SLOWER. CORES RETRY TRIES THEM AGAIN.\n");return;}
 static const char text[]="MOKI was starting the other processor cores. If this file is still here, that went wrong. CORES RETRY removes it.\n";
 const bool was=filesystem.bypass;filesystem.bypass=true;const bool left=filesystem.make_dirs("C:\\SYSTEM")&&filesystem.store_text(try_note,text,sizeof text-1);filesystem.bypass=was;
 if(!left){log("CORES: no note could be left; only the first core is used\n");return;}
 start();
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,s=perf::ticks();while(perf::ticks()-s<per*100)asm volatile("pause");      // a moment for trouble to show
 if(!drop_note())log("CORES: the note could not be removed\n");
}
// ---- the CORES command ------------------------------------------------------------------------------------------------------
volatile uint64_t found[max_cores+1];
constexpr unsigned hunt_top=3000000,hunt_piece=10000;         // 0.83.3: the same job as in 0.71.66, so that the results can be compared
void hunt(uint64_t part){                                       // counts the primes in every parts-th piece of 10000 numbers
 const unsigned parts=unsigned(part>>32),me=unsigned(part);uint64_t n=0;
 for(unsigned from=me*hunt_piece;from<hunt_top;from+=parts*hunt_piece)
  for(unsigned v=from<3?3:from|1;v<from+hunt_piece;v+=2){bool prime=true;for(unsigned d=3;d*d<=v;d+=2)if(v%d==0){prime=false;break;}n+=prime;}
 found[me]=n;
}
volatile uint32_t keep_awake=0;
void stay_awake(uint64_t){while(keep_awake)asm volatile("pause");}
void test(){
 for(unsigned k=0;k<count;++k)if(cores[k].proc>=0){say("A PROGRAM IS USING ANOTHER CORE. TRY AGAIN WHEN IT IS DONE.\n");return;}
 say("COUNTING PRIMES ON ONE CORE, TWICE...\n");
 uint64_t s=perf::ticks();hunt(1ull<<32);const uint64_t one=perf::ticks()-s,answer=found[0]+1;
 unsigned parts=1;Core* who[max_cores];for(unsigned k=0;k<count;++k)if(cores[k].alive)who[parts++-1]=&cores[k];
 // 0.84.2: once more with the other cores awake but doing nothing, as they always were in 0.71.66: a processor often runs one core faster while the others sleep
 keep_awake=1;for(unsigned p=1;p<parts;++p){Core& c=*who[p-1];c.job=&stay_awake;c.job_arg=0;release(c);}
 s=perf::ticks();hunt(1ull<<32);const uint64_t one_awake=perf::ticks()-s;keep_awake=0;
 for(unsigned p=1;p<parts;++p){Core& c=*who[p-1];if(!wait_state(c,Done,1000)){c.alive=0;say("A CORE DID NOT COME BACK. IT IS NOT USED ANY MORE.\n");return;}c.state=Idle;c.job=nullptr;}
 say("AND ON ALL ");userland::say_number(parts);say(" CORES...\n");
 s=perf::ticks();
 for(unsigned p=1;p<parts;++p){Core& c=*who[p-1];c.job=&hunt;c.job_arg=(uint64_t(parts)<<32)|p;release(c);}
 hunt(uint64_t(parts)<<32);bool ok=true;
 for(unsigned p=1;p<parts;++p){Core& c=*who[p-1];if(!wait_state(c,Done,60000)){ok=false;c.alive=0;}else{c.state=Idle;c.job=nullptr;}}
 const uint64_t all=perf::ticks()-s;uint64_t sum=1;for(unsigned p=0;p<parts;++p)sum+=found[p];
 if(!ok){say("A CORE DID NOT FINISH. IT IS NOT USED ANY MORE.\n");return;}
 if(sum!=answer){say("THE TWO ANSWERS DIFFER. THAT SHOULD NOT HAPPEN: PLEASE TELL CLAUDE.\n");return;}
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000;
 const auto line=[&](const char* t,uint64_t v){say(t);userland::say_number(v/per);say(" MS\n");};
 const auto ratio=[&](uint64_t v){const uint64_t x=all?v*10/all:0;userland::say_number(x/10);say(".");userland::say_number(x%10);};
 userland::say_number(answer);say(" PRIMES EACH TIME.\n");
 line("ONE CORE, THE OTHERS ASLEEP:  ",one);line("ONE CORE, THE OTHERS AWAKE:   ",one_awake);line("ALL CORES:                    ",all);
 ratio(one);say(" TIMES FASTER WITH ALL CORES. (COUNTED THE OLD WAY: ");ratio(one_awake);say(")\n");
}
bool command(int argc,char** a){
 if(argc==2&&jfs::same(a[1],"TEST")){test();return true;}
 if(argc==2&&jfs::same(a[1],"OFF")){for(unsigned i=0;i<userland::parts_n;++i)fetch(i,true);on=false;say("PROGRAMS NOW SHARE THE FIRST CORE. CORES ON USES THE OTHERS AGAIN.\n");return true;}
 if(argc==2&&jfs::same(a[1],"RETRY")){
  if(filesystem.resolve(try_note)<0){say("THERE WAS NO TROUBLE WITH THE CORES.\n");return true;}
  if(drop_note())say("THE OTHER CORES ARE TRIED AGAIN AT THE NEXT RESTART.\n");else say("COULD NOT REMOVE THE NOTE.\n");
  return true;}
 if(argc==2&&jfs::same(a[1],"ON"))on=true;
 else if(argc!=1){say("USE CORES, CORES TEST, CORES OFF, CORES ON OR CORES RETRY.\n");return true;}
 say("CORE  DOING               BUSY (SECONDS)\n1     MOKI ITSELF\n");
 for(unsigned k=0;k<count;++k){Core& c=cores[k];
  userland::say_number(k+2);say(k+2<10?"     ":"    ");
  const char* w=!c.alive?"NOT ANSWERING":c.proc>=0?tasks_name(unsigned(c.proc)):"IDLE";say(w);for(size_t n=jfs::length(w);n<20;++n)say(" ");
  const uint64_t u=c.used+(c.proc>=0?timer_ticks-c.since:0);userland::say_number(u/100);say(".");userland::say_number(u/10%10);say("\n");}
 if(!count)say("THIS COMPUTER HAS NO OTHER CORES.\n");
 if(!on)say("THE OTHER CORES ARE SWITCHED OFF. CORES ON USES THEM.\n");
 return true;
}
}  // namespace smp
// An interrupt or fault on one of the other cores (cores.S). Returning goes back to what it was doing.
extern "C" void ap_trap(uint64_t* r){
 smp::Core& c=*smp::mine();const uint64_t v=r[15];const bool program=(r[18]&3)==3;
 if(v==smp::kick_vector){smp::apic_w(0xb0,0);if(!program||!c.stop)return;}
 else if(v==255)return;                                         // a stray one
 if(program){
  for(unsigned i=0;i<22;++i)c.frame[i]=r[i];
  if(v<32){c.vec=v;asm volatile("mov %%cr2,%0":"=r"(c.cr2));}
  user_resume(&c.ctx,v==0x80?smp::Asked:v==smp::kick_vector?smp::CalledBack:smp::Crashed);
 }
 c.vec=v;c.frame[17]=r[17];c.why=smp::Died;c.alive=0;smp::barrier();c.state=smp::Done;   // the kernel's own code failed here: this core stops, the others go on
 for(;;)asm volatile("cli; hlt");
}
extern "C" [[noreturn]] void ap_main(smp::Core* c){
 // 0.83.1: the tables come first, so that a mistake after this stops one core and not the whole computer.
 Table gd{sizeof(c->g)-1,reinterpret_cast<uintptr_t>(c->g)};load_gdt(&gd);
 Table id{sizeof(smp::gates)-1,reinterpret_cast<uintptr_t>(smp::gates)};asm volatile("lidt %0"::"m"(id));
 // The same settings as the first core. Written only when they differ, and never with the read-only "long mode active" bit (0x400) changed:
 // AMD processors answer that with a fault (Intel's ignore it). That made 0.83.0 restart over and over on Joe's laptop.
 uint64_t v;asm volatile("mov %%cr0,%0":"=r"(v));if(v!=smp::cr0_)asm volatile("mov %0,%%cr0"::"r"(smp::cr0_));
 asm volatile("mov %%cr4,%0":"=r"(v));if(v!=smp::cr4_)asm volatile("mov %0,%%cr4"::"r"(smp::cr4_));
 v=smp::msr(0xC0000080u);{const uint64_t want=(smp::efer_&~0x400ull)|(v&0x400);if(want!=v)smp::set_msr(0xC0000080u,want);}
 asm volatile("fninit");
 if(smp::x2&&!(smp::msr(0x1b)&0x400))smp::set_msr(0x1b,smp::msr(0x1b)|0xc00);
 smp::apic_w(0x80,0);smp::apic_w(0xf0,0x1ff);
 c->alive=1;smp::run_forever(*c);
}
