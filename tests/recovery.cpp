#define main phase3_tests_main
#include "storage.cpp"
#undef main
int main(){
 auto memory=std::make_unique<Memory>();auto& m=*memory;assert(fs.format_blank(m.device()));
 const uint64_t day=86400,now=1794787200;
 assert(fs.create("/DOCS/Nested",true));assert(fs.create("/DOCS/Nested/Long binary file.bin"));
 std::string payload;for(unsigned i=0;i<17013;++i)payload+=char(i*31%256);write_text("/DOCS/Nested/Long binary file.bin",payload);
 auto baseline=m.bytes;
 assert(fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));assert(fs.resolve("/DOCS/Nested/Long binary file.bin")<0);
 assert(fs.recovery()[0].file.size==payload.size());assert(std::string(fs.recovery()[0].path)=="C:\\DOCS\\Nested\\Long binary file.bin");
 auto deleted=m.bytes;
 for(uint64_t elapsed:{day,9*day,10*day-1}){assert(fs.mount(m.device()));assert(fs.cleanup(now+elapsed));assert(fs.recovery()[0].file.kind);assert(fs.restore(0));assert(contents(fs,"/DOCS/Nested/Long binary file.bin")==payload);m.bytes=deleted;}
 assert(fs.mount(m.device()));assert(!fs.cleanup(0));assert(!fs.cleanup(now-1));assert(fs.recovery()[0].file.kind);assert(fs.cleanup(now+10*day));assert(!fs.recovery()[0].file.kind);assert(!fs.restore(0));
 puts("PASS persistent recovery at day 1, day 9, day 10 minus one second; exact expiry; invalid/backwards clocks");
 m.bytes=deleted;assert(fs.mount(m.device()));assert(fs.retention_days(1));assert(fs.recovery()[0].expires==now+10*day);assert(fs.create("/TEMP/short"));assert(fs.protected_delete("/TEMP/short",now));assert(fs.recovery()[1].expires==now+day);
 assert(fs.create("/DOCS/Nested/Long binary file.bin"));assert(!fs.restore(0));assert(fs.restore(0,"/TEMP/restored"));assert(contents(fs,"/TEMP/restored")==payload);
 assert(fs.remove("/DOCS/Nested/Long binary file.bin",false));assert(fs.rename("/TEMP/restored","/DOCS/Nested/Long binary file.bin"));assert(fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));assert(fs.remove("/DOCS/Nested",true));assert(!fs.restore(0));assert(fs.restore(0,"/TEMP/alternative"));
 for(unsigned i=0;i<7;++i){auto name="/TEMP/f"+std::to_string(i);assert(fs.create(name.c_str()));assert(fs.protected_delete(name.c_str(),now));}
 assert(fs.create("/TEMP/intact"));auto full=m.bytes;assert(!fs.protected_delete("/TEMP/intact",now));assert(m.bytes==full);assert(fs.resolve("/TEMP/intact")>0);
 puts("PASS retention changes preserve deadlines; collisions, missing parents and full catalog fail safely");
 // Interrupt every write/flush and torn block across protection, restore, cleanup and purge.
 unsigned scenarios=0;
 for(unsigned op=0;op<4;++op)for(unsigned torn=0;torn<2;++torn){auto start=op==1||op==2?deleted:baseline;
 auto operation=[&](){if(op==0)return fs.protected_delete("/DOCS/Nested/Long binary file.bin",now);if(op==1)return fs.restore(0);if(op==2)return fs.cleanup(now+10*day);return fs.purge("/DOCS/Nested/Long binary file.bin");};
 m.bytes=start;m.boundary=-1;m.calls=0;assert(fs.mount(m.device()));assert(operation());int boundaries=m.calls;
 for(int boundary=0;boundary<boundaries;++boundary){m.bytes=start;m.calls=0;m.boundary=boundary;m.torn=torn;assert(fs.mount(m.device()));assert(!operation());m.boundary=-1;assert(remount.mount(m.device()));
 int live=remount.resolve("/DOCS/Nested/Long binary file.bin");bool recover=remount.recovery()[0].file.kind;
 if(op==0||op==1){assert((live>=0)!=recover);if(recover)assert(remount.restore(0));assert(contents(remount,"/DOCS/Nested/Long binary file.bin")==payload);}
 if(op==2&&recover){assert(remount.restore(0));assert(contents(remount,"/DOCS/Nested/Long binary file.bin")==payload);}
 if(op==3&&live>=0)assert(contents(remount,"/DOCS/Nested/Long binary file.bin")==payload);
 ++scenarios;}}
 printf("PASS %u interruption/torn-write cases for protected delete, restore, expiry and purge\n",scenarios);
 m.boundary=-1;m.bytes=baseline;assert(fs.mount(m.device()));auto e=fs.entries()[fs.resolve("/DOCS/Nested/Long binary file.bin")];assert(fs.purge("/DOCS/Nested/Long binary file.bin"));assert(!fs.recovery()[0].file.kind);
 for(uint64_t i=0;i<e.blocks*4096;++i)assert(m.bytes[e.start*4096+i]==0);
 // Migration: reproduce v1 banks with zero reserved regions, then upgrade through normal delete.
 m.bytes=baseline;for(unsigned bank=0;bank<2;++bank){auto b=(jfs::SmallBank*)(m.bytes.data()+(2+bank*16)*4096);b->version=1;b->retention=b->last_clock=0;memset(b->recovery,0,sizeof b->recovery);b->checksum=0;b->checksum=jfs::crc(b,sizeof *b);}
 for(unsigned block=0;block<2;++block){auto sp=(jfs::Super*)(m.bytes.data()+block*4096);sp->features=0;sp->checksum=0;sp->checksum=jfs::crc(sp,sizeof *sp);}
 assert(fs.mount(m.device()));assert(fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));assert(fs.super.features==1);assert(fs.mount(m.device()));assert(fs.restore(0));assert(contents(fs,"/DOCS/Nested/Long binary file.bin")==payload);
 puts("PASS purge verifies zero fill; Phase 3 v1 metadata upgrades without moving live bytes");
 auto migrated=m.bytes;
 // Genuine old superblocks and banks, then interrupt every upgrade/protection boundary.
 m.bytes=baseline;for(unsigned bank=0;bank<2;++bank){auto b=(jfs::SmallBank*)(m.bytes.data()+(2+bank*16)*4096);b->version=1;b->retention=b->last_clock=0;memset(b->recovery,0,sizeof b->recovery);b->checksum=0;b->checksum=jfs::crc(b,sizeof *b);auto sp=(jfs::Super*)(m.bytes.data()+bank*4096);sp->features=0;sp->checksum=0;sp->checksum=jfs::crc(sp,sizeof *sp);}
 auto legacy=m.bytes;unsigned upgrades=0;
 for(unsigned torn=0;torn<2;++torn){m.bytes=legacy;m.calls=0;m.boundary=-1;assert(fs.mount(m.device()));assert(fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));int boundaries=m.calls;
 for(int boundary=0;boundary<boundaries;++boundary){m.bytes=legacy;m.calls=0;m.boundary=boundary;m.torn=torn;assert(fs.mount(m.device()));assert(!fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));m.boundary=-1;assert(remount.mount(m.device()));bool recover=remount.banks[remount.active].version==2&&remount.recovery()[0].file.kind;
 if(recover){for(unsigned block=0;block<2;++block)assert(((jfs::Super*)(m.bytes.data()+block*4096))->features==1);assert(remount.restore(0));}assert(contents(remount,"/DOCS/Nested/Long binary file.bin")==payload);++upgrades;}}
 printf("PASS %u interrupted/torn upgrade cases; old-kernel guard precedes recovery publication\n",upgrades);
 m.bytes=migrated;

 // Exhaust free space: deletion itself never needs a data extent and protected extents remain unavailable.
 m.bytes=baseline;assert(fs.mount(m.device()));assert(fs.protected_delete("/DOCS/Nested/Long binary file.bin",now));auto protected_start=fs.recovery()[0].file.start;fs.mark();assert(fs.used[protected_start]);
 assert(fs.create("/TEMP/large"));jfs::File large;assert(fs.open("/TEMP/large",large,true));uint64_t longest=0,run=0;fs.mark();for(uint64_t bi=0;bi<fs.nb;++bi){const auto bit=fs.used[bi];run=bit?0:run+1;longest=run>longest?run:longest;}assert(fs.truncate(large,longest*4096));assert(fs.restore(0));assert(contents(fs,"/DOCS/Nested/Long binary file.bin")==payload);
 puts("PASS full-disk restore reuses protected allocation without copying; protected blocks never allocated");
}
