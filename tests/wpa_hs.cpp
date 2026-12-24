// Reads hex lines on stdin (pmk, aa, spa, snonce, rsn, msg1, msg3), prints msg2, msg4 and the group key.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../kernel/wpa.inc"
#include "../kernel/wpa_eapol.inc"
static unsigned rd(uint8_t* o,unsigned max){char l[2048];if(!fgets(l,sizeof l,stdin))return 0;unsigned n=0;for(unsigned i=0;l[i]&&l[i+1]&&l[i]!='\n'&&n<max;i+=2){unsigned v;sscanf(l+i,"%2x",&v);o[n++]=uint8_t(v);}return n;}
static void pr(const char* n,const uint8_t* p,unsigned l){printf("%s=",n);for(unsigned i=0;i<l;++i)printf("%02x",p[i]);printf("\n");}
int main(){
 wpa::Hs h;uint8_t m1[400],m3[400],o[400];
 rd(h.pmk,32);rd(h.aa,6);rd(h.spa,6);rd(h.snonce,32);h.rsn_len=rd(h.rsn,64);
 const unsigned n1=rd(m1,400),n3=rd(m3,400);
 unsigned l2=wpa::handle_msg1(h,m1,n1,o);pr("msg2",o,l2);
 unsigned l4=wpa::handle_msg3(h,m3,n3,o);pr("msg4",o,l4);
 pr("gtk",h.gtk,h.gtk_len);printf("gtk_idx=%u\n",h.gtk_idx);
 pr("ptk",h.ptk,48);
 return 0;
}
