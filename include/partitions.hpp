// Reading the partition table of a drive (0.30.2): MBR and GPT, read-only. Pure functions over
// sector buffers so they can be tested on the host. Nothing here talks to hardware.
#pragma once
#include <stdint.h>
namespace parts{
inline uint32_t le32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint64_t le64(const uint8_t* p){return uint64_t(le32(p))|(uint64_t(le32(p+4))<<32);}
inline uint32_t crc32(const uint8_t* d,uint32_t n){
 uint32_t c=0xffffffffu;
 for(uint32_t i=0;i<n;++i){c^=d[i];for(int k=0;k<8;++k)c=(c>>1)^(0xEDB88320u&(0u-(c&1u)));}
 return ~c;
}
struct Entry{
 uint64_t first=0,last=0;
 uint8_t mbr_type=0;          // MBR only
 uint8_t guid[16]={};         // GPT type GUID, as stored
 char name[37]={};            // GPT name (ASCII), may be empty
 bool gpt=false,boot=false;
};
constexpr unsigned max_entries=16;
struct Table{
 bool mbr=false,gpt=false,protective=false;
 bool gpt_header_bad=false,gpt_entries_bad=false;
 unsigned count=0;Entry e[max_entries];
 uint64_t entries_lba=0;uint32_t entry_count=0,entry_size=0,entries_crc=0;
};
// the 512 bytes at LBA 0
inline bool parse_mbr(const uint8_t* s,Table& t){
 if(s[510]!=0x55||s[511]!=0xAA)return false;
 t.mbr=true;
 for(unsigned i=0;i<4;++i){
  const uint8_t* p=s+446+16*i;
  const uint8_t type=p[4];const uint32_t start=le32(p+8),len=le32(p+12);
  if(!type||!len)continue;
  if(type==0xEE)t.protective=true;
  if(t.gpt||type==0xEE)continue;                                 // GPT lists the real partitions
  Entry& e=t.e[t.count++];e.first=start;e.last=uint64_t(start)+len-1;e.mbr_type=type;e.boot=(p[0]==0x80);
 }
 return true;
}
// the sector at LBA 1 (its first 92 bytes); drive_sectors is how big the drive says it is
inline bool parse_gpt_header(const uint8_t* s,uint32_t sector_bytes,uint64_t drive_sectors,Table& t){
 static const char sig[8]={'E','F','I',' ','P','A','R','T'};
 for(int i=0;i<8;++i)if(s[i]!=uint8_t(sig[i]))return false;
 const uint32_t hsize=le32(s+12);
 if(hsize<92||hsize>sector_bytes||le32(s+8)!=0x00010000u||le64(s+24)!=1){t.gpt_header_bad=true;return false;}
 uint8_t copy[512];                                                // the header is at most 512 bytes here
 if(hsize>512){t.gpt_header_bad=true;return false;}
 for(uint32_t i=0;i<hsize;++i)copy[i]=s[i];
 const uint32_t stored=le32(s+16);copy[16]=copy[17]=copy[18]=copy[19]=0;
 if(crc32(copy,hsize)!=stored){t.gpt_header_bad=true;return false;}
 t.entries_lba=le64(s+72);t.entry_count=le32(s+80);t.entry_size=le32(s+84);t.entries_crc=le32(s+88);
 if(t.entry_size<128||t.entry_size>1024||(t.entry_size&(t.entry_size-1))||!t.entry_count||t.entry_count>4096||t.entries_lba<2||t.entries_lba>=drive_sectors){t.gpt_header_bad=true;return false;}
 t.gpt=true;t.count=0;
 return true;
}
// the entry array, read from the drive: bytes = entry_count * entry_size (all of it, for the CRC)
// Entries are examined one at a time so the whole array need not sit in memory:
// call entry_crc_begin / entry_crc_add / entry_crc_end over all bytes, and add_gpt_entry per entry.
struct Crc{uint32_t c=0xffffffffu;};
inline void crc_add(Crc& k,const uint8_t* d,uint32_t n){for(uint32_t i=0;i<n;++i){k.c^=d[i];for(int b=0;b<8;++b)k.c=(k.c>>1)^(0xEDB88320u&(0u-(k.c&1u)));}}
inline uint32_t crc_end(const Crc& k){return ~k.c;}
inline void add_gpt_entry(const uint8_t* p,Table& t){
 bool empty=true;for(int i=0;i<16;++i)if(p[i])empty=false;
 if(empty||t.count>=max_entries)return;
 Entry& e=t.e[t.count++];e.gpt=true;
 for(int i=0;i<16;++i)e.guid[i]=p[i];
 e.first=le64(p+32);e.last=le64(p+40);
 unsigned n=0;
 for(unsigned i=0;i<36;++i){const uint16_t ch=uint16_t(p[56+2*i]|(p[57+2*i]<<8));if(!ch)break;e.name[n++]=(ch>=32&&ch<127)?char(ch):'?';}
 e.name[n]=0;
}
inline bool guid_is(const uint8_t* g,uint32_t a,uint16_t b,uint16_t c,const uint8_t (&d)[8]){
 if(le32(g)!=a||uint16_t(g[4]|(g[5]<<8))!=b||uint16_t(g[6]|(g[7]<<8))!=c)return false;
 for(int i=0;i<8;++i){if(g[8+i]!=d[i])return false;}
 return true;
}
inline const char* gpt_type_name(const uint8_t* g){
 // EFI System: C12A7328-F81F-11D2-BA4B-00A0C93EC93B
 static const uint8_t esp2[8]={0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B};
 // Microsoft basic data: EBD0A0A2-B9E5-4433-87C0-68B6B72699C7
 static const uint8_t msd2[8]={0x87,0xC0,0x68,0xB6,0xB7,0x26,0x99,0xC7};
 // Microsoft reserved: E3C9E316-0B5C-4DB8-817D-F92DF00215AE
 static const uint8_t msr2[8]={0x81,0x7D,0xF9,0x2D,0xF0,0x02,0x15,0xAE};
 // Windows recovery: DE94BBA4-06D1-4D40-A16A-BFD50179D6AC
 static const uint8_t re2[8]={0xA1,0x6A,0xBF,0xD5,0x01,0x79,0xD6,0xAC};
 // Linux filesystem: 0FC63DAF-8483-4772-8E79-3D69D8477DE4
 static const uint8_t lin2[8]={0x8E,0x79,0x3D,0x69,0xD8,0x47,0x7D,0xE4};
 // Linux swap: 0657FD6D-A4AB-43C4-84E5-0933C84B4F4F
 static const uint8_t swp2[8]={0x84,0xE5,0x09,0x33,0xC8,0x4B,0x4F,0x4F};
 // Linux LVM: E6D6D379-F507-44C2-A23C-238F2A3DF928
 static const uint8_t lvm2[8]={0xA2,0x3C,0x23,0x8F,0x2A,0x3D,0xF9,0x28};
 if(guid_is(g,0xC12A7328u,0xF81F,0x11D2,esp2))return "EFI SYSTEM PARTITION";
 if(guid_is(g,0xEBD0A0A2u,0xB9E5,0x4433,msd2))return "WINDOWS DATA (NTFS OR FAT)";
 if(guid_is(g,0xE3C9E316u,0x0B5C,0x4DB8,msr2))return "WINDOWS RESERVED";
 if(guid_is(g,0xDE94BBA4u,0x06D1,0x4D40,re2))return "WINDOWS RECOVERY";
 if(guid_is(g,0x0FC63DAFu,0x8483,0x4772,lin2))return "LINUX";
 if(guid_is(g,0x0657FD6Du,0xA4AB,0x43C4,swp2))return "LINUX SWAP";
 if(guid_is(g,0xE6D6D379u,0xF507,0x44C2,lvm2))return "LINUX LVM";
 return "OTHER";
}
inline const char* mbr_type_name(uint8_t t){
 switch(t){
  case 0x01:case 0x04:case 0x06:case 0x0E:return "FAT";
  case 0x0B:case 0x0C:return "FAT32";
  case 0x07:return "NTFS OR EXFAT";
  case 0x05:case 0x0F:return "EXTENDED";
  case 0x82:return "LINUX SWAP";
  case 0x83:return "LINUX";
  case 0x8E:return "LINUX LVM";
  case 0xEE:return "GPT PROTECTIVE";
  case 0x27:return "WINDOWS RECOVERY";
  default:return "OTHER";
 }
}
}
