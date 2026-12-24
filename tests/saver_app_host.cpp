// Host test of the screensaver program: the picture it hands to the kernel (call 17) is captured and looked at.
#define HOST_SHIM 1
#include "../apps/user/saver_app.cpp"
#include <cstdio>
#include <cstring>
#include <vector>
Mail host_mail;
static u64 fake_time=143005;
static std::vector<uint32_t> pic;static int PW=0,PH=0,blits=0;
u64 sys5(u64 nn,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)b;(void)c;(void)d;(void)e;
 if(nn==SYS_BLIT){const UBlit* q=(const UBlit*)a;++blits;PW=q->w;PH=q->h;pic.assign(size_t(q->w)*size_t(q->h),0);
  for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=((const uint32_t*)q->pixels)[size_t(j)*q->stride+size_t(i)];return 0;}
 if(nn==SYS_SAVER_TIME)return fake_time;
 return ~0ull;
}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static void paint(int w,int h,u64 t,u64 look=0){host_mail.type=PE_PAINT;host_mail.a=u64(w);host_mail.b=u64(h);host_mail.c=t;host_mail.d=look;host_mail.ret=1;app_event();}
static unsigned lit(){unsigned n=0;for(uint32_t p:pic)if((p&0xffffff)>0x101010)++n;return n;}
static void save(const char* name){FILE* f=fopen(name,"wb");if(!f)return;fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(uint32_t p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static double change(const std::vector<uint32_t>& a,const std::vector<uint32_t>& b){double t=0;for(size_t i=0;i<a.size()&&i<b.size();++i)for(int sh=0;sh<24;sh+=8){int x=int((a[i]>>sh)&255)-int((b[i]>>sh)&255);t+=x<0?-x:x;}return t/double(a.size()*3);}
static unsigned diff(const std::vector<uint32_t>& a,const std::vector<uint32_t>& b){unsigned n=0;for(size_t i=0;i<a.size()&&i<b.size();++i)if(a[i]!=b[i])++n;return n;}
int main(){
 paint(1366,768,1000);
 CHECK(blits==1&&PW==1366&&PH==768&&host_mail.ret==0);
 bool solid=true,distinct=false;for(uint32_t p:pic){if((p>>24)!=0xff)solid=false;if(p!=pic[0])distinct=true;}
 CHECK(solid&&distinct);                                   // every pixel opaque, and not one flat color
 unsigned bright=0;for(uint32_t p:pic){unsigned r=(p>>16)&255,g=(p>>8)&255,b=p&255;if(r>110||g>100||b>200)++bright;}
 CHECK(bright==0);                                         // a dark, restful picture
 const std::vector<uint32_t> first=pic;
 paint(1366,768,1001);CHECK(change(first,pic)<4.0);           // one tick later it has hardly moved
 paint(1366,768,3000);CHECK(change(first,pic)>8.0);           // some seconds later it has drifted
 FILE* f=fopen("/tmp/saver.ppm","wb");if(f){fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(uint32_t p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
 paint(1920,1080,5);CHECK(PW==1920&&PH==1080);
 paint(640,480,7);CHECK(PW==640&&PH==480);
 paint(3,2,9);CHECK(PW==3&&PH==2);
 paint(4000,3000,9);CHECK(PW==1920&&PH==1080);              // never more than the picture it has room for
 int before=blits;paint(0,0,1);CHECK(blits==before);
 // stars: a dark sky with bright dots that move
 paint(1366,768,10,1);{unsigned a=lit();CHECK(a>100&&a<20000);const std::vector<uint32_t> p1=pic;for(int i=0;i<20;++i)paint(1366,768,20+u64(i)*8,1);CHECK(diff(p1,pic)>100);save("/tmp/saver-stars.ppm");}
 // clock: lit digits, in different places later, and nothing when the clock is not set
 paint(1366,768,10,2);{unsigned a=lit();CHECK(a>2000&&a<400000);const std::vector<uint32_t> c1=pic;paint(1366,768,2000,2);CHECK(diff(c1,pic)>1000);save("/tmp/saver-clock.ppm");}
 fake_time=~0ull;paint(1366,768,10,2);CHECK(PW==1366);fake_time=1000000+93000;paint(1366,768,10,2);CHECK(lit()>1000);fake_time=143005;
 paint(640,480,99999,2);CHECK(lit()>500);paint(1920,1080,123456789,2);CHECK(lit()>2000);
 // logo: the name draws, bounces inside the screen, and changes color when it bounces
 paint(1366,768,10,3);{unsigned a=lit();CHECK(a>3000&&a<200000);save("/tmp/saver-logo.ppm");}
 for(u64 t=0;t<20000;t+=37){paint(1366,768,t,3);CHECK(lit()>3000);}   // never off the screen
 paint(640,480,500,3);CHECK(lit()>1500);paint(3,2,5,3);paint(3,2,5,2);paint(3,2,5,1);
 // an unknown look is the waves
 paint(800,600,5,9);CHECK(lit()>1000);
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("Screensaver program host tests passed\n");return 0;
}
