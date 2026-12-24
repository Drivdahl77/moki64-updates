// What My Network shows about each device: the part of the scanner that needs no network code (shared by the kernel's scanner,
// include/netscan.hpp, and the My Network program, apps/user/lan_app.cpp).
#pragma once
#include <stdint.h>
namespace scan {
struct Port{uint16_t port;const char* name;};
constexpr Port ports[]={
 {80,"web page"},{443,"secure web page"},{8080,"web page (8080)"},{631,"IPP printing"},{9100,"raw printing"},{515,"LPD printing"},
 {22,"SSH"},{445,"Windows file sharing"},{139,"NetBIOS"},{548,"Apple file sharing"},{7000,"AirPlay"},{62078,"iPhone/iPad"},
 {8009,"Google Cast"},{8008,"Google Cast (8008)"},{5000,"UPnP / NAS"},{5001,"NAS (secure)"},{554,"video stream (RTSP)"},
 {53,"DNS"},{3389,"Remote Desktop"},{1883,"MQTT (smart home)"},{5900,"screen sharing (VNC)"},{9000,"web (9000)"}};
constexpr int port_count=sizeof ports/sizeof ports[0];
constexpr int knock_ports[]={0,1,7,11,12};               // 80 443 445 62078 8009 (indexes into ports)
constexpr int knock_count=sizeof knock_ports/sizeof knock_ports[0];
inline int port_index(uint16_t p){for(int i=0;i<port_count;++i)if(ports[i].port==p)return i;return -1;}

enum Kind:uint8_t{K_DEVICE,K_ROUTER,K_PRINTER,K_COMPUTER,K_WINDOWS,K_MAC,K_PHONE,K_TV,K_NAS,K_CAMERA,K_THIS,K_WEB,K_SMART};
inline const char* kind_name(uint8_t k){
 static const char* n[]={"Device","Router","Printer","Computer","Windows computer","Mac","iPhone or iPad","TV or streaming box",
  "Network storage (NAS)","Camera","This computer","Device with a web page","Smart home device"};
 return k<sizeof n/sizeof n[0]?n[k]:"Device";
}

struct Host{
 uint32_t ip=0;                   // host byte order
 bool alive=false,pinged=false;
 bool probed=false,named=false,titled=false;   // which steps are done for this device
 uint32_t open=0;                 // bit i: ports[i] answered
 char name[96]{};                 // from reverse DNS
 char title[96]{};                // the web page's <title>
 char server[96]{};               // the web server's own name for itself
 uint8_t kind=K_DEVICE;
};

inline void ip_text(uint32_t ip,char* out){
 uint32_t o=0;
 for(int k=3;k>=0;--k){uint32_t v=(ip>>(8*k))&255;char t[4];int n=0;do{t[n++]=char('0'+v%10);v/=10;}while(v);while(n)out[o++]=t[--n];if(k)out[o++]='.';}
 out[o]=0;
}
// "a.b.c.d/n" or "a.b.c.d" (a /24). False if not valid.
inline bool parse_net(const char* s,uint32_t& ip,int& prefix){
 ip=0;prefix=24;
 for(int part=0;part<4;++part){
  uint32_t v=0;int d=0;while(*s>='0'&&*s<='9'){v=v*10+uint32_t(*s-'0');++s;if(++d>3)return false;}
  if(!d||v>255)return false;
  ip=(ip<<8)|v;
  if(part<3){if(*s!='.')return false;++s;}
 }
 if(*s=='/'){++s;int p=0,d=0;while(*s>='0'&&*s<='9'){p=p*10+(*s-'0');++s;++d;}if(!d||p<8||p>30)return false;prefix=p;}
 while(*s==' ')++s;
 return *s==0;
}

enum Phase:uint8_t{P_IDLE,P_FIND,P_PING,P_KNOCK,P_PROBE,P_NAMES,P_TITLES,P_DONE};
// The best short description of what a device is called.
inline const char* host_label(const Host& h){return h.name[0]?h.name:h.title[0]?h.title:h.server[0]?h.server:"";}
}  // namespace scan
