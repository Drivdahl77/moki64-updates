// Host test for "| MORE" (include/more.hpp): the pipe parsing, and the pager run over real
// command output from the storage dispatcher (DIR /S, HELP, TYPE) on a RAM-disk JoeFS.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/more.cpp -o build/more-test
#define PHASE10_TEST
#include "shell_write.cpp"
#include "more.hpp"
#include <vector>

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)

static std::string split(const char* in,int expect){char b[256];strcpy(b,in);const int r=more::split(b);CHECK(r==expect);return b;}

// A screen like the console's: what the pager lets through, with the prompts marked.
struct Screen {
 std::string shown;std::string answers;unsigned prompts=0;
 std::vector<unsigned> lines_between;unsigned since=0;
 void run(more::Pager& p,const std::string& text){
  for(char c:text){
   const bool ok=p.put(c,[&]{++prompts;lines_between.push_back(since);since=0;shown+="<MORE>";
    if(answers.empty()){fprintf(stderr,"pager asked for a key with none left after:\n%s\n",shown.c_str());abort();}
    const char k=answers.front();answers.erase(0,1);return k;});
   if(!ok)continue;
   shown+=c;if(c=='\n')++since;
  }
 }
};
static std::string capture(const std::string& command){
 char line[1024];strcpy(line,command.c_str());char* a[9];static char spill[64];
 const int n=command_arguments(line,a,spill);CHECK(n>0);output.clear();CHECK(storage_command(n,a));return output;
}

int main(){
 // ---- the pipe ------------------------------------------------------------------------------------------
 CHECK(split("DIR",0)=="DIR");
 CHECK(split("DIR /S | MORE",1)=="DIR /S");
 CHECK(split("dir /s|more",1)=="dir /s");
 CHECK(split("TYPE notes.txt  |   More  ",1)=="TYPE notes.txt");
 CHECK(split("WRITE a.txt \"x | y\"",0)=="WRITE a.txt \"x | y\"");      // a quoted | is text
 split("DIR | SORT",-1);split("DIR | MORE X",-1);split("DIR | MOREOVER",-1);split("DIR |",-1);
 CHECK(split("| MORE",1)=="");

 // ---- the pager ---------------------------------------------------------------------------------------
 std::string text;for(int i=1;i<=50;++i)text+="line "+std::to_string(i)+"\n";
 { more::Pager p;p.begin(80,10);Screen s;s.answers="     ";s.run(p,text);
   CHECK(s.prompts==5);for(unsigned n:s.lines_between)CHECK(n==9);   // 9 lines, then the prompt on row 10
   CHECK(s.shown.find("line 9\n<MORE>line 10\n")!=std::string::npos);
   CHECK(s.shown.find("line 50\n")!=std::string::npos&&s.shown.substr(s.shown.size()-6)!="<MORE>");}  // no prompt after the end
 { more::Pager p;p.begin(80,10);Screen s;s.answers="\n\n ";s.run(p,text.substr(0,text.find("line 21")));
   // Enter shows one more line at a time
   CHECK(s.shown.find("line 9\n<MORE>line 10\n<MORE>line 11\n<MORE>line 12\n")!=std::string::npos);}
 { more::Pager p;p.begin(80,10);Screen s;s.answers="q";s.run(p,text);
   CHECK(s.prompts==1&&p.quit&&s.shown.find("line 10")==std::string::npos);}  // Q drops the rest
 { more::Pager p;p.begin(80,10);Screen s;s.answers="\x1b";s.run(p,text);CHECK(p.quit&&s.shown.find("line 10")==std::string::npos);}
 { more::Pager p;p.begin(80,10);Screen s;s.run(p,"short\noutput\n");CHECK(s.prompts==0&&s.shown=="short\noutput\n");}
 // long lines count as the rows they wrap onto
 { more::Pager p;p.begin(20,6);Screen s;s.answers="  ";std::string t;for(int i=0;i<4;++i)t+=std::string(45,'x')+"\n";s.run(p,t);
   // 45 characters on 20 columns take 3 rows; 5 rows fit one line and 40 characters of the next
   CHECK(s.prompts==2);CHECK(s.shown.find("<MORE>")==46+40);}
 { more::Pager p;Screen s;s.run(p,text);CHECK(s.prompts==0);}             // not begun: passes everything
 { more::Pager p;p.begin(80,10);p.end();CHECK(!p.active);}

 // ---- real command output ----------------------------------------------------------------------------------
 auto m=std::make_unique<Memory>();assert(filesystem.format_blank(m->device()));capture("MKDIR /Many");
 for(int d=0;d<6;++d){char path[64];snprintf(path,sizeof path,"/Many/D%d",d);capture(std::string("MKDIR ")+path);
  for(int f=0;f<8;++f){char file[128];snprintf(file,sizeof file,"%s/file%d.txt",path,f);assert(filesystem.store_text(file,"abc",3));}}
 const std::string dir=capture("DIR /Many /S");
 { more::Pager p;p.begin(80,25);Screen s;s.answers=std::string(10,' ');s.run(p,dir);
   CHECK(s.prompts>=3);for(unsigned n:s.lines_between)CHECK(n==24);
   std::string unpaged;for(size_t i=0;i<s.shown.size();){if(s.shown.compare(i,6,"<MORE>")==0){i+=6;continue;}unpaged+=s.shown[i++];}
   CHECK(unpaged==dir);}                                                     // nothing lost or changed
 { more::Pager p;p.begin(80,25);Screen s;s.answers="q";s.run(p,dir);CHECK(s.shown.find("TOTAL FILES LISTED")==std::string::npos);}
 const std::string help=capture("HELP");CHECK(help.find("MORE")!=std::string::npos);
 { more::Pager p;p.begin(80,12);Screen s;s.answers="   ";s.run(p,help);CHECK(s.prompts>=1);}
 CHECK(capture("HELP MORE").find("SPACE NEXT SCREEN")!=std::string::npos);
 CHECK(capture("HELP MORE").find("Example: DIR /S | MORE")!=std::string::npos);
 std::string long_text;for(int i=0;i<200;++i)long_text+="Paragraph "+std::to_string(i)+"\n";
 assert(filesystem.store_text("/long.txt",long_text.data(),long_text.size()));
 const std::string typed=capture("TYPE /long.txt");
 { more::Pager p;p.begin(80,25);Screen s;s.answers=std::string(20,' ');s.run(p,typed);CHECK(s.prompts==8);}
 printf("PASS | MORE: %u checks (pipe parsing, Space/Enter/Q/Esc, wrapping, DIR /S, HELP and TYPE output)\n",checks);
 return 0;
}
