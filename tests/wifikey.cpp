#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../kernel/wpa.inc"
#include "../kernel/wifikey.inc"
static int bad=0;
#define CHECK(c) do{if(!(c)){std::printf("FAIL line %d: %s\n",__LINE__,#c);++bad;}}while(0)
int main(){
 uint8_t k1[20],k2[20],k3[20];
 wifikey::machine_key("Samsung SSD 860","AMD A6-9225 RADEON",0x00810F81,k1);
 wifikey::machine_key("Samsung SSD 860","AMD A6-9225 RADEON",0x00810F81,k2);
 wifikey::machine_key("Other disk","AMD A6-9225 RADEON",0x00810F81,k3);
 CHECK(!memcmp(k1,k2,20));CHECK(memcmp(k1,k3,20));
 uint8_t pmk[32],salt[8]={1,2,3,4,5,6,7,8},blob[wifikey::SIZE];
 for(int i=0;i<32;++i)pmk[i]=uint8_t(i*7+3);
 CHECK(wifikey::seal(k1,"Drivdahl ",9,pmk,salt,blob));
 CHECK(memmem(blob,sizeof blob,pmk,32)==nullptr);               // the key is not in the file in the clear
 char ss[33];uint8_t out[32];
 CHECK(wifikey::open(k1,blob,sizeof blob,ss,out)==0);CHECK(!memcmp(out,pmk,32));CHECK(!strcmp(ss,"Drivdahl "));
 CHECK(wifikey::open(k3,blob,sizeof blob,ss,out)==2);            // another computer
 blob[50]^=1;CHECK(wifikey::open(k1,blob,sizeof blob,ss,out)==2);blob[50]^=1;   // damaged
 CHECK(wifikey::open(k1,blob,sizeof blob-1,ss,out)==1);
 blob[0]='X';CHECK(wifikey::open(k1,blob,sizeof blob,ss,out)==1);
 CHECK(!wifikey::seal(k1,"",0,pmk,salt,blob));
 if(!bad)std::printf("Saved Wi-Fi key tests passed\n");
 return bad;
}
