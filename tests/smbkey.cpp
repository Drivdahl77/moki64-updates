#include <cstdint>
#include <cstdio>
#include <cstring>
#include "smbcrypto.hpp"
#include "../kernel/smbkey.inc"
static int bad=0;
#define CHECK(c) do{if(!(c)){std::printf("FAIL line %d: %s\n",__LINE__,#c);++bad;}}while(0)
int main(){
 uint8_t k1[20],k2[20];
 smbkey::machine_key("Samsung SSD 860","AMD A6-9225 RADEON",0x00810F81,k1);
 smbkey::machine_key("Other disk","AMD A6-9225 RADEON",0x00810F81,k2);
 uint8_t nth[16],salt[8]={9,8,7,6,5,4,3,2},blob[smbkey::SIZE];
 for(int i=0;i<16;++i)nth[i]=uint8_t(i*13+1);
 CHECK(smbkey::seal(k1,"192.168.1.50","Moki Studio","joe",nth,salt,blob));
 CHECK(memmem(blob,sizeof blob,nth,16)==nullptr);                 // the hash is not in the file in the clear
 char h[96],s[64],u[64];uint8_t out[16];
 CHECK(smbkey::open(k1,blob,sizeof blob,h,s,u,out)==0&&!memcmp(out,nth,16));
 CHECK(!strcmp(h,"192.168.1.50")&&!strcmp(s,"Moki Studio")&&!strcmp(u,"joe"));
 CHECK(smbkey::open(k2,blob,sizeof blob,h,s,u,out)==2);           // another computer
 blob[200]^=1;CHECK(smbkey::open(k1,blob,sizeof blob,h,s,u,out)==2);blob[200]^=1;   // damaged
 blob[240]^=1;CHECK(smbkey::open(k1,blob,sizeof blob,h,s,u,out)==2);blob[240]^=1;
 CHECK(smbkey::open(k1,blob,sizeof blob-1,h,s,u,out)==1);
 blob[0]='X';CHECK(smbkey::open(k1,blob,sizeof blob,h,s,u,out)==1);
 CHECK(!smbkey::seal(k1,"","files","joe",nth,salt,blob));
 CHECK(!smbkey::seal(k1,"host","files","",nth,salt,blob));
 if(!bad)std::printf("Saved Dell login tests passed\n");
 return bad;
}
