// Pictures for the Browser: PNG and JPEG (baseline and progressive) decoders.
// No allocation and no library: the caller hands in the work buffers.  A picture too big for the output
// buffer is shrunk while it is decoded (every k-th pixel block is averaged), so a large photo still fits.
// Output pixels are 0xAARRGGBB.
#pragma once
#include <stdint.h>
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

namespace img{

struct Work{
 uint8_t* raw=nullptr;     uint32_t raw_cap=0;      // PNG: the inflated data
 uint8_t* comp=nullptr;    uint32_t comp_cap=0;     // PNG: the IDAT chunks joined
 uint32_t* full=nullptr;   uint32_t full_cap=0;     // PNG interlaced: whole picture (pixels)
 int16_t* coef=nullptr;    uint32_t coef_cap=0;     // JPEG: coefficients (values)
 uint8_t* strip=nullptr;   uint32_t strip_cap=0;    // JPEG: one row of blocks, decoded
 uint32_t* acc=nullptr;    uint32_t acc_cap=0;      // shrinking: sums (values)
 uint8_t* row=nullptr;     uint32_t row_cap=0;      // one picture row, RGBA
};
struct Image{
 uint32_t* px=nullptr;uint32_t cap=0;               // output buffer (pixels)
 int w=0,h=0;                                       // size of what was produced
 int src_w=0,src_h=0;                               // size of the picture itself
};
constexpr int max_side=8192;

// ---- shrinking sink ------------------------------------------------------------------------------------------
struct Sink{
 Image* im=nullptr;Work* wk=nullptr;int sw=0,sh=0,k=1,ow=0,oh=0;int rows=0,oy=0;bool ok=true;
 bool begin(Image& i,Work& w,int srcw,int srch){
  im=&i;wk=&w;sw=srcw;sh=srch;i.src_w=srcw;i.src_h=srch;rows=0;oy=0;ok=true;
  if(srcw<1||srch<1||srcw>max_side||srch>max_side)return false;
  if(wk->row_cap<uint32_t(srcw)*4)return false;
  for(k=1;k<=64;++k){ow=(srcw+k-1)/k;oh=(srch+k-1)/k;if(uint64_t(ow)*uint64_t(oh)<=i.cap&&(k==1||uint64_t(ow)*4*4<=wk->acc_cap*4ull))break;}
  if(k>64)return false;
  if(k>1&&wk->acc_cap<uint32_t(ow)*4)return false;
  i.w=ow;i.h=oh;
  if(k>1)for(uint32_t j=0;j<uint32_t(ow)*4;++j)wk->acc[j]=0;
  return true;
 }
 void flush(){
  // finish one output row from the sums
  const int y0=oy*k;int n_rows=sh-y0;if(n_rows>k)n_rows=k;
  for(int ox=0;ox<ow;++ox){
   int n_cols=sw-ox*k;if(n_cols>k)n_cols=k;
   const uint32_t* a=wk->acc+ox*4;const uint32_t n=uint32_t(n_rows*n_cols);
   uint32_t sa=a[3],r=0,g=0,b=0,alpha;
   if(sa){r=a[0]/sa;g=a[1]/sa;b=a[2]/sa;}
   alpha=sa/n;if(r>255)r=255;if(g>255)g=255;if(b>255)b=255;if(alpha>255)alpha=255;
   im->px[uint32_t(oy)*uint32_t(ow)+uint32_t(ox)]=(alpha<<24)|(r<<16)|(g<<8)|b;
  }
  for(uint32_t j=0;j<uint32_t(ow)*4;++j)wk->acc[j]=0;
  ++oy;
 }
 // one full-size row, RGBA bytes
 void row(const uint8_t* p){
  if(!ok)return;
  if(k==1){
   uint32_t* o=im->px+uint32_t(rows)*uint32_t(ow);
   for(int x=0;x<sw;++x)o[x]=(uint32_t(p[x*4+3])<<24)|(uint32_t(p[x*4])<<16)|(uint32_t(p[x*4+1])<<8)|p[x*4+2];
   ++rows;return;
  }
  for(int x=0;x<sw;++x){
   uint32_t* a=wk->acc+(x/k)*4;const uint32_t al=p[x*4+3];
   a[0]+=p[x*4]*al;a[1]+=p[x*4+1]*al;a[2]+=p[x*4+2]*al;a[3]+=al;
  }
  ++rows;
  if(rows%k==0||rows==sh)flush();
 }
};

// ---- inflate -------------------------------------------------------------------------------------------------
struct Huff{uint16_t count[16];uint16_t symbol[320];};
struct Inf{const uint8_t* p;uint32_t n,pos;uint32_t buf;int cnt;bool err;uint8_t* out;uint32_t cap,o;};
inline int ibits(Inf& s,int need){
 uint32_t v=s.buf;
 while(s.cnt<need){if(s.pos>=s.n){s.err=true;return 0;}v|=uint32_t(s.p[s.pos++])<<s.cnt;s.cnt+=8;}
 s.buf=v>>need;s.cnt-=need;return int(v&((1u<<need)-1));
}
inline int iconstruct(Huff& h,const uint8_t* length,int n){
 for(int i=0;i<16;++i)h.count[i]=0;
 for(int i=0;i<n;++i)h.count[length[i]]++;
 if(h.count[0]==n)return 0;
 int left=1;
 for(int len=1;len<16;++len){left<<=1;left-=h.count[len];if(left<0)return left;}
 uint16_t offs[16];offs[1]=0;
 for(int len=1;len<15;++len)offs[len+1]=uint16_t(offs[len]+h.count[len]);
 for(int i=0;i<n;++i)if(length[i])h.symbol[offs[length[i]]++]=uint16_t(i);
 return left;
}
inline int idecode(Inf& s,const Huff& h){
 int code=0,first=0,index=0;
 for(int len=1;len<=15;++len){
  code|=ibits(s,1);if(s.err)return -1;
  const int count=h.count[len];
  if(code-count<first)return h.symbol[index+(code-first)];
  index+=count;first+=count;first<<=1;code<<=1;
 }
 return -1;
}
inline bool icodes(Inf& s,const Huff& lc,const Huff& dc){
 static const uint16_t lens[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
 static const uint16_t lext[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
 static const uint16_t dists[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
 static const uint16_t dext[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
 for(;;){
  int sym=idecode(s,lc);
  if(sym<0)return false;
  if(sym<256){if(s.o>=s.cap)return false;s.out[s.o++]=uint8_t(sym);}
  else if(sym==256)return true;
  else{
   sym-=257;if(sym>=29)return false;
   const int len=lens[sym]+ibits(s,lext[sym]);
   const int ds=idecode(s,dc);if(ds<0||ds>=30)return false;
   const uint32_t dist=uint32_t(dists[ds]+ibits(s,dext[ds]));
   if(s.err||dist>s.o||s.o+uint32_t(len)>s.cap)return false;
   for(int i=0;i<len;++i){s.out[s.o]=s.out[s.o-dist];++s.o;}
  }
 }
}
// zlib stream in, bytes out
inline bool inflate(const uint8_t* src,uint32_t n,uint8_t* dst,uint32_t cap,uint32_t& outn){
 if(n<2)return false;
 Inf s{src,n,2,0,0,false,dst,cap,0};
 if((src[0]&15)!=8||((src[0]<<8)|src[1])%31!=0||(src[1]&32))return false;
 Huff lc,dc;
 for(;;){
  const int last=ibits(s,1);const int type=ibits(s,2);
  if(s.err)return false;
  if(type==0){
   s.buf=0;s.cnt=0;
   if(s.pos+4>s.n)return false;
   const uint32_t len=src[s.pos]|(uint32_t(src[s.pos+1])<<8);
   const uint32_t nl=src[s.pos+2]|(uint32_t(src[s.pos+3])<<8);
   s.pos+=4;if((len^0xffff)!=nl||s.pos+len>s.n||s.o+len>s.cap)return false;
   for(uint32_t i=0;i<len;++i)s.out[s.o++]=src[s.pos++];
  }else if(type==1){
   uint8_t l[320];int i=0;
   for(;i<144;++i)l[i]=8;for(;i<256;++i)l[i]=9;for(;i<280;++i)l[i]=7;for(;i<288;++i)l[i]=8;
   iconstruct(lc,l,288);
   for(i=0;i<30;++i)l[i]=5;
   iconstruct(dc,l,30);
   if(!icodes(s,lc,dc))return false;
  }else if(type==2){
   static const uint8_t order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
   uint8_t l[320];
   const int nlen=ibits(s,5)+257,ndist=ibits(s,5)+1,ncode=ibits(s,4)+4;
   if(s.err||nlen>286||ndist>30)return false;
   int i=0;
   for(;i<ncode;++i)l[order[i]]=uint8_t(ibits(s,3));
   for(;i<19;++i)l[order[i]]=0;
   if(s.err||iconstruct(lc,l,19)!=0)return false;
   i=0;
   while(i<nlen+ndist){
    int sym=idecode(s,lc);
    if(sym<0)return false;
    if(sym<16)l[i++]=uint8_t(sym);
    else{
     int len=0,rep;
     if(sym==16){if(i==0)return false;len=l[i-1];rep=3+ibits(s,2);}
     else if(sym==17)rep=3+ibits(s,3);
     else rep=11+ibits(s,7);
     if(s.err||i+rep>nlen+ndist)return false;
     while(rep--)l[i++]=uint8_t(len);
    }
   }
   if(l[256]==0)return false;
   int e=iconstruct(lc,l,nlen);
   if(e<0||(e>0&&nlen-lc.count[0]!=1))return false;
   e=iconstruct(dc,l+nlen,ndist);
   if(e<0||(e>0&&ndist-dc.count[0]!=1))return false;
   if(!icodes(s,lc,dc))return false;
  }else return false;
  if(last)break;
 }
 outn=s.o;return true;
}

// ---- PNG -----------------------------------------------------------------------------------------------------
inline uint32_t be32(const uint8_t* p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
inline bool is_png(const uint8_t* d,uint32_t n){return n>=8&&d[0]==0x89&&d[1]=='P'&&d[2]=='N'&&d[3]=='G'&&d[4]==13&&d[5]==10&&d[6]==26&&d[7]==10;}

struct PngInfo{
 int w,h,depth,ctype,interlace,bits;   // bits per pixel
 uint8_t pal[256][3];uint8_t palA[256];int npal;
 bool has_key;uint16_t key[3];
};
inline int paeth(int a,int b,int c){
 const int p=a+b-c;int pa=p>a?p-a:a-p,pb=p>b?p-b:b-p,pc=p>c?p-c:c-p;
 if(pa<=pb&&pa<=pc)return a;if(pb<=pc)return b;return c;
}
// unfilter one row in place; prev is the row above (or null)
inline bool png_unfilter(uint8_t* row,const uint8_t* prev,uint32_t rb,int bpp,int type){
 switch(type){
  case 0:break;
  case 1:for(uint32_t i=uint32_t(bpp);i<rb;++i)row[i]=uint8_t(row[i]+row[i-uint32_t(bpp)]);break;
  case 2:if(prev)for(uint32_t i=0;i<rb;++i)row[i]=uint8_t(row[i]+prev[i]);break;
  case 3:for(uint32_t i=0;i<rb;++i){const int a=i>=uint32_t(bpp)?row[i-uint32_t(bpp)]:0;const int b=prev?prev[i]:0;row[i]=uint8_t(row[i]+((a+b)>>1));}break;
  case 4:for(uint32_t i=0;i<rb;++i){const int a=i>=uint32_t(bpp)?row[i-uint32_t(bpp)]:0;const int b=prev?prev[i]:0;const int c=(prev&&i>=uint32_t(bpp))?prev[i-uint32_t(bpp)]:0;row[i]=uint8_t(row[i]+paeth(a,b,c));}break;
  default:return false;
 }
 return true;
}
inline uint32_t png_sample(const uint8_t* row,uint32_t x,int depth){
 switch(depth){
  case 8:return row[x];
  case 16:return (uint32_t(row[x*2])<<8)|row[x*2+1];
  case 4:return (row[x>>1]>>(4-(x&1)*4))&15;
  case 2:return (row[x>>2]>>(6-(x&3)*2))&3;
  default:return (row[x>>3]>>(7-(x&7)))&1;
 }
}
// one pixel of an unfiltered row -> RGBA
inline void png_pixel(const PngInfo& I,const uint8_t* row,uint32_t x,uint8_t* o){
 const int d=I.depth;
 switch(I.ctype){
  case 0:{const uint32_t v=png_sample(row,x,d);uint32_t g=d==16?v>>8:(d==8?v:v*255/((1u<<d)-1));
   o[0]=o[1]=o[2]=uint8_t(g);o[3]=(I.has_key&&v==I.key[0])?0:255;break;}
  case 2:{
   if(d==8){o[0]=row[x*3];o[1]=row[x*3+1];o[2]=row[x*3+2];
    o[3]=(I.has_key&&o[0]==I.key[0]&&o[1]==I.key[1]&&o[2]==I.key[2])?0:255;}
   else{const uint8_t* q=row+x*6;o[0]=q[0];o[1]=q[2];o[2]=q[4];
    o[3]=(I.has_key&&((uint32_t(q[0])<<8|q[1])==I.key[0])&&((uint32_t(q[2])<<8|q[3])==I.key[1])&&((uint32_t(q[4])<<8|q[5])==I.key[2]))?0:255;}
   break;}
  case 3:{const uint32_t v=png_sample(row,x,d);const uint32_t i=v<uint32_t(I.npal)?v:0;
   o[0]=I.pal[i][0];o[1]=I.pal[i][1];o[2]=I.pal[i][2];o[3]=I.palA[i];break;}
  case 4:{
   if(d==8){o[0]=o[1]=o[2]=row[x*2];o[3]=row[x*2+1];}
   else{o[0]=o[1]=o[2]=row[x*4];o[3]=row[x*4+2];}
   break;}
  default:{
   if(d==8){o[0]=row[x*4];o[1]=row[x*4+1];o[2]=row[x*4+2];o[3]=row[x*4+3];}
   else{o[0]=row[x*8];o[1]=row[x*8+2];o[2]=row[x*8+4];o[3]=row[x*8+6];}
  }
 }
}
inline bool png_decode(const uint8_t* d,uint32_t n,Work& wk,Image& im){
 if(!is_png(d,n))return false;
 PngInfo I{};I.w=0;
 uint32_t pos=8,comp_n=0;bool have_hdr=false,idat=false;
 for(int i=0;i<256;++i)I.palA[i]=255;
 while(pos+12<=n){
  const uint32_t len=be32(d+pos);const uint8_t* t=d+pos+4;const uint8_t* b=d+pos+8;
  if(len>n||pos+12+len>n)return false;
  if(t[0]=='I'&&t[1]=='H'&&t[2]=='D'&&t[3]=='R'){
   if(len<13)return false;
   I.w=int(be32(b));I.h=int(be32(b+4));I.depth=b[8];I.ctype=b[9];I.interlace=b[12];
   if(b[10]!=0||b[11]!=0||I.interlace>1)return false;
   have_hdr=true;
  }else if(t[0]=='P'&&t[1]=='L'&&t[2]=='T'&&t[3]=='E'){
   I.npal=int(len/3);if(I.npal>256)I.npal=256;
   for(int i=0;i<I.npal;++i){I.pal[i][0]=b[i*3];I.pal[i][1]=b[i*3+1];I.pal[i][2]=b[i*3+2];}
  }else if(t[0]=='t'&&t[1]=='R'&&t[2]=='N'&&t[3]=='S'){
   if(have_hdr&&I.ctype==3){for(uint32_t i=0;i<len&&i<256;++i)I.palA[i]=b[i];}
   else if(have_hdr&&I.ctype==0&&len>=2){I.has_key=true;I.key[0]=uint16_t(b[0]<<8|b[1]);}
   else if(have_hdr&&I.ctype==2&&len>=6){I.has_key=true;for(int i=0;i<3;++i)I.key[i]=uint16_t(b[i*2]<<8|b[i*2+1]);}
  }else if(t[0]=='I'&&t[1]=='D'&&t[2]=='A'&&t[3]=='T'){
   if(comp_n+len>wk.comp_cap)return false;
   for(uint32_t i=0;i<len;++i)wk.comp[comp_n+i]=b[i];
   comp_n+=len;idat=true;
  }else if(t[0]=='I'&&t[1]=='E'&&t[2]=='N'&&t[3]=='D')break;
  pos+=12+len;
 }
 if(!have_hdr||!idat)return false;
 int ch;
 switch(I.ctype){case 0:ch=1;break;case 2:ch=3;break;case 3:ch=1;break;case 4:ch=2;break;case 6:ch=4;break;default:return false;}
 if(I.depth!=1&&I.depth!=2&&I.depth!=4&&I.depth!=8&&I.depth!=16)return false;
 if(I.ctype==3&&I.depth==16)return false;
 if((I.ctype==2||I.ctype==4||I.ctype==6)&&I.depth<8)return false;
 if(I.w<1||I.h<1||I.w>max_side||I.h>max_side)return false;
 I.bits=ch*I.depth;
 const int bpp=I.bits>=8?I.bits/8:1;
 uint32_t outn=0;
 if(!inflate(wk.comp,comp_n,wk.raw,wk.raw_cap,outn))return false;
 Sink sk;
 if(!sk.begin(im,wk,I.w,I.h))return false;
 const uint32_t W=uint32_t(I.w);
 if(!I.interlace){
  const uint32_t rb=(W*uint32_t(I.bits)+7)/8;
  if(uint64_t(rb+1)*uint64_t(I.h)>outn)return false;
  const uint8_t* prev=nullptr;
  for(int y=0;y<I.h;++y){
   uint8_t* row=wk.raw+uint64_t(y)*(rb+1);
   if(!png_unfilter(row+1,prev,rb,bpp,row[0]))return false;
   prev=row+1;
   for(uint32_t x=0;x<W;++x)png_pixel(I,row+1,x,wk.row+x*4);
   sk.row(wk.row);
  }
  return true;
 }
 // Adam7
 if(uint64_t(W)*uint64_t(I.h)>wk.full_cap)return false;
 static const int sx[7]={0,4,0,2,0,1,0},sy[7]={0,0,4,0,2,0,1},dx[7]={8,8,4,4,2,2,1},dy[7]={8,8,8,4,4,2,2};
 uint32_t off=0;
 for(int p=0;p<7;++p){
  const uint32_t pw=(W+uint32_t(dx[p]-1-sx[p]))/uint32_t(dx[p]);
  const uint32_t ph=(uint32_t(I.h)+uint32_t(dy[p]-1-sy[p]))/uint32_t(dy[p]);
  if(!pw||!ph)continue;
  const uint32_t rb=(pw*uint32_t(I.bits)+7)/8;
  if(uint64_t(off)+uint64_t(rb+1)*ph>outn)return false;
  const uint8_t* prev=nullptr;
  for(uint32_t y=0;y<ph;++y){
   uint8_t* row=wk.raw+off+uint64_t(y)*(rb+1);
   if(!png_unfilter(row+1,prev,rb,bpp,row[0]))return false;
   prev=row+1;
   for(uint32_t x=0;x<pw;++x){
    uint8_t px[4];png_pixel(I,row+1,x,px);
    const uint32_t X=uint32_t(sx[p])+x*uint32_t(dx[p]),Y=uint32_t(sy[p])+y*uint32_t(dy[p]);
    wk.full[Y*W+X]=(uint32_t(px[0])<<24)|(uint32_t(px[1])<<16)|(uint32_t(px[2])<<8)|px[3];
   }
  }
  off+=(rb+1)*ph;
 }
 for(int y=0;y<I.h;++y){
  for(uint32_t x=0;x<W;++x){const uint32_t v=wk.full[uint32_t(y)*W+x];wk.row[x*4]=uint8_t(v>>24);wk.row[x*4+1]=uint8_t(v>>16);wk.row[x*4+2]=uint8_t(v>>8);wk.row[x*4+3]=uint8_t(v);}
  sk.row(wk.row);
 }
 return true;
}

// ---- JPEG ----------------------------------------------------------------------------------------------------
inline bool is_jpeg(const uint8_t* d,uint32_t n){return n>=4&&d[0]==0xff&&d[1]==0xd8&&d[2]==0xff;}

struct JHuff{uint8_t bits[17];uint8_t vals[256];int32_t maxcode[18];int32_t valptr[17];int32_t mincode[17];bool ok;};
struct JComp{int id,h,v,tq,td,ta;int bw,bh;uint32_t off;int pred;uint32_t cw,ch;};   // bw,bh: blocks, padded to whole MCUs
struct Jpeg{
 const uint8_t* d;uint32_t n,pos;
 uint32_t buf;int cnt;bool marker_hit;bool err;
 uint16_t qt[4][64];bool qok[4];
 JHuff dc[4],ac[4];
 JComp c[4];int nc;int W,H,hmax,vmax,mcux,mcuy;bool prog;int restart;int adobe;
 int eobrun;
 int comps_in_scan[4];int nscan,ss,se,ah,al;
};
static const uint8_t jzz[64+16]={0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63,
 63,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63};
inline void jbuild(JHuff& h){
 int code=0,k=0;
 for(int l=1;l<=16;++l){
  h.valptr[l]=k;h.mincode[l]=code;code+=h.bits[l];k+=h.bits[l];
  h.maxcode[l]=h.bits[l]?code-1:-1;code<<=1;
 }
 h.maxcode[17]=0x7fffffff;h.ok=true;
}
inline void jfill(Jpeg& j){
 while(j.cnt<=24){
  int b=0;
  if(!j.marker_hit){
   if(j.pos>=j.n){j.marker_hit=true;}
   else{
    b=j.d[j.pos];
    if(b==0xff){
     const int b2=j.pos+1<j.n?j.d[j.pos+1]:0xd9;
     if(b2==0){++j.pos;j.pos++;b=0xff;}
     else if(b2==0xff){++j.pos;continue;}   // fill bytes
     else{j.marker_hit=true;b=0;}
    }else ++j.pos;
   }
  }
  j.buf|=uint32_t(b)<<(24-j.cnt);j.cnt+=8;
 }
}
inline int jbit(Jpeg& j){if(j.cnt<1)jfill(j);const int v=int(j.buf>>31);j.buf<<=1;--j.cnt;return v;}
inline int jbits(Jpeg& j,int n){
 if(!n)return 0;
 if(j.cnt<n)jfill(j);
 const int v=int(j.buf>>(32-n));j.buf<<=n;j.cnt-=n;return v;
}
inline int jextend(int v,int t){return v<(1<<(t-1))?v-(1<<t)+1:v;}
inline int jdecode(Jpeg& j,const JHuff& h){
 int code=0;
 for(int l=1;l<=16;++l){
  code=(code<<1)|jbit(j);
  if(h.bits[l]&&code<=h.maxcode[l]&&code>=h.mincode[l])return h.vals[h.valptr[l]+code-h.mincode[l]];
 }
 j.err=true;return 0;
}
inline void jreset(Jpeg& j){
 j.buf=0;j.cnt=0;j.eobrun=0;
 for(int i=0;i<j.nc;++i)j.c[i].pred=0;
}
// decode one block into coef
inline void jblock(Jpeg& j,JComp& c,int16_t* b){
 if(!j.prog){
  const int t=jdecode(j,j.dc[c.td]);
  if(t>11){j.err=true;return;}
  c.pred+=t?jextend(jbits(j,t),t):0;b[0]=int16_t(c.pred);
  for(int k=1;k<64;){
   const int rs=jdecode(j,j.ac[c.ta]);if(j.err)return;
   const int r=rs>>4,s=rs&15;
   if(!s){if(r<15)break;k+=16;continue;}
   k+=r;if(k>63){j.err=true;return;}
   b[jzz[k]]=int16_t(jextend(jbits(j,s),s));++k;
  }
  return;
 }
 if(j.ss==0){
  if(j.ah==0){
   const int t=jdecode(j,j.dc[c.td]);if(t>11){j.err=true;return;}
   c.pred+=t?jextend(jbits(j,t),t):0;b[0]=int16_t(c.pred*(1<<j.al));
  }else if(jbit(j))b[0]=int16_t(b[0]|(1<<j.al));
  return;
 }
 if(j.ah==0){   // AC first
  if(j.eobrun>0){--j.eobrun;return;}
  for(int k=j.ss;k<=j.se;){
   const int rs=jdecode(j,j.ac[c.ta]);if(j.err)return;
   const int r=rs>>4,s=rs&15;
   if(!s){
    if(r<15){j.eobrun=(1<<r)-1;if(r)j.eobrun+=jbits(j,r);return;}
    k+=16;continue;
   }
   k+=r;if(k>63){j.err=true;return;}
   b[jzz[k]]=int16_t(jextend(jbits(j,s),s)*(1<<j.al));++k;
  }
  return;
 }
 // AC refine
 const int p1=1<<j.al,m1=-(1<<j.al);
 int k=j.ss;
 if(j.eobrun==0){
  for(;k<=j.se;++k){
   const int rs=jdecode(j,j.ac[c.ta]);if(j.err)return;
   int r=rs>>4;const int s0=rs&15;int s=0;
   if(!s0){
    if(r<15){j.eobrun=1<<r;if(r)j.eobrun+=jbits(j,r);break;}
   }else s=jbit(j)?p1:m1;
   do{
    int16_t* p=&b[jzz[k]];
    if(*p!=0){
     if(jbit(j)){if((*p&p1)==0)*p=int16_t(*p+(*p>=0?p1:m1));}
    }else{if(--r<0)break;}
    ++k;
   }while(k<=j.se);
   if(s&&k<64)b[jzz[k]]=int16_t(s);
  }
 }
 if(j.eobrun>0){
  for(;k<=j.se;++k){
   int16_t* p=&b[jzz[k]];
   if(*p!=0&&jbit(j)){if((*p&p1)==0)*p=int16_t(*p+(*p>=0?p1:m1));}
  }
  --j.eobrun;
 }
}
inline bool jrestart(Jpeg& j){
 // find the RSTn marker
 j.cnt=0;j.buf=0;
 uint32_t p=j.pos;
 while(p+1<j.n&&!(j.d[p]==0xff&&j.d[p+1]>=0xd0&&j.d[p+1]<=0xd7)){
  if(j.d[p]==0xff&&j.d[p+1]!=0&&j.d[p+1]!=0xff)return false;   // some other marker
  ++p;
 }
 if(p+1>=j.n)return false;
 j.pos=p+2;j.marker_hit=false;j.eobrun=0;
 for(int i=0;i<j.nc;++i)j.c[i].pred=0;
 return true;
}
inline bool jscan(Jpeg& j,Work& wk){
 jreset(j);j.marker_hit=false;
 const int nsc=j.nscan;
 int cc[4];for(int i=0;i<nsc;++i)cc[i]=j.comps_in_scan[i];
 int total,perrow;
 if(nsc==1){
  JComp& c=j.c[cc[0]];
  perrow=int((c.cw+7)/8);total=perrow*int((c.ch+7)/8);
 }else{perrow=j.mcux;total=j.mcux*j.mcuy;}
 int todo=j.restart;
 for(int m=0;m<total;++m){
  if(j.restart&&todo==0){if(!jrestart(j))return false;todo=j.restart;}
  if(nsc==1){
   JComp& c=j.c[cc[0]];
   const int bx=m%perrow,by=m/perrow;
   int16_t* b=wk.coef+c.off+(uint64_t(by)*uint64_t(c.bw)+uint64_t(bx))*64;
   jblock(j,c,b);
  }else{
   const int mx=m%perrow,my=m/perrow;
   for(int i=0;i<nsc;++i){
    JComp& c=j.c[cc[i]];
    for(int v=0;v<c.v;++v)for(int h=0;h<c.h;++h){
     const int bx=mx*c.h+h,by=my*c.v+v;
     int16_t* b=wk.coef+c.off+(uint64_t(by)*uint64_t(c.bw)+uint64_t(bx))*64;
     jblock(j,c,b);
    }
   }
  }
  if(j.err)return false;
  if(j.restart)--todo;
 }
 return true;
}
template<double X> constexpr int f2f_v=int(X*4096.0+0.5);
#define IMG_F2F(x) (f2f_v<x>)
inline void jidct(const int16_t* in,const uint16_t* q,uint8_t* out,int stride){
 int val[64];
 for(int i=0;i<8;++i){
  auto dq=[&](int k){int v=int(in[k*8+i])*int(q[k*8+i]);return v<-4096?-4096:(v>4096?4096:v);};
  const int s0=dq(0),s1=dq(1),s2=dq(2),s3=dq(3),s4=dq(4),s5=dq(5),s6=dq(6),s7=dq(7);
  int p1,p2,p3,p4,p5,t0,t1,t2,t3,x0,x1,x2,x3;
  p2=s2;p3=s6;p1=(p2+p3)*IMG_F2F(0.5411961);t2=p1+p3*IMG_F2F(-1.847759065);t3=p1+p2*IMG_F2F(0.765366865);
  p2=s0;p3=s4;t0=(p2+p3)*4096;t1=(p2-p3)*4096;
  x0=t0+t3;x3=t0-t3;x1=t1+t2;x2=t1-t2;
  t0=s7;t1=s5;t2=s3;t3=s1;
  p3=t0+t2;p4=t1+t3;p1=t0+t3;p2=t1+t2;p5=(p3+p4)*IMG_F2F(1.175875602);
  t0*=IMG_F2F(0.298631336);t1*=IMG_F2F(2.053119869);t2*=IMG_F2F(3.072711026);t3*=IMG_F2F(1.501321110);
  p1=p5+p1*IMG_F2F(-0.899976223);p2=p5+p2*IMG_F2F(-2.562915447);p3*=IMG_F2F(-1.961570560);p4*=IMG_F2F(-0.390180644);
  t3+=p1+p4;t2+=p2+p3;t1+=p2+p4;t0+=p1+p3;
  x0+=512;x1+=512;x2+=512;x3+=512;
  val[i]=(x0+t3)>>10;val[56+i]=(x0-t3)>>10;val[8+i]=(x1+t2)>>10;val[48+i]=(x1-t2)>>10;
  val[16+i]=(x2+t1)>>10;val[40+i]=(x2-t1)>>10;val[24+i]=(x3+t0)>>10;val[32+i]=(x3-t0)>>10;
 }
 for(int i=0;i<8;++i){
  const int* v=val+i*8;uint8_t* o=out+i*stride;
  int p1,p2,p3,p4,p5,t0,t1,t2,t3,x0,x1,x2,x3;
  p2=v[2];p3=v[6];p1=(p2+p3)*IMG_F2F(0.5411961);t2=p1+p3*IMG_F2F(-1.847759065);t3=p1+p2*IMG_F2F(0.765366865);
  p2=v[0];p3=v[4];t0=(p2+p3)*4096;t1=(p2-p3)*4096;
  x0=t0+t3;x3=t0-t3;x1=t1+t2;x2=t1-t2;
  t0=v[7];t1=v[5];t2=v[3];t3=v[1];
  p3=t0+t2;p4=t1+t3;p1=t0+t3;p2=t1+t2;p5=(p3+p4)*IMG_F2F(1.175875602);
  t0*=IMG_F2F(0.298631336);t1*=IMG_F2F(2.053119869);t2*=IMG_F2F(3.072711026);t3*=IMG_F2F(1.501321110);
  p1=p5+p1*IMG_F2F(-0.899976223);p2=p5+p2*IMG_F2F(-2.562915447);p3*=IMG_F2F(-1.961570560);p4*=IMG_F2F(-0.390180644);
  t3+=p1+p4;t2+=p2+p3;t1+=p2+p4;t0+=p1+p3;
  const int bias=65536+(128<<17);
  x0+=bias;x1+=bias;x2+=bias;x3+=bias;
  int r[8]={(x0+t3)>>17,(x1+t2)>>17,(x2+t1)>>17,(x3+t0)>>17,(x3-t0)>>17,(x2-t1)>>17,(x1-t2)>>17,(x0-t3)>>17};
  for(int k=0;k<8;++k){int y=r[k];o[k]=uint8_t(y<0?0:(y>255?255:y));}
 }
}
inline uint8_t jclamp(int v){return uint8_t(v<0?0:(v>255?255:v));}

inline bool jpeg_decode(const uint8_t* d,uint32_t n,Work& wk,Image& im){
 if(!is_jpeg(d,n))return false;
 static Jpeg J;   // large; keep off the stack
 Jpeg& j=J;
 j.d=d;j.n=n;j.pos=2;j.nc=0;j.W=j.H=0;j.prog=false;j.restart=0;j.adobe=-1;j.err=false;j.nscan=0;
 for(int i=0;i<4;++i){j.qok[i]=false;j.dc[i].ok=j.ac[i].ok=false;}
 bool have_frame=false,any_scan=false;
 uint32_t total_coef=0;
 while(j.pos+4<=n){
  if(d[j.pos]!=0xff){++j.pos;continue;}
  int m=d[j.pos+1];
  if(m==0xff){++j.pos;continue;}
  if(m==0||(m>=0xd0&&m<=0xd8)||m==1){j.pos+=2;continue;}
  if(m==0xd9)break;
  const uint32_t len=uint32_t(d[j.pos+2]<<8|d[j.pos+3]);
  if(len<2||j.pos+2+len>n)break;
  const uint8_t* b=d+j.pos+4;const uint32_t bl=len-2;
  const uint32_t next=j.pos+2+len;
  if(m==0xdb){
   uint32_t p=0;
   while(p<bl){
    const int pq=b[p]>>4,tq=b[p]&15;++p;
    if(tq>3)return false;
    for(int i=0;i<64;++i){
     if(pq){if(p+1>=bl)return false;j.qt[tq][jzz[i]]=uint16_t(b[p]<<8|b[p+1]);p+=2;}
     else{if(p>=bl)return false;j.qt[tq][jzz[i]]=b[p++];}
    }
    j.qok[tq]=true;
   }
  }else if(m==0xc4){
   uint32_t p=0;
   while(p+17<=bl){
    const int tc=b[p]>>4,th=b[p]&15;++p;
    if(th>3||tc>1)return false;
    JHuff& h=tc?j.ac[th]:j.dc[th];
    int cnt=0;h.bits[0]=0;
    for(int i=1;i<=16;++i){h.bits[i]=b[p+uint32_t(i)-1];cnt+=h.bits[i];}
    p+=16;
    if(cnt>256||p+uint32_t(cnt)>bl)return false;
    for(int i=0;i<cnt;++i)h.vals[i]=b[p+uint32_t(i)];
    p+=uint32_t(cnt);jbuild(h);
   }
  }else if(m==0xc0||m==0xc1||m==0xc2){
   if(have_frame||bl<6||b[0]!=8)return false;
   j.prog=(m==0xc2);
   j.H=b[1]<<8|b[2];j.W=b[3]<<8|b[4];j.nc=b[5];
   if(j.nc!=1&&j.nc!=3)return false;
   if(bl<6u+uint32_t(j.nc)*3)return false;
   if(j.W<1||j.H<1||j.W>max_side||j.H>max_side)return false;
   j.hmax=j.vmax=1;
   for(int i=0;i<j.nc;++i){
    JComp& c=j.c[i];c.id=b[6+i*3];c.h=b[7+i*3]>>4;c.v=b[7+i*3]&15;c.tq=b[8+i*3];
    if(c.h<1||c.h>4||c.v<1||c.v>4||c.tq>3)return false;
    if(c.h>j.hmax)j.hmax=c.h;if(c.v>j.vmax)j.vmax=c.v;
   }
   j.mcux=(j.W+j.hmax*8-1)/(j.hmax*8);j.mcuy=(j.H+j.vmax*8-1)/(j.vmax*8);
   for(int i=0;i<j.nc;++i){
    JComp& c=j.c[i];
    c.bw=j.mcux*c.h;c.bh=j.mcuy*c.v;
    c.cw=uint32_t((j.W*c.h+j.hmax-1)/j.hmax);c.ch=uint32_t((j.H*c.v+j.vmax-1)/j.vmax);
    c.off=total_coef;
    const uint64_t add=uint64_t(c.bw)*uint64_t(c.bh)*64;
    if(uint64_t(total_coef)+add>wk.coef_cap)return false;
    total_coef+=uint32_t(add);
   }
   for(uint32_t i=0;i<total_coef;++i)wk.coef[i]=0;
   have_frame=true;
  }else if(m==0xc3||(m>=0xc5&&m<=0xcf&&m!=0xc8&&m!=0xcc)){return false;}   // lossless, arithmetic, hierarchical
  else if(m==0xdd){if(bl>=2)j.restart=b[0]<<8|b[1];}
  else if(m==0xee){if(bl>=12&&b[0]=='A'&&b[1]=='d'&&b[2]=='o'&&b[3]=='b'&&b[4]=='e')j.adobe=b[11];}
  else if(m==0xda){
   if(!have_frame||bl<1)return false;
   j.nscan=b[0];
   if(j.nscan<1||j.nscan>4||bl<1u+uint32_t(j.nscan)*2+3)return false;
   for(int i=0;i<j.nscan;++i){
    const int id=b[1+i*2];int ci=-1;
    for(int k=0;k<j.nc;++k)if(j.c[k].id==id)ci=k;
    if(ci<0)return false;
    j.comps_in_scan[i]=ci;j.c[ci].td=b[2+i*2]>>4;j.c[ci].ta=b[2+i*2]&15;
    if(j.c[ci].td>3||j.c[ci].ta>3)return false;
   }
   const uint32_t q=1u+uint32_t(j.nscan)*2;
   j.ss=b[q];j.se=b[q+1];j.ah=b[q+2]>>4;j.al=b[q+2]&15;
   if(!j.prog){j.ss=0;j.se=63;j.ah=j.al=0;}
   if(j.se>63||j.ss>j.se||j.al>13)return false;
   if(j.prog&&j.ss==0&&j.se!=0)return false;
   if(j.prog&&j.ss>0&&j.nscan!=1)return false;
   j.pos=next;
   if(!jscan(j,wk)){if(!any_scan)return false;break;}   // keep what was decoded of a damaged progressive file
   any_scan=true;
   // continue after the entropy-coded data: jscan left pos at the last byte read
   continue;
  }
  j.pos=next;
 }
 if(!have_frame||!any_scan)return false;
 for(int i=0;i<j.nc;++i)if(!j.qok[j.c[i].tq])return false;
 // IDCT and color, one row of MCUs at a time
 Sink sk;
 if(!sk.begin(im,wk,j.W,j.H))return false;
 const uint32_t sw=uint32_t(j.mcux*j.hmax*8),sh=uint32_t(j.vmax*8);
 uint32_t need=0;
 uint32_t plane_off[4];
 for(int i=0;i<j.nc;++i){plane_off[i]=need;need+=uint32_t(j.c[i].bw)*8*uint32_t(j.c[i].v)*8;}
 if(need>wk.strip_cap)return false;
 (void)sw;
 for(int my=0;my<j.mcuy;++my){
  for(int i=0;i<j.nc;++i){
   JComp& c=j.c[i];const int stride=c.bw*8;
   for(int v=0;v<c.v;++v)for(int bx=0;bx<c.bw;++bx){
    const int16_t* b=wk.coef+c.off+(uint64_t(my*c.v+v)*uint64_t(c.bw)+uint64_t(bx))*64;
    jidct(b,j.qt[c.tq],wk.strip+plane_off[i]+uint32_t(v*8*stride+bx*8),stride);
   }
  }
  for(uint32_t yy=0;yy<sh;++yy){
   const int Y=my*int(sh)+int(yy);if(Y>=j.H)break;
   uint8_t* o=wk.row;
   for(int x=0;x<j.W;++x){
    int pl[3];
    for(int i=0;i<j.nc;++i){
     const JComp& c=j.c[i];
     const int px=x*c.h/j.hmax,py=int(yy)*c.v/j.vmax;
     pl[i]=wk.strip[plane_off[i]+uint32_t(py*c.bw*8+px)];
    }
    if(j.nc==1){o[0]=o[1]=o[2]=uint8_t(pl[0]);}
    else if(j.adobe==0){o[0]=uint8_t(pl[0]);o[1]=uint8_t(pl[1]);o[2]=uint8_t(pl[2]);}
    else{
     const int Yc=pl[0]<<16,cb=pl[1]-128,cr=pl[2]-128;
     o[0]=jclamp((Yc+91881*cr+32768)>>16);
     o[1]=jclamp((Yc-22554*cb-46802*cr+32768)>>16);
     o[2]=jclamp((Yc+116130*cb+32768)>>16);
    }
    o[3]=255;o+=4;
   }
   sk.row(wk.row);
  }
 }
 return true;
}

inline bool decode(const uint8_t* d,uint32_t n,Work& wk,Image& im){
 if(is_png(d,n))return png_decode(d,n,wk,im);
 if(is_jpeg(d,n))return jpeg_decode(d,n,wk,im);
 return false;
}

}   // namespace img
#pragma GCC diagnostic pop
