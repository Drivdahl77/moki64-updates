#define main original_storage_tests
#include "storage.cpp"
#undef main
#include "arguments.hpp"
int main(){
 auto mem=std::make_unique<Memory>();auto&m=*mem;assert(fs.format_blank(m.device()));
 char input[1024]="WRITE FILE SHOW.TXT \"This is a file. That was a space.\"";char* a[4];assert(arguments(input,a)==4);
 std::string text=a[3];assert(text=="This is a file. That was a space.");assert(fs.store_text(a[2],a[3],strlen(a[3])));assert(contents(fs,"SHOW.TXT")==text);
 assert(remount.mount(m.device()));assert(contents(remount,"SHOW.TXT")==text);
 char escaped[]="WRITE Q.TXT \"a  b. \"\"quoted\"\".  \"";assert(arguments(escaped,a)==3);assert(std::string(a[2])=="a  b. \"quoted\".  ");assert(fs.store_text(a[1],a[2],strlen(a[2])));assert(contents(fs,"Q.TXT")==a[2]);
 char empty[]="WRITE E.TXT \"\"";assert(arguments(empty,a)==3&&!*a[2]);assert(fs.store_text(a[1],a[2],0));assert(contents(fs,"E.TXT").empty());
 char bad[]="WRITE X.TXT \"unclosed";assert(arguments(bad,a)==-1);char extra[]="WRITE X.TXT \"text\"oops";assert(arguments(extra,a)==-1);
 assert(fs.chdir("/DOCS"));std::string longtext(900,'x');assert(fs.store_text("long.txt",longtext.data(),longtext.size()));assert(fs.chdir("/"));assert(contents(fs,"/DOCS/long.txt")==longtext);
 assert(fs.store_text("SHOW.TXT","new",3));assert(contents(fs,"SHOW.TXT")=="new");assert(fs.store_text("SHOW.TXT"," plus",5,true));assert(contents(fs,"SHOW.TXT")=="new plus");
 auto stable=m.bytes;
 // Inject every write/flush failure through data staging and metadata publication.
 for(int boundary=0;boundary<24;++boundary){m.bytes=stable;m.calls=0;m.boundary=-1;assert(fs.mount(m.device()));m.boundary=boundary;
 bool ok=fs.store_text("SHOW.TXT","replacement",11);m.boundary=-1;assert(remount.mount(m.device()));auto result=contents(remount,"SHOW.TXT");assert(result=="new plus"||result=="replacement");if(ok)assert(result=="replacement");
 m.bytes=stable;m.calls=0;m.boundary=-1;assert(fs.mount(m.device()));m.boundary=boundary;ok=fs.store_text("NEW.TXT","complete",8);m.boundary=-1;assert(remount.mount(m.device()));int id=remount.resolve("NEW.TXT");if(id>=0)assert(contents(remount,"NEW.TXT")=="complete");if(ok)assert(id>=0);}
 puts("PASS write reliability: literal FILE syntax tokens; complete punctuation/spaces/escaped quotes; empty/malformed text; 900-byte payload; directories; remount; overwrite/append; 48 injected write/flush failure cases, no partial or empty published file");
}
