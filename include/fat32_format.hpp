// Setting up a drive as FAT32 (0.84.2): one partition, from 1 MB to the end. Pure logic over a fat32::Device for the WHOLE drive, done in small steps so
// that the screen keeps moving; tests/fat32_format.cpp runs it on the host and tests/fat32_check.py looks at the result.
// Order: the old first sector is wiped first and the new one is written last. If the drive is pulled out in between it is simply not set up, never half right.
#pragma once
#include "fat32.hpp"
namespace fat32{
struct Formatter{
 Device dev{};uint32_t start=2048,n=0,fat=0,clusters=0,data=0;unsigned spc=0,res=32;char label[12]={};uint32_t serial=0,stamp=0;
 uint64_t at=0,end=0;const char* error="";bool running=false,done=false;
 static void p16(uint8_t*p,unsigned v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
 static void p32(uint8_t*p,uint32_t v){p16(p,v&65535);p16(p+2,v>>16);}
 bool fail(const char* e){error=e;running=false;return false;}
 // A name as it can stand on a FAT32 drive: up to 11 letters, digits and simple signs, in capitals.
 static void clean_label(const char* from,char out[12]){
  unsigned k=0;for(;*from&&k<11;++from){char c=*from;if(c>='a'&&c<='z')c=char(c-32);if((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='-'||c=='_')out[k++]=c;}
  while(k&&out[k-1]==' '){--k;}
  bool any=false;for(unsigned i=0;i<k;++i)if(out[i]!=' ')any=true;
  if(!any){const char* d="MOKI";for(k=0;d[k];++k)out[k]=d[k];}
  while(k<11)out[k++]=' ';
  out[11]=0;
 }
 bool begin(Device d,const char* name,uint32_t id,uint32_t when){
  dev=d;done=false;error="";serial=id;stamp=when;clean_label(name,label);
  if(!dev.write||!dev.read)return fail("The drive is write protected.");
  if(dev.sectors<100000)return fail("The drive is too small for FAT32.");                       // about 50 MB
  uint64_t all=dev.sectors-start;if(all>0xffffffffull)all=0xffffffffull;n=uint32_t(all);
  const uint32_t mb=n/2048;                                                                       // the usual sizes of the pieces
  spc=mb<=260?1:mb<=8192?8:mb<=16384?16:mb<=32768?32:64;
  while(spc<128&&n/spc>=clusters_max-2)spc*=2;
  res=32;fat=((n-res)/spc+2+127)/128;
  while((res+2*fat)%(spc<8?8:spc))++res;                                                         // files begin on a round place, which is quicker on a thumb drive
  data=res+2*fat;clusters=(n-data)/spc;
  if(clusters<65525||clusters>=clusters_max)return fail("A drive of this size cannot be FAT32.");
  at=0;end=uint64_t(start)+data+spc;running=true;return true;
 }
 unsigned percent()const{return done?100:end?unsigned(at*99/end):0;}
 bool put(uint64_t lba,const uint8_t* b){return dev.write(dev.context,lba,b)?true:fail("The drive stopped answering.");}
 bool same(uint64_t lba,const uint8_t* b){uint8_t r[512];if(!dev.read(dev.context,lba,r))return fail("The drive stopped answering.");for(unsigned i=0;i<512;++i)if(r[i]!=b[i])return fail("The drive did not keep what was written. It may be worn out.");return true;}
 // One step: up to 1 MB of zeros, or the last part. Returns true while there is more to do.
 bool step(){
  if(!running)return false;
  if(at<end){
   for(unsigned k=0;k<16&&at<end;++k){
    const unsigned c=end-at<128?unsigned(end-at):128;
    for(unsigned i=0;i<c*512;++i)run_buffer[i]=0;
    if(dev.write_run){if(!dev.write_run(dev.context,at,c,run_buffer))return fail("The drive stopped answering.");}
    else for(unsigned i=0;i<c;++i)if(!put(at+i,run_buffer))return false;
    at+=c;
   }
   return true;
  }
  uint8_t b[512];const auto zero=[&]{for(auto& x:b)x=0;};
  zero();for(unsigned i=1;i<=33;++i)if(dev.sectors-i>=uint64_t(start)+n-64&&!put(dev.sectors-i,b))return false;     // a second partition table may lie at the end
  zero();p32(b,0x0ffffff8);p32(b+4,0x0fffffff);p32(b+8,0x0fffffff);                                             // cluster 2 is the root folder
  for(unsigned k=0;k<2;++k)if(!put(uint64_t(start)+res+k*uint64_t(fat),b)||!same(uint64_t(start)+res+k*uint64_t(fat),b))return false;
  zero();for(unsigned i=0;i<11;++i)b[i]=uint8_t(label[i]);b[11]=8;p16(b+22,stamp&65535);p16(b+24,stamp>>16);
  if(!put(uint64_t(start)+data,b))return false;
  for(unsigned copy=0;copy<2;++copy){
   zero();p32(b,0x41615252);p32(b+484,0x61417272);p32(b+488,clusters-1);p32(b+492,3);p32(b+508,0xaa550000);
   if(!put(uint64_t(start)+copy*6+1,b))return false;
   zero();b[510]=0x55;b[511]=0xaa;if(!put(uint64_t(start)+copy*6+2,b))return false;
  }
  zero();b[0]=0xeb;b[1]=0x58;b[2]=0x90;{const char* t="MOKI64  ";for(unsigned i=0;i<8;++i)b[3+i]=uint8_t(t[i]);}
  p16(b+11,512);b[13]=uint8_t(spc);p16(b+14,res);b[16]=2;b[21]=0xf8;p16(b+24,63);p16(b+26,255);p32(b+28,start);p32(b+32,n);p32(b+36,fat);p32(b+44,2);p16(b+48,1);p16(b+50,6);
  b[64]=0x80;b[66]=0x29;p32(b+67,serial);for(unsigned i=0;i<11;++i)b[71+i]=uint8_t(label[i]);{const char* t="FAT32   ";for(unsigned i=0;i<8;++i)b[82+i]=uint8_t(t[i]);}
  b[90]=0xeb;b[91]=0xfe;b[510]=0x55;b[511]=0xaa;
  if(!put(uint64_t(start)+6,b)||!put(start,b)||!same(start,b))return false;
  if(dev.flush&&!dev.flush(dev.context))return fail("The drive stopped answering.");
  zero();p32(b+440,serial);b[446]=0;b[447]=0xfe;b[448]=0xff;b[449]=0xff;b[450]=0x0c;b[451]=0xfe;b[452]=0xff;b[453]=0xff;p32(b+454,start);p32(b+458,n);b[510]=0x55;b[511]=0xaa;
  if(!put(0,b)||!same(0,b))return false;
  if(dev.flush&&!dev.flush(dev.context))return fail("The drive stopped answering.");
  running=false;done=true;return false;
 }
};
}
