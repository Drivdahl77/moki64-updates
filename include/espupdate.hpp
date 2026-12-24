// Installing a new kernel on the boot partition (0.66.90). Pure logic over a mounted fat32::Fs, so it is
// tested on the host against real FAT32 images (tests/espupdate.cpp) and run unchanged in the kernel.
//
// It touches exactly two files: \moki64\kernel.old (a copy of the kernel that works now) and
// \moki64\kernel.elf (the new kernel). Nothing else is created, renamed or deleted, and it refuses to start
// unless \moki64\kernel.elf already exists, so it can only ever work on a partition MOKI 64 was installed on.
//
// Order of work (the FAT writer replaces a file by writing new clusters first and repointing the entry
// afterwards, so a power cut never leaves a half-written file under the name):
//   1. read the kernel that works now,   2. save it as kernel.old and read it back,
//   3. write the new kernel as kernel.elf and read it back.
// If step 3 does not read back right, the old kernel is put back in place.
#pragma once
#include "fat32.hpp"
#include "partitions.hpp"
namespace espu{
constexpr const char* kernel_path="\\moki64\\kernel.elf";
constexpr const char* old_path="\\moki64\\kernel.old";
// CRC-32 of a file as it reads back from the disk; false if it cannot be read or is not `size` bytes.
inline bool file_crc(fat32::Fs& fs,const char* path,uint32_t size,uint32_t& crc){
 fat32::Entry e;if(!fs.resolve(path,e)||e.directory||e.size!=size)return false;
 parts::Crc c;uint32_t n=0;
 if(!fs.file(e,[&](const uint8_t* p,unsigned k){parts::crc_add(c,p,k);n+=k;return true;}))return false;
 crc=parts::crc_end(c);return n==size;
}
// `scratch` (scratch_cap bytes) is used to hold the working kernel. Returns true when kernel.elf is the new kernel.
inline bool install(fat32::Fs& fs,const uint8_t* neu,uint32_t neu_size,uint32_t neu_crc,uint8_t* scratch,uint32_t scratch_cap,const char*& why,bool keep_old=false){
 // keep_old (0.83.1): this computer was started from kernel.old, the previous version, so kernel.elf may be the one that does not work:
 // then kernel.old stays as it is, and is never written over with it.
 why="";
 if(!fs.mounted||!fs.writable){why="THE BOOT PARTITION COULD NOT BE OPENED FOR WRITING.";return false;}
 if(neu_size<64||neu[0]!=0x7f||neu[1]!='E'||neu[2]!='L'||neu[3]!='F'){why="THE NEW KERNEL IS NOT AN ELF PROGRAM.";return false;}
 if(parts::crc32(neu,neu_size)!=neu_crc){why="THE NEW KERNEL IN MEMORY IS DAMAGED.";return false;}
 fat32::Entry cur;
 if(!fs.resolve(kernel_path,cur)||cur.directory||!cur.size){why="THIS BOOT PARTITION HAS NO MOKI 64 KERNEL IN \\moki64. NOTHING WAS CHANGED.";return false;}
 if(cur.size>scratch_cap){why="THE KERNEL ON THE BOOT PARTITION IS BIGGER THAN EXPECTED. NOTHING WAS CHANGED.";return false;}
 uint64_t room=0;
 if(fs.free_bytes(room)&&room<uint64_t(cur.size)+uint64_t(neu_size)+(8ull<<20)){why="THE BOOT PARTITION IS TOO FULL FOR THE UPDATE. NOTHING WAS CHANGED.";return false;}
 uint32_t have=0;
 if(!fs.file(cur,[&](const uint8_t* p,unsigned k){if(have+k>scratch_cap)return false;for(unsigned i=0;i<k;++i)scratch[have+i]=p[i];have+=k;return true;})||have!=cur.size){
  why="COULD NOT READ THE KERNEL THAT WORKS NOW. NOTHING WAS CHANGED.";return false;}
 const uint32_t old_size=cur.size,old_crc=parts::crc32(scratch,old_size);
 uint32_t back;
 if(keep_old){fat32::Entry o;if(!fs.resolve(old_path,o)||o.directory||!o.size){why="THE PREVIOUS VERSION IS NOT WHERE IT SHOULD BE. NOTHING WAS CHANGED.";return false;}}
 else if(!fs.write_file(old_path,scratch,old_size)||!file_crc(fs,old_path,old_size,back)||back!=old_crc){
  why="COULD NOT SAVE A COPY OF THE KERNEL THAT WORKS NOW. THE KERNEL WAS NOT REPLACED.";return false;}
 if(!fs.write_file(kernel_path,neu,neu_size)||!file_crc(fs,kernel_path,neu_size,back)||back!=neu_crc){
  // put the old kernel back
  const bool restored=fs.write_file(kernel_path,scratch,old_size)&&file_crc(fs,kernel_path,old_size,back)&&back==old_crc;
  why=restored?"THE NEW KERNEL DID NOT WRITE CORRECTLY. THE OLD KERNEL WAS PUT BACK. NOTHING CHANGED.":
               "THE NEW KERNEL DID NOT WRITE CORRECTLY AND THE OLD ONE COULD NOT BE PUT BACK. START MOKIE64 PREVIOUS VERSION FROM THE BOOT MENU, OR USE LINUX: bash install-to-laptop.sh";
  return false;}
 return true;
}
}
