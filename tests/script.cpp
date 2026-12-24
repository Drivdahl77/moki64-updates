// Host test of include/script.hpp
#include "../include/script.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
static std::string said,ran;
static void do_exec(char* l){ran+=l;ran+="|";}
static bool do_exists(const char* p){return !std::strcmp(p,"C:\\HERE.TXT");}
static void do_say(const char* t){said+=t;}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static bool go(const char* t,std::initializer_list<const char*> a={}){said.clear();ran.clear();std::vector<const char*>v(a);return script::run(t,unsigned(std::strlen(t)),v.data(),unsigned(v.size()),{do_exec,do_exists,do_say});}
int main(){
 CHECK(go("VER\n# note\n\nREM another\nMEM\n")&&ran=="VER|MEM|");
 CHECK(go("ECHO Hello there\r\necho  again\n")&&said=="Hello there\nagain\n"&&ran.empty());
 CHECK(go("REPEAT 3\nDIR\nEND\nVER")&&ran=="DIR|DIR|DIR|VER|");
 CHECK(go("REPEAT 2\nREPEAT 2\nX\nEND\nY\nEND")&&ran=="X|X|Y|X|X|Y|");
 CHECK(go("REPEAT 0\nX\nREPEAT 5\nX\nEND\nEND\nVER")&&ran=="VER|");
 CHECK(go("VER\nSTOP\nMEM")&&ran=="VER|");
 CHECK(go("IF EXISTS C:\\HERE.TXT TYPE C:\\HERE.TXT\nIF NOT EXISTS C:\\HERE.TXT ECHO x\nIF EXISTS C:\\NO.TXT VER\nIF NOT EXISTS C:\\NO.TXT MEM")&&ran=="TYPE C:\\HERE.TXT|MEM|");
 CHECK(go("DIR %1 %2 100%%\nTYPE %3",{"C:\\A","B"})&&ran=="DIR C:\\A B 100%|TYPE |");
 // ECHO and STOP also work after IF (0.66.60)
 CHECK(go("IF EXISTS C:\\HERE.TXT ECHO it is here\nIF NOT EXISTS C:\\HERE.TXT ECHO nope\nIF EXISTS C:\\HERE.TXT STOP\nVER")&&said=="it is here\n"&&ran.empty());
 // mistakes
 CHECK(!go("END")&&said.find("LINE 1")!=std::string::npos);
 CHECK(!go("VER\nREPEAT 2\nVER")&&said.find("NO END")!=std::string::npos&&ran=="VER|VER|");
 CHECK(!go("REPEAT x\nEND")&&said.find("NUMBER")!=std::string::npos);
 CHECK(!go("REPEAT 99999\nREPEAT 99999\nX\nEND\nEND")&&said.find("TOO MANY")!=std::string::npos);
 CHECK(!go("IF EXISTS\n")&&!go("IF MAYBE X Y\n")&&!go("IF EXISTS C:\\A\n"));
 CHECK(!go("REPEAT 0\nX"));
 { std::string deep;for(int i=0;i<7;++i)deep+="REPEAT 1\n";CHECK(!go(deep.c_str())&&said.find("DEEP")!=std::string::npos); }
 { std::string longl="ECHO ";longl.append(300,'a');CHECK(!go(longl.c_str())&&said.find("TOO LONG")!=std::string::npos); }
 { std::string many;for(int i=0;i<450;++i)many+="VER\n";CHECK(!go(many.c_str())&&said.find("400 LINES")!=std::string::npos); }
 CHECK(go("")&&go("\n\n")&&go("   ")&&ran.empty());
 CHECK(go("  VER  \n\tMEM")&&ran=="VER|MEM|");
 CHECK(go("repeat 2\nver\nend")&&ran=="ver|ver|");
 CHECK(go("ECHOES\nREPEATER 3")&&ran=="ECHOES|REPEATER 3|");   // only whole words are keywords
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("script tests passed\n");return 0;
}
