#include "logo_dimensions.h"
#include <stdint.h>
#include <stddef.h>
#include "limine.h"
#include "validate.hpp"
#include "pages.hpp"
#include "joefs64.hpp"
#include "ata.hpp"
#include "fat32.hpp"
#include "fat32_format.hpp"
#include "bdrive.hpp"
#include "disc.hpp"
#include "burn.hpp"
#include "battery.hpp"
#include "mp3.hpp"
#include "mp3_make.hpp"
#include "pattern.hpp"
#include "partitions.hpp"
#include "update.hpp"
#include "wifiwatch.hpp"
#include "espupdate.hpp"
#include "console_font.hpp"
#include "console_tint.hpp"
#include "tuey.hpp"
#include "blit.hpp"
#include "tuey_outline.hpp"
#include "accounts.hpp"
#include "tuey_font.hpp"
#include "book.hpp"
#include "more.hpp"
#include "script.hpp"
#include "clock.hpp"
#include "e1000.hpp"
#include "rtl8168.hpp"
#include "rtw8821c.hpp"
#include "net.hpp"
extern "C" {
#include "bearssl.h"
}
#include "html.hpp"
#include "netscan.hpp"
#include "print.hpp"
#include "printqueue.hpp"
#include "version.hpp"
#include "printraster.hpp"
#include "calc.hpp"
#include "websearch.hpp"
#include "ruth.hpp"
#include "../apps/studio/studio.hpp"   // 0.29.0: Moki Studio (engine, AC'97 driver, icon)
#include "song_master.hpp"
#include "player_eq.hpp"
#ifndef JOE_TEST
#define JOE_TEST 0
#endif
namespace {
__attribute__((used,section(".limine_requests_start"))) volatile LIMINE_REQUESTS_START_MARKER
__attribute__((used,section(".limine_requests"))) volatile LIMINE_BASE_REVISION(2)
__attribute__((used,section(".limine_requests"))) volatile limine_framebuffer_request fb_req={LIMINE_FRAMEBUFFER_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_memmap_request mm_req={LIMINE_MEMMAP_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_hhdm_request hd_req={LIMINE_HHDM_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_rsdp_request acpi_req={LIMINE_RSDP_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_kernel_address_request ka_req={LIMINE_KERNEL_ADDRESS_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_kernel_file_request file_req={LIMINE_KERNEL_FILE_REQUEST,0,nullptr};
__attribute__((used,section(".limine_requests"))) volatile limine_smp_request smp_req={LIMINE_SMP_REQUEST,0,nullptr,0};   // 0.73.0: the other cores
__attribute__((used,section(".limine_requests_end"))) volatile LIMINE_REQUESTS_END_MARKER
inline void out(uint16_t p,uint8_t v){ asm volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
inline uint8_t in(uint16_t p){uint8_t v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
void serial_init(){out(0x3f9,0);out(0x3fb,0x80);out(0x3f8,1);out(0x3f9,0);out(0x3fb,3);out(0x3fa,0xc7);out(0x3fc,0x0b);}
void put(char c){for(unsigned n=0;n<100000;++n)if(in(0x3fd)&0x20){out(0x3f8,static_cast<uint8_t>(c));break;}}
void log(const char* s){while(*s)put(*s++);}
void hex(uint64_t v){log("0x");for(int i=60;i>=0;i-=4)put("0123456789ABCDEF"[(v>>i)&15]);}
[[noreturn]] void halt(){for(;;)asm volatile("cli; hlt");}
void fault_screen(const char*);
[[noreturn]] void panic(const char* code){log("PANIC ");log(code);log("\nHALTED\n");fault_screen(code);halt();}
struct [[gnu::packed]] Table {uint16_t size;uint64_t base;};
struct [[gnu::packed]] Tss {uint32_t r0;uint64_t rsp[3];uint64_t r1;uint64_t ist[7];uint64_t r2;uint16_t r3,iomap;};
struct [[gnu::packed]] Gate {uint16_t lo,sel;uint8_t ist,attr;uint16_t mid;uint32_t hi,zero;};
alignas(16) uint8_t fault_stack[32768];
alignas(16) uint8_t user_kstack[65536];   // 0.66.11: the stack the processor switches to when a program calls the kernel
Tss tss{}; uint64_t gdt[7]{}; Gate idt[256]{};
extern "C" void load_gdt(const Table*);
extern "C" uintptr_t isr_table[];
extern "C" void isr255();
extern "C" void isr_stray();
extern "C" volatile uint64_t stray_interrupts;
extern "C" void isr_syscall();
extern "C" void isr_timer();
extern "C" volatile uint64_t timer_ticks;
void tables(){
 tss.ist[0]=reinterpret_cast<uintptr_t>(fault_stack+sizeof fault_stack);tss.iomap=sizeof tss;
 auto a=reinterpret_cast<uintptr_t>(&tss);uint64_t lim=sizeof(tss)-1;
 gdt[1]=0x00af9a000000ffff;gdt[2]=0x00cf92000000ffff;
 gdt[3]=(lim&65535)|((a&0xffffff)<<16)|(uint64_t(0x89)<<40)|((lim&0xf0000)<<32)|((a&0xff000000)<<32);
 gdt[4]=a>>32;gdt[5]=0x00cff2000000ffff;gdt[6]=0x00affa000000ffff;   // 0.66.11: programs: data 0x28, code 0x30 (ring 3)
 tss.rsp[0]=reinterpret_cast<uintptr_t>(user_kstack+sizeof user_kstack);
 Table gd{sizeof(gdt)-1,reinterpret_cast<uintptr_t>(gdt)};load_gdt(&gd);
 for(unsigned i=0;i<256;++i){auto h=i<32?isr_table[i]:reinterpret_cast<uintptr_t>(&isr_stray);
 idt[i]={uint16_t(h),8,uint8_t(i<32?1:0),0x8e,uint16_t(h>>16),uint32_t(h>>32),0};}
 {const auto h=reinterpret_cast<uintptr_t>(&isr_timer);idt[0x20]={uint16_t(h),8,0,0x8e,uint16_t(h>>16),uint32_t(h>>32),0};}   // 0.66.11: timer tick, own stack = the current one
 {const auto h=reinterpret_cast<uintptr_t>(&isr_syscall);idt[0x80]={uint16_t(h),8,0,0xee,uint16_t(h>>16),uint32_t(h>>32),0};}
 Table id{sizeof(idt)-1,reinterpret_cast<uintptr_t>(idt)};asm volatile("lidt %0"::"m"(id));
 out(0x21,255);out(0xa1,255);log("CPU: GDT IDT TSS IST installed; IRQs masked\n");
}
limine_framebuffer* fb=nullptr;
void fault_screen(const char*);
uint32_t color(uint32_t rgb){return ((rgb>>16)&255)<<fb->red_mask_shift | ((rgb>>8)&255)<<fb->green_mask_shift | (rgb&255)<<fb->blue_mask_shift;}
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb){uint32_t c=color(rgb);
 for(unsigned yy=y;yy<y+h&&yy<fb->height;++yy){auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+yy*fb->pitch);
 for(unsigned xx=x;xx<x+w&&xx<fb->width;++xx)row[xx]=c;}}
// Compact 5x7 font with distinct uppercase and lowercase glyphs. Seven rows, five bits per row.
struct Glyph{char c;uint8_t rows[7];};
constexpr Glyph glyphs[]={
{'a',{0,0,14,1,15,17,15}},
{'b',{16,16,22,25,17,17,30}},
{'c',{0,0,14,16,16,17,14}},
{'d',{1,1,13,19,17,17,15}},
{'e',{0,0,14,17,31,16,14}},
{'f',{6,9,8,28,8,8,8}},
{'g',{0,14,17,17,15,1,14}},
{'h',{16,16,22,25,17,17,17}},
{'i',{4,0,12,4,4,4,14}},
{'j',{2,0,6,2,2,18,12}},
{'k',{16,16,18,20,24,20,18}},
{'l',{12,4,4,4,4,4,14}},
{'m',{0,0,26,21,21,21,21}},
{'n',{0,0,22,25,17,17,17}},
{'o',{0,0,14,17,17,17,14}},
{'p',{0,0,30,17,30,16,16}},
{'q',{0,0,15,17,15,1,1}},
{'r',{0,0,22,25,16,16,16}},
{'s',{0,0,15,16,14,1,30}},
{'t',{8,8,28,8,8,9,6}},
{'u',{0,0,17,17,17,19,13}},
{'v',{0,0,17,17,17,10,4}},
{'w',{0,0,17,17,21,21,10}},
{'x',{0,0,17,10,4,10,17}},
{'y',{0,0,17,17,15,1,14}},
{'z',{0,0,31,2,4,8,31}},
{'@',{14,17,23,21,23,16,14}},{'#',{10,31,10,10,31,10,0}},
{'$',{4,15,20,14,5,30,4}},{'%',{25,25,2,4,8,19,19}},
{'^',{4,10,17,0,0,0,0}},{'&',{12,18,20,8,21,18,13}},
{'*',{0,21,14,31,14,21,0}},{'+',{0,4,4,31,4,4,0}},
{'<',{1,2,4,8,4,2,1}},{';',{0,12,12,0,4,4,8}},
{'\'',{4,4,8,0,0,0,0}},{'"',{10,10,20,0,0,0,0}},
{'`',{8,4,2,0,0,0,0}},{'~',{0,0,9,22,0,0,0}},
{'{',{3,4,4,8,4,4,3}},{'}',{24,4,4,2,4,4,24}},
{'|',{4,4,4,4,4,4,4}},{'\\',{16,8,8,4,2,2,1}},
{'A',{14,17,17,31,17,17,17}},{'B',{30,17,17,30,17,17,30}},{'C',{14,17,16,16,16,17,14}},
{'D',{30,17,17,17,17,17,30}},{'E',{31,16,16,30,16,16,31}},{'F',{31,16,16,30,16,16,16}},
{'G',{14,17,16,23,17,17,15}},{'H',{17,17,17,31,17,17,17}},{'I',{31,4,4,4,4,4,31}},
{'J',{7,2,2,2,18,18,12}},{'K',{17,18,20,24,20,18,17}},{'L',{16,16,16,16,16,16,31}},
{'M',{17,27,21,21,17,17,17}},{'N',{17,25,21,19,17,17,17}},{'O',{14,17,17,17,17,17,14}},
{'P',{30,17,17,30,16,16,16}},{'Q',{14,17,17,17,21,18,13}},{'R',{30,17,17,30,20,18,17}},
{'S',{15,16,16,14,1,1,30}},{'T',{31,4,4,4,4,4,4}},{'U',{17,17,17,17,17,17,14}},
{'V',{17,17,17,17,17,10,4}},{'W',{17,17,17,21,21,21,10}},{'X',{17,17,10,4,10,17,17}},
{'Y',{17,17,10,4,4,4,4}},{'Z',{31,1,2,4,8,16,31}},
{'0',{14,17,19,21,25,17,14}},{'1',{4,12,4,4,4,4,14}},{'2',{14,17,1,2,4,8,31}},
{'3',{30,1,1,14,1,1,30}},{'4',{2,6,10,18,31,2,2}},{'5',{31,16,16,30,1,1,30}},
{'6',{14,16,16,30,17,17,14}},{'7',{31,1,2,4,8,8,8}},{'8',{14,17,17,14,17,17,14}},
{'9',{14,17,17,15,1,1,14}},{'-',{0,0,0,31,0,0,0}},{'.',{0,0,0,0,0,12,12}},
{'>',{16,8,4,2,4,8,16}},{'?',{14,17,1,2,4,0,4}},
{'!',{4,4,4,4,4,0,4}},{'=',{0,0,31,0,31,0,0}},
{'(',{2,4,8,8,8,4,2}},{')',{8,4,2,2,2,4,8}},
{'[',{14,8,8,8,8,8,14}},{']',{14,2,2,2,2,2,14}},
{'_', {0,0,0,0,0,0,31}},{',',{0,0,0,0,0,4,8}},
{':',{0,12,12,0,12,12,0}},{'/',{1,2,2,4,8,8,16}}
};
void text(unsigned x,unsigned y,const char*s,unsigned scale,uint32_t rgb){unsigned start=x;
 for(;*s;++s){if(*s=='\n'){x=start;y+=10*scale;continue;}char c=*s;
 bool found=false;
 for(const auto& g:glyphs) { if(g.c==c) {found=true;
 for(unsigned row=0;row<7;++row) { for(unsigned col=0;col<5;++col) {
 if(g.rows[row]&(16>>col)) { rect(x+col*scale,y+row*scale,scale,scale,rgb); }
 }} break; }}
 // Unsupported bytes must remain visible rather than silently blanking names.
 if(!found&&c!=' ') {rect(x,y,5*scale,scale,rgb);rect(x,y+6*scale,5*scale,scale,rgb);rect(x,y,scale,7*scale,rgb);rect(x+4*scale,y,scale,7*scale,rgb);}
 x+=6*scale; }}

extern "C" const uint8_t mokie_logo_start[], mokie_logo_end[];
void boot_splash(){
 if(!fb || fb->width<MOKIE_LOGO_WIDTH || fb->height<MOKIE_LOGO_HEIGHT) return;
 if(size_t(mokie_logo_end-mokie_logo_start)!=size_t(MOKIE_LOGO_WIDTH)*MOKIE_LOGO_HEIGHT*2) return;
 rect(0,0,unsigned(fb->width),unsigned(fb->height),0xffffff);
 unsigned x=(unsigned(fb->width)-MOKIE_LOGO_WIDTH)/2;
 unsigned y=(unsigned(fb->height)-MOKIE_LOGO_HEIGHT)/2;
 for(unsigned iy=0;iy<MOKIE_LOGO_HEIGHT;++iy){
  auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+(y+iy)*fb->pitch);
  for(unsigned ix=0;ix<MOKIE_LOGO_WIDTH;++ix){
   size_t i=(size_t(iy)*MOKIE_LOGO_WIDTH+ix)*2;
   uint16_t v=uint16_t(mokie_logo_start[i])|(uint16_t(mokie_logo_start[i+1])<<8);
   uint32_t r=((v>>11)&31)*255/31,g=((v>>5)&63)*255/63,b=(v&31)*255/31;
   row[x+ix]=color((r<<16)|(g<<8)|b);
  }
 }
 // Short bounded splash, then always restore the normal console.
 for(unsigned i=0;i<16000000;++i)asm volatile("pause" ::: "memory");
}
void fault_screen(const char* code){
 if(!fb)return;
 rect(0,0,unsigned(fb->width),unsigned(fb->height),0x411c27);
 text(24,24,"MOKI 64 - CPU OR BOOT ERROR",2,0xffffff);
 text(24,64,code,2,0xffffff);
 text(24,104,"SYSTEM HALTED. CLOSE QEMU. SERIAL LOG HAS DETAILS.",1,0xffffff);
}
// UEFI supplies a framebuffer, not a portable VGA text-mode aperture.
// Full-display DOS bitmap font rasterized directly into approved 10x20 cells.
// Windowed Console: while true, console output goes to the Console window's own buffer.
bool wc_capture=false;
bool desktop_key_input=false;                                     // the desktop (or the login window) is on the screen
namespace gui{void wc_put(char,bool,uint8_t=0);void wc_clear();void wc_idle();void wc_erase_line();}
constexpr unsigned max_cols=240,max_rows=135,console_x=0,console_y=0;
constexpr unsigned cw=10,ch=20;
unsigned cols=80,rows=25;
uint64_t console_scrolls=0;
struct ConsoleCell {char character;bool bold;uint8_t tint;};
constexpr ConsoleCell blank_cell{' ',false,0};
ConsoleCell cells[max_rows][max_cols]{};unsigned cx=0,cy=0;
ConsoleCell scrollback[500][max_cols]{};unsigned saved_rows=0,saved_next=0,view_offset=0;
void paint_cell(unsigned x,unsigned y,ConsoleCell cell){
 unsigned code=uint8_t(cell.character);if(code>127)code=unsigned('?');const unsigned short* bits=console_font[code];
 uint32_t fg=color(console_tint_rgb(cell.tint,0xaaaaaa)),bg=color(0x000000);
 for(unsigned yy=0;yy<ch;++yy){auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+(console_y+y*ch+yy)*fb->pitch);
 unsigned pixels=bits[yy];
 if(cell.bold)pixels|=pixels>>1;
 for(unsigned xx=0;xx<cw;++xx){bool on=pixels&(512>>xx);row[console_x+x*cw+xx]=on?fg:bg;}}
}
void draw_cell(unsigned x,unsigned y){paint_cell(x,y,cells[y][x]);}
void cursor(bool show){if(view_offset)return;rect(console_x+cx*cw,console_y+cy*ch+ch-1,8,1,show?0xaaaaaa:0x000000);}
void redraw_view(){
 for(unsigned y=0;y<rows;++y)for(unsigned x=0;x<cols;++x){
 int line=int(saved_rows)-int(view_offset)+int(y);ConsoleCell cell=blank_cell;
 if(line>=0&&line<int(saved_rows))cell=scrollback[(saved_next+500-saved_rows+unsigned(line))%500][x];
 else if(line>=int(saved_rows)&&line<int(saved_rows+rows))cell=cells[line-saved_rows][x];
 paint_cell(x,y,cell);}
}
void browse(int lines){
 const int offset=int(view_offset)+lines;
 const unsigned next=offset<0?0:offset>int(saved_rows)?saved_rows:unsigned(offset);
 if(next==view_offset)return;
 cursor(false);view_offset=next;redraw_view();cursor(true);
}
void clear_console(){
 if(wc_capture){gui::wc_clear();return;}
 cx=cy=view_offset=0;
 cols=unsigned(fb->width)/cw;rows=unsigned(fb->height)/ch;
 if(cols>max_cols)cols=max_cols;
 if(rows>max_rows)rows=max_rows;
 for(auto& row:cells)for(auto& cell:row)cell=blank_cell;
 rect(0,console_y,unsigned(fb->width),unsigned(fb->height)-console_y,0x000000);
}
void newline(){cx=0;if(++cy<rows)return;cy=rows-1;++console_scrolls;
 for(unsigned x=0;x<cols;++x)scrollback[saved_next][x]=cells[0][x];
 saved_next=(saved_next+1)%500;if(saved_rows<500)++saved_rows;
 for(unsigned y=0;y<rows;++y)for(unsigned x=0;x<cols;++x)cells[y][x]=y+1<rows?cells[y+1][x]:blank_cell;
 // 0.32.1: repaint from the text kept in memory. Reading pixels back out of video memory is very
 // slow on real hardware (it made the console scroll in slow waves); only writing is needed.
 for(unsigned y=0;y+1<rows;++y)for(unsigned x=0;x<cols;++x)paint_cell(x,y,cells[y][x]);
 rect(console_x,console_y+(rows-1)*ch,cols*cw,ch,0x000000);
}
void console_char(char c,bool bold=false);
char key();
// "| MORE": the pager sits in front of all console output.
more::Pager pager;
char more_prompt(){
 pager.active=false;
 const char* text="-- MORE --";for(const char* p=text;*p;++p)console_char(*p,true);
 char k;for(;;){k=key();if(k)break;asm volatile("pause");}
 // Take the prompt away again.
 if(wc_capture)gui::wc_erase_line();
 else{for(unsigned x=0;x<cols;++x){cells[cy][x]=blank_cell;draw_cell(x,cy);}cx=0;}
 pager.active=true;return k;
}
void console_char(char c,bool bold){
 if(pager.active&&!pager.put(c,more_prompt))return;
 if(wc_capture){gui::wc_put(c,bold,console_tint);return;}
 if(desktop_key_input)return;                                    // 0.74.0: the desktop is up and no Console asked for this: it is in the log, and must not be drawn over the windows
 if(c=='\n'){newline();return;}
 if(c=='\t'){unsigned n=8-cx%8;while(n--)console_char(' ');return;}
 cells[cy][cx]={c,bold,console_tint};draw_cell(cx,cy);if(++cx==cols)newline();
}
void say(const char* s){log(s);while(*s)console_char(*s++);}
void say_path_with_bold_filename(const char* path){
 const char* filename=path;
 for(const char* p=path;*p;++p)if(*p=='\\')filename=p+1;
 log(path);
 for(const char* p=path;*p;++p)console_char(*p,p>=filename);
}
void number(uint64_t n){char b[24];unsigned i=0;do{b[i++]=char('0'+n%10);n/=10;}while(n);while(i){char c[2]={b[--i],0};say(c);}}
limine_memmap_entry regions[4096]{};uint64_t region_count=0,total_usable=0,total_reserved=0;
mokie::Pages pages;
mokie::HighPages high_pages;
extern "C" char kernel_end[];
// Is this physical address in the direct map, for writing? (Asked of the page tables themselves.)
bool direct_mapped(uint64_t phys,uint64_t off){
 uint64_t t;asm volatile("mov %%cr3,%0":"=r"(t));const uint64_t v=phys+off;
 for(int level=3;level>=0;--level){
  t&=0x000ffffffffff000ull;const uint64_t e=reinterpret_cast<volatile uint64_t*>(t+off)[(v>>(12+9*level))&511];
  if((e&3)!=3)return false;
  if(!level||(level<3&&(e&0x80)))return true;
  t=e;}
 return true;
}
// 0.82.0: memory above 1 GiB, for programs. A region counts only when all of it is in the direct map and keeps what is written.
void high_memory_init(uint64_t off){
 uint64_t cr4;asm volatile("mov %%cr4,%0":"=r"(cr4));if(cr4&(1ull<<12)){log("MEMORY: 5-level paging: nothing above 1 GiB is used\n");return;}
 constexpr uint64_t first=mokie::HighPages::first,limit=mokie::HighPages::limit;
 for(uint64_t i=0;i<region_count;++i){const auto& e=regions[i];if(e.type!=LIMINE_MEMMAP_USABLE||e.length>UINT64_MAX-e.base)continue;
  uint64_t a=e.base<first?first:(e.base+4095)&~4095ull,b=(e.base+e.length)&~4095ull;if(b>limit)b=limit;
  if(b<=a)continue;
  bool ok=true;for(uint64_t p=a;p<b&&ok;p=(p|0x1fffff)+1)ok=direct_mapped(p,off);      // the map is made of pieces of 2 MiB or more, or whole tables of 4 KiB
  if(ok)ok=direct_mapped(b-4096,off);
  const uint64_t probe[3]={a,(a+(b-a)/2)&~4095ull,b-4096};
  for(unsigned k=0;k<3&&ok;++k){auto x=reinterpret_cast<volatile uint64_t*>(probe[k]+off);const uint64_t mark=0x4d4f4b4936340000ull^probe[k];x[0]=mark;x[511]=~mark;}
  for(unsigned k=0;k<3&&ok;++k){auto x=reinterpret_cast<volatile uint64_t*>(probe[k]+off);const uint64_t mark=0x4d4f4b4936340000ull^probe[k];if(x[0]!=mark||x[511]!=~mark)ok=false;}
  if(ok)high_pages.usable(a,b-a);else log("MEMORY: a region above 1 GiB cannot be used; left out\n");
 }
 for(uint64_t i=0;i<region_count;++i)if(regions[i].type!=LIMINE_MEMMAP_USABLE)high_pages.reserve(regions[i].base,regions[i].length);
 log("MEMORY: above 1 GiB, for programs: ");hex(high_pages.managed);log(" pages\n");
}
void memory_init(){
 auto m=mm_req.response;region_count=m->entry_count;
 for(uint64_t i=0;i<region_count;++i){regions[i]=*m->entries[i];auto e=regions[i];
 if(e.type==LIMINE_MEMMAP_USABLE){total_usable+=e.length;pages.usable(e.base,e.length);}
 else total_reserved+=e.length;
 }
 // Never reclaim bootloader memory, ACPI, firmware, page tables or framebuffer.
 for(uint64_t i=0;i<region_count;++i){auto e=regions[i];if(e.type!=LIMINE_MEMMAP_USABLE)pages.reserve(e.base,e.length);}
 pages.reserve(0,0x100000); // BIOS/legacy space and page zero remain excluded.
 auto k=ka_req.response;if(!k)panic("E020_KERNEL_ADDRESS");
 uint64_t size=reinterpret_cast<uintptr_t>(kernel_end)-k->virtual_base;
 if(!joe::span(k->physical_base,size))panic("E021_KERNEL_RANGE");
 pages.reserve(k->physical_base,size);
 uint64_t fa=reinterpret_cast<uintptr_t>(fb->address),off=hd_req.response->offset;
 if(fa<off)panic("E022_FB_ADDRESS");
 pages.reserve(fa-off,fb->pitch*fb->height);
 if(pages.available<4)panic("E023_PAGE_POOL");
 uint64_t before=pages.available,a=pages.alloc(),b=pages.alloc();
 if(!a||!b||a==b||a%4096||b%4096||pages.free(a+1)||pages.free(0)||pages.free(mokie::Pages::limit)||pages.free(4096))panic("E024_ALLOC_TEST");
 // Prove the actual page is writable through the retained direct map.
 auto x=reinterpret_cast<volatile uint64_t*>(a+off);
 x[0]=0x4d4f4b49453634ull;x[511]=0x123456789abcdef0ull;
 if(x[0]!=0x4d4f4b49453634ull||x[511]!=0x123456789abcdef0ull)panic("E025_PAGE_WRITE");
 x[0]=0;x[511]=0;
 if(!pages.free(a)||pages.free(a)||!pages.free(b)||pages.available!=before)panic("E026_FREE_TEST");
 for(uint64_t p=0;p<mokie::Pages::count;++p)if(pages.state[p]){
  bool usable=false;uint64_t base=p*4096;
  for(uint64_t i=0;i<region_count;++i){auto e=regions[i];if(e.type==LIMINE_MEMMAP_USABLE&&base>=e.base&&e.length>=4096&&base-e.base<=e.length-4096)usable=true;}
  if(!usable||base<0x100000||(base<k->physical_base+size&&base+4096>k->physical_base)||(base<fa-off+fb->pitch*fb->height&&base+4096>fa-off))panic("E027_RESERVED_PAGE");
 }
 log("MEMORY: allocation/free/write/reservation self-tests PASS\n");
 high_memory_init(off);
}
// Poll the q35 i8042; no firmware calls, IRQs or USB stack required.
bool wait_input(){for(unsigned n=0;n<100000;++n)if(!(in(0x64)&2))return true;return false;}
void kbd_command(uint8_t v){if(!wait_input())panic("E030_KEYBOARD_TIMEOUT");out(0x64,v);}
void kbd_data(uint8_t v){if(!wait_input())panic("E030_KEYBOARD_TIMEOUT");out(0x60,v);}
uint8_t kbd_read(){for(unsigned n=0;n<1000000;++n)if(in(0x64)&1)return in(0x60);panic("E031_KEYBOARD_REPLY");}
void keyboard_init(){
 kbd_command(0xad);kbd_command(0xa7);
 for(unsigned drained=0;in(0x64)&1;++drained){if(drained==256)panic("E033_KEYBOARD_DRAIN");(void)in(0x60);}
 kbd_command(0x20);uint8_t cfg=kbd_read();
 kbd_command(0x60);kbd_data(uint8_t((cfg|0x40)&~0x13));kbd_command(0xae);
 kbd_data(0xf5);if(kbd_read()!=0xfa)panic("E032_KEYBOARD_ACK");
 kbd_data(0xf0);if(kbd_read()!=0xfa)panic("E032_KEYBOARD_ACK");
 kbd_data(2);if(kbd_read()!=0xfa)panic("E032_KEYBOARD_ACK");
 kbd_data(0xf4);if(kbd_read()!=0xfa)panic("E032_KEYBOARD_ACK");
 log("KEYBOARD: i8042 polling, translated set 1 ready\n");
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "pointer.inc"
#pragma GCC diagnostic pop
// (desktop_key_input is declared above, with the console)
bool rescue_boot();void net_tick();void usb_boot();void wifi_autostart();void smb_autostart();void spare_boot_check();void touchpad_boot();
// Sets the keyboard's lights (bit 0 scroll, 1 num, 2 caps). Every wait is bounded, so this can never hang or stop boot.
// Returns 0 = done, 1 = the controller never took the byte, 2 = no answer to the LED command, 3 = no answer to the light
// pattern; `seen` gets the last byte the keyboard sent back (for the LEDS test command).
unsigned kbd_leds_try(uint8_t mask,unsigned* seen=nullptr){
 for(unsigned step=0;step<2;++step){
  unsigned n=0;while((in(0x64)&2)&&n<100000)++n;
  if(n==100000)return 1;
  out(0x60,step==0?uint8_t(0xed):mask);
  bool ok=false;
  for(unsigned t=0;t<300000&&!ok;++t){
   const uint8_t st=in(0x64);
   if(!(st&1))continue;
   const uint8_t b=in(0x60);
   if(st&32){if(pointer_ready)pointer_byte(b);continue;}                   // a mouse byte, not the keyboard's answer
   if(seen)*seen=b;
   if(b==0xfa)ok=true;else if(b==0xfe)break;
  }
  if(!ok)return 2+step;
 }
 return 0;
}
void kbd_set_leds(uint8_t mask){(void)kbd_leds_try(mask);}
bool key_alone=false;void touchpad_tick();                                 // 0.89.0: while a file is being written: only the keyboard and the pointer, no disks and no network
char key(){
 if(!key_alone)net_tick();
 static bool leds_ready=false;
 if(!leds_ready){leds_ready=true;kbd_set_leds(0);}
 static bool left=false,right=false,extended=false,caps=false,caps_down=false;
 static unsigned pause_bytes=0;
 const char normal[]="\0\0" "1234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
 const char shifted[]="\0\0" "!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
 uint8_t st=in(0x64);if(!(st&1)){if(wc_capture)gui::wc_idle();return 0;}
 uint8_t sc=in(0x60);if(st&0xc0)return 0;if(st&32){if(pointer_ready)pointer_byte(sc);return 0;}
 if(pause_bytes){--pause_bytes;return 0;}
 if(sc==0xe1){pause_bytes=5;extended=false;return 0;}
 if(sc==0xe0){extended=true;return 0;}
 key_held[(sc&0x7f)|(extended?0x80:0)]=!(sc&0x80);
 if(extended){extended=false;if(sc==0x1c)return '\n';if((sc&0x7f)==0x1d){key_ctrl=!(sc&0x80);return 0;}if((sc&0x7f)==0x38){key_alt=!(sc&0x80);return 0;}if(sc==0x48)return 1;if(sc==0x50)return 2;if(sc==0x4b)return 3;if(sc==0x4d)return 4;if(sc==0x47)return 5;if(sc==0x4f)return 6;if(sc==0x53)return 7;if(sc==0x52)return 11;if(sc==0x49)return 12;if(sc==0x51)return 13;return 0;}
 bool up=sc&0x80;sc&=0x7f;
 if(sc==29){key_ctrl=!up;return 0;}if(sc==56){key_alt=!up;return 0;}
 if(sc==42){left=!up;key_shift=left||right;return 0;}if(sc==54){right=!up;key_shift=left||right;return 0;}
 if(sc==58){if(!up&&!caps_down){caps=!caps;kbd_set_leds(caps?4:0);}caps_down=!up;return 0;}
 if(up)return 0;
 if(sc==1)return key_ctrl&&key_shift&&desktop_key_input?22:key_ctrl?14:27;   // 22: Ctrl+Shift+Esc, the Task Manager
 if(sc==15&&key_alt)return 15;
 if(sc==20&&key_alt&&key_ctrl)return 16;
 if(sc==0x3f)return desktop_key_input?17:0; // F5, handled by Navigator.
 if(sc==0x3c)return desktop_key_input?18:0; // F2, edits a Bookkeeper cell.
 if(sc==0x3d)return desktop_key_input?19:0; // F3, Bookkeeper's Insert Function.
 if(sc==0x57)return desktop_key_input?20:0; // F11, Bookkeeper's New Page.
 if(sc==0x41)return desktop_key_input?21:0; // F7, Wordsmith's Spelling.
 if(sc>=sizeof(normal)-1)return 0;
 char c=normal[sc];
 if(c>='a'&&c<='z')return ((left||right)!=caps)?char(c-32):c;
 return (left||right)?shifted[sc]:c;
}
bool equal(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
namespace gui{void wc_size(unsigned&,unsigned&);}
// The text area DIR /P and /W fit to: the full-screen console, or the Console window.
void console_size(unsigned& c,unsigned& r){if(wc_capture){gui::wc_size(c,r);return;}c=cols;r=rows;}
#include "storage_shell.inc"
#include "net.inc"
#include "drives.inc"
#include "optical.inc"
#include "burner.inc"
#include "mp3maker.inc"
#include "masterer.inc"
#define MOKI_USERLAND 1
#include "userland.inc"
#include "timer.inc"
#include "cores.inc"
#include "power.inc"
void gui_bright_keep(unsigned percent);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "battery.inc"
#pragma GCC diagnostic pop
#pragma GCC diagnostic pop
struct TimingScope {const char* label;uint64_t start,r,w,f,p,t,rc,wc,fc;bool on;
 TimingScope(const char* name):label(name),start(perf::enabled?perf::ticks():0),r(perf::reads),w(perf::writes),f(perf::flushes),p(perf::polls),t(perf::timeouts),rc(perf::read_cycles),wc(perf::write_cycles),fc(perf::flush_cycles),on(perf::enabled){}
 ~TimingScope(){if(!on)return;log("TIMING ");log(label);log(" cycles=");hex(perf::ticks()-start);log(" reads=");hex(perf::reads-r);log(" writes=");hex(perf::writes-w);log(" flushes=");hex(perf::flushes-f);log(" polls=");hex(perf::polls-p);log(" timeouts=");hex(perf::timeouts-t);log(" read_cycles=");hex(perf::read_cycles-rc);log(" write_cycles=");hex(perf::write_cycles-wc);log(" flush_cycles=");hex(perf::flush_cycles-fc);log("\n");}
};
void desktop();
namespace gui{void ruth_console(const char* text);void search_path_console(const char* text);void saver_console(const char* text);void printq_console(const char* text);}
bool acct_line(char* line);bool service_command(int argc,char** a);
// 0.66.55: RUN NAME [WORDS] runs the script C:\SCRIPTS\NAME.MOKI (include/script.hpp); RUN C:\ANY\PATH.MOKI works too; RUN /SAMPLE writes a sample.
void command(char* line);
namespace scripting{
unsigned depth=0;
bool is_file(const char* path){if(!filesystem.mounted)return false;const int id=filesystem.resolve(path);return id>=0&&filesystem.entries()[id].kind==1;}
bool is_there(const char* path){if(!filesystem.mounted)return false;return filesystem.resolve(path)>=0;}
void exec_line(char* l){command(l);}
void say_it(const char* t){say(t);}
void run_command(const char* rest){
 while(*rest==' ')++rest;
 static char all_words[3][9][64];const unsigned my=depth<3?depth:2;char (*words)[64]=all_words[my];const char* av[9];unsigned ac=0;
 while(*rest&&ac<9){unsigned k=0;while(*rest&&*rest!=' '&&k+1<sizeof words[0])words[ac][k++]=*rest++;words[ac][k]=0;while(*rest&&*rest!=' ')++rest;while(*rest==' ')++rest;av[ac]=words[ac];++ac;}
 if(!ac){say("USE: RUN NAME [WORDS]  (RUNS C:\\SCRIPTS\\NAME.MOKI; %1 TO %9 ARE THE WORDS)   RUN /SAMPLE  WRITES A SAMPLE SCRIPT.\n");return;}
 if(!filesystem.mounted){say("DRIVE C IS NOT MOUNTED.\n");return;}
 if(av[0][0]=='/'&&(av[0][1]=='S'||av[0][1]=='s')){
  static const char sample[]="# C:\\SCRIPTS\\HELLO.MOKI: try  RUN HELLO  or  RUN HELLO Joe\r\nECHO Hello %1, this is a script.\r\nREPEAT 2\r\nECHO ...and again\r\nEND\r\nIF EXISTS C:\\APPS\\PERMS.TXT ECHO The permissions file is there.\r\nVER\r\n";
  if(!filesystem.make_dirs("C:\\SCRIPTS")||!filesystem.store_text("C:\\SCRIPTS\\HELLO.MOKI",sample,sizeof sample-1)){say(filesystem.error?filesystem.error:"COULD NOT WRITE.");say("\n");return;}
  say("WROTE C:\\SCRIPTS\\HELLO.MOKI. TYPE RUN HELLO\n");return;
 }
 char path[128];unsigned k=0;bool full=false,dot=false;
 for(const char* p=av[0];*p&&k+1<sizeof path;++p){if(*p==':'||*p=='\\')full=true;if(*p=='.')dot=true;path[k++]=*p;}
 path[k]=0;
 if(!full){const char* pre="C:\\SCRIPTS\\";char tmp[128];unsigned o=0;for(const char* q=pre;*q;++q)tmp[o++]=*q;for(unsigned i=0;path[i]&&o+6<sizeof tmp;++i)tmp[o++]=path[i];tmp[o]=0;for(unsigned i=0;i<=o;++i)path[i]=tmp[i];k=o;}
 if(!dot&&k+6<sizeof path){const char* e=".MOKI";for(unsigned i=0;e[i];++i)path[k++]=e[i];path[k]=0;}
 if(!is_file(path)){say("NO SCRIPT ");say(path);say(". (RUN /SAMPLE WRITES A SAMPLE.)\n");return;}
 if(depth>=3){say("SCRIPTS RUNNING SCRIPTS ARE TOO DEEP (3).\n");return;}
 static char text[3][8192];
 const int id=filesystem.resolve(path);const uint64_t sz=filesystem.entries()[id].size;
 if(sz>sizeof text[0]){say("THE SCRIPT IS TOO BIG (8 KIB AT MOST).\n");return;}
 if(sz&&!filesystem.read_at(unsigned(id),0,text[depth],size_t(sz))){say("COULD NOT READ THE SCRIPT.\n");return;}
 ++depth;
 script::run(text[depth-1],unsigned(sz),av+1,ac-1,{exec_line,is_there,say_it});
 --depth;
}
}
void command(char* line){
 TimingScope timing("command");
 while(*line==' ')++line;
 unsigned n=0;while(line[n])++n;while(n&&line[n-1]==' ')line[--n]=0;
 // COMMAND | MORE
 const int pipe=more::split(line);
 if(pipe<0){say("ONLY | MORE CAN FOLLOW A PIPE. EXAMPLE: DIR /S | MORE\n");return;}
 if(pipe>0){
  if(pager.active){say("ONLY ONE | MORE PER COMMAND.\n");return;}
  unsigned c,r;console_size(c,r);pager.begin(c,r);command(line);pager.end();return;
 }
 // 0.28.1: PATH shows the search path; PATH C:\DOCS;B:\ sets it; PATH ; empties it; PATH /D resets it.
 if((line[0]=='P'||line[0]=='p')&&(line[1]=='A'||line[1]=='a')&&(line[2]=='T'||line[2]=='t')&&(line[3]=='H'||line[3]=='h')&&(line[4]==' '||line[4]=='='||!line[4])){gui::search_path_console(line+4);return;}
 // 0.27.0: RUTH <anything>: Ruth reads the whole sentence herself.
 if((line[0]=='R'||line[0]=='r')&&(line[1]=='U'||line[1]=='u')&&(line[2]=='T'||line[2]=='t')&&(line[3]=='H'||line[3]=='h')&&(line[4]==' '||!line[4])){gui::ruth_console(line+4);return;}
 // 0.66.49: SAVER shows the screensaver time; SAVER 10 sets it to 10 minutes; SAVER OFF turns it off; SAVER NOW starts it.
 if((line[0]=='S'||line[0]=='s')&&(line[1]=='A'||line[1]=='a')&&(line[2]=='V'||line[2]=='v')&&(line[3]=='E'||line[3]=='e')&&(line[4]=='R'||line[4]=='r')&&(line[5]==' '||!line[5])){gui::saver_console(line+5);return;}
 // 0.66.58: PRINTQ shows the print queue; PRINTQ CANCEL 3, PRINTQ RETRY 3, PRINTQ CLEAR.
 if((line[0]=='P'||line[0]=='p')&&(line[1]=='R'||line[1]=='r')&&(line[2]=='I'||line[2]=='i')&&(line[3]=='N'||line[3]=='n')&&(line[4]=='T'||line[4]=='t')&&(line[5]=='Q'||line[5]=='q')&&(line[6]==' '||!line[6])){gui::printq_console(line+6);return;}
 // 0.66.55: RUN NAME runs a script.
 if((line[0]=='R'||line[0]=='r')&&(line[1]=='U'||line[1]=='u')&&(line[2]=='N'||line[2]=='n')&&(line[3]==' '||!line[3])){scripting::run_command(line+3);return;}
 if(acct_line(line))return;   // 0.55.0: WHOAMI, MOKI, ACCOUNT, LOGOUT
 static char dir_switches[64];char* args[9];int argc=command_arguments(line,args,dir_switches);if(argc<0){say("BAD ARGUMENTS OR UNMATCHED QUOTE. USE HELP.\n");return;}
 if(!argc)return;
 // Not in HELP: HOLYSHIT or HOLY SHIT, any capitals.
 if((argc==1&&jfs::same(args[0],"HOLYSHIT"))||(argc==2&&jfs::same(args[0],"HOLY")&&jfs::same(args[1],"SHIT"))){say("Holy shit, Ruth! It works.\n");return;}
 if(argc==1&&equal(args[0],"DESKTOP")){if(pager.active)say("DESKTOP CANNOT BE PAGED.\n");else desktop();return;}
 // MORE FILE (or MORE < FILE): the file a screen at a time, as TYPE FILE | MORE.
 if(equal(args[0],"MORE")){
  if(argc>1&&args[1][0]=='<'){if(args[1][1])++args[1];else{for(int i=1;i+1<argc;++i)args[i]=args[i+1];--argc;}}
  if(argc!=2){say("USE MORE FILE, OR COMMAND | MORE.\n");return;}
  static char type_word[]="TYPE";args[0]=type_word;
  const bool outer=!pager.active;
  if(outer){unsigned c,r;console_size(c,r);pager.begin(c,r);}
  storage_command(argc,args);
  if(outer)pager.end();
  return;
 }
 if(service_command(argc,args))return;   // 0.66.56: SERVICE
 if(zdrive_command(argc,args))return;   // 0.51.0: Z: is the Dell
 if(net_command(argc,args))return;
 if(storage_command(argc,args))return;
 if(argc!=1){say("UNKNOWN COMMAND OR EXTRA ARGUMENTS. TYPE HELP.\n");return;}
 if(!*line)return;
 if(equal(line,"VER")||equal(line,"ABOUT"))say("MOKI 64 - VERSION " MOKI_VERSION "\nNo Windows. No Gates. No Problems.\n");
 else if(equal(line,"CLS")){clear_console();log("CONSOLE: cleared\n");}
 else if(equal(line,"MEM")){
 say("UEFI MAP USABLE: ");number(total_usable/1024);say(" KIB\nRESERVED ADDRESS SPACE (INCLUDES MMIO): ");number(total_reserved/1024);say(" KIB\n");
 say("PAGE POOL BELOW 1 GIB: ");number(pages.managed);say(" PAGES\nFREE: ");number(pages.available);say(" PAGES / ");number(pages.available*4);say(" KIB\n");
 say("ALLOCATED: ");number(pages.managed-pages.available);say(" PAGES\n4 KIB PAGES. BOOT AND FIRMWARE MEMORY EXCLUDED.\nSELF-TESTS PASSED.\nABOVE 1 GIB (FOR PROGRAMS): ");number(high_pages.managed/256);say(" MIB, FREE ");number(high_pages.available/256);say(" MIB\n");
 }else say("UNKNOWN COMMAND. TYPE HELP.\n");
}
// Anchor follows console scrolling; redraw never logs or writes storage.
void edit_redraw(const char*line,unsigned n,unsigned pos,unsigned old,unsigned from,int& anchor,uint64_t& scroll,bool force=false){
 anchor-=int(console_scrolls-scroll)*int(cols);scroll=console_scrolls;
 unsigned end=n>old?n:old;
 for(unsigned i=from;i<end;++i){int cell=anchor+int(i);if(cell<0)continue;
  while(cell>=int(rows*cols)){cx=0;cy=rows-1;newline();anchor-=int(cols);cell-=int(cols);}
  unsigned x=unsigned(cell)%cols,y=unsigned(cell)/cols;char c=i<n?line[i]:' ';
  if(force||cells[y][x].character!=c||cells[y][x].bold){cells[y][x]={c,false,0};draw_cell(x,y);}
 }
 int at=anchor+int(pos);
 while(at>=int(rows*cols)){cx=0;cy=rows-1;newline();anchor-=int(cols);at-=int(cols);}
 // A very long prompt/line can exceed the viewport; reveal the earlier text.
 if(at<0){unsigned shift=unsigned(-at+int(cols)-1)/cols;
  for(int y=int(rows)-1;y>=0;--y)for(unsigned x=0;x<cols;++x){cells[y][x]=unsigned(y)>=shift?cells[y-shift][x]:blank_cell;draw_cell(x,unsigned(y));}
  anchor+=int(shift*cols);at=anchor+int(pos);
  for(unsigned i=0;i<n;++i){int cell=anchor+int(i);if(cell>=0&&cell<int(rows*cols)){unsigned x=unsigned(cell)%cols,y=unsigned(cell)/cols;cells[y][x]={line[i],false,0};draw_cell(x,y);}}
 }
 cx=unsigned(at)%cols;cy=unsigned(at)/cols;scroll=console_scrolls;
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "desktop.inc"
// BRIGHT in the Console: remembered like the slider. Without the desktop the settings are read first, so that nothing else in them changes.
void gui_bright_keep(unsigned p){if(!gui::settings_read)gui::settings_load();gui::settings.bright=uint8_t(p);gui::settings_changed();if(!gui::running)gui::settings_flush();}
void hda_mic_level(int db){gui::mic_level(db);}
bool desktop_idle(){return !gui::running||(gui::sv.last&&timer_ticks-gui::sv.last>2000);}
void desktop_show(){if(gui::running&&!gui::sv_on())gui::paint();}
#include "login.inc"
#include "services.inc"
#include "rescue.inc"
#pragma GCC diagnostic pop
// Restore the pixels beneath the arrow before any console paint or text shift.
struct ConsolePointer {
 uint32_t pixels[pointer_height][pointer_width]{};
 unsigned x=0,y=0;
 bool visible=false;
 void hide(){if(visible){copy_pixels(false);visible=false;}}
 void show(){
  x=unsigned(pointer_x);y=unsigned(pointer_y);
  copy_pixels(true);paint_pointer();visible=true;
 }
 void copy_pixels(bool save){
  for(unsigned yy=0;yy<pointer_height&&y+yy<fb->height;++yy){
   auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+(y+yy)*fb->pitch);
   for(unsigned xx=0;xx<pointer_width&&x+xx<fb->width;++xx){
    if(save)pixels[yy][xx]=row[x+xx];else row[x+xx]=pixels[yy][xx];
   }
  }
 }
};
constexpr int wheel_scroll_lines=3;
[[noreturn]] void shell(){
 char line[1024]{},draft[1024]{};unsigned n=0,pos=0;bool overflow=false,insert=true;
 if(rescue_boot())rescue::go();
 services::boot();say("TYPE HELP FOR COMMANDS. SHUTDOWN TO EXIT.\n");prompt();cursor(true);
 int anchor=int(cy*cols+cx);uint64_t scroll=console_scrolls;
 log("MOKIE64: READY\n");
 if(!console_boot())desktop();
 ConsolePointer mouse;
 for(;;){
 const int previous_x=pointer_x,previous_y=pointer_y;
 pointer_wheel=0;
 char c=key();
 if(pointer_wheel||pointer_x!=previous_x||pointer_y!=previous_y){
  mouse.hide();
  if(pointer_wheel)browse(pointer_wheel*wheel_scroll_lines);
  mouse.show();
 }
 if(!c){userland::background_tick();asm volatile("pause");continue;}   // 0.66.40: background programs get their turns at the Console too
 mouse.hide();
 if(c==12||c==13){browse(c==12?int(rows)-1:1-int(rows));continue;}
 if(view_offset){view_offset=0;redraw_view();}
 cursor(false);unsigned old=n,from=pos;
 if(c=='\n'){
  edit_redraw(line,n,n,n,n,anchor,scroll);say("\n");line[n]=0;
  if(overflow)say("COMMAND TOO LONG. LIMIT IS 1023 CHARACTERS.\n");else {history_add(line);command(line);}
  n=pos=0;line[0]=draft[0]=0;overflow=false;history_index=history_count;prompt();anchor=int(cy*cols+cx);scroll=console_scrolls;
 }else {
  if(c==1||c==2){
   if(history_index==history_count)jfs::copy(draft,line,n+1);
   if(c==1&&history_index)--history_index;else if(c==2&&history_index<history_count)++history_index;
   const char* recall=history_index<history_count?history_lines[history_index]:draft;
   jfs::copy(line,recall,jfs::length(recall)+1);n=pos=jfs::length(line);from=0;overflow=false;
  }else if(c==3){if(pos)--pos;from=n;}
  else if(c==4){if(pos<n)++pos;from=n;}
  else if(c==5){pos=0;from=n;}
  else if(c==6){pos=n;from=n;}
  else if(c==11){insert=!insert;from=n;}
  else if(c==27){n=pos=0;from=0;overflow=false;history_index=history_count;draft[0]=0;}
  else if(c=='\b'){if(pos){from=--pos;for(unsigned i=pos;i<n;++i)line[i]=line[i+1];--n;overflow=false;}}
  else if(c==7){if(pos<n){for(unsigned i=pos;i<n;++i)line[i]=line[i+1];--n;overflow=false;}}
  else if(c>=32&&c<=126){
   if(!insert&&pos<n)line[pos++]=c;
   else if(n<sizeof(line)-1){for(unsigned i=n+1;i>pos;--i)line[i]=line[i-1];line[pos++]=c;++n;}
   else overflow=true;
   char echo[2]={c,0};log(echo);
  }
  // A recall replaces the whole line: repaint even if the cell cache matches.
  line[n]=0;edit_redraw(line,n,pos,old,from,anchor,scroll,c==1||c==2);
 }
 cursor(true);
 }
}

bool checksum(const uint8_t*p,unsigned n){uint8_t s=0;for(unsigned i=0;i<n;++i)s=uint8_t(s+p[i]);return s==0;}
void boot_data(){
 if(!LIMINE_BASE_REVISION_SUPPORTED)panic("E001_PROTOCOL");
 auto m=mm_req.response;auto hd=hd_req.response;
 if(!m||!hd||!m->entries||!m->entry_count||m->entry_count>4096)panic("E002_MEMMAP");
 uint64_t usable=0,end=0;
 for(uint64_t i=0;i<m->entry_count;++i){auto e=m->entries[i];
 if(!e||!joe::span(e->base,e->length)||e->base<end)panic("E003_MEMMAP_RANGE");
 end=e->base+e->length;if(e->type==LIMINE_MEMMAP_USABLE)usable+=e->length;}
 if(usable<16*1024*1024)panic("E004_RAM");
 log("MEMMAP: validated; usable bytes=");hex(usable);log("\n");
 auto ar=acpi_req.response;if(!ar||!ar->address)panic("E005_ACPI_MISSING");
 // Pinned base revision 2 supplies an HHDM RSDP pointer.
 uint64_t virt=reinterpret_cast<uintptr_t>(ar->address);
 if(virt<hd->offset)panic("E006_ACPI_RANGE");
 uint64_t phys=virt-hd->offset;bool contained=false;
 for(uint64_t i=0;i<m->entry_count;++i){auto e=m->entries[i];
 if(phys>=e->base&&e->length>=36&&phys-e->base<=e->length-36)contained=true;}
 if(!contained||phys>UINT64_MAX-hd->offset)panic("E006_ACPI_RANGE");
 auto rsdp=reinterpret_cast<const uint8_t*>(phys+hd->offset);
 const char sig[]="RSD PTR ";for(unsigned i=0;i<8;++i)if(rsdp[i]!=sig[i])panic("E007_ACPI_SIGNATURE");
 if(!checksum(rsdp,20))panic("E008_ACPI_CHECKSUM");
 if(rsdp[15]>=2){uint32_t len=uint32_t(rsdp[20])|(uint32_t(rsdp[21])<<8)|(uint32_t(rsdp[22])<<16)|(uint32_t(rsdp[23])<<24);
 if(len!=36||!checksum(rsdp,36))panic("E009_ACPI_EXTENDED");}
 acpi_rsdp=rsdp;log("ACPI: RSDP validated; tables not yet enabled\n");
 auto f=fb_req.response;
 if(!f||!f->framebuffers||!f->framebuffer_count)panic("E010_NO_FRAMEBUFFER");
 auto candidate=f->framebuffers[0];
 if(!candidate||!candidate->address||!joe::framebuffer(candidate->width,candidate->height,candidate->pitch,candidate->bpp,candidate->memory_model,
 candidate->red_mask_size,candidate->green_mask_size,candidate->blue_mask_size,candidate->red_mask_shift,candidate->green_mask_shift,candidate->blue_mask_shift)
 ||!joe::span(reinterpret_cast<uintptr_t>(candidate->address),candidate->pitch*candidate->height))panic("E011_FRAMEBUFFER");
 fb=candidate;
 log("FRAMEBUFFER: validated RGB32\n");
}
}
extern "C" void syscall_dispatch(uint64_t*r){userland::syscall(r);}
extern "C" [[noreturn]] void exception_panic(const uint64_t*r){
 if((r[18]&3)==3&&userland::running)userland::fault(r);   // a program misbehaved: stop it, not the system
 log("PANIC E100_EXCEPTION vector=");hex(r[15]);log(" error=");hex(r[16]);
 log(" rip=");hex(r[17]);log(" cs=");hex(r[18]);log(" flags=");hex(r[19]);
 log(" rsp=");hex(r[20]);uint64_t cr2;asm volatile("mov %%cr2,%0":"=r"(cr2));log(" cr2=");hex(cr2);log("\n");
 const char* names[]={"r15","r14","r13","r12","r11","r10","r9","r8","rbp","rdi","rsi","rdx","rcx","rbx","rax"};
 for(unsigned i=0;i<15;++i){log(names[i]);put('=');hex(r[i]);put(' ');}log("\nHALTED\n");fault_screen("CPU EXCEPTION - SEE SERIAL LOG");halt();
}
extern "C" void page_fault(const uint64_t* r){
 uint64_t cr2;asm volatile("mov %%cr2,%0":"=r"(cr2));
 if((r[18]&3)==3){                                                        // 0.115.0: a program: only its own memory counts
  if(userland::running&&userland::inside&&userland::lazy_fault(*userland::inside,cr2))return;
  exception_panic(r);}
 // MOKI itself, while it answers a call on the program's own map: what it wants may be in its own
 if(kernel_root){uint64_t cr3;asm volatile("mov %%cr3,%0":"=r"(cr3));if(cr3!=kernel_root){asm volatile("mov %0,%%cr3"::"r"(kernel_root):"memory");return;}}
 for(auto& p:userland::procs)if(p.resident&&cr2>=p.lazy_from&&cr2<p.lazy_to){if(userland::lazy_fault(p,cr2))return;break;}
 if(userland::take_page_for(cr2))return;
 exception_panic(r);
}
extern "C" void kernel_main(){
 serial_init();log("MOKIE64: ENTER 0.11.0-gui-phase1-candidate\n");tables();
 if constexpr(JOE_TEST==3){fb_req.response=nullptr;}
 boot_data();memory_init();
 net_start();
 boot_splash();
 rect(0,0,unsigned(fb->width),unsigned(fb->height),0x000000);
 if constexpr(JOE_TEST==1){asm volatile("xor %%edx,%%edx; mov $1,%%eax; xor %%ecx,%%ecx; div %%ecx":::"rax","rcx","rdx");}
 if constexpr(JOE_TEST==2){*reinterpret_cast<volatile uint64_t*>(0x400000000000ull)=1;}
 clear_console();say("MOKI 64 " MOKI_VERSION "\nNo Windows. No Gates. No Problems.\nPgUp/PgDn: scrollback. HELP: commands.\n\n");
 log("CONSOLE: full-display DOS grid, 500 scrollback rows\n");keyboard_init();pointer_init();usb_boot();touchpad_boot();userland::fpu_start();tls::start();timer_start();shell();
}
extern "C" void* memset(void*p,int v,size_t n){auto b=static_cast<uint8_t*>(p);for(size_t i=0;i<n;++i)b[i]=uint8_t(v);return p;}
extern "C" void* memcpy(void*d,const void*s,size_t n){auto a=static_cast<uint8_t*>(d);auto b=static_cast<const uint8_t*>(s);for(size_t i=0;i<n;++i)a[i]=b[i];return d;}
extern "C" void* memmove(void*d,const void*s,size_t n){auto a=static_cast<uint8_t*>(d);auto b=static_cast<const uint8_t*>(s);if(a<b){for(size_t i=0;i<n;++i)a[i]=b[i];}else{while(n){--n;a[n]=b[n];}}return d;}
extern "C" int memcmp(const void*a,const void*b,size_t n){auto x=static_cast<const uint8_t*>(a);auto y=static_cast<const uint8_t*>(b);for(size_t i=0;i<n;++i)if(x[i]!=y[i])return x[i]<y[i]?-1:1;return 0;}
