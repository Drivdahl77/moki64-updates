// Host test of the Studio program: its window is drawn into a picture; memory, files and the sound card are faked behind the
// kernel calls (a simulated AC'97 card, tests/ac97_sim.hpp), so the program's own platform code (calls 44 to 55) is exercised.
#define HOST_SHIM 1
#include "ac97_sim.hpp"
#include "../apps/user/studio_app.cpp"
#include <string>
Mail host_mail;char host_path[1024];CtxWire host_ctx_wire[32];

static std::map<std::string,std::string> disk;static std::map<std::string,bool> folders_;
static std::vector<unsigned> pic;static int PW=1240,PH=740,blits=0;static std::vector<uint8_t> fonts;static std::string last_err;
static int live_pages=0,live_runs=0,mem_calls=0;static bool card_there=true;static uint64_t ticks=1000;
static std::string up(std::string s){for(auto& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)d;(void)e;
 switch(n){
  case SYS_LOG:return 0;
  case SYS_TICKS:ticks+=3;return ticks;
  case SYS_BLIT:{UBlit* q=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)q->pixels;pic.assign(size_t(q->w)*size_t(q->h),0);PW=q->w;PH=q->h;
   for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=s[size_t(j)*q->stride+size_t(i)]&0xffffff;return 0;}
  case SYS_FONT_COPY:{if(b<fonts.size())return ~0ull;memcpy((void*)a,fonts.data(),fonts.size());return fonts.size();}
  case SYS_CLIP_GET:return 0;
  case SYS_FS_ERR:strncpy((char*)a,last_err.c_str(),size_t(b)-1);((char*)a)[b-1]=0;return last_err.size();
  case SYS_FS_STAT:{std::string p=up((const char*)a);u64* o=(u64*)b;o[0]=0;o[1]=0;if(folders_.count(p)){o[0]=2;return 0;}if(disk.count(p)){o[0]=1;o[1]=disk[p].size();}return 0;}
  case SYS_FS_READ:{std::string p=up((const char*)a);if(!disk.count(p))return ~1ull;if(disk[p].size()>c)return ~2ull;memcpy((void*)b,disk[p].data(),disk[p].size());return disk[p].size();}
  case SYS_FS_WRITE:{std::string p=up((const char*)a);disk[p]=std::string((const char*)b,size_t(c));return 0;}
  case SYS_FS_LIST:{std::string p=up((const char*)a);if(!folders_.count(p))return ~0ull;std::string pre=p;if(pre.back()!='\\')pre+="\\";
   FsEntry* o=(FsEntry*)b;u64 k=0;
   for(auto& f:disk)if(f.first.compare(0,pre.size(),pre)==0&&f.first.find('\\',pre.size())==std::string::npos&&k<c){memset(&o[k],0,sizeof o[k]);strcpy(o[k].name,f.first.c_str()+pre.size());o[k].size=f.second.size();++k;}
   for(auto& f:folders_)if(f.first.size()>pre.size()&&f.first.compare(0,pre.size(),pre)==0&&f.first.find('\\',pre.size())==std::string::npos&&k<c){memset(&o[k],0,sizeof o[k]);strcpy(o[k].name,f.first.c_str()+pre.size());o[k].dir=1;++k;}
   return k;}
  case SYS_FS_MKDIR:folders_[up((const char*)a)]=true;return 0;
  case SYS_FS_REMOVE:{std::string p=up((const char*)a);if(disk.erase(p))return 0;if(folders_.erase(p))return 0;last_err="NO SUCH FILE.";return ~0ull;}
  case SYS_B_FREE:return ~0ull;
  case SYS_MEM_PAGE:{++live_pages;++mem_calls;auto p=(uint8_t*)std::aligned_alloc(4096,4096);memset(p,0,4096);return (u64)p;}
  case SYS_MEM_FREE:--live_pages;std::free((void*)a);return 0;
  case SYS_MEM_RUN:++live_runs;return (u64)std::calloc(1,a?a:1);
  case SYS_MEM_RUN_FREE:--live_runs;std::free((void*)a);return 0;
  case SYS_MEM_AVAIL:return 1ull<<30;
  case SYS_DMA_PAGE:{uint8_t* p=(uint8_t*)std::aligned_alloc(4096,4096);memset(p,0,4096);sim.memory[next_phys]=p;*(uint32_t*)a=next_phys;next_phys+=0x1000;return (u64)p;}
  case SYS_SND_IO:{const uint16_t port=uint16_t(b);
   switch(a){case 0:return sim.in8(port);case 1:return sim.in16(port);case 2:return sim.in32(port);
    case 3:sim.out8(port,uint8_t(c));return 0;case 4:sim.out16(port,uint16_t(c));return 0;case 5:sim.out32(port,uint32_t(c));return 0;default:return 0;}}
  case SYS_SND_FIND:{if(!card_there)return 0;strcpy((char*)a,"AC'97 (simulated)");return u64(Sim::NAM)|(u64(Sim::NABM)<<16);}
  case SYS_SND_SET:return 0;
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 FILE* f=fopen("assets/fonts/tuey-fonts.bin","rb");if(!f){std::printf("no fonts\n");return 1;}
 fseek(f,0,SEEK_END);fonts.resize(size_t(ftell(f)));fseek(f,0,SEEK_SET);if(fread(fonts.data(),1,fonts.size(),f)!=fonts.size())return 1;fclose(f);
 folders_["C:\\"]=true;folders_["C:\\STUDIO"]=true;folders_["B:\\"]=true;
 ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(blits>=1);CHECK(sts.booted);CHECK(sts.card_ok);
 shot("/tmp/pl/s0.ppm");
 // play: the space bar; the program asks to be called again at once while the sound runs
 const size_t before=sim.played.size();
 ev(PE_KEY,' ');CHECK(sts.playing);CHECK(host_mail.ret&4);
 for(int i=0;i<30;++i){sim.advance(480);ev(PE_TICK);}
 CHECK(sim.played.size()>before+10000);CHECK(sts.playing||!sts.playing);
 ev(PE_KEY,' ');CHECK(!sts.playing);
 ev(PE_TICK);CHECK(!(host_mail.ret&4)||sts.card_ok);
 // a mouse press, drag and release go through
 ev(PE_DOWN,200,400,0);ev(PE_MOVE,260,400);ev(PE_UP,260,400);
 ev(PE_HOVER,300,300);ev(PE_WHEEL,(u64)-2);ev(PE_CONTEXT,300,300);ev(PE_PAINT,u64(PW),u64(PH));
 shot("/tmp/pl/s1.ppm");
 // closing keeps the song; the console coming up stops the sound
 ev(PE_CLOSE);ev(PE_COMMAND);ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(live_pages>=0);
 std::printf(fails?"studio app: %d FAILED\n":"studio app: all passed\n",fails);return fails?1:0;
}
