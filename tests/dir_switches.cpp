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
 output.clear();const int argc=command_arguments(line,args,spill);
 if(argc<0){output="BAD ARGUMENTS OR UNMATCHED QUOTE. USE HELP.\n";return;}
 if(!storage_command(argc,args))output="NOT A STORAGE COMMAND";
}
static bool has(const char* s){return output.find(s)!=std::string::npos;}
static size_t at(const char* s){const size_t p=output.find(s);if(p==std::string::npos){fprintf(stderr,"missing \"%s\" in:\n%s\n",s,output.c_str());abort();}return p;}
static std::vector<std::string> out_lines(){std::vector<std::string> v;size_t s=0;while(s<output.size()){size_t e=output.find('\n',s);if(e==std::string::npos)e=output.size();v.push_back(output.substr(s,e-s));s=e+1;}return v;}

// ---- a small FAT32 image -----------------------------------------------------------------------------------
namespace img {
constexpr uint32_t reserved=32,fats=2,clusters=66000,fatsize=(clusters+2)*4/512+1,total=reserved+fats*fatsize+clusters;
std::vector<uint8_t> disk(size_t(total)*512);
uint32_t next_cluster=3;
void put16(uint8_t* p,unsigned v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
void put32(uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
void set_fat(uint32_t c,uint32_t v){for(uint32_t f=0;f<fats;++f)put32(&disk[(size_t(reserved)+f*fatsize)*512+c*4],v);}
uint8_t* cluster(uint32_t c){return &disk[(size_t(reserved)+fats*fatsize+(c-2))*512];}
uint16_t date(int y,int m,int d){return uint16_t((y-1980)<<9|m<<5|d);}
uint16_t time(int h,int m){return uint16_t(h<<11|m<<5);}
std::map<uint32_t,unsigned> used;   // directory cluster -> entries written
uint8_t* slot(uint32_t dir){unsigned& n=used[dir];return cluster(dir)+32*(n++);}
void short_name(uint8_t* p,const char* alias){
 memset(p,' ',11);const char* dot=strchr(alias,'.');
 for(int i=0;alias[i]&&alias+i!=dot&&i<8;++i)p[i]=uint8_t(alias[i]);
 if(dot)for(int i=0;dot[1+i]&&i<3;++i)p[8+i]=uint8_t(dot[1+i]);
}
// Adds an entry; a long name gets LFN entries in front of it. Returns its cluster (folders).
uint32_t add(uint32_t dir,const char* alias,uint8_t attr,uint32_t size,uint16_t md,uint16_t mt,uint16_t cd,uint16_t ct,const char* long_name=nullptr){
 uint8_t sn[11];short_name(sn,alias);
 if(long_name){
  uint8_t sum=0;for(int i=0;i<11;++i)sum=uint8_t(((sum&1)<<7)+(sum>>1)+sn[i]);
  const unsigned len=unsigned(strlen(long_name)),parts=(len+12)/13;
  for(unsigned k=parts;k>=1;--k){
   uint8_t* p=slot(dir);memset(p,0,32);p[0]=uint8_t(k|(k==parts?0x40:0));p[11]=0x0f;p[13]=sum;
   const unsigned offsets[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
   for(unsigned i=0;i<13;++i){const unsigned at=(k-1)*13+i;const unsigned v=at<len?uint8_t(long_name[at]):at==len?0:0xffff;put16(p+offsets[i],v);}
  }
 }
 uint8_t* p=slot(dir);memset(p,0,32);memcpy(p,sn,11);p[11]=attr;
 put16(p+14,ct);put16(p+16,cd);put16(p+22,mt);put16(p+24,md);put32(p+28,size);
 uint32_t c=0;if(attr&0x10){c=next_cluster++;set_fat(c,0x0fffffff);}
 put16(p+20,c>>16);put16(p+26,c&0xffff);
 return c;
}
bool read(void*,uint64_t n,void* out){if(n>=total)return false;memcpy(out,&disk[size_t(n)*512],512);return true;}
void build(){
 uint8_t* b=disk.data();b[0]=0xeb;b[1]=0x58;b[2]=0x90;put16(b+11,512);b[13]=1;put16(b+14,reserved);b[16]=fats;
 put32(b+32,total);put32(b+36,fatsize);put32(b+44,2);put16(b+48,1);put16(b+50,6);b[510]=0x55;b[511]=0xaa;
 uint8_t* fi=disk.data()+512;put32(fi,0x41615252);put32(fi+484,0x61417272);put32(fi+488,0xffffffff);put32(fi+492,0xffffffff);put32(fi+508,0xaa550000);
 set_fat(0,0x0ffffff8);set_fat(1,0x0fffffff);set_fat(2,0x0fffffff);
 const uint32_t docs=add(2,"DOCS",0x10,0,date(2025,3,4),time(9,15),date(2025,3,4),time(9,15));
 add(2,"GAMES",0x12,0,date(2025,3,5),time(10,0),date(2025,3,5),time(10,0));
 add(2,"README.TXT",0x20,120,date(2024,1,2),time(8,0),date(2023,5,6),time(7,0));
 add(2,"BIG.DAT",0x20,5000,date(2026,6,30),time(23,59),date(2020,1,1),time(0,0));
 add(2,"SECRET.SYS",0x26,10,date(2024,2,2),time(2,2),date(2024,2,2),time(2,2));
 add(2,"LONGRE~1.TXT",0x21,300,date(2025,12,25),time(12,30),date(2025,12,24),time(11,0),"Long Report.txt");
 add(docs,"A.TXT",0x20,5,date(2025,1,1),time(1,1),date(2025,1,1),time(1,1));
 add(docs,"B.TXT",0x20,7,date(2025,1,2),time(1,1),date(2025,1,2),time(1,1));
 const uint32_t sub=add(docs,"SUB",0x10,0,date(2025,1,3),time(1,1),date(2025,1,3),time(1,1));
 add(sub,"C.TXT",0x20,9,date(2025,1,4),time(1,1),date(2025,1,4),time(1,1));
}
}

int main(){
 // ---- C: -----------------------------------------------------------------------------------------------------------
 auto m=std::make_unique<Memory>();assert(filesystem.format_blank(m->device()));
 for(const char* c:{"MKDIR /Sort","MKDIR /Sort/ZETA","MKDIR /Sort/ALPHA","MKDIR /Sort/ALPHA/DEEP"}){cmd(c);CHECK(has("OK."));}
 assert(filesystem.store_text("/Sort/zebra.txt","Z",1));assert(filesystem.store_text("/Sort/apple.txt","A",1));
 std::string big(1500,'b');assert(filesystem.store_text("/Sort/big.dat",big.data(),big.size()));
 assert(filesystem.store_text("/Sort/note.md","12345",5));assert(filesystem.store_text("/Sort/ALPHA/inner.txt","xyz",3));
 assert(filesystem.store_text("/Sort/ALPHA/DEEP/deep.txt","dddd",4));assert(filesystem.store_text("/Sort/ZETA/z.bin","zz",2));

 // Plain DIR: the familiar listing (folders first, by name, counts, space).
 cmd("DIR /Sort");
 { const auto l=out_lines();CHECK(l[0]=="DIRECTORY OF C:\\Sort");
   CHECK(l[1]=="         <DIR>  ALPHA");CHECK(l[2]=="         <DIR>  ZETA");
   CHECK(l[3]=="             1  apple.txt");CHECK(l[4]=="         1,500  big.dat");CHECK(l[5]=="             5  note.md");CHECK(l[6]=="             1  zebra.txt");
   CHECK(l[7]=="4 FILES, 2 DIRECTORIES, 1,507 BYTES");CHECK(l[8].find(" BYTES AVAILABLE")!=std::string::npos);CHECK(l.size()==9);}
 cmd("DIR /Sort /-C");CHECK(has("          1500  big.dat")&&has("1507 BYTES"));
 // /W and /D
 cmd("DIR /Sort /W");
 { const auto l=out_lines();CHECK(l[1]=="[ALPHA]         [ZETA]          apple.txt       big.dat         note.md");   // five across, as in DOS
   CHECK(l[2]=="zebra.txt");CHECK(l[3]=="4 FILES, 2 DIRECTORIES, 1,507 BYTES");}
 cols=40;cmd("DIR /Sort /W");                                  // 16-wide columns: two per line
 { const auto l=out_lines();CHECK(l[1]=="[ALPHA]         [ZETA]");CHECK(l[2]=="apple.txt       big.dat");CHECK(l[3]=="note.md         zebra.txt");}
 cmd("DIR /Sort /D");                                          // down the columns
 { const auto l=out_lines();CHECK(l[1]=="[ALPHA]         big.dat");CHECK(l[2]=="[ZETA]          note.md");CHECK(l[3]=="apple.txt       zebra.txt");}
 cols=80;
 // /B and /L
 cmd("DIR /Sort /B");CHECK(output=="ALPHA\nZETA\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 cmd("DIR /Sort /B /L");CHECK(output=="alpha\nzeta\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 // /O
 cmd("DIR /Sort /B /O:-N");CHECK(output=="ZETA\nzebra.txt\nnote.md\nbig.dat\napple.txt\nALPHA\n");
 cmd("DIR /Sort /B /O:S");CHECK(output.find("ALPHA\nZETA\napple.txt\nzebra.txt\nnote.md\nbig.dat\n")==0);
 cmd("DIR /Sort /B /O:-S");CHECK(output.find("big.dat\nnote.md\n")==0);
 cmd("DIR /Sort /B /O:E");CHECK(output=="ALPHA\nZETA\nbig.dat\nnote.md\napple.txt\nzebra.txt\n");
 cmd("DIR /Sort /B /O:-GN");CHECK(output=="apple.txt\nbig.dat\nnote.md\nzebra.txt\nALPHA\nZETA\n");
 cmd("DIR /Sort /B /O");CHECK(output=="ALPHA\nZETA\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 cmd("DIR /Sort /B /ON");CHECK(output=="ALPHA\napple.txt\nbig.dat\nnote.md\nzebra.txt\nZETA\n");   // no G: mixed
 cmd("DIR /Sort /B /O:D");CHECK(output=="ALPHA\napple.txt\nbig.dat\nnote.md\nzebra.txt\nZETA\n");  // C: keeps no dates: name order
 // /A
 cmd("DIR /Sort /B /A:D");CHECK(output=="ALPHA\nZETA\n");
 cmd("DIR /Sort /B /A-D");CHECK(output=="apple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 cmd("DIR /Sort /A:H");CHECK(has("0 FILES, 0 DIRECTORIES, 0 BYTES"));
 cmd("DIR /Sort /B /A");CHECK(output=="ALPHA\nZETA\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 // /S
 cmd("DIR /Sort /S");
 { CHECK(at("DIRECTORY OF C:\\Sort\n")<at("DIRECTORY OF C:\\Sort\\ALPHA\n"));
   CHECK(at("DIRECTORY OF C:\\Sort\\ALPHA\n")<at("DIRECTORY OF C:\\Sort\\ALPHA\\DEEP\n"));
   CHECK(at("DIRECTORY OF C:\\Sort\\ALPHA\\DEEP\n")<at("DIRECTORY OF C:\\Sort\\ZETA\n"));
   CHECK(has("\n\nDIRECTORY OF C:\\Sort\\ALPHA\n"));
   CHECK(at("TOTAL FILES LISTED:\n7 FILES, 3 DIRECTORIES, 1,516 BYTES\n")<at(" BYTES AVAILABLE"));}
 cmd("DIR /Sort/*.txt /S /B");CHECK(output=="C:\\Sort\\apple.txt\nC:\\Sort\\zebra.txt\nC:\\Sort\\ALPHA\\inner.txt\nC:\\Sort\\ALPHA\\DEEP\\deep.txt\n");
 cmd("DIR /Sort/*.txt /S");CHECK(!has("ZETA")&&has("DIRECTORY OF C:\\Sort\\ALPHA\\DEEP")&&has("TOTAL FILES LISTED:\n4 FILES, 0 DIRECTORIES, 9 BYTES"));
 cmd("DIR /Sort/*.xyz /S");CHECK(output=="No matching files.\n");
 cmd("DIR /Sort/*.xyz");CHECK(output=="No matching files.\n");
 cmd("DIR /Sort/ZETA");CHECK(has("1 FILES, 0 DIRECTORIES, 2 BYTES"));
 // Joined switches, switches after DIR, minus to turn one off, order of path and switches.
 cmd("DIR/B /Sort");CHECK(output=="ALPHA\nZETA\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 cmd("dir/b/l /Sort");CHECK(output=="alpha\nzeta\napple.txt\nbig.dat\nnote.md\nzebra.txt\n");
 cmd("DIR /S/B /Sort/ZETA");CHECK(output=="C:\\Sort\\ZETA\\z.bin\n");
 cmd("DIR /Sort /B /-B");CHECK(has("DIRECTORY OF"));
 cmd("DIR /S /W /L /B /O:N /A:-D /Sort/ZETA");CHECK(output=="C:\\Sort\\ZETA\\z.bin\n");   // 8 tokens
 cmd("DIR /S /W /L /B /O:N /A:-D /X /Sort/ZETA");CHECK(has("BAD ARGUMENTS"));          // 9 tokens
 cmd("COPY a b c d");CHECK(has("BAD ARGUMENTS"));                                       // others keep 4
 // Errors and help
 cmd("DIR /?");CHECK(has("/P  PAUSE")&&has("/O[:]ORDER")&&has("Example: DIR"));
 cmd("DIR /Q");CHECK(output=="DIR /Q IS NOT AVAILABLE: MOKI 64 FILES HAVE NO OWNERS.\n");
 cmd("DIR /OZ");CHECK(output=="INVALID SWITCH - /OZ\n");
 cmd("DIR /T:Z");CHECK(output=="INVALID SWITCH - /T:Z\n");
 cmd("DIR /Sort /ZETA");CHECK(has("USE DIR [PATH] [SWITCHES]"));
 cmd("DIR /NOPE");CHECK(output=="No matching files.\n");                                // an ordinary missing name
 cmd("DIR /Sort/nothing.txt");CHECK(output=="No matching files.\n");
 cmd("DIR /Sort/apple.txt");CHECK(has("1  apple.txt")&&has("1 FILES, 0 DIRECTORIES, 1 BYTES"));
 // /P: a pause every screen; any key goes on, Esc stops.
 for(int i=0;i<30;++i){char n[64];snprintf(n,sizeof n,"/Sort/ZETA/f%02d.txt",i);assert(filesystem.store_text(n,"x",1));}
 rows=10;keys="   ";cmd("DIR /Sort/ZETA /P");
 { size_t pauses=0,p=0;while((p=output.find("PRESS ANY KEY TO CONTINUE . . .",p))!=std::string::npos){++pauses;++p;}CHECK(pauses>=2);
   CHECK(has("31 FILES, 0 DIRECTORIES"));CHECK(keys.empty());
   // never more than rows-1 lines between pauses
   const auto l=out_lines();unsigned run=0;for(const auto& s:l){if(s.find("PRESS ANY KEY")==0)run=0;else CHECK(++run<=rows-1);}}
 keys="\x1b";cmd("DIR /Sort/ZETA /P");CHECK(has("CANCELLED.")&&!has("31 FILES"));CHECK(keys.empty());
 rows=25;cmd("DIR /Sort/ZETA /W /P");CHECK(!has("PRESS ANY KEY"));                     // fits on one screen
 // ---- B: -------------------------------------------------------------------------------------------------------------
 img::build();
 assert(exchange.mount({nullptr,img::total,img::read}));
 cmd("DIR B:\\");
 { const auto l=out_lines();CHECK(l[0]=="DIRECTORY OF B:\\");
   CHECK(l[1]=="2025-03-04  09:15           <DIR>  DOCS");
   CHECK(l[2]=="2026-06-30  23:59           5,000  BIG.DAT");
   CHECK(l[3]=="2025-12-25  12:30             300  Long Report.txt");
   CHECK(l[4]=="2024-01-02  08:00             120  README.TXT");
   CHECK(l[5]=="3 FILES, 1 DIRECTORIES, 5,420 BYTES");CHECK(l.size()==6);}      // GAMES and SECRET.SYS are hidden
 cmd("DIR B:\\ /A /B");CHECK(output=="DOCS\nGAMES\nBIG.DAT\nLong Report.txt\nREADME.TXT\nSECRET.SYS\n");
 cmd("DIR B:\\ /A:H /B");CHECK(output=="GAMES\nSECRET.SYS\n");
 cmd("DIR B:\\ /A:HD /B");CHECK(output=="GAMES\n");
 cmd("DIR B:\\ /A:R /B");CHECK(output=="Long Report.txt\n");
 cmd("DIR B:\\ /A:-A /B");CHECK(output=="DOCS\nGAMES\n");                               // /A replaces the hidden filter
 cmd("DIR B:\\ /A:-A /B /A:-H");CHECK(output=="DOCS\nBIG.DAT\nLong Report.txt\nREADME.TXT\n");   // the last /A wins
 cmd("DIR B:\\ /X");CHECK(has("             300  LONGRE~1.TXT  Long Report.txt")&&has("           120                README.TXT"));
 cmd("DIR B:\\LONGRE~1.TXT /B");CHECK(output=="Long Report.txt\n");
 cmd("DIR B:\\*.TXT /B");CHECK(output=="Long Report.txt\nREADME.TXT\n");
 cmd("DIR B:\\ /B /O:D");CHECK(output=="README.TXT\nDOCS\nLong Report.txt\nBIG.DAT\n");
 cmd("DIR B:\\ /B /O:-D");CHECK(output=="BIG.DAT\nLong Report.txt\nDOCS\nREADME.TXT\n");
 cmd("DIR B:\\ /T:C /O:D /A:-D");
 { const auto l=out_lines();CHECK(l[1]=="2020-01-01  00:00           5,000  BIG.DAT");CHECK(l[2]=="2023-05-06  07:00             120  README.TXT");}
 cmd("DIR B:\\ /S");
 CHECK(at("DIRECTORY OF B:\\\n")<at("DIRECTORY OF B:\\DOCS\n")&&at("DIRECTORY OF B:\\DOCS\n")<at("DIRECTORY OF B:\\DOCS\\SUB\n"));
 CHECK(!has("GAMES")&&has("TOTAL FILES LISTED:\n6 FILES, 2 DIRECTORIES, 5,441 BYTES\n")&&!has("AVAILABLE"));
 cmd("DIR B:\\ /S /B /A:-D");CHECK(output=="B:\\BIG.DAT\nB:\\Long Report.txt\nB:\\README.TXT\nB:\\SECRET.SYS\nB:\\DOCS\\A.TXT\nB:\\DOCS\\B.TXT\nB:\\DOCS\\SUB\\C.TXT\n");
 cmd("DIR B:\\DOCS /W");CHECK(has("[SUB]")&&has("A.TXT")&&has("2 FILES, 1 DIRECTORIES, 12 BYTES"));
 cmd("B:");cmd("DIR /B");CHECK(output=="DOCS\nBIG.DAT\nLong Report.txt\nREADME.TXT\n");     // B: is the current drive
 cmd("DIR /B C:\\Sort\\ZETA\\f0*.txt");CHECK(output.find("f00.txt\nf01.txt\n")==0);
 cmd("C:");
 // ---- the help topic ---------------------------------------------------------------------------------------------
 cmd("HELP DIR");CHECK(has("/W")&&has("/S")&&has("DIR /?"));
 printf("PASS DIR switches: %u checks (C: JoeFS and B: FAT32; /P /W /D /S /B /L /X /C /A /O /T, joined and DIR/ forms, errors)\n",checks);
 return 0;
}
