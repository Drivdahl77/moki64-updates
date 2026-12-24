// MOKI 64 0.66.56: the service manager's list. A service is something the system starts at boot and keeps up: the C: drive, Wi-Fi, the
// Dell as Z:, and so on. This file holds what does not touch hardware: the names, which ones may be left out, and the file
// C:\SYSTEM\SERVICES.TXT (one line per service: NAME=ON or NAME=OFF) that says which of the optional ones start at boot.
// The kernel side (kernel/services.inc) holds the functions that start, stop and look at each service.
#pragma once
#include <stdint.h>
namespace svc{
enum Id{DISK,SPARES,WIFI,ACCOUNTS,HISTORY,ZDRIVE,COUNT};
struct Info{const char* name;const char* what;bool required;};
constexpr Info info[COUNT]={
 {"DISK","THE C: DRIVE",true},
 {"SPARES","SPARE COPIES OF SYSTEM FILES",false},
 {"WIFI","THE WI-FI ADAPTER AND NETWORK",false},
 {"ACCOUNTS","LOG IN AND ACCOUNTS",true},
 {"HISTORY","THE COMMAND HISTORY",false},
 {"ZDRIVE","Z: THE DELL",false},
};
inline bool same(const char* a,const char* b){while(*a&&*b){char x=*a,y=*b;if(x>='a'&&x<='z')x=char(x-32);if(y>='a'&&y<='z')y=char(y-32);if(x!=y)return false;++a;++b;}return !*a&&!*b;}
inline int find(const char* name){for(int i=0;i<COUNT;++i)if(same(name,info[i].name))return i;return -1;}
inline bool autostart[COUNT]={true,true,true,true,true,true};
inline unsigned config_bad=0;
// Reads the file's text. A line that is not NAME=ON or NAME=OFF, or names a required service with OFF, is left out (and counted).
inline void parse(const char* t,unsigned n){
 for(int i=0;i<COUNT;++i)autostart[i]=true;
 config_bad=0;
 for(unsigned at=0;at<n;){
  unsigned e=at;while(e<n&&t[e]!='\n')++e;
  char line[64];unsigned l=0;for(unsigned i=at;i<e&&l+1<sizeof line;++i)if(t[i]!='\r'&&t[i]!=' '&&t[i]!='\t')line[l++]=t[i];line[l]=0;at=e+1;
  if(!l||line[0]=='#')continue;
  unsigned eq=0;while(line[eq]&&line[eq]!='=')++eq;
  if(!line[eq]){++config_bad;continue;}
  line[eq]=0;const int id=find(line);const char* v=line+eq+1;
  if(id<0||(!same(v,"ON")&&!same(v,"OFF"))){++config_bad;continue;}
  if(same(v,"OFF")&&info[id].required){++config_bad;continue;}
  autostart[id]=same(v,"ON");
 }
}
// The text of the file for the current settings. Returns the length.
inline unsigned render(char* out,unsigned cap){
 unsigned l=0;auto put=[&](const char* x){while(*x&&l+1<cap)out[l++]=*x++;};
 put("# Which services start at boot. NAME=ON or NAME=OFF. DISK and ACCOUNTS always start.\n");
 for(int i=0;i<COUNT;++i){if(info[i].required)continue;put(info[i].name);put(autostart[i]?"=ON\n":"=OFF\n");}
 out[l]=0;return l;
}
}
