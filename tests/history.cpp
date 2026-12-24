#define main previous_storage_tests
#include "storage.cpp"
#undef main
static jfs::Fs& filesystem=fs;
void say(const char*){}
#include "perf.hpp"
void log(const char*){}
void hex(uint64_t){}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "../kernel/history.inc"
#pragma GCC diagnostic pop
void reset_history(){memset(history_lines,0,sizeof history_lines);history_count=history_index=0;history_dirty=false;}
int main(){
 auto memory=std::make_unique<Memory>();auto&m=*memory;assert(fs.format_blank(m.device()));
 m.calls=0;history_add("ver");history_add("ver");history_add("");assert(history_count==1&&m.calls==0);
 for(int i=1;i<8;++i){std::string s="command "+std::to_string(i);history_add(s.c_str());}
 assert(history_dirty&&m.calls==0);history_save();assert(!history_dirty&&m.calls>0);auto expected=contents(fs,"/SYSTEM/HISTORY.TXT");
 reset_history();history_load();assert(history_count==8&&std::string(history_lines[0])=="ver"&&history_index==8);
 m.calls=0;for(int i=0;i<100;++i){std::string command="ram command "+std::to_string(i);history_add(command.c_str());}assert(m.calls==0&&history_dirty);
 for(int i=0;i<65;++i){std::string s="new "+std::to_string(i);history_add(s.c_str());}history_save();assert(history_count==50);
 reset_history();history_load();assert(history_count==50&&std::string(history_lines[0])=="new 15"&&std::string(history_lines[49])=="new 64");
 // Failed snapshot update never marks the dirty batch saved; old file survives.
 auto stable=contents(fs,"/SYSTEM/HISTORY.TXT");history_add("unsaved");m.boundary=m.calls;history_save();assert(history_dirty);m.boundary=-1;assert(fs.mount(m.device()));assert(contents(fs,"/SYSTEM/HISTORY.TXT")==stable);
 reset_history();history_load();assert(std::string(history_lines[49])=="new 64");
 // Full-width commands must fit the enlarged serialization buffer exactly.
 reset_history();for(int i=0;i<50;++i){std::string s(1023,'x');s[0]=char('A'+i%26);history_add(s.c_str());}
 history_save();assert(!history_dirty&&contents(fs,"/SYSTEM/HISTORY.TXT").size()==51200);
 reset_history();history_load();assert(history_count==50&&strlen(history_lines[49])==1023);
 puts("PASS history: 100 commands cause no disk I/O; explicit shutdown-style save/reload; duplicate/empty filtering; 50-entry rollover/reload; failed save preserves previous snapshot");
}
