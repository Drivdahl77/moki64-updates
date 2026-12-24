// Picture decoder tests: files made by Pillow/ImageMagick in a directory (argv[1]), each with a .rgba reference.
#include "image.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>
#include <dirent.h>
#include <algorithm>

static std::vector<uint8_t> slurp(const std::string& p){std::vector<uint8_t> v;FILE* f=fopen(p.c_str(),"rb");if(!f)return v;uint8_t b[65536];size_t n;while((n=fread(b,1,sizeof b,f))>0)v.insert(v.end(),b,b+n);fclose(f);return v;}
static img::Work wk;static img::Image im;
static std::vector<uint8_t> raw,comp,strip,row;static std::vector<uint32_t> full,acc,out;static std::vector<int16_t> coef;
static void setup(uint32_t out_px){
 raw.assign(64u<<20,0);comp.assign(16u<<20,0);full.assign(4u<<20,0);coef.assign(16u<<20,0);strip.assign(2u<<20,0);acc.assign(1u<<20,0);row.assign(1u<<18,0);out.assign(out_px,0);
 wk.raw=raw.data();wk.raw_cap=uint32_t(raw.size());wk.comp=comp.data();wk.comp_cap=uint32_t(comp.size());wk.full=out.data();wk.full_cap=out_px;   // as in the Browser: an interlaced picture is built in the output space
 wk.coef=coef.data();wk.coef_cap=uint32_t(coef.size());wk.strip=strip.data();wk.strip_cap=uint32_t(strip.size());wk.acc=acc.data();wk.acc_cap=uint32_t(acc.size());wk.row=row.data();wk.row_cap=uint32_t(row.size());
 im.px=out.data();im.cap=out_px;
}
int main(int argc,char** argv){
 if(argc<2){fprintf(stderr,"usage: image-tests DIR\n");return 2;}
 setup(4u<<20);
 std::vector<std::string> names;
 DIR* d=opendir(argv[1]);dirent* e;
 while((e=readdir(d))){std::string s=e->d_name;if(s.size()>4&&((s.substr(s.size()-4)==".png"&&s!="t.png"&&s!="t2.png")||s.substr(s.size()-4)==".jpg"))names.push_back(s);}
 closedir(d);std::sort(names.begin(),names.end());
 int fail=0,ok=0;
 for(auto& nm:names){
  auto data=slurp(std::string(argv[1])+"/"+nm);auto ref=slurp(std::string(argv[1])+"/"+nm.substr(0,nm.size()-4)+".rgba");
  if(ref.size()<8){printf("%s: no reference\n",nm.c_str());++fail;continue;}
  const int rw=int(ref[0]|ref[1]<<8),rh=int(ref[4]|ref[5]<<8);
  const bool jpg=nm.substr(nm.size()-4)==".jpg";
  wk.comp=data.data();wk.comp_cap=uint32_t(data.size());   // as in the Browser: the PNG data chunks are joined in place
  if(!img::decode(data.data(),uint32_t(data.size()),wk,im)){printf("%s: DECODE FAILED\n",nm.c_str());++fail;continue;}
  if(im.w!=rw||im.h!=rh){printf("%s: size %dx%d expected %dx%d\n",nm.c_str(),im.w,im.h,rw,rh);++fail;continue;}
  uint64_t sum=0;int mx=0;
  for(int y=0;y<rh;++y)for(int x=0;x<rw;++x){
   const uint32_t p=im.px[y*rw+x];const uint8_t* r=&ref[8+(y*rw+x)*4];
   const int got[4]={int(p>>16&255),int(p>>8&255),int(p&255),int(p>>24)};
   for(int c=0;c<4;++c){int df=abs(got[c]-r[c]);if(c==3&&got[3]==0&&r[3]==0)df=0;sum+=df;if(df>mx)mx=df;}
  }
  const double avg=double(sum)/(rw*rh*4.0);
  const bool sub=jpg&&(nm.find("_s1_")!=std::string::npos||nm.find("_s2_")!=std::string::npos);   // chroma is repeated, Pillow smooths it
  bool good=jpg?(sub?(avg<4&&mx<110):(avg<2.5&&mx<48)):(mx==0);
  // a fully transparent pixel may carry any color
  if(!good&&!jpg){good=true;for(int y=0;y<rh&&good;++y)for(int x=0;x<rw;++x){const uint32_t p=im.px[y*rw+x];const uint8_t* r=&ref[8+(y*rw+x)*4];
    if((p>>24)!=r[3]||((p>>24)&&(int((p>>16)&255)!=r[0]||int((p>>8)&255)!=r[1]||int(p&255)!=r[2]))){good=false;break;}}}
  if(!good){printf("%s: wrong pixels (max diff %d, avg %.2f)\n",nm.c_str(),mx,avg);++fail;}else ++ok;
 }
 // shrinking: a 130x97 picture into a small buffer
 {auto data=slurp(std::string(argv[1])+"/png_rgb_130x97.png");setup(40*30);
  wk.comp=data.data();wk.comp_cap=uint32_t(data.size());bool r=img::decode(data.data(),uint32_t(data.size()),wk,im);
  if(!r||uint64_t(im.w)*im.h>40*30||im.src_w!=130||im.src_h!=97){printf("shrink failed %d %dx%d\n",r,im.w,im.h);++fail;}else ++ok;
  auto jd=slurp(std::string(argv[1])+"/jpg_130x97_s2_p_r0.jpg");
  r=img::decode(jd.data(),uint32_t(jd.size()),wk,im);
  if(!r||uint64_t(im.w)*im.h>40*30||im.src_w!=130){printf("jpeg shrink failed\n");++fail;}else ++ok;
  setup(4u<<20);}
 // damaged files: nothing may crash
 srand(3);
 for(auto& nm:names){
  auto data=slurp(std::string(argv[1])+"/"+nm);if(data.size()>4000)continue;
  for(int r=0;r<20;++r){
   auto m=data;const int k=1+rand()%4;
   for(int i=0;i<k;++i)m[size_t(rand())%m.size()]=uint8_t(rand());
   if(r%4==3)m.resize(1+size_t(rand())%m.size());
   wk.comp=m.data();wk.comp_cap=uint32_t(m.size());img::decode(m.data(),uint32_t(m.size()),wk,im);
  }
 }
 printf("picture tests: %d ok, %d failed\n",ok,fail);
 return fail?1:0;
}
