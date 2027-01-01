// Host test of include/permissions.hpp: every call number has exactly one kind, the groups match the numbers in the program sources.
#include "../include/permissions.hpp"
#include <cstdio>
#include <cstring>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 // the calls the kernel has numbers for: 0 to 18, 20 to 113, 115 and 116 are used; 19, 114 and anything past 119 belong to nobody
 for(unsigned n=0;n<=119;++n){
  const uint32_t k=perm::for_call(n);
  if(n==19||n==114){CHECK(k==perm::unknown);continue;}
  CHECK(k==perm::None||(k!=perm::unknown&&(k&(k-1))==0));   // none, or one kind exactly
 }
 CHECK(perm::for_call(114)==perm::unknown&&perm::for_call(117)==perm::Sound&&perm::for_call(118)==perm::Sound&&perm::for_call(119)==perm::DellLink&&perm::for_call(120)==perm::None&&perm::for_call(121)==perm::None&&perm::for_call(122)==perm::unknown&&perm::for_call(115)==perm::FileManager&&perm::for_call(116)==perm::FileManager&&perm::for_call(1000)==perm::unknown);
 // spot checks that say what each kind is for
 CHECK(perm::for_call(3)==perm::None&&perm::for_call(17)==perm::None&&perm::for_call(0)==perm::None);
 CHECK(perm::for_call(22)==perm::Files&&perm::for_call(23)==perm::Files&&perm::for_call(11)==perm::Files);
 CHECK(perm::for_call(60)==perm::Network&&perm::for_call(71)==perm::HomeNetwork&&perm::for_call(92)==perm::ServerFiles);
 CHECK(perm::for_call(38)==perm::Sound&&perm::for_call(44)==perm::Memory&&perm::for_call(77)==perm::Settings);
 CHECK(perm::for_call(97)==perm::Console&&perm::for_call(105)==perm::Clock&&perm::for_call(89)==perm::Background);
 // every kind is used by some call, and the names line up
 for(unsigned b=0;b<perm::kind_count;++b){bool used=false;for(unsigned n=0;n<=119;++n)if(perm::for_call(n)==(1u<<b))used=true;CHECK(used&&perm::kind_names[b][0]);}
 // the table: no duplicates, the Calculator cannot reach the network, the Browser cannot touch the sound card
 for(unsigned i=0;i<perm::table_count;++i)for(unsigned j=i+1;j<perm::table_count;++j)CHECK(std::strcmp(perm::table[i].name,perm::table[j].name)!=0);
 for(unsigned i=0;i<perm::table_count;++i){
  const auto& e=perm::table[i];
  if(!std::strcmp(e.name,"CALC")){CHECK(!(e.allowed&perm::Network)&&!(e.allowed&perm::Files));}
  if(!std::strcmp(e.name,"BROWSER")){CHECK((e.allowed&perm::Network)&&!(e.allowed&perm::Sound)&&!(e.allowed&perm::Settings));}
  if(!std::strcmp(e.name,"SAVER")){CHECK(e.allowed==perm::Clock);}
 }
 // 0.66.53: the slots. The Calculator (0) may paste but not read files; the Browser (8) may use the internet, not the sound card;
 // the test programs (2 and 12) may only draw, log and quit; every program has a name in its slot
 CHECK(perm::allows(0,3)&&perm::allows(0,8)&&!perm::allows(0,22)&&!perm::allows(0,60)&&!perm::allows(0,76));
 CHECK(perm::allows(8,60)&&perm::allows(8,22)&&!perm::allows(8,38)&&!perm::allows(8,76)&&!perm::allows(8,97));
 CHECK(perm::allows(2,1)&&perm::allows(2,0)&&perm::allows(2,2)&&!perm::allows(2,22)&&!perm::allows(2,8)&&perm::allows(12,3)&&!perm::allows(12,23));
 // 0.108.0: the Dell Browser (18) works on what comes from outside: its one connection and a second thread, no files, no network of its own, no clipboard; and nobody else gets that connection
 CHECK(perm::allows(18,119)&&perm::allows(18,88)&&!perm::allows(18,22)&&!perm::allows(18,11)&&!perm::allows(18,60)&&!perm::allows(18,71)&&!perm::allows(18,92)&&!perm::allows(18,8)&&!perm::allows(18,97)&&!perm::allows(18,77));
 for(unsigned i=0;i<18;++i)CHECK(!perm::allows(i,119));
 CHECK(perm::allows(13,97)&&perm::allows(13,100)&&!perm::allows(13,22)&&perm::allows(14,105)&&perm::allows(14,17)&&!perm::allows(14,22));
 CHECK(perm::allows(7,88)&&perm::allows(7,94)&&perm::allows(7,44)&&!perm::allows(7,60)&&perm::allows(6,38)&&!perm::allows(6,60));
 CHECK(perm::allows(11,77)&&perm::allows(11,102)&&!perm::allows(11,56)&&perm::allows(9,64)&&perm::allows(10,71)&&!perm::allows(10,64));
 CHECK(perm::allows(0,18)&&!perm::allows(0,19)&&!perm::allows(0,106)&&!perm::allows(0,5000)&&!perm::allows(0,~0ull)&&perm::allows(20,3));
 for(unsigned sl=0;sl<15;++sl){if(sl==2||sl==12){CHECK(!perm::slot_names[sl][0]);continue;}bool found=false;for(unsigned i=0;i<perm::table_count;++i)if(perm::same_name(perm::table[i].name,perm::slot_names[sl]))found=true;CHECK(found);}
 // 0.93.0: programs made with the toolkit (16): their window, files, the clipboard and the clock, nothing else
 for(unsigned n=0;n<=116;++n){const uint32_t k=perm::for_call(n);CHECK(perm::allows(16,n)==(n!=19&&n!=114&&(k&~(perm::Files|perm::Clipboard|perm::Clock))==0));}
 CHECK(!perm::allows(16,60)&&!perm::allows(16,64)&&!perm::allows(16,97)&&!perm::allows(16,77)&&perm::allows(16,22)&&perm::allows(16,110));
 CHECK(perm::allowed_in_slot(99)==perm::None&&!perm::allows(99,22));
 // 0.66.54: the file C:\APPS\PERMS.TXT. The text APP INSTALL writes gives exactly the built-in lists.
 {
  char buf[2048];const unsigned l=perm::render(buf,sizeof buf);CHECK(l>100&&l<2000);
  perm::parse(buf,l);CHECK(perm::file_bad==0&&perm::file_programs==perm::table_count);
  for(unsigned sl=0;sl<15;++sl)CHECK(perm::allowed_in_slot(sl)==perm::builtin_in_slot(sl));
  // an edited file: the Calculator may now read files; lower case, spaces, comments and blank lines are fine; a program not named keeps its list
  const char t1[]="# test\n\n calc = clipboard, files \r\nSOLITAIRE=\nsaver=Clock\n";
  perm::parse(t1,sizeof t1-1);CHECK(perm::file_bad==0&&perm::file_programs==3);
  CHECK(perm::allows(0,22)&&perm::allows(0,8)&&!perm::allows(0,60));
  CHECK(perm::allowed_in_slot(1)==perm::None&&perm::allowed_in_slot(14)==perm::Clock);
  CHECK(perm::allowed_in_slot(8)==perm::builtin_in_slot(8)&&perm::allows(8,60));
  // lines that are not understood are left out, and counted; they never grant anything
  const char t2[]="CALC=Clipboard,Teleport\nNOSUCH=Files\nEDIT Files\nBROWSER=Files\n";
  perm::parse(t2,sizeof t2-1);CHECK(perm::file_bad==3&&perm::file_programs==1&&std::strcmp(perm::file_first_bad,"CALC=Clipboard,Teleport")==0);
  CHECK(perm::allowed_in_slot(0)==perm::builtin_in_slot(0)&&!perm::allows(0,22)&&perm::allowed_in_slot(8)==perm::Files&&!perm::allows(8,60));
  // the two test-program slots and unnamed slots cannot be given anything, even by a file
  const char t3[]="=Files\nTEST=Files\n";perm::parse(t3,sizeof t3-1);CHECK(perm::file_programs==0&&!perm::allows(2,22)&&!perm::allows(12,22));
  // no last newline, and an empty file
  const char t4[]="EDIT=Files";perm::parse(t4,sizeof t4-1);CHECK(perm::file_programs==1&&perm::allows(3,22)&&!perm::allows(3,8));
  perm::parse("",0);CHECK(perm::file_programs==0&&perm::allows(3,8));
  perm::forget_file();
 }
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("permissions table tests passed\n");return 0;
}
