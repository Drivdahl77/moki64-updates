// Host test of the partition table reader (include/partitions.hpp): MBR, GPT, damaged tables.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../include/partitions.hpp"
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void p32(uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
static void p64(uint8_t* p,uint64_t v){for(int i=0;i<8;++i)p[i]=uint8_t(v>>(8*i));}
static void put_guid(uint8_t* g,uint32_t a,uint16_t b,uint16_t c,const uint8_t (&d)[8]){p32(g,a);g[4]=uint8_t(b);g[5]=uint8_t(b>>8);g[6]=uint8_t(c);g[7]=uint8_t(c>>8);memcpy(g+8,d,8);}
// a GPT disk image: sector 0 protective MBR, sector 1 header, sectors 2.. entries
struct Disk{
 std::vector<uint8_t> hdr=std::vector<uint8_t>(512),mbr=std::vector<uint8_t>(512),ents=std::vector<uint8_t>(128*128);
 void build(uint64_t total){
  std::fill(hdr.begin(),hdr.end(),0);
  memcpy(hdr.data(),"EFI PART",8);p32(&hdr[8],0x00010000);p32(&hdr[12],92);p64(&hdr[24],1);p64(&hdr[32],total-1);p64(&hdr[40],34);p64(&hdr[48],total-34);
  p64(&hdr[72],2);p32(&hdr[80],128);p32(&hdr[84],128);p32(&hdr[88],parts::crc32(ents.data(),uint32_t(ents.size())));
  p32(&hdr[16],0);p32(&hdr[16],parts::crc32(hdr.data(),92));
  std::fill(mbr.begin(),mbr.end(),0);uint8_t* e=&mbr[446];e[4]=0xEE;p32(e+8,1);p32(e+12,uint32_t(total-1));mbr[510]=0x55;mbr[511]=0xAA;
 }
 void entry(unsigned i,const uint8_t* guid,uint64_t first,uint64_t last,const char* name){
  uint8_t* e=&ents[128*i];memcpy(e,guid,16);memcpy(e+16,"UNIQUE-GUID-0000",16);p64(e+32,first);p64(e+40,last);
  for(unsigned k=0;name[k];++k){e[56+2*k]=uint8_t(name[k]);e[57+2*k]=0;}
 }
};
int main(){
 // the standard CRC-32 test vector
 CHECK(parts::crc32(reinterpret_cast<const uint8_t*>("123456789"),9)==0xCBF43926u);
 { parts::Crc c;parts::crc_add(c,reinterpret_cast<const uint8_t*>("1234"),4);parts::crc_add(c,reinterpret_cast<const uint8_t*>("56789"),5);CHECK(parts::crc_end(c)==0xCBF43926u); }
 uint8_t esp[16],msd[16],lin[16],msr[16],unk[16]={1,2,3,4};
 put_guid(esp,0xC12A7328u,0xF81F,0x11D2,{0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B});
 put_guid(msd,0xEBD0A0A2u,0xB9E5,0x4433,{0x87,0xC0,0x68,0xB6,0xB7,0x26,0x99,0xC7});
 put_guid(msr,0xE3C9E316u,0x0B5C,0x4DB8,{0x81,0x7D,0xF9,0x2D,0xF0,0x02,0x15,0xAE});
 put_guid(lin,0x0FC63DAFu,0x8483,0x4772,{0x8E,0x79,0x3D,0x69,0xD8,0x47,0x7D,0xE4});
 CHECK(!strcmp(parts::gpt_type_name(esp),"EFI SYSTEM PARTITION"));
 CHECK(!strcmp(parts::gpt_type_name(msd),"WINDOWS DATA (NTFS OR FAT)"));
 CHECK(!strcmp(parts::gpt_type_name(msr),"WINDOWS RESERVED"));
 CHECK(!strcmp(parts::gpt_type_name(lin),"LINUX"));
 CHECK(!strcmp(parts::gpt_type_name(unk),"OTHER"));
 const uint64_t total=976773168;
 Disk d;d.entry(0,esp,2048,534527,"EFI system partition");d.entry(1,msr,534528,567295,"Microsoft reserved");d.entry(2,msd,567296,900000000,"Basic data partition");d.entry(5,lin,900000001,976000000,"");
 d.build(total);
 parts::Table t;
 CHECK(parts::parse_mbr(d.mbr.data(),t)&&t.mbr&&t.protective&&t.count==0);
 CHECK(parts::parse_gpt_header(d.hdr.data(),512,total,t)&&t.gpt&&!t.gpt_header_bad);
 CHECK(t.entries_lba==2&&t.entry_count==128&&t.entry_size==128);
 parts::Crc c;parts::crc_add(c,d.ents.data(),uint32_t(d.ents.size()));CHECK(parts::crc_end(c)==t.entries_crc);
 for(unsigned o=0;o<d.ents.size();o+=128)parts::add_gpt_entry(&d.ents[o],t);
 CHECK(t.count==4);
 CHECK(t.e[0].first==2048&&t.e[0].last==534527&&!strcmp(t.e[0].name,"EFI system partition"));
 CHECK(!strcmp(parts::gpt_type_name(t.e[2].guid),"WINDOWS DATA (NTFS OR FAT)")&&t.e[2].last==900000000);
 CHECK(!strcmp(parts::gpt_type_name(t.e[3].guid),"LINUX")&&t.e[3].name[0]==0);
 // a damaged header (one flipped bit) is refused
 { Disk e=d;e.hdr[50]^=1;parts::Table u;CHECK(parts::parse_mbr(e.mbr.data(),u));CHECK(!parts::parse_gpt_header(e.hdr.data(),512,total,u)&&u.gpt_header_bad&&!u.gpt); }
 // nonsense in the header (entry size 3, entries before sector 2): refused even with a matching checksum
 { Disk e=d;p32(&e.hdr[84],3);p32(&e.hdr[16],0);p32(&e.hdr[16],parts::crc32(e.hdr.data(),92));parts::Table u;CHECK(!parts::parse_gpt_header(e.hdr.data(),512,total,u)&&u.gpt_header_bad); }
 { Disk e=d;p64(&e.hdr[72],total+10);p32(&e.hdr[16],0);p32(&e.hdr[16],parts::crc32(e.hdr.data(),92));parts::Table u;CHECK(!parts::parse_gpt_header(e.hdr.data(),512,total,u)); }
 // no signature at all
 { uint8_t z[512]={};parts::Table u;CHECK(!parts::parse_gpt_header(z,512,total,u)&&!u.gpt_header_bad); }
 // an old-style MBR with two partitions and a boot flag
 { uint8_t m[512]={};m[510]=0x55;m[511]=0xAA;
   uint8_t* a=m+446;a[0]=0x80;a[4]=0x07;p32(a+8,2048);p32(a+12,1000000);
   uint8_t* b=m+446+16;b[4]=0x83;p32(b+8,1002048);p32(b+12,500000);
   parts::Table u;CHECK(parts::parse_mbr(m,u)&&u.mbr&&!u.protective&&u.count==2);
   CHECK(u.e[0].boot&&u.e[0].mbr_type==0x07&&u.e[0].first==2048&&u.e[0].last==1002047);
   CHECK(!strcmp(parts::mbr_type_name(0x07),"NTFS OR EXFAT")&&!strcmp(parts::mbr_type_name(0x83),"LINUX")&&!strcmp(parts::mbr_type_name(0x0C),"FAT32")); }
 // no boot signature: not an MBR
 { uint8_t m[512]={};parts::Table u;CHECK(!parts::parse_mbr(m,u)&&!u.mbr); }
 // more partitions than the table holds: the first 16 are kept, nothing overflows
 { Disk e;for(unsigned i=0;i<20;++i)e.entry(i,lin,2048+i*1000,2999+i*1000,"x");e.build(total);parts::Table u;parts::parse_gpt_header(e.hdr.data(),512,total,u);for(unsigned o=0;o<e.ents.size();o+=128)parts::add_gpt_entry(&e.ents[o],u);CHECK(u.count==parts::max_entries); }
 printf("Partition table tests passed: %d checks\n",checks);return 0;
}
