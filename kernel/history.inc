#include "accounts_core.inc"
// Bounded persistent history; never execute recalled commands automatically.
char history_lines[50][1024]{};unsigned history_count=0,history_index=0;
bool history_dirty=false;
void history_load(){if(!filesystem.mounted)return;jfs::File f;int id=filesystem.resolve(history_file);if(id<0||filesystem.entries()[id].size>51200||!filesystem.open(history_file,f))return;
 static char data[51200];unsigned size=unsigned(filesystem.entries()[id].size);
 bool ok=filesystem.read_file(f,data,size);filesystem.close(f);if(!ok)return;
 unsigned n=0;for(unsigned i=0;i<size&&history_count<50;++i){char c=data[i];if(c=='\n'){history_lines[history_count][n]=0;if(n)++history_count;n=0;}else if(c>=32&&c<127&&n<1023)history_lines[history_count][n++]=c;else break;}history_index=history_count;}

void history_add(const char*s){if(!*s)return;if(history_count&&jfs::same(s,history_lines[history_count-1]))return;if(history_count==50){for(unsigned i=1;i<50;++i)jfs::copy(history_lines[i-1],history_lines[i],1024);--history_count;}jfs::copy(history_lines[history_count++],s,jfs::length(s)+1);history_index=history_count;history_dirty=true;}
void history_save(){if(!history_dirty||!filesystem.mounted)return;uint64_t started=perf::enabled?perf::ticks():0;static char data[51200];unsigned n=0;for(unsigned i=0;i<history_count;++i){unsigned m=jfs::length(history_lines[i]);jfs::copy(data+n,history_lines[i],m);n+=m;data[n++]='\n';}int id=filesystem.resolve(history_file);if(id<0){if(!filesystem.create(history_file)){say("HISTORY SAVE FAILED.\n");return;}id=filesystem.resolve(history_file);}if(!filesystem.rewrite(unsigned(id),n,0,data,n))say("HISTORY SAVE FAILED.\n");else {history_dirty=false;}if(perf::enabled){log("TIMING history cycles=");hex(perf::ticks()-started);log("\n");}}

// History stays in RAM while the shell runs. SHUTDOWN is the only save caller.
