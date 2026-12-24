"""Exercise actual logo/console drawing, including scroll and CLS, in a framebuffer."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'kernel/main.cpp').read_text()
code='''#include <cstdint>
#include <cstddef>
#include <cassert>
#include <vector>
#include <fstream>
#include "logo_dimensions.h"
struct Frame {void* address; unsigned width,height,pitch; unsigned red_mask_shift=16,green_mask_shift=8,blue_mask_shift=0;};
Frame* fb;
'''+s[s.index('uint32_t color('):s.index('void boot_splash(){')]+s[s.index('constexpr unsigned cw='):s.index('void say(')]+'''
int main(){
 for(unsigned width:{640u,1024u}){
 std::vector<uint32_t> data(width*768,0x101b2c);Frame frame{data.data(),width,768,width*4};fb=&frame;
 console_logo();auto header=std::vector<uint32_t>(data.begin(),data.begin()+width*154);
 unsigned changed=0;for(auto p:header)changed+=p!=0x101b2c;assert(changed>10000);
 clear_console();for(unsigned i=0;i<5000;++i)console_char('a');cursor(true);cursor(false);clear_console();
 assert(std::vector<uint32_t>(data.begin(),data.begin()+width*154)==header);
 assert(cols>0&&rows>0);
 }
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['gcc','-c','arch/x86_64/logo.S','-o',str(p/'logo.o')],cwd=r,check=True)
 subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror','-Ikernel',str(p/'test.cpp'),str(p/'logo.o'),'-o',str(p/'test')],cwd=r,check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS actual framebuffer logo at 640/1024 pixels; header survives scrolling, cursor drawing and CLS')
