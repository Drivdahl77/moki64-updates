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
}
