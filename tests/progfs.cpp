// Tests for include/progfs.hpp with a pretend disk.
#include "../include/progfs.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <map>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
struct Fake{
 std::map<std::string,std::string> files;std::map<std::string,int> dirs;bool broken=false;
 int kind(const char* p){if(dirs.count(p))return 2;return files.count(p)?1:0;}
 uint64_t size(const char* p){return files[p].size();}
 template<class F> bool list(const char* p,F fn){
  if(broken)return false;
  std::string pre=std::string(p);
  if(pre.back()!='\\')pre+="\\";
  for(auto& f:files)if(f.first.compare(0,pre.size(),pre)==0&&f.first.find('\\',pre.size())==std::string::npos&&!fn(f.first.c_str()+pre.size(),false,f.second.size()))return true;
  for(auto& d:dirs)if(d.first.compare(0,pre.size(),pre)==0&&d.first.size()>pre.size()&&d.first.find('\\',pre.size())==std::string::npos&&!fn(d.first.c_str()+pre.size(),true,0))return true;
  return true;}
 const char* read_all(const char* p,uint8_t* b,uint64_t cap,uint64_t& s){auto& v=files[p];if(broken)return "DISK ERROR.";if(v.size()>cap)return "TOO BIG";memcpy(b,v.data(),v.size());s=v.size();return nullptr;}
 const char* write_all(const char* p,const void* b,uint32_t n){if(broken)return "DISK FULL.";files[p]=std::string((const char*)b,n);return nullptr;}
};
int main(){
 Fake f;f.dirs["C:\\"]=1;f.dirs["C:\\DOCS"]=1;f.dirs["C:\\apple"]=1;
 f.files["C:\\b.txt"]="bb";f.files["C:\\A.txt"]="a";f.files["C:\\DOCS\\x.doc"]="hello";
 char out[100];
 progfs::full_path("NOTES.TXT","C:\\DOCS",out,sizeof out);CHECK(!strcmp(out,"C:\\DOCS\\NOTES.TXT"));
 progfs::full_path("NOTES.TXT","C:\\",out,sizeof out);CHECK(!strcmp(out,"C:\\NOTES.TXT"));
 progfs::full_path("Z:\\a\\b","C:\\DOCS",out,sizeof out);CHECK(!strcmp(out,"Z:\\a\\b"));
 progfs::full_path("\\x","C:\\DOCS",out,sizeof out);CHECK(!strcmp(out,"\\x"));
 char tiny[8];progfs::full_path("LONGNAME.TXT","C:\\DOCS",tiny,sizeof tiny);CHECK(strlen(tiny)==7);
 const char* err;progfs::Entry e[10];
 uint64_t n=progfs::list(f,"C:\\",e,10,err);
 CHECK(n==4&&!err);CHECK(!strcmp(e[0].name,"apple")&&e[0].dir&&!strcmp(e[1].name,"DOCS")&&e[1].dir);
 CHECK(!strcmp(e[2].name,"A.txt")&&!e[2].dir&&e[2].size==1&&!strcmp(e[3].name,"b.txt"));
 CHECK(sizeof(progfs::Entry)==144);
 n=progfs::list(f,"C:\\",e,2,err);CHECK(n==2);                       // only as many as fit
 CHECK(progfs::list(f,"C:\\nothing",e,10,err)==progfs::FAIL&&err);
 CHECK(progfs::list(f,"C:\\A.txt",e,10,err)==progfs::FAIL);
 f.broken=true;CHECK(progfs::list(f,"C:\\",e,10,err)==progfs::FAIL&&err);f.broken=false;
 uint8_t buf[16];
 CHECK(progfs::read(f,"C:\\DOCS\\x.doc",buf,16,err)==5&&!memcmp(buf,"hello",5));
 CHECK(progfs::read(f,"C:\\DOCS\\x.doc",buf,4,err)==progfs::TOO_BIG);
 CHECK(progfs::read(f,"C:\\none",buf,16,err)==progfs::MISSING);
 CHECK(progfs::read(f,"C:\\DOCS",buf,16,err)==progfs::FAIL&&err);
 f.broken=true;CHECK(progfs::read(f,"C:\\A.txt",buf,16,err)==progfs::FAIL&&!strcmp(err,"DISK ERROR."));f.broken=false;
 CHECK(progfs::write(f,"C:\\new.txt","abc",3,err)==0&&f.files["C:\\new.txt"]=="abc");
 CHECK(progfs::write(f,"C:\\DOCS","abc",3,err)==progfs::FAIL);
 f.broken=true;CHECK(progfs::write(f,"C:\\q","abc",3,err)==progfs::FAIL&&!strcmp(err,"DISK FULL."));
 CHECK(progfs::write(f,"C:\\q","abc",0x100000000ull,err)==progfs::FAIL);
 std::printf(fails?"PROGFS TESTS FAILED\n":"File service tests passed\n");return fails?1:0;
}
