// Host test of UNDELETE /OLD (0.66.67): a file whose protection ended can be brought back while its space is unused.
#include "joefs64.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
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
static std::string content(const char* path){
 int id=fs.resolve(path);if(id<=0)return "<none>";
 std::string out(size_t(fs.entries()[id].size),'\0');
 if(!out.empty()&&!fs.read_at(unsigned(id),0,out.data(),out.size()))return "<unreadable>";
 return out;
}
static std::string pattern(char c,size_t n){std::string s;for(size_t i=0;i<n;++i)s+=char(c+char(i%7));return s;}
static void put(const char* path,const std::string& s){assert(fs.store_text(path,s.data(),s.size()));}
static void expire(){now+=11ull*86400;assert(fs.cleanup(now));}   // the default protection is 10 days
int main(){
 auto m=std::make_unique<Memory>();
 assert(fs.format_blank(m->device()));
 fs.clock=fake_clock;now=1795000000;
 // 1. a file whose protection ended comes back, byte for byte, while nothing has written over its space
 const std::string a=pattern('a',9000);
 put("C:\\DOCS\\LETTER.TXT",a);
 assert(fs.protected_delete("C:\\DOCS\\LETTER.TXT",now));
 assert(fs.restore_tomb(0)==false);                     // nothing old yet: the file is still protected
 expire();
 for(const auto& r:fs.recovery_array())assert(!r.file.kind);   // gone from the 10 day list
 assert(fs.tomb_count()==1);
 jfs::Tomb t;assert(fs.tomb_info(0,t)&&fs.tomb_intact(t)&&t.size==9000&&strcmp(t.path,"C:\\DOCS\\LETTER.TXT")==0);
 assert(fs.resolve("C:\\DOCS\\LETTER.TXT")<0);
 assert(fs.restore_tomb(0));
 assert(content("C:\\DOCS\\LETTER.TXT")==a);
 assert(fs.tomb_count()==0);
 // 2. the note survives a remount and one more restore is refused
 const std::string b=pattern('k',5000);
 put("C:\\B.TXT",b);assert(fs.protected_delete("C:\\B.TXT",now));expire();
 {static jfs::Fs again;again.clock=fake_clock;assert(again.mount(m->device()));assert(again.tomb_count()==1);}
 // 3. the same name is taken: refused, then a new path works
 put("C:\\B.TXT","new");
 assert(!fs.restore_tomb(0));
 assert(fs.restore_tomb(0,"C:\\B-OLD.TXT"));
 assert(content("C:\\B-OLD.TXT")==b&&content("C:\\B.TXT")=="new");
 // 4. once something new takes the space, the file is gone for good (and says so)
 const std::string c=pattern('m',4096*3);
 put("C:\\C.TXT",c);assert(fs.protected_delete("C:\\C.TXT",now));expire();
 assert(fs.tomb_count()==1);assert(fs.tomb_info(0,t));
 bool stomped=false;
 for(int i=0;i<40&&!stomped;++i){
  char name[32];snprintf(name,sizeof name,"C:\\FILL%02d.TXT",i);put(name,pattern('x',4096*3));
  if(!fs.tomb_intact(t))stomped=true;
 }
 assert(stomped);
 assert(!fs.restore_tomb(0));
 assert(strstr(fs.error,"WRITTEN OVER")!=nullptr);
 assert(fs.resolve("C:\\C.TXT")<0);
 // 5. a missing folder: refused with a way out
 {static jfs::Fs f2;static std::unique_ptr<Memory> m2;m2=std::make_unique<Memory>();assert(f2.format_blank(m2->device()));f2.clock=fake_clock;
  const std::string d=pattern('d',6000);
  assert(f2.make_dirs("C:\\GONE"));assert(f2.store_text("C:\\GONE\\FILE.TXT",d.data(),d.size()));assert(f2.protected_delete("C:\\GONE\\FILE.TXT",now));
  now+=11ull*86400;assert(f2.cleanup(now));assert(f2.remove("C:\\GONE",true));
  assert(!f2.restore_tomb(0));assert(strstr(f2.error,"PARENT MISSING")!=nullptr);
  assert(f2.restore_tomb(0,"C:\\BACK.TXT"));assert(f2.resolve("C:\\BACK.TXT")>0);}
 // 6. only 11 notes are kept: the oldest makes room
 {static jfs::Fs f3;static std::unique_ptr<Memory> m3;m3=std::make_unique<Memory>();assert(f3.format_blank(m3->device()));f3.clock=fake_clock;
  for(int i=0;i<13;++i){char name[32];snprintf(name,sizeof name,"C:\\N%02d.TXT",i);const std::string s=pattern('a'+char(i),5000);
   assert(f3.store_text(name,s.data(),s.size()));assert(f3.protected_delete(name,now));now+=11ull*86400;assert(f3.cleanup(now));}
  assert(f3.tomb_count()==11);
  bool has0=false,has12=false;for(unsigned i=0;i<jfs::tomb_capacity;++i){jfs::Tomb x;if(f3.tomb_info(i,x)){if(strcmp(x.path,"C:\\N00.TXT")==0)has0=true;if(strcmp(x.path,"C:\\N12.TXT")==0)has12=true;}}
  assert(!has0&&has12);}
 // 7. the permanent delete (DELETE /P) leaves no note
 {static jfs::Fs f4;static std::unique_ptr<Memory> m4;m4=std::make_unique<Memory>();assert(f4.format_blank(m4->device()));f4.clock=fake_clock;
  const std::string s=pattern('q',5000);assert(f4.store_text("C:\\P.TXT",s.data(),s.size()));assert(f4.purge("C:\\P.TXT"));
  now+=11ull*86400;assert(f4.cleanup(now));assert(f4.tomb_count()==0);}
 puts("PASS joefs tomb");return 0;
}
