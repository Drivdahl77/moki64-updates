// SBC audio encoder for Bluetooth A2DP (0.66.83): 44.1 kHz or 48 kHz, stereo (not joint), 16 blocks, 8 subbands,
// loudness allocation. Integer arithmetic only (the kernel has no floating point).
// The filter and the bit allocation follow the A2DP specification; the numbers below are its prototype filter.
#pragma once
#include <stdint.h>
namespace sbc{
static const int32_t proto[80]={0,42030,92142,148880,221169,305996,396319,478813,540045,564713,535407,433943,242170,-47998,-442846,-938766,1519209,2155379,2807417,3421809,3933258,4269348,4354250,4112005,3472798,2377687,784928,-1319570,-3930004,-7008816,-10489153,-14277358,18253327,22276051,26192695,29849134,33088575,35772894,37783231,39027790,39447951,39027790,37783231,35772894,33088575,29849134,26192695,22276051,-18253327,-14277358,-10489153,-7008816,-3930004,-1319570,784928,2377687,3472798,4112005,4354250,4269348,3933258,3421809,2807417,2155379,-1519209,-938766,-442846,-47998,242170,433943,535407,564713,540045,478813,396319,305996,221169,148880,92142,42030};
static const int32_t cosm[8][16]={{23170,27246,30274,32138,32768,32138,30274,27246,23170,18205,12540,6393,0,-6393,-12540,-18205},{-23170,-6393,12540,27246,32768,27246,12540,-6393,-23170,-32138,-30274,-18205,0,18205,30274,32138},{-23170,-32138,-12540,18205,32768,18205,-12540,-32138,-23170,6393,30274,27246,0,-27246,-30274,-6393},{23170,-18205,-30274,6393,32768,6393,-30274,-18205,23170,27246,-12540,-32138,0,32138,12540,-27246},{23170,18205,-30274,-6393,32768,-6393,-30274,18205,23170,-27246,-12540,32138,0,-32138,12540,27246},{-23170,32138,-12540,-18205,32768,-18205,-12540,32138,-23170,-6393,30274,-27246,0,27246,-30274,6393},{-23170,6393,12540,-27246,32768,-27246,12540,6393,-23170,32138,-30274,18205,0,-18205,30274,-32138},{23170,-27246,30274,-32138,32768,-32138,30274,-27246,23170,-18205,12540,-6393,0,6393,-12540,18205}};
static const int8_t offset8[4][8]={{-2,0,0,0,0,0,0,1},{-3,0,0,0,0,0,1,2},{-4,0,0,0,0,0,1,2},{-4,0,0,0,0,0,1,2}};
inline uint8_t crc8(const uint8_t* d,unsigned nbits){
 uint8_t c=0x0F;
 for(unsigned i=0;i<nbits;++i){
  const unsigned bit=(d[i>>3]>>(7-(i&7)))&1,top=(c>>7)&1;
  c=uint8_t(c<<1);if(top^bit)c^=0x1D;
 }
 return c;
}
struct Encoder{
 int32_t x[2][80]={};                     // the last 80 input samples of each channel, newest first
 unsigned freq=2;                         // 0 16 kHz, 1 32 kHz, 2 44.1 kHz, 3 48 kHz
 unsigned bitpool=35;
 unsigned frame_bytes()const{return 4+8+(16*bitpool+7)/8;}
 // One block of 8 new samples of one channel -> 8 subband samples (scaled by 2^15).
 void block(unsigned ch,const int16_t* in,unsigned stride,int32_t* out){
  int32_t* X=x[ch];
  for(int i=79;i>=8;--i)X[i]=X[i-8];
  for(unsigned i=0;i<8;++i)X[7-i]=in[i*stride];
  int64_t y[16];
  for(unsigned i=0;i<16;++i){
   int64_t a=0;
   for(unsigned j=0;j<5;++j)a+=int64_t(proto[i+16*j])*X[i+16*j];
   y[i]=a>>8;                              // Q20
  }
  for(unsigned k=0;k<8;++k){
   int64_t a=0;
   for(unsigned i=0;i<16;++i)a+=y[i]*cosm[k][i];
   out[k]=int32_t(a>>20);
  }
 }
 static void alloc(const unsigned sf[2][8],unsigned bitpool,unsigned freq,int bits[2][8]){
  int bitneed[2][8];int mx=0;
  for(unsigned ch=0;ch<2;++ch)for(unsigned sb=0;sb<8;++sb){
   if(sf[ch][sb]==0)bitneed[ch][sb]=-5;
   else{const int l=int(sf[ch][sb])-offset8[freq][sb];bitneed[ch][sb]=l>0?l/2:l;}
   if(bitneed[ch][sb]>mx)mx=bitneed[ch][sb];
  }
  int bitcount=0,slice=0,bitslice=mx+1;
  do{
   --bitslice;bitcount+=slice;slice=0;
   for(unsigned ch=0;ch<2;++ch)for(unsigned sb=0;sb<8;++sb){
    const int bn=bitneed[ch][sb];
    if(bn>bitslice+1&&bn<bitslice+16)++slice;else if(bn==bitslice+1)slice+=2;
   }
  }while(bitcount+slice<int(bitpool));
  if(bitcount+slice==int(bitpool)){bitcount+=slice;--bitslice;}
  for(unsigned ch=0;ch<2;++ch)for(unsigned sb=0;sb<8;++sb){
   const int bn=bitneed[ch][sb];
   if(bn<bitslice+2)bits[ch][sb]=0;else{bits[ch][sb]=bn-bitslice;if(bits[ch][sb]>16)bits[ch][sb]=16;}
  }
  unsigned ch=0,sb=0;
  while(bitcount<int(bitpool)){
   if(bits[ch][sb]>=2&&bits[ch][sb]<16){++bits[ch][sb];++bitcount;}
   else if(bitneed[ch][sb]==bitslice+1&&int(bitpool)>bitcount+1){bits[ch][sb]=2;bitcount+=2;}
   if(ch==1){ch=0;++sb;if(sb>=8)break;}else ch=1;
  }
  ch=0;sb=0;
  while(bitcount<int(bitpool)){
   if(bits[ch][sb]<16){++bits[ch][sb];++bitcount;}
   if(ch==1){ch=0;++sb;if(sb>=8)break;}else ch=1;
  }
 }
 // `pcm`: 128 stereo frames (left, right, left, right ...). Writes one SBC frame; returns its length.
 unsigned encode(const int16_t* pcm,uint8_t* out){
  static int32_t sb[16][2][8];
  for(unsigned b=0;b<16;++b)for(unsigned ch=0;ch<2;++ch)block(ch,pcm+b*16+ch,2,sb[b][ch]);
  unsigned sf[2][8];
  for(unsigned ch=0;ch<2;++ch)for(unsigned s=0;s<8;++s){
   uint32_t xx=1u<<15;
   for(unsigned b=0;b<16;++b){int32_t v=sb[b][ch][s];if(v<0)v=-v;if(v)xx|=uint32_t(v-1);}
   unsigned top=0;while((xx>>top)>1)++top;
   sf[ch][s]=top>=15?(top-15>15?15:top-15):0;
  }
  int bits[2][8];alloc(sf,bitpool,freq,bits);
  const unsigned total=frame_bytes();
  for(unsigned i=0;i<total;++i)out[i]=0;
  out[0]=0x9C;out[1]=uint8_t((freq<<6)|(3u<<4)|(2u<<2)|1u);out[2]=uint8_t(bitpool);
  unsigned pos=32;                          // bit position in the frame (header is 4 bytes)
  auto put=[&](uint32_t v,unsigned n){for(unsigned i=0;i<n;++i){if((v>>(n-1-i))&1)out[pos>>3]|=uint8_t(0x80>>(pos&7));++pos;}};
  for(unsigned ch=0;ch<2;++ch)for(unsigned s=0;s<8;++s)put(sf[ch][s],4);
  uint8_t crcb[10];crcb[0]=out[1];crcb[1]=out[2];for(unsigned i=0;i<8;++i)crcb[2+i]=out[4+i];
  out[3]=crc8(crcb,16+64);
  for(unsigned b=0;b<16;++b)for(unsigned ch=0;ch<2;++ch)for(unsigned s=0;s<8;++s){
   const int nb=bits[ch][s];if(!nb)continue;
   const int64_t levels=(int64_t(1)<<nb)-1;
   const int64_t delta=int64_t(1)<<(sf[ch][s]+16);
   int64_t q=(levels*(int64_t(sb[b][ch][s])+delta))>>(sf[ch][s]+17);
   if(q<0)q=0;
   if(q>levels)q=levels;
   put(uint32_t(q),unsigned(nb));
  }
  return total;
 }
};
}
