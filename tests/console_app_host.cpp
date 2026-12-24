// Host test of the Console program: the kernel behind calls 97 to 101 and the drawing calls is pretended.
#define HOST_SHIM 1
#include "../apps/user/console_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
Mail host_mail;
static std::vector<std::string> lines={"C:\\> "};            // the kernel's scrolling text, oldest first (the last is the prompt line)
static std::vector<std::string> hist;static bool busy_=false;
static std::vector<std::string> submitted;static std::vector<int> overflows;
static int boxes=0;static std::vector<std::string> drawn;  // text drawn with call 100, one entry per call
u64 sys5(u64 nn,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)e;
 switch(nn){
  case SYS_CON_SUBMIT:{submitted.push_back(std::string((const char*)a,b));overflows.push_back(int(c));return 0;}
  case SYS_CON_FETCH:{if(a>=lines.size())return ~0ull;const std::string& s=lines[lines.size()-1-a];uint8_t* o=(uint8_t*)b;
   for(size_t i=0;i<s.size();++i){o[i]=uint8_t(s[i]);o[256+i]=uint8_t(i%3);}return s.size();}
  case SYS_CON_INFO:{uint32_t* o=(uint32_t*)a;o[0]=uint32_t(lines.size());o[1]=busy_?1:0;o[2]=uint32_t(hist.size());o[3]=0;return 0;}
  case SYS_CON_ROW:{std::string t;for(u64 i=0;i<e;++i)t+=char(((const uint8_t*)c)[i]&0x7f);(void)d;drawn.push_back(t);return 0;}
  case SYS_CON_HISTORY:{if(a>=hist.size())return ~0ull;strcpy((char*)b,hist[a].c_str());return hist[a].size();}
  case SYS_BOX:++boxes;return 0;
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static void type(const char* s){for(;*s;++s)ev(PE_KEY,u64(uint8_t(*s)));}
static std::string typed(){return std::string(in,n);}
static std::string all_drawn(){std::string t;for(auto& s:drawn)t+=s+"|";return t;}
static void paint_t(int w=800,int h=500,u64 focus=1){drawn.clear();boxes=0;ev(PE_PAINT,u64(w),u64(h),focus);}
int main(){
 // typing and editing
 type("HELP");CHECK(typed()=="HELP"&&pos==4);
 paint_t();CHECK(all_drawn().find("C:\\> HELP ")!=std::string::npos);   // the typed words follow the prompt, with a place for the cursor
 CHECK(boxes>=2);                                                         // the black background and the cursor
 ev(PE_KEY,27);CHECK(n==0);
 type("DIX");ev(PE_KEY,8);type("R");CHECK(typed()=="DIR");
 ev(PE_KEY,3);ev(PE_KEY,3);type("A");CHECK(typed()=="DAIR");
 ev(PE_KEY,5);type("_");CHECK(typed()=="_DAIR");ev(PE_KEY,6);CHECK(pos==n);
 ev(PE_KEY,5);ev(PE_KEY,7);CHECK(typed()=="DAIR");
 ev(PE_KEY,11);ev(PE_KEY,5);type("XY");CHECK(typed()=="XYIR");ev(PE_KEY,11);   // overwrite, then insert again
 ev(PE_KEY,27);
 // Enter hands the line over and empties the box
 type("DIR");ev(PE_KEY,'\n');
 CHECK(submitted.size()==1&&submitted[0]=="DIR"&&overflows[0]==0&&n==0&&pos==0);
 // history: Up and Down ask the kernel; the line being typed comes back on the way down
 hist={"HELP","MANY"};
 type("x");ev(PE_KEY,1);CHECK(typed()=="MANY");ev(PE_KEY,1);CHECK(typed()=="HELP");ev(PE_KEY,1);CHECK(typed()=="HELP");
 ev(PE_KEY,2);CHECK(typed()=="MANY");ev(PE_KEY,2);CHECK(typed()=="x");ev(PE_KEY,27);
 // overlong input
 for(int i=0;i<1100;++i)type("z");CHECK(n==1023&&overflow);
 ev(PE_KEY,'\n');CHECK(submitted.size()==2&&submitted[1].size()==1023&&overflows[1]==1&&n==0&&!overflow);
 // scrolling: PgUp and PgDn, the wheel, and typing returns to the bottom
 for(int i=0;i<150;++i)lines.push_back("line "+std::to_string(i));lines.push_back("C:\\> ");
 paint_t();CHECK(all_drawn().find("line 149")!=std::string::npos);
 ev(PE_WHEEL,2);CHECK(scroll==6);
 paint_t();CHECK(all_drawn().find("line 149")==std::string::npos);
 ev(PE_KEY,12);CHECK(scroll>6);ev(PE_KEY,13);ev(PE_KEY,13);ev(PE_KEY,13);CHECK(scroll==0);
 ev(PE_WHEEL,u64(int64_t(-5)));CHECK(scroll==0);
 ev(PE_WHEEL,500);paint_t();CHECK(scroll>0&&scroll<=int(lines.size()));   // pulled back to the text that exists
 type("a");CHECK(scroll==0);ev(PE_KEY,27);
 // a running command shows no typed words and no cursor
 type("abc");busy_=true;paint_t();CHECK(all_drawn().find("abc")==std::string::npos);busy_=false;ev(PE_KEY,27);
 // a long line wraps; tiny and huge windows draw without trouble
 lines.push_back(std::string(240,'x'));lines.push_back("C:\\> ");
 paint_t();CHECK(all_drawn().find(std::string(60,'x'))!=std::string::npos);
 paint_t(120,60);paint_t(2000,1200);paint_t(20,20);
 // the cursor only shows while the window has focus
 type("q");paint_t(800,500,0);int unfocused=boxes;paint_t(800,500,1);CHECK(boxes==unfocused+1);
 // keys that belong to the desktop are ignored
 ev(PE_KEY,17);ev(PE_KEY,14);CHECK(typed()=="q");
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("Console program host tests passed\n");return 0;
}
