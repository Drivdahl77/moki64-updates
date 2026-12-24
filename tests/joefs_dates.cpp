// Host test for C: file dates (0.27.0): created stays, modified moves, renames keep both.
#include "joefs64.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
struct Memory {
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static uint64_t now=0;
static uint64_t fake_clock(){return now;}
static jfs::Fs fs;
const jfs::Entry& entry(const char* p){int id=fs.resolve(p);assert(id>0);return fs.entries()[id];}
int main(){
 auto m=std::make_unique<Memory>();
 // A file written by an older kernel (no clock) has no dates.
 assert(fs.format_blank(m->device()));
 assert(fs.store_text("C:\\OLD.TXT","old",3));
 assert(jfs::created(entry("C:\\OLD.TXT"))==0&&jfs::modified(entry("C:\\OLD.TXT"))==0);
 fs.clock=fake_clock;now=1795000000;   // Nov 2026
 assert(fs.store_text("C:\\DOCS\\LETTER.TUI","Dear Ruth",9));
 assert(jfs::created(entry("C:\\DOCS\\LETTER.TUI"))==now&&jfs::modified(entry("C:\\DOCS\\LETTER.TUI"))==now);
 const uint64_t made=now;now+=3600;
 assert(fs.store_text("C:\\DOCS\\LETTER.TUI","Dear Ruth, again",16));
 assert(jfs::created(entry("C:\\DOCS\\LETTER.TUI"))==made);
 assert(jfs::modified(entry("C:\\DOCS\\LETTER.TUI"))==now);
 now+=60;assert(fs.rename("C:\\DOCS\\LETTER.TUI","C:\\DOCS\\RUTH.TUI",false,true));
 assert(jfs::created(entry("C:\\DOCS\\RUTH.TUI"))==made&&jfs::modified(entry("C:\\DOCS\\RUTH.TUI"))==now-60);
 now+=60;assert(fs.copy_file("C:\\DOCS\\RUTH.TUI","C:\\DOCS\\COPY.TUI"));
 assert(jfs::created(entry("C:\\DOCS\\COPY.TUI"))==now);
 assert(fs.store_text("C:\\DOCS\\RUTH.TUI","!",1,true));   // append
 assert(jfs::modified(entry("C:\\DOCS\\RUTH.TUI"))==now&&jfs::created(entry("C:\\DOCS\\RUTH.TUI"))==made);
 // The old file is untouched by unrelated transactions.
 assert(jfs::created(entry("C:\\OLD.TXT"))==0);
 // Dates survive a remount.
 static jfs::Fs again;assert(again.mount(m->device()));int id=again.resolve("C:\\DOCS\\RUTH.TUI");assert(id>0&&jfs::created(again.entries()[id])==made);
 puts("PASS joefs dates");return 0;
}
