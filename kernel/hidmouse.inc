// Reads a USB mouse's HID report descriptor and finds where the buttons, X, Y and the scroll wheel sit in a report.
// (0.43.1) A mouse in "boot protocol" has no wheel, which is why the wheel stopped working once MOKI took USB over
// from the firmware. Pure code, tested on the host with several real-world descriptors (tests/hidmouse.cpp).
// Included inside namespace usbx.
struct MouseMap{
 bool ok=false;                 // X and Y were found
 unsigned id=0;                 // report ID (0 = the reports have none)
 unsigned bo=0,bn=0;            // buttons: first bit, how many
 unsigned xo=0,xs=0,yo=0,ys=0,wo=0,ws=0;bool xsg=true,ysg=true,wsg=true;   // bit offset and size of X, Y, wheel (ws==0: no wheel)
 unsigned bytes=0;              // size of one report in bytes (including the ID byte)
};
inline int hid_bits(const uint8_t* r,unsigned len,unsigned off,unsigned size,bool sg){
 if(!size||size>24)return 0;
 uint32_t v=0;
 for(unsigned i=0;i<size;++i){const unsigned b=off+i;if(b/8>=len)return 0;if(r[b/8]&(1u<<(b%8)))v|=1u<<i;}
 if(sg&&(v&(1u<<(size-1))))return int(v)-(1<<size);
 return int(v);
}
inline MouseMap hid_parse_mouse(const uint8_t* d,unsigned n){
 MouseMap m;
 unsigned page=0,rsize=0,rcount=0,rid=0,off=0;int lmin=0;
 unsigned usages[16],nus=0,umin=0,umax=0;bool have_range=false;
 bool chosen=false;
 for(unsigned i=0;i<n;){
  const uint8_t b=d[i];
  if(b==0xFE){if(i+1>=n)break;i+=3+d[i+1];continue;}                       // long item: skip
  const unsigned sz=(b&3)==3?4:(b&3),type=(b>>2)&3,tag=b>>4;
  if(i+1+sz>n)break;
  uint32_t v=0;for(unsigned k=0;k<sz;++k)v|=uint32_t(d[i+1+k])<<(8*k);
  int sv=int(v);if(sz==1)sv=int8_t(v);else if(sz==2)sv=int16_t(v);
  i+=1+sz;
  if(type==1){                                                              // global
   if(tag==0)page=v;else if(tag==1)lmin=sv;else if(tag==7)rsize=v;else if(tag==9)rcount=v;
   else if(tag==8){rid=v;off=8;}
  }else if(type==2){                                                        // local
   if(tag==0){if(nus<16)usages[nus++]=(sz==4)?(v&0xffff):v;if(sz==4&&(v>>16))page=v>>16;}
   else if(tag==1){umin=v;have_range=true;}else if(tag==2){umax=v;have_range=true;}
  }else if(type==0){                                                        // main
   if(tag==8){                                                             // input
    const bool constant=v&1;
    if(!constant){
     for(unsigned f=0;f<rcount&&f<64;++f){
      unsigned u=0xFFFFFFFF;
      if(have_range){if(umin+f<=umax)u=umin+f;}else if(f<nus)u=usages[f];else if(nus)u=usages[nus-1];
      const unsigned fo=off+f*rsize;
      if(chosen&&rid!=m.id)continue;
      if(page==9&&u==1&&!m.bn){m.bo=fo;m.bn=3;}
      else if(page==1&&u==0x30&&!m.xs){m.xo=fo;m.xs=rsize;m.xsg=lmin<0;m.id=rid;chosen=true;}
      else if(page==1&&u==0x31&&!m.ys){m.yo=fo;m.ys=rsize;m.ysg=lmin<0;}
      else if(page==1&&u==0x38&&!m.ws){m.wo=fo;m.ws=rsize;m.wsg=lmin<0;}
     }
    }
    if(!chosen||rid==m.id){const unsigned end=off+rcount*rsize;if(end>m.bytes*8)m.bytes=(end+7)/8;}
    off+=rcount*rsize;
   }
   if(tag==8||tag==9||tag==11||tag==10||tag==12){nus=0;have_range=false;umin=umax=0;}
  }
 }
 m.ok=m.xs&&m.ys;
 if(m.ok&&!m.bn){m.bo=rid?8:0;m.bn=3;}
 return m;
}
// Applies one report: returns false if it is not a mouse report (wrong ID).
inline bool hid_mouse_apply(const MouseMap& m,const uint8_t* r,unsigned len,unsigned& buttons,int& dx,int& dy,int& wheel){
 if(m.id&&(len<1||r[0]!=m.id))return false;
 buttons=unsigned(hid_bits(r,len,m.bo,m.bn,false));
 dx=hid_bits(r,len,m.xo,m.xs,m.xsg);dy=hid_bits(r,len,m.yo,m.ys,m.ysg);
 wheel=m.ws?hid_bits(r,len,m.wo,m.ws,m.wsg):0;
 return true;
}
