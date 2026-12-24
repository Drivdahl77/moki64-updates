// MOKI 64 0.66.12: the file service for programs outside the kernel. One set of rules for every drive (C:, B:, Z:):
// stat, list a folder (folders first, then by name), read a whole file, write a whole file. The drives themselves are
// reached through a small interface (Fs), so this file can be tested on its own with a pretend disk.
//   Fs needs: int kind(path) 0 none / 1 file / 2 folder;  uint64_t size(path);
//             bool list(path, fn(name,isdir,size)->bool);
//             const char* read_all(path,buf,cap,uint64_t& size);  const char* write_all(path,bytes,n)   (nullptr = fine)
#pragma once
#include <stdint.h>

namespace progfs {
constexpr uint64_t FAIL=~0ull,MISSING=~1ull,TOO_BIG=~2ull;       // answers of a read (anything else is the size)
struct Entry{char name[128];uint32_t dir,pad;uint64_t size;};    // what a program gets for each item of a folder (144 bytes)

inline uint32_t len(const char* s){uint32_t n=0;while(s[n])++n;return n;}
inline void put(char* d,const char* s,uint32_t cap){uint32_t i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}if(cap)d[i]=0;}
inline char up(char c){return c>='a'&&c<='z'?char(c-32):c;}

// "NOTES.TXT" typed in the folder `cwd` ("C:\DOCS") becomes "C:\DOCS\NOTES.TXT". Full paths stay as they are.
inline void full_path(const char* in,const char* cwd,char* out,uint32_t cap){
 const bool absolute=in[0]=='\\'||in[0]=='/'||(in[0]&&in[1]==':');
 if(absolute){put(out,in,cap);return;}
 put(out,cwd,cap);uint32_t n=len(out);
 if(n&&out[n-1]!='\\'&&n+1<cap){out[n++]='\\';out[n]=0;}
 for(uint32_t i=0;in[i]&&n+1<cap;++i)out[n++]=in[i];
 if(cap)out[n]=0;
}
// Folders before files, then by name ignoring capitals.
inline int order(const Entry& a,const Entry& b){
 if(a.dir!=b.dir)return a.dir?-1:1;
 for(uint32_t i=0;;++i){const char x=up(a.name[i]),y=up(b.name[i]);if(x!=y)return x<y?-1:1;if(!x)return 0;}
}
// Fills `out` (room for `max` items) with the folder's contents, sorted. Returns how many, or FAIL (err says why).
template<class Fs> uint64_t list(Fs& fs,const char* folder,Entry* out,uint64_t max,const char*& err){
 err=nullptr;
 if(fs.kind(folder)!=2){err="THAT IS NOT A FOLDER.";return FAIL;}
 uint64_t n=0;
 if(!fs.list(folder,[&](const char* name,bool dir,uint64_t size){
   if(n>=max)return false;
   Entry& e=out[n++];put(e.name,name,sizeof e.name);e.dir=dir?1:0;e.pad=0;e.size=size;return true;}))
  {err="THE FOLDER COULD NOT BE READ.";return FAIL;}
 for(uint64_t i=1;i<n;++i){Entry key=out[i];uint64_t j=i;while(j>0&&order(out[j-1],key)>0){out[j]=out[j-1];--j;}out[j]=key;}
 return n;
}
// Reads a whole file into buf. Returns its size, or MISSING (no such file), TOO_BIG (does not fit in cap), FAIL (err says why).
template<class Fs> uint64_t read(Fs& fs,const char* path,uint8_t* buf,uint64_t cap,const char*& err){
 err=nullptr;
 const int k=fs.kind(path);
 if(k==0)return MISSING;
 if(k==2){err="THAT IS A FOLDER, NOT A FILE.";return FAIL;}
 if(fs.size(path)>cap)return TOO_BIG;
 uint64_t size=0;const char* e=fs.read_all(path,buf,cap,size);
 if(e){err=e;return FAIL;}
 return size;
}
// Writes a whole file. Returns 0, or FAIL (err says why).
template<class Fs> uint64_t write(Fs& fs,const char* path,const void* bytes,uint64_t n,const char*& err){
 err=nullptr;
 if(n>0xffffffffull){err="THE FILE IS TOO LARGE.";return FAIL;}
 if(fs.kind(path)==2){err="THAT IS A FOLDER, NOT A FILE.";return FAIL;}
 const char* e=fs.write_all(path,bytes,n);
 if(e){err=e;return FAIL;}
 return 0;
}
}  // namespace progfs
