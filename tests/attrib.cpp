// Attributes, spare copies and snapshot repair (0.46.0), against an in-memory JoeFS.
#include "joefs64.hpp"
#include <vector>
#include <string>
#include <cstdio>
#include <cstring>
#include <memory>
struct Memory {
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static int bad=0;
#define CHECK(c) do{if(!(c)){std::printf("FAIL line %d: %s\n",__LINE__,#c);++bad;}}while(0)
static jfs::Fs fs;
static std::string text(const char* path){int id=fs.resolve(path);if(id<0)return "<missing>";std::string s(fs.entries()[id].size,'\0');if(s.size()&&!fs.read_at(unsigned(id),0,s.data(),s.size()))return "<unreadable>";return s;}
int main(){
 auto mem=std::make_unique<Memory>();auto& m=*mem;
 CHECK(fs.format_blank(m.device()));
 CHECK(fs.store_text("/DOCS/NOTES.TXT","hello",5));
 const unsigned id=unsigned(fs.resolve("/DOCS/NOTES.TXT"));
 // read-only
 CHECK(fs.set_attr(id,jfs::attr_readonly,0));
 CHECK(jfs::attrs(fs.entries()[id])==jfs::attr_readonly);
 CHECK(!fs.store_text("/DOCS/NOTES.TXT","x",1));
 CHECK(!fs.rewrite(id,3,0,"abc",3));
 CHECK(!fs.remove("/DOCS/NOTES.TXT",false));
 CHECK(!fs.protected_delete("/DOCS/NOTES.TXT",1000));
 CHECK(!fs.rename("/DOCS/NOTES.TXT","/DOCS/N2.TXT"));
 CHECK(!fs.copy_file("/DOCS/NOTES.TXT","/DOCS/NOTES.TXT"));
 CHECK(fs.store_text("/DOCS/OTHER.TXT","o",1));
 CHECK(!fs.copy_file("/DOCS/OTHER.TXT","/DOCS/NOTES.TXT",true));        // cannot overwrite a read-only file
 CHECK(text("/DOCS/NOTES.TXT")=="hello");
 CHECK(fs.copy_file("/DOCS/NOTES.TXT","/DOCS/COPY.TXT"));               // reading it is fine; the copy is not read-only
 CHECK(jfs::attrs(fs.entries()[fs.resolve("/DOCS/COPY.TXT")])==0);
 CHECK(fs.set_attr(id,0,jfs::attr_readonly));
 CHECK(fs.store_text("/DOCS/NOTES.TXT","hello again",11));              // attributes and dates survive a rewrite
 CHECK(text("/DOCS/NOTES.TXT")=="hello again");
 // hidden survives a rewrite
 CHECK(fs.set_attr(id,jfs::attr_hidden|jfs::attr_archive,0));
 CHECK(fs.store_text("/DOCS/NOTES.TXT","v3",2));
 CHECK(jfs::attrs(fs.entries()[id])==(jfs::attr_hidden|jfs::attr_archive));
 CHECK(fs.set_attr(id,0,jfs::attr_hidden|jfs::attr_archive));
 // system file with a spare copy
 CHECK(fs.store_text("/DOCS/PROG.BIN","PROGRAM-ONE",11));
 const unsigned pid=unsigned(fs.resolve("/DOCS/PROG.BIN"));
 CHECK(fs.set_attr(pid,jfs::attr_system,0));
 CHECK(fs.resolve("/SPARE/DOCS!PROG.BIN")>0);
 CHECK(text("/SPARE/DOCS!PROG.BIN")=="PROGRAM-ONE");
 CHECK(jfs::attrs(fs.entries()[fs.resolve("/SPARE")])==(jfs::attr_readonly|jfs::attr_hidden));
 CHECK(!fs.store_text("/DOCS/PROG.BIN","tamper",6));
 CHECK(!fs.remove("/DOCS/PROG.BIN",false));
 CHECK(!fs.remove("/DOCS",true));                                        // not empty anyway
 CHECK(!fs.rename("/DOCS","/DOCS2"));                                   // a folder holding system files cannot move
 CHECK(!fs.set_attr(unsigned(fs.resolve("/DOCS")),jfs::attr_system,0)); // folders cannot be system files
 auto quiet=[](const char*,const char*){};
 auto r=fs.check_spares(false,quiet);CHECK(r.checked==1&&r.good==1&&r.damaged==0);
 // damage the file's data on disk (flip a byte) -> check sees it, fix puts it back
 {const auto& e=fs.entries()[pid];m.bytes[e.start*4096+3]^=0xFF;}
 std::string seen;auto rep=[&](const char* p,const char* w){seen+=std::string(p)+"|"+w+";";};
 r=fs.check_spares(false,rep);CHECK(r.damaged==1&&r.repaired==0);CHECK(seen.find("DAMAGED")!=std::string::npos);
 CHECK(text("/DOCS/PROG.BIN")!="PROGRAM-ONE");
 r=fs.check_spares(true,rep);CHECK(r.repaired==1&&r.damaged==0);
 CHECK(text("/DOCS/PROG.BIN")=="PROGRAM-ONE");
 CHECK(jfs::attrs(fs.entries()[pid])==jfs::attr_system);
 // damage the spare instead -> made again from the file
 {const unsigned sid=unsigned(fs.resolve("/SPARE/DOCS!PROG.BIN"));m.bytes[fs.entries()[sid].start*4096+1]^=0x55;}
 r=fs.check_spares(false,quiet);CHECK(r.damaged==1);
 r=fs.check_spares(true,quiet);CHECK(r.repaired==1);
 r=fs.check_spares(false,quiet);CHECK(r.good==1&&r.damaged==0);
 // both damaged -> reported, not "repaired"
 {const unsigned sid=unsigned(fs.resolve("/SPARE/DOCS!PROG.BIN"));m.bytes[fs.entries()[sid].start*4096+1]^=1;m.bytes[fs.entries()[pid].start*4096+2]^=1;}
 r=fs.check_spares(true,quiet);CHECK(r.damaged==1&&r.repaired==0);
 // restore both for the next step
 {const unsigned sid=unsigned(fs.resolve("/SPARE/DOCS!PROG.BIN"));m.bytes[fs.entries()[sid].start*4096+1]^=1;m.bytes[fs.entries()[pid].start*4096+2]^=1;}
 CHECK(fs.check_spares(false,quiet).good==1);
 // lost file: delete it behind the guard's back (as damage would), spare puts it back with folders and attributes
 {fs.bypass=true;CHECK(fs.remove("/DOCS/PROG.BIN",false));fs.bypass=false;}
 CHECK(fs.resolve("/DOCS/PROG.BIN")<0);
 r=fs.check_spares(true,quiet);CHECK(r.repaired==1);
 CHECK(text("/DOCS/PROG.BIN")=="PROGRAM-ONE");
 CHECK(jfs::attrs(fs.entries()[fs.resolve("/DOCS/PROG.BIN")])==jfs::attr_system);
 // -S drops the spare and allows editing; +S takes a new one
 {const unsigned q=unsigned(fs.resolve("/DOCS/PROG.BIN"));
  CHECK(fs.set_attr(q,0,jfs::attr_system));CHECK(fs.resolve("/SPARE/DOCS!PROG.BIN")<0);
  CHECK(fs.store_text("/DOCS/PROG.BIN","PROGRAM-TWO",11));
  CHECK(fs.set_attr(q,jfs::attr_system,0));CHECK(text("/SPARE/DOCS!PROG.BIN")=="PROGRAM-TWO");}
 // survives a remount
 {static jfs::Fs again;CHECK(again.mount(m.device()));CHECK(jfs::attrs(again.entries()[again.resolve("/DOCS/PROG.BIN")])==jfs::attr_system);}
 // snapshot repair: wreck the older snapshot and superblock 1, mount, repair, remount clean
 {
  unsigned old=1-fs.active;
  for(unsigned i=0;i<16;++i)memset(m.bytes.data()+(2+16*old+i)*4096ull,0xA5,4096);
  memset(m.bytes.data()+1*4096ull,0x5A,4096);
  static jfs::Fs w;CHECK(w.mount(m.device()));CHECK(!(w.valid[0]&&w.valid[1]));CHECK(!(w.super_valid[0]&&w.super_valid[1]));
  unsigned fixed=0;CHECK(w.repair_metadata(fixed));CHECK(fixed==2);
  static jfs::Fs again;CHECK(again.mount(m.device()));CHECK(again.valid[0]&&again.valid[1]&&again.super_valid[0]&&again.super_valid[1]);
  CHECK(std::string(again.error)=="JOEFS 64 MOUNTED.");
  CHECK(again.resolve("/DOCS/PROG.BIN")>0);
  CHECK(w.repair_metadata(fixed)&&fixed==0);
 }
 if(!bad)std::printf("Attribute, spare copy and repair tests passed\n");
 return bad;
}
