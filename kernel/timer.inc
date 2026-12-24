// MOKI 64 0.65.1: the timer, step 1. The PC's timer chip (PIT, channel 0) is set to 100 ticks a second and the
// interrupt controller (PIC) lets only that one line through. The tick handler (arch/x86_64/start.S isr_timer)
// counts; in 0.65.2 programs run with interrupts on, and a tick that finds one past its deadline stops it.
constexpr unsigned timer_hz=100;
extern "C" void timer_user(uint64_t* r){
 if(!userland::running)return;
 if(userland::cur->background){if(timer_ticks>=userland::slice_end)userland::preempt(r);}      // background program: pause it
 else if(userland::can_pause){if(timer_ticks>=userland::pause_at)userland::pause_call(r);}         // 0.72.0: a slow call: pause it, the others get their turn
 else if(timer_ticks>userland::deadline)userland::timeout(r);                                    // anything else: stop it
}   // called from isr_timer for a tick that interrupted a program
uint64_t timer_tsc0=0;bool timer_on=false;
void timer_start(){
 const unsigned div=1193182u/timer_hz;
 // PIC: IRQ 0-7 -> vectors 0x20-0x27, IRQ 8-15 -> 0x28-0x2f; only IRQ 0 (the timer) is let through
 out(0x20,0x11);out(0xa0,0x11);out(0x21,0x20);out(0xa1,0x28);out(0x21,4);out(0xa1,2);out(0x21,1);out(0xa1,1);
 out(0x21,0xfe);out(0xa1,0xff);
 out(0x43,0x34);out(0x40,uint8_t(div));out(0x40,uint8_t(div>>8));        // channel 0, low+high byte, rate generator
 timer_tsc0=perf::ticks();timer_on=true;
 asm volatile("sti");
 log("TIMER: PIT 100 Hz on IRQ 0, stops runaway programs\n");
}
void timer_command(){
 const uint64_t t=timer_ticks,cycles=perf::ticks()-timer_tsc0,ms=tsc_per_ms?cycles/tsc_per_ms:0;
 say("TIMER TICKS ");userland::say_number(t);say("\nCLOCK TIME ");userland::say_number(ms);say(" MS\n");
 if(ms>=1000){say("TICKS PER SECOND ");userland::say_number(t*1000/ms);say(" (SHOULD BE ABOUT 100)\n");}
 if(stray_interrupts){say("STRAY INTERRUPTS IGNORED ");userland::say_number(stray_interrupts);say("\n");}
 if(t==0)say("NO TICKS YET. THE TIMER INTERRUPT DID NOT ARRIVE ON THIS COMPUTER.\n");
}
