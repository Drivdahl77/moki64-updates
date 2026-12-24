#include "../include/services.hpp"
#include <cstdio>
#include <cstring>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 CHECK(svc::find("wifi")==svc::WIFI&&svc::find("ZDRIVE")==svc::ZDRIVE&&svc::find("NOPE")<0&&svc::find("")<0);
 for(int i=0;i<svc::COUNT;++i)for(int j=i+1;j<svc::COUNT;++j)CHECK(!svc::same(svc::info[i].name,svc::info[j].name));
 CHECK(svc::info[svc::DISK].required&&svc::info[svc::ACCOUNTS].required&&!svc::info[svc::WIFI].required);
 svc::parse("",0);for(int i=0;i<svc::COUNT;++i)CHECK(svc::autostart[i]);
 const char t[]="# c\n wifi = off \r\nZDRIVE=ON\n\nDISK=OFF\nBOGUS=ON\nHISTORY=maybe\nSPARES\n";
 svc::parse(t,sizeof t-1);
 CHECK(!svc::autostart[svc::WIFI]&&svc::autostart[svc::ZDRIVE]&&svc::autostart[svc::DISK]&&svc::autostart[svc::HISTORY]&&svc::config_bad==4);
 char out[512];const unsigned l=svc::render(out,sizeof out);CHECK(l>20);
 svc::parse(out,l);CHECK(svc::config_bad==0&&!svc::autostart[svc::WIFI]&&svc::autostart[svc::ZDRIVE]&&svc::autostart[svc::SPARES]);
 CHECK(!std::strstr(out,"DISK=")&&std::strstr(out,"WIFI=OFF"));
 char small[16];CHECK(svc::render(small,sizeof small)<16);
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("services tests passed\n");return 0;
}
