// Host test for kernel/wpa.inc. Prints values; tests/wpa_check.py compares them with Python's hashlib/cryptography.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../kernel/wpa.inc"
static void hex(const char* n,const uint8_t* p,unsigned l){printf("%s=",n);for(unsigned i=0;i<l;++i)printf("%02x",p[i]);printf("\n");}
int main(){
 uint8_t key[20];memset(key,0x0b,20);uint8_t h[20];wpa::hmac_sha1(key,20,(const uint8_t*)"Hi There",8,h);hex("hmac1",h,20);
 uint8_t psk[32];wpa::pbkdf2_psk("password",8,(const uint8_t*)"IEEE",4,psk);hex("psk_ieee",psk,32);
 uint8_t pmk[32],an[32],sn[32],aa[6]={0xe4,0x6c,0xd1,0xe6,0xfa,0xd6},sp[6]={0x74,0x19,0xf8,0x12,0xfe,0x85};
 for(unsigned i=0;i<32;++i){pmk[i]=uint8_t(i*7+1);an[i]=uint8_t(200-i);sn[i]=uint8_t(i*3);}
 uint8_t ptk[48];wpa::derive_ptk(pmk,aa,sp,an,sn,ptk);hex("ptk",ptk,48);
 uint8_t pmk2[32];wpa::pbkdf2_psk("Joe's long pass phrase 123",26,(const uint8_t*)"Drivdahl ",9,pmk2);hex("psk_joe",pmk2,32);
 uint8_t kek[16],wrapped[40],plain[32];for(unsigned i=0;i<16;++i)kek[i]=uint8_t(i);
 const char* w="1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5";uint8_t wb[24];for(unsigned i=0;i<24;++i){unsigned v;sscanf(w+2*i,"%2x",&v);wb[i]=uint8_t(v);}
 bool ok=wpa::aes_unwrap(kek,wb,24,plain);printf("unwrap_ok=%d\n",ok);hex("unwrap",plain,16);
 // a wrapped value made by Python (tests/wpa_check.py passes it on the command line as hex)
 (void)wrapped;
 wb[3]^=1;
 printf("tamper_ok=%d\n",wpa::aes_unwrap(kek,wb,24,plain));
 return 0;
}
