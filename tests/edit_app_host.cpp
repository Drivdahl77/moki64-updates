// Host test of the Edit program: drawing goes into a picture, files into a small fake disk.
#define HOST_SHIM 1
#include "../apps/user/edit_app.cpp"
#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <cstring>
Mail host_mail;
char host_path[1024];
static const int PW=800,PH=600;
static std::vector<unsigned> pic;static bool bad=false;static int quits=0;static std::string title,clip;
static std::map<std::string,std::string> disk;
static std::string last_err;
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 switch(n){
 case SYS_BOX:{int x=int(a),y=int(b),w=int(c),h=int(d);if(x<0||y<0||x+w>PW||y+h>PH)bad=true;
  for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=unsigned(e);return 0;}
 case SYS_TEXT:{UText* t=(UText*)a;int len=int(strlen(t->text));for(int j=t->y-10;j<t->y;++j)for(int i=t->x;i<t->x+len*7;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=t->color;return 0;}
 case SYS_MONO:{UMono* t=(UMono*)a;if(t->x<0||t->x+t->len*10>PW||t->y<0||t->y+20>PH)bad=true;
  for(int k=0;k<t->len;++k)if(t->text[k]!=' ')for(int j=t->y+4;j<t->y+16;++j)for(int i=t->x+k*10+2;i<t->x+k*10+8;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=t->color;return 0;}
 case SYS_CLIP_PUT:clip.assign((const char*)a,size_t(b));return 0;
 case SYS_CLIP_GET:{size_t k=clip.size()<b?clip.size():size_t(b);memcpy((void*)a,clip.data(),k);return k;}
 case SYS_FILE_READ:{auto it=disk.find((const char*)a);if(it==disk.end())return ~1ul;if(it->second.size()>b)return ~2ul;memcpy((void*)b,it->second.data(),it->second.size());return it->second.size();}
 case SYS_FILE_WRITE:disk[(const char*)a]=std::string((const char*)b,size_t(c));return 0;
 case SYS_TITLE:title.assign((const char*)a,size_t(b));return 0;
 case SYS_QUIT:++quits;return 0;
 case SYS_ERRTEXT:((char*)a)[0]=0;return 0;
 }
 return 0;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;app_event();}
static void key(char c,unsigned mods=0){ev(PE_KEY,(u64)(unsigned char)c,mods);}
static void type(const char* s){for(;*s;++s)key(*s=='\n'?'\n':*s);}
static void repaint(){pic.assign(size_t(PW)*PH,0);ev(PE_PAINT,PW,PH);}
static std::string body(){return std::string(edb.text,edb.len);}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static void open_file(const char* p){strcpy(host_path,p);}
int main(){
 pic.assign(size_t(PW)*PH,0);
 repaint();CHECK(!bad);CHECK(title=="Untitled - Edit");
 type("hello world\nsecond line");CHECK(body()=="hello world\nsecond line");CHECK(title=="Untitled * - Edit");
 key(1);key(5);CHECK(ed.cur==0);                                   // up, home
 key('x',MOD_CTRL);                                                // nothing selected
 key(6,MOD_SHIFT);CHECK(ed.cur==11&&ed.anchor==0);                // shift+end selects the first line
 key('c',MOD_CTRL);CHECK(clip=="hello world");
 key(6);key('v',MOD_CTRL);CHECK(body()=="hello worldhello world\nsecond line");
 key('z',MOD_CTRL);CHECK(body()=="hello world\nsecond line");
 key('y',MOD_CTRL);CHECK(body()=="hello worldhello world\nsecond line");
 key('z',MOD_CTRL);
 // save as
 key('w',MOD_CTRL);CHECK(ed.mode==M_SAVEAS);type("C:\\DOCS\\A.TXT");key('\n');CHECK(ed.mode==M_TEXT);CHECK(disk["C:\\DOCS\\A.TXT"]=="hello world\nsecond line");CHECK(title=="A.TXT - Edit");
 repaint();CHECK(!bad);shot("build/edit1.ppm");
 // find and go to
 key('f',MOD_CTRL);type("SEC");key('\n');CHECK(has_sel()&&ed.anchor==12&&ed.cur==15);
 key(19);CHECK(ed.anchor==12);                                     // F3 wraps to the same one
 key('g',MOD_CTRL);type("1");key('\n');CHECK(ed.cur==0);
 // tabs and auto-indent
 key(6);key('\n');type("  x");key('\n');CHECK(body().find("\n  x\n  ")!=std::string::npos);
 key('\t');
 // load with Windows line endings, change, save: still Windows line endings
 key('s',MOD_CTRL);
 disk["C:\\W.TXT"]="a\r\nb\r\n";open_file("C:\\W.TXT");ev(PE_OPEN);CHECK(host_mail.ret==1);CHECK(body()=="a\nb\n"&&ed.crlf);
 key(6,MOD_CTRL);type("c");key('s',MOD_CTRL);CHECK(disk["C:\\W.TXT"]=="a\r\nb\r\nc");
 // a missing file starts empty and is made on save
 open_file("C:\\NEW.TXT");ev(PE_OPEN);CHECK(host_mail.ret==1&&body()==""&&ed.has_name);type("hi");key('s',MOD_CTRL);CHECK(disk["C:\\NEW.TXT"]=="hi");
 // opening another file while there are unsaved changes is refused
 type("x");open_file("C:\\W.TXT");ev(PE_OPEN);CHECK(host_mail.ret==0&&body()=="hix");
 // closing with changes asks; N closes, Esc keeps
 ev(PE_CLOSE);CHECK(ed.mode==M_CLOSE&&quits==0);key(27);CHECK(ed.mode==M_TEXT);
 ev(PE_CLOSE);key('y');CHECK(quits==1&&disk["C:\\NEW.TXT"]=="hix");
 key(27);type("q");ev(PE_CLOSE);key('n');CHECK(quits==2&&disk["C:\\NEW.TXT"]=="hix");
 ed.modified=false;ed.mode=M_TEXT;   // (the real program is unloaded after it quits)
 // a file with zero bytes or a binary file
 disk["C:\\Z.BIN"]=std::string("ab\0cd",5);open_file("C:\\Z.BIN");ev(PE_OPEN);key(27);CHECK(body()==""&&!ed.has_name);
 // big file refused
 disk["C:\\BIG.TXT"]=std::string(edt::cap+1,'x');open_file("C:\\BIG.TXT");ev(PE_OPEN);CHECK(body()==""&&!ed.has_name);
 // a long document: scrolling, wheel, page keys, painting stays inside the window
 {std::string t;for(int i=0;i<500;++i){t+="line number ";t+=std::to_string(i);t+=" with a rather long tail that goes past the right edge of the window and keeps going on and on to test scrolling";t+="\n";}
  disk["C:\\LONG.TXT"]=t;open_file("C:\\LONG.TXT");ev(PE_OPEN);CHECK(ed.top==0);
  key(13);CHECK(ed.cur>0&&ed.top>0);key(13);key(12);repaint();CHECK(!bad);
  ev(PE_WHEEL,(u64)(long)-5);repaint();CHECK(!bad);key(6,MOD_CTRL);repaint();CHECK(!bad&&ed.top>400);shot("build/edit2.ppm");
  key(1);key(6);repaint();CHECK(!bad&&ed.left>0);key(5);repaint();CHECK(ed.left==0);
  key(5,MOD_CTRL);CHECK(ed.cur==0);
  // mouse: click, drag
  ev(PE_DOWN,300,32+20*3,0);CHECK(ed.capture);ev(PE_MOVE,420,32+20*5);ev(PE_UP,420,32+20*5);CHECK(!ed.capture&&has_sel()&&edb.line_of(ed.cur)==5&&edb.line_of(ed.anchor)==3);repaint();CHECK(!bad);shot("build/edit3.ppm");
 }
 // a big paste
 open_file("C:\\P.TXT");ev(PE_OPEN);clip.assign(20000,'q');key('v',MOD_CTRL);CHECK(edb.len==20000);key('a',MOD_CTRL);key('c',MOD_CTRL);CHECK(clip.size()==20000);key('z',MOD_CTRL);CHECK(edb.len==0);
 // overwrite and delete keys
 open_file("C:\\NEW2.TXT");ev(PE_OPEN);type("abc");key(3);key(3);key(7);CHECK(body()=="ac");key('\b');CHECK(body()=="c");
 key(11);key(5);type("Z");CHECK(body()=="Z");key(11);
 // random keys never break the window rules
 {unsigned s=12345;for(int i=0;i<4000;++i){s=s*1103515245u+12345u;const unsigned r=(s>>8)%40;char c=r<26?char('a'+r):r<30?char(1+(r-26)):r<33?'\n':r<35?'\b':r<36?char(7):r<37?char(12):r<38?char(13):'\t';unsigned m=((s>>20)&3)==0?MOD_SHIFT:0;
   if(c>=1&&c<=4&&((s>>22)&1))m|=MOD_CTRL;key(c,m);if(i%97==0){repaint();CHECK(!bad);}
   if(ed.mode!=M_TEXT)key(27);CHECK(ed.cur<=edb.len&&ed.anchor<=edb.len);}}
 repaint();CHECK(!bad);
 std::printf(fails?"EDIT PROGRAM TESTS FAILED\n":"Edit program tests passed\n");return fails?1:0;
}
