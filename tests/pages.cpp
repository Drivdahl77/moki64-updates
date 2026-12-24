#include "pages.hpp"
#include <cassert>
static mokie::Pages pool;
int main(){
 pool.usable(1,4095);assert(pool.available==0);
 pool.usable(0x100003,0x10000);assert(pool.available==15);
 pool.reserve(0x102001,4096);assert(pool.available==13);
 pool.reserve(0,4096);
 const auto before=pool.available;
 uint64_t last=0;
 while(auto p=pool.alloc()){
  assert(p%4096==0&&p>=0x101000&&p<=0x10f000);
  assert(p!=0x102000&&p!=0x103000&&p!=last);last=p;
 }
 assert(pool.available==0&&pool.alloc()==0);
 assert(!pool.free(0)&&!pool.free(0x102000)&&!pool.free(last+1));
 assert(pool.free(last)&&!pool.free(last));
 for(uint64_t i=0;i<mokie::Pages::count;++i)if(pool.state[i]==2)assert(pool.free(i*4096));
 assert(pool.available==before);
 pool.usable(UINT64_MAX-1,4096);assert(pool.available==before);
 pool.usable(mokie::Pages::limit-8192,UINT64_MAX);assert(pool.available==before);
 pool.usable(mokie::Pages::limit-4096,8192);assert(pool.available==before+1);
 pool.reserve(mokie::Pages::limit-1,UINT64_MAX);assert(pool.available==before);
 static mokie::HighPages high;const uint64_t G=1ull<<30;
 high.usable(0,G);assert(high.available==0);high.usable(G-4096,3*4096);assert(high.available==2);
 high.usable(G,2*4096);assert(high.available==2);                 // told twice: counted once
 high.usable(5*G+1,10*4096);assert(high.available==11);high.reserve(5*G+4096,1);assert(high.available==10&&high.managed==10);
 high.usable(64*G-4096,8192);assert(high.available==11);high.usable(200*G,G);high.usable(UINT64_MAX-1,4096);assert(high.available==11);
 uint64_t got[11];for(auto& x:got){x=high.alloc();assert(x>=G&&x%4096==0&&x!=5*G&&x!=5*G+4096);}
 for(int a=0;a<11;++a)for(int b=0;b<a;++b)assert(got[a]!=got[b]);
 assert(!high.alloc()&&high.available==0);
 for(auto x:got)assert(high.free(x)&&!high.free(x)&&!high.free(x+1));
 assert(high.available==11&&!high.free(0)&&!high.free(5*G+4096)&&!high.free(64*G)&&!high.free(3*G));
 return 0;
}
