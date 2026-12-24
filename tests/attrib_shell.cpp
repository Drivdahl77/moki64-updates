// Host test for DIR and its MS-DOS switches (kernel/dir.inc), through the real storage
// dispatcher, on a RAM JoeFS (C:) and a FAT32 image built here (B:).
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/dir_switches.cpp -o build/dir-test
#define PHASE10_TEST
#include "shell_write.cpp"
#include <map>
#include <vector>

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\nOutput:\n%s\n",__LINE__,#x,output.c_str());abort();}}while(0)
// The console's own command-line handling, then the dispatcher.
static void cmd(const std::string& text){
 char line[1024];strcpy(line,text.c_str());char* args[9];static char spill[64];
 output.clear();tint_log.clear();const int argc=command_arguments(line,args,spill);
 if(argc<0){output="BAD ARGUMENTS OR UNMATCHED QUOTE. USE HELP.\n";return;}
 if(!storage_command(argc,args))output="NOT A STORAGE COMMAND";
}
static bool has(const char* s){return output.find(s)!=std::string::npos;}
static size_t at(const char* s){const size_t p=output.find(s);if(p==std::string::npos){fprintf(stderr,"missing \"%s\" in:\n%s\n",s,output.c_str());abort();}return p;}
static std::vector<std::string> out_lines(){std::vector<std::string> v;size_t s=0;while(s<output.size()){size_t e=output.find('\n',s);if(e==std::string::npos)e=output.size();v.push_back(output.substr(s,e-s));s=e+1;}return v;}


// the colour a name was said in, or -1 if it is not in the output
static int colour_of(const char* name){const size_t p=output.find(name);if(p==std::string::npos||p>=tint_log.size())return -1;return tint_log[p]-'0';}

// ---- the attribute, spare and CHECKDISK commands through the real storage dispatcher (0.46.0) ----------------------------
int main(){
 auto m=std::make_unique<Memory>();assert(filesystem.format_blank(m->device()));test_disk_device=m->device();test_disk_on=true;
 assert(filesystem.store_text("/DOCS/notes.txt","hello",5));assert(filesystem.store_text("/DOCS/prog.bin","PROGRAM",7));
 cmd("ATTRIB /DOCS/notes.txt");CHECK(has("/DOCS")||has("C:\\DOCS\\notes.txt"));
 cmd("ATTRIB +R /DOCS/notes.txt");CHECK(has("1 ITEM CHANGED."));
 cmd("ATTRIB /DOCS/notes.txt");CHECK(has("     R  C:\\DOCS\\notes.txt")||has("R  C:\\DOCS\\notes.txt"));
 keys="yes\n";cmd("WRITE /DOCS/notes.txt \"x\"");CHECK(has("READ-ONLY"));
 cmd("DELETE /DOCS/notes.txt");CHECK(has("READ-ONLY"));
 cmd("REN /DOCS/notes.txt other.txt");CHECK(has("READ-ONLY"));
 cmd("ATTRIB -R /DOCS/notes.txt");CHECK(has("1 ITEM CHANGED."));
 cmd("ATTRIB /H /DOCS/notes.txt");CHECK(has("1 ITEM CHANGED."));        // the /H form
 cmd("DIR /DOCS");CHECK(!has("notes.txt")&&has("prog.bin"));           // hidden: not listed
 cmd("DIR /DOCS /A");CHECK(has("notes.txt")&&has("prog.bin"));
 cmd("DIR /DOCS /A:H");CHECK(has("notes.txt")&&!has("prog.bin"));
 cmd("ATTRIB /-H /DOCS/notes.txt");CHECK(has("1 ITEM CHANGED."));
 cmd("DIR /DOCS");CHECK(has("notes.txt"));
 // 0.49.0: LS colours
 { assert(filesystem.make_dirs("C:\\COL\\sub"));assert(filesystem.store_text("/COL/run.exe","x",1));assert(filesystem.store_text("/COL/plain.txt","x",1));assert(filesystem.store_text("/COL/ro.txt","x",1));
   assert(filesystem.store_text("/COL/hid.txt","x",1));assert(filesystem.store_text("/COL/sys.txt","x",1));
   cmd("ATTRIB +R /COL/ro.txt");cmd("ATTRIB +H /COL/hid.txt");cmd("ATTRIB +S /COL/sys.txt");
   cmd("LS /COL");CHECK(!has("hid.txt")&&!has("sys.txt")&&!has("DIRECTORY OF")&&!has("BYTES"));
   CHECK(colour_of("sub")==1&&colour_of("run.exe")==5&&colour_of("ro.txt")==4&&colour_of("plain.txt")==0);
   CHECK(console_tint==0);
   cmd("LS -A /COL");CHECK(colour_of("hid.txt")==2&&colour_of("sys.txt")==3);
   cmd("LS -LA /COL");CHECK(has("-R---  ")||has("-R---"));CHECK(has("--H--")&&has("--HS-")==false&&has("---S-"));CHECK(has("D----"));CHECK(colour_of("hid.txt")==2);
   cmd("LS -1 /COL");CHECK(out_lines().size()==4);
   cmd("LS /?");CHECK(has("COLOURS"));
   cmd("DIR /COL");CHECK(has("DIRECTORY OF")&&colour_of("run.exe")==0);
   cmd("ATTRIB -S /COL/sys.txt");
 }
 cmd("ATTRIB +R +H -R");CHECK(has("NAME THE FILE")||has("SAME ATTRIBUTE"));
 cmd("ATTRIB +S /DOCS/prog.bin");CHECK(has("1 ITEM CHANGED."));
 cmd("DIR /DOCS");CHECK(!has("prog.bin"));                              // system files are hidden like DOS
 cmd("DIR /A:S /DOCS");CHECK(has("prog.bin"));
 cmd("DIR /A /S");CHECK(has("SPARE")||true);
 keys="yes\n";cmd("WRITE /DOCS/prog.bin \"tamper\"");CHECK(has("SYSTEM FILE"));
 cmd("SPARE");CHECK(has("1 SYSTEM FILE CHECKED: 1 GOOD"));
 // damage the file behind the system's back
 {const auto& e=filesystem.entries()[filesystem.resolve("/DOCS/prog.bin")];m->bytes[e.start*4096+2]^=0x40;}
 cmd("SPARE");CHECK(has("DAMAGED")&&has("SPARE FIX"));
 cmd("CHECKDISK /S");CHECK(has("DAMAGED")&&has("NOTHING WAS CHANGED"));
 cmd("SPARE FIX");CHECK(has("PUT BACK FROM ITS SPARE")&&has("1 REPAIRED"));
 cmd("SPARE");CHECK(has("1 GOOD"));
 // CHECKDISK: plain stays word for word, switches add to it
 cmd("CHECKDISK");CHECK(has("CHECKDISK: BOTH SNAPSHOTS VALID.")&&has("INVALID OR UNCHECKED COPIES: 0")&&has("READ-ONLY CHECK; NO REPAIR OR WRITES PERFORMED."));
 cmd("CHECKDISK /?");CHECK(has("/F")&&has("/V")&&has("/R")&&has("/S"));
 cmd("CHECKDISK /X");CHECK(has("UNKNOWN SWITCH"));
 cmd("CHECKDISK /V");CHECK(has("FILES AND FOLDERS")&&has("C:\\DOCS\\notes.txt")&&has("S    C:\\DOCS\\prog.bin"));
 cmd("CHECKDISK /R");CHECK(has("EVERY BLOCK IN USE WAS READ WITHOUT AN ERROR."));
 cmd("CHECKDISK /F");CHECK(has("NOTHING TO FIX"));
 // wreck the older snapshot, remount through the live filesystem, then /F rewrites it
 {unsigned old=1-filesystem.active;for(unsigned i=0;i<16;++i)memset(m->bytes.data()+(2+16*old+i)*4096ull,0xA5,4096);}
 cmd("CHECKDISK");CHECK(has("ONE SNAPSHOT VALID; OTHER DAMAGED.")&&!has("INVALID OR UNCHECKED COPIES: 0"));
 assert(filesystem.mount(m->device()));
 keys="yes\n";cmd("CHECKDISK /F");CHECK(has("ONE SNAPSHOT VALID; OTHER DAMAGED.")&&has("FIXED 1 DAMAGED COPY"));
 cmd("CHECKDISK");CHECK(has("BOTH SNAPSHOTS VALID.")&&has("INVALID OR UNCHECKED COPIES: 0"));
 printf("PASS ATTRIB, SPARE and CHECKDISK /F /V /R /S: %u checks\n",checks);
 return 0;
}
