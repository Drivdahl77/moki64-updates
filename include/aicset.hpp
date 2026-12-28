// MOKI 64 0.105.0: two things about the AIC8800DC Wi-Fi card. Pure sums: tests/aicset.cpp.
// 1. The recording of Linux that MOKI plays back at the start tells the card to save power (ME_CONFIG_REQ, ps_on). A card that dozes gets its frames only when it wakes;
//    the router keeps them until then. Here that one byte is put to 0.
// 2. The answer to "station info" (MM_GET_STA_INFO, every 6 seconds): signal and failed frames.
#pragma once
#include <stdint.h>
namespace aicset{
constexpr unsigned config_id=5120,config_len=128;                                // the whole message, 16 bytes of header included
// m: the message without its header. In Linux's struct me_config_req: 100 lifetime (1000), 102 width, 103 HT, 104 VHT, 105 HE, 106 uplink OFDMA, 107 ps_on, 108 antennas, 109 dpsm.
// Only when everything around it is as expected; true: done.
inline bool stay_awake(unsigned id,unsigned len,uint8_t* m){
 if(id!=config_id||len!=config_len)return false;
 if(m[100]!=232||m[101]!=3||m[102]>3||m[109]>1)return false;
 for(unsigned i=103;i<109;++i)if(m[i]>1)return false;
 m[107]=0;return true;}
struct Air{
 uint32_t asked=0,fail=0,fail_most=0;int signal=0,weakest=0;                       // dBm: -40 is strong, -80 is weak
 // r: the answer without its header, n bytes of it
 void answer(const uint8_t* r,unsigned n){
  if(n<9)return;
  const uint32_t f=uint32_t(r[4])|uint32_t(r[5])<<8|uint32_t(r[6])<<16|uint32_t(r[7])<<24;const int s=int8_t(r[8]);
  if(!asked||s<weakest)weakest=s;
  signal=s;fail=f;if(f>fail_most)fail_most=f;++asked;}
};
}
