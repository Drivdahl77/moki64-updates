from pathlib import Path
import subprocess
s=Path('kernel/desktop.inc').read_text()
pointer=Path('kernel/pointer.inc').read_text()
code=pointer[pointer.index('constexpr unsigned pointer_width='):]+s[s.index('struct ResizeGrip'):s.index('void paint(){')]
preamble='''#include <cstdint>
#include <cassert>
#include <vector>
struct Frame {void* address;uint64_t pitch;};
int width=640,height=480,pointer_x=0,pointer_y=0;
constexpr int panel=44;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
Window windows[2]={{20,20,500,300,0,0,0,0,true},{100,100,400,200,0,0,0,0}};
int order[]={0,1},drag=-1;
bool menu=false,file_menu=false;
enum class FileDialog {None, Open};
FileDialog file_dialog=FileDialog::None;
bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
void reveal(){}
uint32_t buffer[640*480];Frame frame;Frame*screen=&frame,*fb=&frame;
void rect(int x,int y,int w,int h,uint32_t c){for(int yy=y;yy<y+h&&yy<height;++yy)for(int xx=x;xx<x+w&&xx<width;++xx)if(xx>=0&&yy>=0)((uint32_t*)fb->address)[yy*width+xx]=c;}
'''
preamble += """void box(int x,int y,int w,int h,uint32_t c){rect(x,y,w,h,c);}
"""
main='''int main(){std::vector<uint32_t> v(width*height);screen->address=v.data();screen->pitch=width*4;
for(int i=0;i<width*height;++i)buffer[i]=v[i]=i+1;
auto point=[](int x,int y){pointer_x=x;pointer_y=y;return resize_grip();};
assert(point(20,20).x==-1&&point(20,20).y==-1);
assert(point(250,20).x==0&&point(250,20).y==-1);
assert(point(519,110).x==1&&point(519,110).y==0);
assert(point(519,319).x==1&&point(519,319).y==1);
assert(point(250,100).window==-1);
windows[1].open=true;
assert(point(250,100).window==1);
windows[1].max=true;
assert(point(250,100).window==-1);
windows[1].open=false;
menu=true;
assert(point(519,319).window==-1);
menu=false;
resizing=point(519,319);resize_start=windows[0];resize_x=519;resize_y=319;
point(539,349);update_resize();
assert(windows[0].w==520&&windows[0].h==330);
point(0,0);update_resize();
assert(windows[0].w==360&&windows[0].h==190);
point(639,479);update_resize();
assert(windows[0].w==620&&windows[0].h==416);
resizing={};
point(20,20);resizing=resize_grip();resize_start=windows[0];resize_x=20;resize_y=20;
point(40,50);update_resize();
assert(windows[0].x==40&&windows[0].y==50&&windows[0].w==600&&windows[0].h==386);
windows[0].open=false;
for(ResizeGrip grip : {ResizeGrip{},ResizeGrip{0,1,0},ResizeGrip{0,0,1},
                         ResizeGrip{0,1,1},ResizeGrip{0,1,-1}}){
 resizing=grip;
 for(int y : {0,8,100,479})for(int x : {0,8,100,639}){
  point(x,y);move_pointer();
  assert(v[y*width+x]==(grip.window<0?0xffffff:0));
  restore_pointer();
  for(int i=0;i<width*height;++i)assert(v[i]==buffer[i]);
 }
}
}'''
Path('/tmp/cursor-test.cpp').write_text(preamble+code+main)
subprocess.run(['g++','-fsanitize=address,undefined','-g','/tmp/cursor-test.cpp','-o','/tmp/cursor-test'],check=True)
subprocess.run(['/tmp/cursor-test'],check=True)
print('PASS resize hit testing, geometry limits, cursor colors and restoration at screen edges; ASan/UBSan')
