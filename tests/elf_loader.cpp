// Checks include/elf64.hpp against a real test program (argument 1) and against damaged copies of it.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include "elf64.hpp"
static int bad=0;
#define CHECK(x) do{if(!(x)){++bad;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
int main(int argc,char** argv){
 if(argc<2){puts("USE: elf_loader test.elf");return 2;}
 FILE* f=fopen(argv[1],"rb");if(!f){puts("no file");return 2;}
 std::vector<uint8_t> d(1<<20);const size_t n=fread(d.data(),1,d.size(),f);fclose(f);d.resize(n);
 const uint64_t lo=(argc>2?uint64_t(atoi(argv[2])):1ull)<<39,hi=lo+0x10000000ull;   // second argument: the games' slot. 0.66.9: the same limit as the kernel (the program must end below its mail page, 256 MB up)
 const unsigned maxp=argc>3?unsigned(atoi(argv[3])):64;
 elf::Plan p;
 CHECK(!elf::plan(d.data(),d.size(),lo,hi,maxp,p));
 CHECK(p.count==3&&p.pages>=3&&p.entry>=lo+0x1000&&p.entry<lo+0x100000);
 CHECK(p.seg[0].exec&&!p.seg[0].write&&!p.seg[1].exec&&!p.seg[1].write&&p.seg[2].write&&!p.seg[2].exec);
 { auto e=d;e[0]='X';CHECK(elf::plan(e.data(),e.size(),lo,hi,maxp,p)); }
 { auto e=d;e[4]=1;CHECK(elf::plan(e.data(),e.size(),lo,hi,maxp,p)); }
 { auto e=d;e[18]=3;CHECK(elf::plan(e.data(),e.size(),lo,hi,maxp,p)); }
 CHECK(elf::plan(d.data(),40,lo,hi,maxp,p));                                // cut short
 {elf::Plan q=p;CHECK(elf::plan(d.data(),size_t(q.seg[2].offset)+1,lo,hi,maxp,p));}   // data part cut off (0.66.14: where the data starts, whatever the program's size)
 CHECK(elf::plan(d.data(),d.size(),lo+0x1000000000ull,hi+0x8000000000ull,maxp,p)); // outside the allowed window
 CHECK(elf::plan(d.data(),d.size(),lo,hi,2,p));                           // too many pages
 { auto e=d;e[64+4]=7;CHECK(elf::plan(e.data(),e.size(),lo,hi,maxp,p)); }   // first part writable and runnable
 { auto e=d;const uint64_t outside=lo+0x2000000ull;for(int k=0;k<8;++k)e[24+k]=uint8_t(outside>>(8*k));CHECK(elf::plan(e.data(),e.size(),lo,hi,maxp,p)); } // entry not in code
 puts(bad?"ELF TESTS FAILED":"ELF loader tests passed");return bad?1:0;
}
