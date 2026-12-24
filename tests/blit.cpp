// Tests for include/blit.hpp: clipping, see-through pixels, blending, colour order, bad requests.
#include "../include/blit.hpp"
#include <cstdio>
#include <vector>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 const int W=40,H=30;
 std::vector<uint32_t> screen(W*H,0);
 // a 4 x 3 picture with a row stride of 6: red, then green, then see-through, then half-blue over the screen
 std::vector<uint32_t> pic(6*3,0xDEADBEEF);
 for(int y=0;y<3;++y){pic[y*6+0]=0xFFFF0000;pic[y*6+1]=0xFF00FF00;pic[y*6+2]=0x00123456;pic[y*6+3]=0x800000FF;}
 for(auto& p:screen)p=0x00102030;
 // normal order: red at bit 16, green at 8, blue at 0
 uint64_t n=blit::copy(screen.data(),W,H,0,0,W,H,16,8,0,10,5,4,3,pic.data(),6);
 CHECK(n==4*3-3);                                           // the see-through column is skipped
 CHECK(screen[5*W+10]==0x00FF0000);CHECK(screen[5*W+11]==0x0000FF00);
 CHECK(screen[5*W+12]==0x00102030);                         // untouched
 // half blue (alpha 128) over 0x102030: red 16 -> 8, green 32 -> 16, blue (255*128+48*127+127)/255 = 152
 CHECK(screen[5*W+13]==((8u<<16)|(16u<<8)|152u));
 CHECK(screen[4*W+10]==0x00102030&&screen[8*W+10]==0x00102030);   // nothing outside the picture
 // a different colour order (blue first): the same picture gives red in the low bits
 std::vector<uint32_t> bgr(W*H,0);
 blit::copy(bgr.data(),W,H,0,0,W,H,0,8,16,0,0,4,3,pic.data(),6);
 CHECK(bgr[0]==0x000000FF&&bgr[1]==0x0000FF00);
 // other bits of a pixel (the top byte of the screen word) are kept
 std::vector<uint32_t> hi(W*H,0xAB000000u);
 blit::copy(hi.data(),W,H,0,0,W,H,16,8,0,0,0,2,1,pic.data(),6);
 CHECK(hi[0]==0xABFF0000u);
 // clipping: to the clip rectangle, and to the screen
 std::fill(screen.begin(),screen.end(),0u);
 n=blit::copy(screen.data(),W,H,11,5,2,10,16,8,0,10,5,4,3,pic.data(),6);
 CHECK(n==3);                                               // columns 11 and 12 only: green is drawn (3 rows), the see-through one is skipped
 CHECK(screen[5*W+10]==0&&screen[5*W+11]==0x0000FF00&&screen[5*W+12]==0);
 std::fill(screen.begin(),screen.end(),0u);
 n=blit::copy(screen.data(),W,H,0,0,W,H,16,8,0,-2,-1,4,3,pic.data(),6);   // partly off the top left
 CHECK(screen[0*W+0]==0&&screen[0*W+1]==0x80u);             // columns 0-1 of the picture are off screen; column 2 is see-through; column 3 is half blue over black
 CHECK(n==2);                                               // only the half-blue column, rows 1 and 2 of the picture, lands on screen
 n=blit::copy(screen.data(),W,H,0,0,W,H,16,8,0,W-1,H-1,4,3,pic.data(),6);   // partly off the bottom right: only the corner pixel
 CHECK(n==1&&screen[(H-1)*W+W-1]==0x00FF0000);
 n=blit::copy(screen.data(),W,H,0,0,W,H,16,8,0,100,100,4,3,pic.data(),6);   // completely off screen
 CHECK(n==0);
 // the checks on a request
 blit::Request q{0,0,4,3,6,0,0x1000};uint64_t bytes=0;
 CHECK(blit::check(q,bytes)&&bytes==(2*6+4)*4);
 q.w=0;CHECK(!blit::check(q,bytes));q.w=4;
 q.stride=3;CHECK(!blit::check(q,bytes));q.stride=6;
 q.pixels=0x1002;CHECK(!blit::check(q,bytes));q.pixels=0x1000;
 q.w=5000;q.stride=6000;CHECK(!blit::check(q,bytes));q.w=4;q.stride=100000;CHECK(!blit::check(q,bytes));
 q.stride=6;q.h=-1;CHECK(!blit::check(q,bytes));
 CHECK(sizeof(blit::Request)==32);
 std::printf(fails?"BLIT TESTS FAILED\n":"Blit tests passed\n");return fails?1:0;
}
