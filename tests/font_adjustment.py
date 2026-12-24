"""Exercise the actual console renderer against bounded host framebuffers."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'kernel/main.cpp').read_text()
console=s[s.index('constexpr unsigned max_cols='):s.index('void say(')]
pre='#include <cstdint>\n#include <cassert>\n#include <vector>\n#include <cstdio>\n#include "console_font.hpp"\n#include "more.hpp"\nnamespace gui{void wc_put(char,bool){}void wc_erase_line(){}void wc_clear(){}}\nchar key(){return 0;}\nbool wc_capture=false;\nstruct Frame {unsigned width,height,pitch;void* address;};\nFrame frame{},*fb=&frame;\nuint32_t color(uint32_t c){return c;}\nvoid rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t c){assert(x+w<=fb->width&&y+h<=fb->height);for(unsigned yy=y;yy<y+h;++yy)for(unsigned xx=x;xx<x+w;++xx)static_cast<uint32_t*>(fb->address)[yy*fb->width+xx]=c;}\n'
post='int main(){for(auto size:{std::pair{1280u,800u},std::pair{1024u,768u},std::pair{640u,480u}}){std::vector<uint32_t> pixels(size.first*size.second);frame={size.first,size.second,size.first*4,pixels.data()};clear_console();assert(cw==10&&ch==20&&cols==size.first/10&&rows==size.second/20);saved_rows=saved_next=0;\nfor(unsigned i=0;i<cols;++i){console_char(\'A\');}assert(cx==0&&cy==1);\nfor(unsigned i=0;i<550;++i){console_char(\'Z\');newline();}assert(saved_rows==500);auto before=pixels;browse(1);assert(pixels!=before);browse(-1);cursor(false);assert(pixels==before);clear_console();for(auto p:pixels)assert(p==0);}\nputs("PASS actual console renderer: 10x20 at 1280x800 (128x40), 1024x768 (102x38), 640x480 (64x24); bounds, wrapping, 500-line ring, PgUp/PgDn pixel restoration and CLS");}\n'
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(pre+console+post)
 subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
