// Replays Joe's recording through kernel/aicframe.inc: every received packet must parse, IPv4 header checksums must
// verify, and the frames we built must equal what Linux sent byte for byte. Input: tests/aic_frames.bin (made by tools).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
namespace usbx{
#include "../kernel/aicframe.inc"
#include "../kernel/aic_replay.inc"
}
using namespace usbx;
static bool ipsum(const uint8_t* p,unsigned n){uint32_t s=0;for(unsigned i=0;i+1<n;i+=2)s+=(unsigned(p[i])<<8)|p[i+1];while(s>>16)s=(s&0xffff)+(s>>16);return s==0xffff;}
int main(int,char** argv){
 FILE* f=fopen(argv[1],"rb");if(!f)return 2;
 // file: records of [kind 1 byte 'R' or 'T'][len 4][data]
 unsigned rxpk=0,eapol=0,ip=0,ipok=0,arp=0,other=0,txok=0,txbad=0;
 for(;;){
  int k=fgetc(f);if(k==EOF)break;uint32_t n;if(fread(&n,4,1,f)!=1)break;
  std::vector<uint8_t> d(n);if(fread(d.data(),1,n,f)!=n)break;
  if(k=='R'){
   ++rxpk;
   aic_rx_frames(d.data(),n,[&](const uint8_t*,const uint8_t*,unsigned type,const uint8_t* pay,unsigned len){
    if(type==0x888e)++eapol;
    else if(type==0x0800){++ip;if(len>=20&&ipsum(pay,(pay[0]&15)*4))++ipok;}
    else if(type==0x0806)++arp;
    else ++other;
   });
  }else{ // 'T': a recorded transmit transfer; rebuild it from its own fields and compare
   const uint8_t* b=d.data();
   const unsigned plen=b[4]|(b[5]<<8);uint32_t st=b[8]|(b[9]<<8)|(b[10]<<16)|(uint32_t(b[11])<<24);
   uint8_t out[2048];
   const unsigned t=aic_build_tx(out,b+12,b+18,uint16_t((b[24]<<8)|b[25]),b+32,plen,st,b[29],b[26],b[27]);
   if(t==n&&memcmp(out,b,n)==0)++txok;else ++txbad;
  }
 }
 // the message templates the join patches: the offsets must land on the right fields
 auto at=[&](unsigned idx){unsigned o=0;for(unsigned i=0;i<idx;++i)o+=aic_len[i];return aic_blob+o+16;};
 const uint8_t ap[6]={0xe4,0x6c,0xd1,0xe6,0xfa,0xd6};
 const uint8_t* c=at(aic_connect_idx);
 bool tpl=c[0]==9&&memcmp(c+1,"Drivdahl ",9)==0&&memcmp(c+34,ap,6)==0&&(c[40]|(c[41]<<8))==2437&&c[42]==0;
 const uint8_t* s2=at(aic_scan2_idx);tpl=tpl&&s2[252]==9&&memcmp(s2+253,"Drivdahl ",9)==0&&s2[368]==2;
 const uint8_t* kp=at(aic_key_ptk_idx);const uint8_t* kg=at(aic_key_gtk_idx);
 tpl=tpl&&kp[0]==0&&kp[1]==1&&kp[4]==16&&kp[40]==2&&kp[43]==1&&kg[0]==1&&kg[1]==0xff&&kg[4]==16&&kg[40]==2&&kg[43]==0;
 printf("templates %s\n",tpl?"ok":"WRONG");
 if(!tpl)return 1;
 printf("rx transfers %u: eapol %u, ipv4 %u (checksum ok %u), arp %u, other %u; tx rebuilt ok %u, different %u\n",rxpk,eapol,ip,ipok,arp,other,txok,txbad);
 return (ip==ipok&&txbad==0&&eapol>=2&&txok>10)?0:1;
}
