#define main original_storage_tests
#include "storage.cpp"
#undef main
#include "ata.hpp"
#include "fat32.hpp"
#include <cstdlib>
unsigned cols=80,rows=25;
void console_size(unsigned& c,unsigned& r){c=cols;r=rows;}
std::string output,keys;
unsigned read_calls=0;
bool counted_read(void*p,uint64_t b,void*out){++read_calls;return Memory::read(p,b,out);}
#include "console_tint.hpp"
std::string tint_log;   // one digit per output character: the colour it was said in (0.49.0)
void say(const char*s){output+=s;tint_log.append(strlen(s),char('0'+console_tint));}
void say_path_with_bold_filename(const char* path){say(path);}
void number(uint64_t n){output+=std::to_string(n);}
void log(const char*){}
void hex(uint64_t){}
uint8_t rtc_index=0;
void out(uint16_t p,uint8_t v){if(p==0x70)rtc_index=v;}
uint8_t in(uint16_t p){if(p!=0x71)return 0;switch(rtc_index){case 4:return 0x12;case 7:return 0x17;case 8:return 0x11;case 9:return 0x26;case 11:return 2;default:return 0;}}
char key(){if(keys.empty()){fprintf(stderr,"Unexpected keyboard read. Output: %s\n",output.c_str());abort();}char c=keys.front();keys.erase(0,1);return c;}
[[noreturn]] void halt(){abort();}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
void power_off(){}void power_reboot(){}
jfs::Device test_disk_device{};bool test_disk_on=false;   // a test may point the "data disk" at its RAM disk (CHECKDISK reads it)
bool ahci_storage_init(){return false;}bool ahci_active(){return test_disk_on;}jfs::Device ahci_device(){return test_disk_device;}const char* ahci_model(){return "";}
uint64_t ahci_blocks(){return 0;}const char* ahci_why(){return "";}bool app_command(int,char**){return false;}void timer_command(){}
namespace gui{bool edit_launch(const char*){return false;}}
#include "../kernel/storage_shell.inc"
#pragma GCC diagnostic pop
void run(std::string cmd,const char* expected){char line[1024];strcpy(line,cmd.c_str());char*a[4];int n=arguments(line,a);output.clear();if(n<0){output="BAD ARGUMENTS";}else assert(storage_command(n,a));if(output.find(expected)==std::string::npos){fprintf(stderr,"Command: %s\nExpected: %s\nActual: %s\n",cmd.c_str(),expected,output.c_str());assert(false);}}
int shell_write_tests(){auto m=std::make_unique<Memory>();auto device=m->device();device.read=counted_read;assert(filesystem.format_blank(device));
 run("WRITE FILE SHOW.TXT \"This is a file. That was a space.\"","OK.");assert(contents(filesystem,"SHOW.TXT")=="This is a file. That was a space.");run("TYPE SHOW.TXT","This is a file. That was a space.");run("DIR","SHOW.TXT");
 keys="no\n";run("WRITE FILE SHOW.TXT \"changed\"","CANCELLED.");assert(contents(filesystem,"SHOW.TXT")=="This is a file. That was a space.");keys="yes\n";run("WRITE SHOW.TXT \"changed\"","OK.");assert(contents(filesystem,"SHOW.TXT")=="changed");
 run("WRITE FILE QUOTE.TXT \"a  b. \"\"quote\"\"\"","OK.");assert(contents(filesystem,"QUOTE.TXT")=="a  b. \"quote\"");
 run("WRITE FILE EMPTY.TXT \"\"","OK.");assert(contents(filesystem,"EMPTY.TXT").empty());run("WRITE FILE BAD.TXT \"oops","BAD ARGUMENTS");assert(filesystem.resolve("BAD.TXT")<0);
 run("WRITE FILE LETTER.TXT \"A: literal text\"","OK.");assert(contents(filesystem,"LETTER.TXT")=="A: literal text");
 run("CD DOCS","");assert(output.empty());run("WRITE FILE JOE.TXT \"subdir\"","OK.");run("CD ..","");assert(output.empty());assert(filesystem.mount(m->device()));run("TYPE DOCS/JOE.TXT","subdir");
 run("A:","A: IS NOT AVAILABLE");run("CD A:\\DOCS","A: IS NOT AVAILABLE");
 run("COPY SHOW.TXT A:\\BAD.TXT","A: IS NOT AVAILABLE");assert(filesystem.resolve("BAD.TXT")<0);
 run("C:","");run("DRIVE","C: JOEFS");
 run("WRITE Case.txt \"MiXeD case 123.\"","OK.");run("TYPE case.TXT","MiXeD case 123.");run("DIR","Case.txt");
 std::string payload(9000,'x');assert(filesystem.store_text("large.txt",payload.data(),payload.size()));filesystem.dev.read=counted_read;read_calls=0;
 run("TYPE large.txt",payload.c_str());assert(read_calls==3);assert(filesystem.mount(device));run("TYPE Case.txt","MiXeD case 123.");

 assert(filesystem.resolve("TEMP")>=0);
 run("COPY *.TXT TEMP","COMPLETED");assert(contents(filesystem,"TEMP/Case.txt")=="MiXeD case 123.");assert(contents(filesystem,"TEMP/large.txt")==payload);
 run("COPY zzz*.TXT TEMP","No matching files.");
 keys="no\n";run("COPY Case.t?t TEMP","0 COMPLETED");assert(contents(filesystem,"TEMP/Case.txt")=="MiXeD case 123.");
 keys="yes\n";run("COPY Case.t?t TEMP","1 COMPLETED");
 run("COPY TEMP/Case.* DOCS","1 COMPLETED");assert(contents(filesystem,"DOCS/Case.txt")=="MiXeD case 123.");
 run("COPY *.TXT SHOW.TXT","EXISTING C: DESTINATION DIRECTORY");
 run("CD TEMP","");assert(output.empty());run("CD","C:\\TEMP");run("PWD","C:\\TEMP");
 run("COPY Case.* .","0 COMPLETED");assert(contents(filesystem,"Case.txt")=="MiXeD case 123.");
 assert(filesystem.mount(device));assert(contents(filesystem,"TEMP/large.txt")==payload);
 // Execute the real dispatcher on an isolated new image for batch safety cases.
 assert(filesystem.format_blank((m=std::make_unique<Memory>())->device()));
 run("MKDIR /Batch","OK.");run("MKDIR /Dest","OK.");
 run("WRITE /Batch/a.txt \"Alpha\"","OK.");run("WRITE /Batch/b.TXT \"Bravo\"","OK.");
 run("WRITE /Batch/plain \"No extension\"","OK.");run("DIR /Batch/*.*","3 FILES");
 run("DIR /B*/?.txt","WILDCARD DIRECTORIES");run("COPY /Batch/*.txt B:\\\\", "NO FAT32 EXCHANGE DISK");
 keys="\x1b";run("TYPE /Batch/*.txt","TYPE CANCELLED");
 keys="N\n";run("DELETE /Batch/*.txt","CANCELLED.");assert(filesystem.resolve("/Batch/a.txt")>=0);
 keys="\x1b";run("DELETE /Batch/*.txt","CANCELLED.");assert(filesystem.resolve("/Batch/b.txt")>=0);
 run("REN /Batch/*.txt *.bak","2 COMPLETED");
 run("WRITE /Batch/b.z \"Keep\"","OK.");run("REN /Batch/*.bak *.z","RENAME COLLISION");assert(filesystem.resolve("/Batch/a.bak")>=0&&filesystem.resolve("/Batch/a.z")<0);
 run("MOVE /Batch/*.bak /Dest","2 COMPLETED");assert(filesystem.resolve("/Batch/a.bak")<0&&contents(filesystem,"/Dest/a.bak")=="Alpha");
 keys="Y\n";run("DELETE /Dest/*.bak","2 COMPLETED");assert(filesystem.resolve("/Dest/a.bak")<0);run("UNDELETE a.bak","OK.");assert(contents(filesystem,"/Dest/a.bak")=="Alpha");
 keys="Y\nYES\n";run("DELETE /Dest/*.bak /P","1 COMPLETED");assert(filesystem.resolve("/Dest/a.bak")<0);
 // Failed staged writes stop the batch and leave both sources intact.
 run("WRITE /Batch/fail.bin \"Original\"","OK.");
 m->calls=0;m->boundary=0;
 run("COPY /Batch/*.bin /Dest","1 FAILED");m->boundary=-1;assert(filesystem.mount(m->device()));
 assert(contents(filesystem,"/Batch/fail.bin")=="Original");
 // A full disk must fail safely through the dispatcher, not just the file API.
 run("WRITE /Batch/x.dat \"X\"","OK.");run("WRITE /Batch/y.dat \"Y\"","OK.");
 run("TOUCH /fill","OK.");jfs::File full;assert(filesystem.open("/fill",full,true));
 auto available=filesystem.free_blocks();assert(available>1);assert(filesystem.truncate(full,(available-1)*jfs::block_size));filesystem.close(full);
 run("COPY /Batch/*.dat /Dest","1 FAILED");assert(contents(filesystem,"/Batch/x.dat")=="X"&&contents(filesystem,"/Batch/y.dat")=="Y");
 puts("PASS batch I/O fault and disk exhaustion: stop, honest totals, intact sources");
 puts("PASS Phase 9 actual dispatcher: shared patterns, cancellation, preflight collisions, atomic MOVE and protected DELETE/restore");
 puts("PASS wildcard COPY: multi-file contents/remount, question mark, source paths, no match, overwrite yes/no, self-copy and invalid target; silent CD and explicit PWD");
 puts("PASS TYPE I/O: 9000 bytes use exactly 3 block reads (previous loop required 71); mixed case survives remount");
 // 0.66.67: UNDELETE /OLD brings back a file whose 10 days ran out while its space is unused
 {auto m2=std::make_unique<Memory>();assert(filesystem.format_blank(m2->device()));
  const uint64_t t0=clock_now()-11ull*86400;
  assert(filesystem.store_text("OLDDOC.TXT","Old words",9));assert(filesystem.protected_delete("OLDDOC.TXT",t0));
  run("UNDELETE /OLD","SPACE NOT WRITTEN OVER");assert(filesystem.resolve("OLDDOC.TXT")<0);
  run("UNDELETE /OLD 1","OK.");assert(contents(filesystem,"OLDDOC.TXT")=="Old words");
  run("UNDELETE /OLD 1","NO SUCH OLD RECORD");run("UNDELETE /OLD 99","USE UNDELETE /OLD ID");}
 puts("PASS actual storage shell: both WRITE syntaxes, full TYPE/DIR content, declined/approved overwrite, doubled quotes, empty/unmatched input, unchanged A: text, directories and remount");return 0;}

#ifndef PHASE10_TEST
int main(){return shell_write_tests();}
#endif
