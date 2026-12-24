"""Exercise actual font drawing and scancode decoder with mocked hardware ports."""
from pathlib import Path
import tempfile, subprocess
r=Path(__file__).resolve().parents[1]
s=(r/'kernel/main.cpp').read_text()
font=s[s.index('struct Glyph'):s.index('extern "C" const uint8_t mokie_logo_start')]
key=s[s.index('char key(){'):s.index('bool equal(')]
code=r'''#include <cstdint>
#include <cassert>
#include <set>
#include <utility>
std::set<std::pair<unsigned,unsigned>> pixels;
void rect(unsigned x,unsigned y,unsigned,unsigned,uint32_t){pixels.emplace(x,y);}
uint8_t scan;uint8_t in(uint16_t p){return p==0x64?1:scan;}
'''+font+key+r'''
char press(uint8_t s){scan=s;return key();}
int main(){
 for(char c='a';c<='z';++c){char low[]={c,0},upper[]={char(c-32),0};pixels.clear();text(0,0,low,1,0);auto a=pixels;pixels.clear();text(0,0,upper,1,0);assert(!a.empty()&&a!=pixels);}
 assert(press(30)=='a');press(42);assert(press(30)=='A');press(0xaa);
 press(58);assert(press(30)=='A');press(58);assert(press(30)=='A');press(0xba);
 press(54);assert(press(30)=='a');assert(press(2)=='!');press(0xb6);assert(press(2)=='1');
 press(58);press(0xba);assert(press(30)=='a');
 press(42);press(54);press(0xaa);assert(press(30)=='A');press(0xb6);assert(press(30)=='a');
 press(0xe0);assert(press(0x48)==1);press(0xe0);assert(press(0xc8)==0);
 for(auto c:{0xe1,0x1d,0x45,0xe1,0x9d,0xc5})assert(press(c)==0);
 assert(press(30)=='a');
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS actual font/keyboard: all 26 lowercase glyphs differ; both Shift keys; Caps repeat/release; Shift XOR Caps; punctuation; extended arrow/release; Pause sequence')
