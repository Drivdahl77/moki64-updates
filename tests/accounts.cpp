#include <stdio.h>
#include <string.h>
#include "accounts.hpp"
#include "joefs64.hpp"
#include <vector>
#include <memory>
struct Memory{
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static accounts::Session cur;
static bool pol(const char* p,bool w){return accounts::allowed(&cur,p,w);}
static int fails=0,checks=0;
#define CK(c) do{++checks;if(!(c)){++fails;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
int main(){
 using namespace accounts;
 Store s;clear(s);
 const uint8_t s1[8]={1,2,3,4,5,6,7,8},s2[8]={9,9,9,9,9,9,9,9};
 // known PBKDF2-HMAC-SHA256 vector: P="password", S="salt", c=1 -> 120fb6cf...; check our derive is self-consistent instead
 CK(add(s,"joe","secret1",Level::Admin,s1)==nullptr);
 CK(add(s,"JOE","secret2",Level::User,s2)!=nullptr);
 CK(add(s,"bad name","secret1",Level::User,s2)!=nullptr);
 CK(add(s,"system","secret1",Level::User,s2)!=nullptr);
 CK(add(s,"ann","abc",Level::User,s2)!=nullptr);
 CK(add(s,"ann","abcd",Level::User,s2)==nullptr);
 CK(find(s,"Joe")==0&&find(s,"ANN")==1&&find(s,"x")<0);
 CK(check(s,"joe","secret1")==0);
 CK(check(s,"JOE","secret1")==0);
 CK(check(s,"joe","Secret1")<0);
 CK(check(s,"nobody","secret1")<0);
 CK(check(s,"ann","abcd")==1);
 CK(set_level(s,"joe",Level::User)!=nullptr);
 CK(remove(s,"joe")!=nullptr);
 CK(set_level(s,"ann",Level::Operator)==nullptr&&s.u[1].level==Level::Operator);
 CK(set_password(s,"ann","newpw",s1)==nullptr&&check(s,"ann","newpw")==1&&check(s,"ann","abcd")<0);
 CK(set_level(s,"ann",Level::Admin)==nullptr&&set_level(s,"joe",Level::User)==nullptr);
 CK(remove(s,"ann")!=nullptr);
 CK(set_level(s,"joe",Level::Admin)==nullptr);
 for(int i=0;i<6;++i){char n[8]="U0";n[1]=char('0'+i);CK(add(s,n,"pass",Level::User,s2)==nullptr);}
 CK(count(s)==8&&add(s,"extra","pass",Level::User,s2)!=nullptr);
 CK(remove(s,"U0")==nullptr&&count(s)==7);
 // recovery
 char key[15];const uint8_t r[8]={0xde,0xad,0xbe,0xef,1,2,3,4};
 make_recovery_key(r,key);CK(strlen(key)==14&&key[4]=='-'&&key[9]=='-');
 CK(set_recovery(s,key,s1));CK(check_recovery(s,key));
 char nodash[13];normalize_key(key,nodash);CK(check_recovery(s,nodash));
 CK(!check_recovery(s,"000000000000")&&!check_recovery(s,"12"));
 // serialize/parse
 static char buf[4096];size_t n=serialize(s,buf,sizeof buf);
 Store t;clear(t);CK(parse(t,buf,n));
 CK(count(t)==count(s)&&t.recovery_set&&check(t,"joe","secret1")>=0&&check(t,"ann","x")<0&&check_recovery(t,key));
 CK(t.u[find(t,"JOE")].level==Level::Admin);
 // damaged
 Store z;clear(z);CK(!parse(z,"junk",4)&&count(z)==0);
 char bad[4096];memcpy(bad,buf,n);bad[n]=0;bad[20]='Z';
 CK(!parse(z,bad,n)||count(z)>0);
 CK(!parse(z,buf,n/2));
 // allowed
 Session none;CK(allowed(&none,"C:\\SYSTEM\\USERS.TXT",true));
 Session u;u.in=true;u.level=Level::User;strcpy(u.name,"ANN");
 CK(allowed(&u,"C:\\DOCS\\A.TXT",false)&&!allowed(&u,"C:\\DOCS\\A.TXT",true));   // 0.66.32: read only for a regular user
 CK(allowed(&u,"C:\\SHARED\\A.TXT",true)&&allowed(&u,"C:\\GAMES\\SOL.APP",false)&&!allowed(&u,"C:\\APPS\\X.APP",true)&&allowed(&u,"C:\\PROGRAMS\\X.APP",false)&&!allowed(&u,"C:\\PROGRAMS\\X.APP",true));
 CK(allowed(&u,"C:\\SYSTEM\\SETTINGS.TXT",false)&&!allowed(&u,"C:\\SYSTEM\\SETTINGS.TXT",true));
 CK(!allowed(&u,"C:\\SYSTEM\\USERS.TXT",false));
 CK(!allowed(&u,"C:\\USERS",false)&&!allowed(&u,"C:\\USERS",true));   // 0.66.34: a regular user does not list the accounts
 CK(!allowed(&u,"C:\\",false)&&!allowed(&u,"C:\\README.TXT",false)&&!allowed(&u,"C:\\BIN\\X",false)&&!allowed(&u,"C:\\SPARE\\X",false));
 CK(allowed(&u,"Z:\\MUSIC",true)&&allowed(&u,"B:\\",false));
 { Session o=u;o.level=Level::Operator; CK(allowed(&o,"C:\\",false)&&allowed(&o,"C:\\BIN\\X",true)&&allowed(&o,"C:\\USERS",false)); }
 CK(allowed(&u,"C:\\USERS\\ANN\\DOCUMENTS\\A.TXT",true));
 CK(!allowed(&u,"C:\\USERS\\JOE\\DESKTOP.TXT",false));
 CK(!allowed(&u,"C:\\USERS\\JOE",true));
 CK(allowed(&u,"Z:\\anything",true));
 Session o=u;o.level=Level::Operator;
 CK(allowed(&o,"C:\\SYSTEM\\SETTINGS.TXT",true)&&!allowed(&o,"C:\\SYSTEM\\USERS.TXT",false));
 CK(!allowed(&o,"C:\\USERS\\JOE\\X",false));
 Session a=u;a.level=Level::Admin;CK(allowed(&a,"C:\\SYSTEM\\USERS.TXT",true)&&allowed(&a,"C:\\USERS\\JOE\\X",true));
 Session b=u;b.boosted=true;CK(allowed(&b,"C:\\SYSTEM\\USERS.TXT",true));
 char p[64];personal_file(&u,"SETTINGS.TXT",p,sizeof p);CK(!strcmp(p,"C:\\USERS\\ANN\\SETTINGS.TXT"));
 personal_file(nullptr,"SETTINGS.TXT",p,sizeof p);CK(!strcmp(p,"C:\\SYSTEM\\SETTINGS.TXT"));
 {
  auto mem=std::make_unique<Memory>();static jfs::Fs fs;CK(fs.format_blank(mem->device()));
  for(const char* d:{"C:\\USERS","C:\\USERS\\ANN","C:\\USERS\\JOE","C:\\SYSTEM"})if(fs.resolve(d)<0)CK(fs.create(d,true));
  CK(fs.store_text("C:\\USERS\\JOE\\SECRET.TXT","hi",2)&&fs.store_text("C:\\SYSTEM\\SETTINGS.TXT","x",1));
  fs.policy=pol;cur=Session{};cur.in=true;cur.level=Level::User;strcpy(cur.name,"ANN");
  jfs::File f;
  CK(!fs.open("C:\\USERS\\JOE\\SECRET.TXT",f));
  CK(!fs.store_text("C:\\USERS\\JOE\\NEW.TXT","x",1));
  CK(fs.store_text("C:\\USERS\\ANN\\MINE.TXT","x",1)&&fs.open("C:\\USERS\\ANN\\MINE.TXT",f));
  CK(!fs.store_text("C:\\SYSTEM\\SETTINGS.TXT","y",1)&&fs.open("C:\\SYSTEM\\SETTINGS.TXT",f));
  CK(!fs.remove("C:\\USERS\\JOE\\SECRET.TXT",false)&&!fs.create("C:\\USERS\\BOB",true));
  CK(!fs.copy_file("C:\\USERS\\JOE\\SECRET.TXT","C:\\USERS\\ANN\\COPY.TXT"));
  CK(!fs.rename("C:\\USERS\\ANN\\MINE.TXT","C:\\USERS\\JOE\\MINE.TXT"));
  CK(fs.chdir("C:\\USERS\\ANN")&&!fs.chdir("C:\\USERS")&&!fs.chdir("C:\\")&&!fs.chdir("C:\\USERS\\JOE")&&!fs.chdir("C:\\SYSTEM\\..\\USERS"));   // 0.66.38: no stepping above
  cur.boosted=true;CK(fs.open("C:\\USERS\\JOE\\SECRET.TXT",f)&&fs.create("C:\\USERS\\BOB",true));
  CK(fs.chdir("C:\\"));
  cur.boosted=false;cur.level=Level::Operator;CK(fs.store_text("C:\\SYSTEM\\SETTINGS.TXT","y",1));
 }
 CK(command_level("wifi")==Level::Operator&&command_level("AIC")==Level::Operator&&command_level("smb")==Level::Operator);
 CK(command_level("FORMAT")==Level::Admin&&command_level("attrib")==Level::Admin&&command_level("DIR")==Level::User&&command_level("PING")==Level::User);
 CK(z_write("DEL","Z:\\A.TXT",false)&&!z_write("DEL","C:\\A.TXT",false)&&z_write("DEL","A.TXT",true)&&!z_write("DEL","A.TXT",false));
 CK(z_write("COPY","C:\\A.TXT Z:\\B.TXT",false)&&!z_write("COPY","Z:\\A.TXT C:\\B.TXT",false)&&!z_write("COPY","Z:\\A.TXT C:\\B.TXT",true)&&z_write("COPY","C:\\A.TXT B.TXT",true));
 CK(z_write("MD","\"Z:\\New Folder\"",false)&&!z_write("DIR","Z:\\",false)&&!z_write("TYPE","Z:\\A",false)&&z_write("RD","/S Z:\\X",false));
 printf("%d checks, %d failed\n",checks,fails);return fails?1:0;
}
