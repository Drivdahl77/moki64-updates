#define PHASE10_TEST
#include "shell_write.cpp"
int main(){
 auto m=std::make_unique<Memory>();assert(filesystem.format_blank(m->device()));
 run("MKDIR /Sort","OK.");run("MKDIR /Sort/ZETA","OK.");
 run("WRITE /Sort/zebra.txt \"Z\"","OK.");run("WRITE /Sort/apple.txt \"A\"","OK.");run("MKDIR /Sort/ALPHA","OK.");
 for(const char* c:{"DIR /Sort","DIR /Sort/*","DIR /Sort/*.*"}){
  run(c,"2 FILES, 2 DIRECTORIES, 2 BYTES");
  assert(output.find("ALPHA")<output.find("ZETA"));assert(output.find("ZETA")<output.find("apple.txt"));assert(output.find("apple.txt")<output.find("zebra.txt"));
  assert(output.find("BYTES AVAILABLE")!=std::string::npos);
 }
 run("DIR /Sort/*.TXT","2 FILES, 0 DIRECTORIES");assert(output.find("apple.txt")<output.find("zebra.txt"));
 run("DIR /Sort/ALPHA","0 FILES, 0 DIRECTORIES, 0 BYTES");
 run("DIR /Sort/ALPHA/*.txt","No matching files.");
 assert(contents(filesystem,"/Sort/apple.txt")=="A");assert(filesystem.mount(m->device()));
 run("DIR /Sort","2 FILES");assert(output.find("ALPHA")<output.find("apple.txt"));
 for(unsigned width:{80u,64u,40u}){cols=width;run("HELP","MOKI 64 COMMAND REFERENCE");
  for(const char* group:{"\nFile\n","\nDirectory\n","\nSystem\n","\nUtility\n","\nNetwork\n"})assert(output.find(group)!=std::string::npos);
  assert(output.find("UNDELETE")!=std::string::npos&&output.find("RETENTION")!=std::string::npos);
  assert(output.find("IPCONFIG")!=std::string::npos&&output.find("FETCH")!=std::string::npos&&output.find("NSLOOKUP")!=std::string::npos);
  assert(output.find("PATH ")!=std::string::npos);   // 0.28.1: PATH (the search path) is a command now
  if(width==80){size_t start=0;while(start<output.size()){size_t end=output.find('\n',start);if(end==std::string::npos)end=output.size();assert(end-start<=80);start=end+1;}}
 }
 for(const char* topic:{"DIR","COPY","DELETE","DEL","UNDELETE","RETENTION","TYPE","MOVE","REN","RENAME","APPEND","WRITE","FORMAT","SHUTDOWN","PERF","MD","RMDIR","IPCONFIG","PING","NSLOOKUP","FETCH","PCI","NETSCAN","PATH"})run(std::string("HELP ")+topic,"Example:");
 run("HELP PATH","PATH ; EMPTIES IT");
 run("HELP DELETE","VERIFIED ZERO FILL");run("HELP RETENTION","EXISTING EXPIRATION TIMES DO NOT CHANGE");
 puts("PASS Phase 10: actual dispatcher directory-first ordering, wildcard/path/empty listings, counts/space, unchanged contents/remount, HELP groups/aliases/examples at 80/64/40 columns");
}
