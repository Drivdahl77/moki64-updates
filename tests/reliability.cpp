#define main previous_storage_tests
#include "storage.cpp"
#undef main
static void seal(jfs::SmallBank& b){b.checksum=0;b.checksum=jfs::crc(&b,sizeof b);}
static void accounting(){auto a=fs.accounting();assert(a.reconciles());assert(a.available==fs.free_blocks());}
int main(){
 auto memory=std::make_unique<Memory>();auto& m=*memory;assert(fs.format_blank(m.device()));
 const uint64_t now=1794787200;
 assert(fs.create("/DOCS/Nested",true));assert(fs.create("/DOCS/Nested/file.bin"));
 std::string payload(17013,'x');for(unsigned i=0;i<payload.size();++i)payload[i]=char(i*71%256);
 write_text("/DOCS/Nested/file.bin",payload);accounting();auto a=fs.accounting();assert(a.live==5&&a.live_bytes==17013&&!a.protected_blocks&&!a.fallback);
 assert(fs.protected_delete("/DOCS/Nested/file.bin",now));accounting();a=fs.accounting();assert(!a.live&&a.protected_blocks==5&&a.protected_bytes==17013&&!a.fallback);
 auto protected_disk=m.bytes;
 assert(fs.create("/TEMP/new"));write_text("/TEMP/new",std::string(8193,'z'));accounting();assert(fs.restore(0));assert(contents(fs,"/DOCS/Nested/file.bin")==payload);accounting();assert(fs.accounting().protected_blocks==0);
 assert(fs.protected_delete("/DOCS/Nested/file.bin",now));assert(fs.cleanup(now+10*86400));accounting();a=fs.accounting();assert(!a.protected_blocks&&a.fallback==5);fs.begin();assert(fs.commit());accounting();assert(!fs.accounting().fallback);
 puts("PASS exact disjoint FREE totals: live, protected, fallback, overhead and free; expiry holds fallback until next commit");
 // Diagnostic checks must not write; CRC-valid corruptions exercise structural validation.
 unsigned checked=0;
 const char* errors[]={"INVALID PARENT DIRECTORY","DIRECTORY CYCLE","DUPLICATE NAME IN DIRECTORY","FILE LENGTH AND BLOCK COUNT DISAGREE","FILE EXTENT OUT OF DATA RANGE","INVALID RECOVERY FILE","INVALID RECOVERY PATH COMPONENT","RECOVERY PATH AND NAME DISAGREE","INVALID RECOVERY TIMESTAMPS","RECOVERY LENGTH AND BLOCK COUNT DISAGREE","RECOVERY EXTENT OUT OF DATA RANGE","RECOVERY BLOCK ALREADY OWNED","DUPLICATE BLOCK OWNERSHIP","METADATA CRC MISMATCH","INVALID ROOT ENTRY","INVALID RETENTION DAYS"};
 for(unsigned c=0;c<16;++c){m.bytes=protected_disk;assert(fs.mount(m.device()));
 for(unsigned bank=0;bank<2;++bank){auto& b=*(jfs::SmallBank*)(m.bytes.data()+(2+16*bank)*4096);
 // Use the current protected snapshot for both banks to make diagnostic expectations identical.
 jfs::Fs::pack(fs.banks[fs.active],b);auto& r=b.recovery[0];auto& e=b.entries[10];
 switch(c){
 case 0:b.entries[1].parent=999;break;
 case 1:b.entries[1].parent=1;break;
 case 2:b.entries[2]=b.entries[1];break;
 case 3:e.kind=1;e.parent=0;strcpy(e.name,"bad");e.size=4096;break;
 case 4:e.kind=1;e.parent=0;strcpy(e.name,"bad");e.size=4096;e.blocks=1;e.start=2;break;
 case 5:r.file.kind=2;break;
 case 6:strcpy(r.path,"C:\\DOCS\\..\\file.bin");break;
 case 7:strcpy(r.path,"C:\\DOCS\\wrong.bin");break;
 case 8:r.deleted=b.last_clock+1;break;
 case 9:r.file.blocks=0;break;
 case 10:r.file.start=jfs::disk_blocks-1;break;
 case 11:e=r.file;strcpy(e.name,"live");e.parent=0;break;
 case 12:e=r.file;strcpy(e.name,"live");e.parent=0;b.entries[11]=e;strcpy(b.entries[11].name,"another");break;
 case 14:b.entries[0].kind=1;break;
 case 15:b.retention=0;break;
 }seal(b);if(c==13)b.checksum^=1;
 }
 auto before=m.bytes;m.calls=0;assert(!remount.mount(m.device()));assert(m.bytes==before&&m.calls==0);
 for(unsigned bank=0;bank<2;++bank){assert(std::string(remount.bank_error[bank])==errors[c]);if(c>=5&&c<=11)assert(remount.bank_record[bank]==jfs::capacity);}
 ++checked;
 }
 printf("PASS %u checksum/structural corruption fixtures: precise diagnostics and byte-identical read-only checks, including unmountable disks\n",checked);
 // One damaged superblock must be reported even with both good snapshots.
 m.bytes=protected_disk;m.bytes[0]^=1;auto before=m.bytes;m.calls=0;assert(remount.mount(m.device()));assert(!remount.super_valid[0]&&remount.super_valid[1]);assert(m.bytes==before&&m.calls==0);
 // Duplicate recovery names require an unambiguous index or full original path.
 m.bytes=protected_disk;assert(fs.mount(m.device()));assert(fs.create("/TEMP/file.bin"));write_text("/TEMP/file.bin","other");assert(fs.protected_delete("/TEMP/file.bin",now));assert(fs.recovery_match("file.bin")==-1);assert(fs.recovery_match("C:\\TEMP\\file.bin")==1);
 // Failed overwrite, move overwrite and same-directory rename overwrite: source and destination remain whole.
 m.bytes=protected_disk;assert(fs.mount(m.device()));assert(fs.create("/TEMP/source"));write_text("/TEMP/source",payload);assert(fs.create("/TEMP/dest"));write_text("/TEMP/dest","OLD DEST");auto baseline=m.bytes;
 unsigned scenarios=0;
 for(unsigned op=0;op<3;++op)for(unsigned torn=0;torn<2;++torn){
 auto operation=[&](){return op==0?fs.copy_file("/TEMP/source","/TEMP/dest",true):fs.rename("/TEMP/source","/TEMP/dest",true,op==2);};
 m.bytes=baseline;m.boundary=-1;m.calls=0;assert(fs.mount(m.device()));assert(operation());int count=m.calls;
 for(int at=0;at<count;++at){m.bytes=baseline;m.boundary=at;m.calls=0;m.torn=torn;assert(fs.mount(m.device()));assert(!operation());m.boundary=-1;assert(remount.mount(m.device()));
 auto dest=contents(remount,"/TEMP/dest");assert(dest=="OLD DEST"||dest==payload);int src=remount.resolve("/TEMP/source");if(op==0||dest=="OLD DEST")assert(src>=0);if(src>=0)assert(contents(remount,"/TEMP/source")==payload);if(op!=0&&dest==payload)assert(src<0);++scenarios;}
 }
 printf("PASS %u interrupted/torn COPY, MOVE and REN overwrite cases: complete old or committed contents\n",scenarios);
 m.boundary=-1;m.bytes=baseline;assert(fs.mount(m.device()));before=m.bytes;
 assert(!fs.copy_file("/TEMP/source","/TEMP/dest"));assert(!fs.rename("/TEMP/source","/TEMP/dest"));assert(m.bytes==before);
 assert(!fs.rename("/SYSTEM","/SYSTEM/loop"));assert(!fs.create("/../bad:metadata"));assert(m.bytes==before);
 puts("PASS collision refusal preserves all bytes; cycles and invalid metadata names refused");
}
