// The power saving of the Wi-Fi card is put off in the recording, and nothing else; the card's answer about the signal (include/aicset.hpp).
#include "aicset.hpp"
#include "../kernel/aic_replay.inc"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(){
 unsigned off=0,done=0;
 for(unsigned k=0;k<aic_count;off+=aic_len[k],++k){
  uint8_t b[600];memcpy(b,aic_blob+off,aic_len[k]);
  if(!aicset::stay_awake(aic_id[k],aic_len[k],b+16)){CHECK(!memcmp(b,aic_blob+off,aic_len[k]));continue;}
  ++done;CHECK(k<aic_startup_n);unsigned other=0;for(unsigned i=0;i<aic_len[k];++i)if(b[i]!=aic_blob[off+i]){++other;CHECK(i==16+107&&aic_blob[off+i]==1&&b[i]==0);}CHECK(other==1);
  b[16+100]=1;b[16+107]=1;CHECK(!aicset::stay_awake(aic_id[k],aic_len[k],b+16)&&b[16+107]==1);          // another recording: hands off
 }
 CHECK(off==sizeof aic_blob&&done==1);(void)aic_expect;
 aicset::Air a;uint8_t r[12]={1,2,3,4,5,0,0,0,uint8_t(-60),0,0,0};a.answer(r,8);CHECK(!a.asked);
 a.answer(r,9);CHECK(a.signal==-60&&a.weakest==-60&&a.fail==5);r[8]=uint8_t(-71);r[4]=9;a.answer(r,12);r[8]=uint8_t(-50);r[4]=2;a.answer(r,12);
 CHECK(a.signal==-50&&a.weakest==-71&&a.fail==2&&a.fail_most==9&&a.asked==3);
 puts("PASS Wi-Fi card: stays awake, tells its signal");}
