from pathlib import Path
import subprocess,tempfile
s=Path('kernel/desktop.inc').read_text()
k=Path('kernel/main.cpp').read_text()
pre=r'''
#include <cstdint>
#include <cassert>
#include <vector>
#include <string>
uint64_t now=0,step=2000000;unsigned pit_polls=0;uint8_t port61=0;
namespace perf {uint64_t ticks(){uint64_t t=now;now+=step;return t;}}
uint8_t in(unsigned p){if(p==0x61)return ++pit_polls>=2?32:0;return 0;}
void out(unsigned p,uint8_t b){if(p==0x61)port61=b;}
void log(const char*){}
uint64_t double_click_ticks=0,last_click=0;int last_row=-1;
'''
pre+=r"""
uint16_t click_timer_port=0;uint64_t release_second=0,wall=30;bool acpi=false;
uint32_t port_read32(uint16_t){return perf::ticks();}
uint64_t clock_now(){return wall;}
uint32_t lpc_register(unsigned offset){return !acpi?0:offset==0?0x29188086u:offset==0x44?0x80:0x601;}
"""
pre+=s[s.index('uint64_t click_time()'):s.index('// Measure TSC')]
cal=s[s.index('void calibrate_click_timer()'):s.index('const char* dialog_title')]
stubs=r'''
struct Window {int x=0,y=0,w=720,h=470;bool open=true,hidden=false,max=false;};
Window windows[2];int order[2]={1,0},focus=0,drag=-1,dragx=0,dragy=0,hover=-1;
int pointer_x=20,pointer_y=130,width=1024,height=768,panel=44;unsigned pointer_buttons=0,last_buttons=0;
bool dirty=false,menu=false,drive_b=false;int menu_item=0,selected=0,top=0;unsigned count=5;char path[100];int opens=0;
bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
bool browser_visible=false;void browser_content(Window&,bool){}void launch(int){}void focus_window(int i){focus=i;}void maximize(Window&){}void copystr(char*,const char*,unsigned){}void refresh(){reset_click();}void up(){reset_click();}void reveal(){}
void open_item(){++opens;refresh();selected=0;}
'''
pe=s[s.index('void pointer_event()'):s.index('void keyboard(char c)')]
main=r'''
void press(int row){pointer_y=128+row*24;pointer_buttons=1;pointer_event();pointer_buttons=0;pointer_event();}
int main(){
 for(uint64_t frequency:{1000000000ull,3000000000ull,5000000000ull}){
 step=frequency/50;pit_polls=0;calibrate_click_timer();assert(double_click_ticks==frequency*6/5);step=0;
 opens=0;reset_click();selected=0;now=100;press(2);now+=frequency;press(2);assert(opens==1);
 reset_click();pointer_y=128+2*24;pointer_buttons=1;pointer_event();
 now+=frequency*2;pointer_buttons=0;pointer_event();
 now+=frequency/15;press(2);assert(opens==2);opens=1;
 // The second click must not carry into the new folder's matching row.
 now+=frequency/10;press(0);assert(opens==1);now+=frequency/10;press(0);assert(opens==2);
 reset_click();now+=frequency;press(1);now+=frequency*13/10;press(1);assert(opens==2);
 reset_click();press(2);now+=frequency/10;press(3);assert(opens==2);
 reset_click();press(2);pointer_y=50;pointer_x=400;pointer_buttons=1;pointer_event();pointer_buttons=0;pointer_event();pointer_x=20;now+=frequency/10;press(2);assert(opens==2);
 }
 acpi=true;step=1;calibrate_click_timer();step=0;
 assert(click_timer_port==0x608&&double_click_ticks==4295454);
 reset_click();opens=0;now=0xffff00;press(2);now+=286364;press(2);assert(opens==1);
 reset_click();press(2);now+=4400000;press(2);assert(opens==1);
 reset_click();press(2);now+=0x1000000+100;wall+=5;press(2);assert(opens==1);
}
'''
# Test actual key decoder including extended make/break and interleaved mouse bytes.
key=k[k.index('char key(){'):k.index('bool equal(')]
kp=r'''
#include <cstdint>
#include <cassert>
#include <deque>
std::deque<uint8_t> input;bool mouse=false,pointer_ready=true,key_ctrl=false,key_alt=false,key_shift=false;int packets=0;
uint8_t in(unsigned p){if(p==0x64)return input.empty()?0:(mouse?33:1);auto b=input.front();input.pop_front();return b;}
void pointer_byte(uint8_t){++packets;}
'''
km=r'''
int main(){input={0xe0,0x1c,0xe0,0x9c,0x1c,0x9c};assert(key()==0);assert(key()=='\n');assert(key()==0);assert(key()==0);assert(key()=='\n');assert(key()==0);
input={0xe0};assert(key()==0);mouse=true;input={8};assert(key()==0&&packets==1);mouse=false;input={0x1c};assert(key()=='\n');input={0xe0,0x48};assert(key()==0);assert(key()==1);}
'''
with tempfile.TemporaryDirectory() as d:
 for name,source in [('clicks',pre+cal+stubs+pe+main),('keys',kp+key+km)]:
  p=Path(d)/name;p.with_suffix('.cpp').write_text(source)
  subprocess.run(['g++','-std=c++20','-fsanitize=address,undefined','-g',str(p.with_suffix('.cpp')),'-o',str(p)],check=True)
  subprocess.run([str(p)],check=True)
print('PASS actual click handler: calibrated 1,200 ms at 1/3/5 GHz, timely/late/different-row clicks, navigation reset, intervening toolbar click; actual key decoder: both Enter keys, release, mouse interleaving, arrow key; ASan/UBSan')
