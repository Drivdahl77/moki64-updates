// Draws the twelve court cards into a picture (build/faces.ppm) to look at, and checks nothing leaves the picture.
#define HOST_SHIM 1
#include "../apps/user/solitaire_app.cpp"
#include <cstdio>
#include <vector>
#include <cstring>
Mail host_mail;
#ifndef SHOT_W
#define SHOT_W 1000
#define SHOT_H 760
#endif
static std::vector<unsigned> pic;static const int PW=SHOT_W,PH=SHOT_H;static bool bad=false;static long boxes=0,blits=0;
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 if(n==SYS_BOX){++boxes;int x=int(a),y=int(b),w=int(c),h=int(d);if(x<-4||y<0||x+w>PW+4||y+h>PH+4)bad=true;
  for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=unsigned(e);return 0;}
 if(n==SYS_TEXT){UText* t=(UText*)a;int len=int(strlen(t->text));for(int j=t->y-10;j<t->y;++j)for(int i=t->x;i<t->x+len*8;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=t->color;return 0;}
 if(n==SYS_TEXTW){UText* t=(UText*)a;return unsigned(strlen(t->text)*8);}
 if(n==SYS_BLIT){UBlit* b=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)b->pixels;if(b->x<0||b->y<0||b->x+b->w>PW||b->y+b->h>PH)bad=true;
  for(int j=0;j<b->h;++j)for(int i=0;i<b->w;++i){const unsigned p=s[size_t(j)*b->stride+size_t(i)];const int X=b->x+i,Y=b->y+j;if((p>>24)==255&&X>=0&&Y>=0&&X<PW&&Y<PH)pic[size_t(Y)*PW+size_t(X)]=p&0xffffff;}
  return 0;}
 if(n==SYS_METRICS)return (14ul<<16)|4;
 return 0;
}
int main(){
 pic.assign(size_t(PW)*PH,0x195d32);
 host_mail.type=PE_PAINT;host_mail.a=PW;host_mail.b=PH;app_event();      // sets up the layout
 auto draw_all=[&]{pic.assign(size_t(PW)*PH,0x195d32);int n=0;
  for(int s=0;s<4;++s)for(int r=10;r<13;++r){const int col=n%6,row=n/6;++n;draw_face(20+col*(CW+10),20+row*(CH+10),s*13+r,true);}};
 // 1) with the window canvas (each panel is made once, then one call puts it on the window)
 boxes=0;blits=0;draw_all();const long boxes_first=boxes,blits_first=blits;
 const std::vector<unsigned> with_canvas=pic;
 boxes=0;blits=0;draw_all();const long boxes_again=boxes;       // 2) the same again: panels come from the cache
 const bool same_again=pic==with_canvas;
 // 3) the old way, box by box: it must look exactly the same
 blit_ok=false;boxes=0;draw_all();const long boxes_old=boxes;
 const bool same_old=pic==with_canvas;
 FILE* f=fopen("build/faces.ppm","wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);
 const bool ok=!bad&&same_again&&same_old&&blits_first==12&&boxes_old>boxes_first+5000&&boxes_again==boxes_first;
 if(ok)std::printf("Court card test passed (box by box: %ld boxes; with the canvas: %ld boxes and %ld pictures for 12 cards)\n",boxes_old,boxes_first,blits_first);
 else std::printf("FACES TEST FAILED (bad=%d again=%d old=%d blits=%ld boxes %ld/%ld/%ld)\n",int(bad),int(same_again),int(same_old),blits_first,boxes_old,boxes_first,boxes_again);
 return ok?0:1;
}
