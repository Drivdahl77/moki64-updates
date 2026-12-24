// The MOKI 64 Browser's style sheet reader (0.66.72): "CSS lite". It reads the parts of CSS that change how plain pages look
// and ignores the rest on purpose: no hover, no pseudo-elements, no media queries, no floats, no positioning.
//
//  Selectors:   tag  .class  #id  *  and combinations like  div.note  ul li  ul > li  h1, h2 {...}
//  Properties:  color  background / background-color  font-weight  font-style  font-size  font-family (monospace or not)
//               text-decoration  text-align  display (none, block, inline)  visibility:hidden (as display:none)
//  A rule with anything else in its selector (:hover, [attr], ::before, +, ~) is dropped. @media and @font-face blocks are skipped.
//
// No drawing and no I/O here: tests/css.cpp checks it on the host.
#pragma once
#include <stdint.h>
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"   // short guarded statements share lines

namespace css{

inline char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline bool space(char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\f';}
inline uint32_t hash(const char* s,uint32_t n,bool fold){
 uint32_t h=2166136261u;
 for(uint32_t i=0;i<n;++i){h^=uint8_t(fold?lower(s[i]):s[i]);h*=16777619u;}
 return h?h:1u;
}
inline bool is(const char* s,uint32_t n,const char* lit){uint32_t i=0;while(i<n&&lit[i]&&lower(s[i])==lit[i])++i;return i==n&&!lit[i];}
inline bool starts(const char* s,uint32_t n,const char* lit){uint32_t i=0;while(lit[i]&&i<n&&lower(s[i])==lit[i])++i;return !lit[i];}

// ---- colors ---------------------------------------------------------------------------------------------------
inline int hexv(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
// A number such as 12, 0.5 or 50%: value times 1000, and whether it had a percent sign. Moves p past it.
inline bool number(const char*& p,const char* e,int32_t& v1000,bool& pct){
 const char* q=p;bool neg=false;if(q<e&&(*q=='-'||*q=='+')){neg=*q=='-';++q;}
 int64_t whole=0;uint32_t digits=0;
 while(q<e&&*q>='0'&&*q<='9'){if(whole<1000000)whole=whole*10+(*q-'0');++q;++digits;}
 int32_t frac=0;
 if(q<e&&*q=='.'){++q;int32_t scale=100;while(q<e&&*q>='0'&&*q<='9'){frac+=(*q-'0')*scale;scale/=10;++q;}++digits;}
 if(!digits)return false;
 pct=false;if(q<e&&*q=='%'){pct=true;++q;}
 v1000=int32_t((whole*1000+frac)*(neg?-1:1));p=q;return true;
}
struct Named{const char* name;uint32_t rgb;};
inline bool named(const char* s,uint32_t n,uint32_t& rgb){
 static const Named table[]={
  {"black",0x000000},{"white",0xffffff},{"red",0xff0000},{"green",0x008000},{"blue",0x0000ff},{"yellow",0xffff00},
  {"gray",0x808080},{"grey",0x808080},{"silver",0xc0c0c0},{"maroon",0x800000},{"olive",0x808000},{"lime",0x00ff00},
  {"aqua",0x00ffff},{"cyan",0x00ffff},{"teal",0x008080},{"navy",0x000080},{"fuchsia",0xff00ff},{"magenta",0xff00ff},
  {"purple",0x800080},{"orange",0xffa500},{"brown",0xa52a2a},{"pink",0xffc0cb},{"gold",0xffd700},
  {"lightgray",0xd3d3d3},{"lightgrey",0xd3d3d3},{"darkgray",0xa9a9a9},{"darkgrey",0xa9a9a9},{"dimgray",0x696969},{"dimgrey",0x696969},
  {"lightblue",0xadd8e6},{"darkblue",0x00008b},{"darkgreen",0x006400},{"darkred",0x8b0000},{"crimson",0xdc143c},
  {"coral",0xff7f50},{"tomato",0xff6347},{"salmon",0xfa8072},{"khaki",0xf0e68c},{"indigo",0x4b0082},{"violet",0xee82ee},
  {"beige",0xf5f5dc},{"ivory",0xfffff0},{"whitesmoke",0xf5f5f5},{"lightyellow",0xffffe0},{"steelblue",0x4682b4},
  {"skyblue",0x87ceeb},{"slategray",0x708090},{"slategrey",0x708090},{"firebrick",0xb22222},{"royalblue",0x4169e1},
  {"dodgerblue",0x1e90ff},{"midnightblue",0x191970},{"forestgreen",0x228b22},{"seagreen",0x2e8b57},{"limegreen",0x32cd32},
  {"orangered",0xff4500},{"chocolate",0xd2691e},{"tan",0xd2b48c},{"wheat",0xf5deb3},{"lavender",0xe6e6fa},
  {"aliceblue",0xf0f8ff},{"gainsboro",0xdcdcdc},{"mintcream",0xf5fffa},{"lightgreen",0x90ee90},{"darkorange",0xff8c00},
  {"darkslategray",0x2f4f4f},{"darkslategrey",0x2f4f4f},{"cornflowerblue",0x6495ed},{"turquoise",0x40e0d0},{"orchid",0xda70d6},
  {"plum",0xdda0dd},{"snow",0xfffafa},{"linen",0xfaf0e6},{"azure",0xf0ffff},{"honeydew",0xf0fff0},{"lightpink",0xffb6c1},
  {"hotpink",0xff69b4},{"deeppink",0xff1493},{"sienna",0xa0522d},{"peru",0xcd853f},{"goldenrod",0xdaa520},{"darkgoldenrod",0xb8860b},
  {"olivedrab",0x6b8e23},{"darkolivegreen",0x556b2f},{"lightseagreen",0x20b2aa},{"mediumblue",0x0000cd},{"darkviolet",0x9400d3},
  {"blueviolet",0x8a2be2},{"rebeccapurple",0x663399},{"lightcoral",0xf08080},{"lightsalmon",0xffa07a},{"lightskyblue",0x87cefa},
  {"palegreen",0x98fb98},{"paleturquoise",0xafeeee},{"lightsteelblue",0xb0c4de},{"cadetblue",0x5f9ea0},{"darkcyan",0x008b8b},
  {"darkmagenta",0x8b008b},{"darkkhaki",0xbdb76b},{"navajowhite",0xffdead},{"bisque",0xffe4c4},{"mistyrose",0xffe4e1}};
 for(const Named& t:table)if(is(s,n,t.name)){rgb=t.rgb;return true;}
 return false;
}
// A color value. transparent is set for "transparent" and for an alpha of about 0.
inline bool color(const char* s,uint32_t n,uint32_t& rgb,bool& transparent){
 transparent=false;
 while(n&&space(*s)){++s;--n;}
 while(n&&space(s[n-1]))--n;
 if(!n)return false;
 if(s[0]=='#'){
  uint32_t v=0,k=0;
  for(uint32_t i=1;i<n;++i){const int h=hexv(s[i]);if(h<0)return false;v=v*16+uint32_t(h);++k;}
  if(k==3){rgb=(((v>>8)&15)*17)<<16|(((v>>4)&15)*17)<<8|((v&15)*17);return true;}
  if(k==4){rgb=(((v>>12)&15)*17)<<16|(((v>>8)&15)*17)<<8|(((v>>4)&15)*17);if((v&15)*17<13)transparent=true;return true;}
  if(k==6){rgb=v;return true;}
  if(k==8){rgb=v>>8;if((v&255)<13)transparent=true;return true;}
  return false;
 }
 if(is(s,n,"transparent")){rgb=0xffffff;transparent=true;return true;}
 if(starts(s,n,"rgb")){
  const char* p=s+3;const char* e=s+n;
  if(p<e&&lower(*p)=='a')++p;
  if(p>=e||*p!='(')return false;
  ++p;
  int32_t v[4]={0,0,0,1000};bool pc[4]={false,false,false,false};uint32_t got=0;
  while(p<e&&got<4){
   while(p<e&&(space(*p)||*p==','||*p=='/'))++p;
   if(p>=e||*p==')')break;
   if(!number(p,e,v[got],pc[got]))return false;
   ++got;
  }
  if(got<3)return false;
  uint32_t c[3];
  for(int k=0;k<3;++k){int32_t x=pc[k]?v[k]*255/100:v[k];x=(x+500)/1000;if(x<0)x=0;if(x>255)x=255;c[k]=uint32_t(x);}
  rgb=c[0]<<16|c[1]<<8|c[2];
  if(got==4){const int32_t a=pc[3]?v[3]/100:v[3];if(a<50)transparent=true;}
  return true;
 }
 return named(s,n,rgb);
}

// ---- what a rule or a style="" says ------------------------------------------------------------------------------
// The box around a block: margins, padding, width, borders (pixels). Each value has its own "set" bit.
struct BoxP{
 enum : uint32_t{ML=1,MR=2,MT=4,MB=8,PL=16,PR=32,PT=64,PB=128,W=256,MAXW=512,BT=1024,BB=2048,BL=4096,BCOLOR=8192,AUTO_L=16384,AUTO_R=32768,BR=65536,H=131072,MINH=262144,FLOAT=524288};
 uint32_t set=0;
 int16_t ml=0,mr=0,mt=0,mb=0,pl=0,pr=0,pt=0,pb=0;
 uint16_t w=0,maxw=0,h=0,minh=0;bool w_pct=false,maxw_pct=false;uint8_t flt=0;   // flt: 1 float left, 2 float right, 0 none
 uint8_t bt=0,bb=0,bl=0,br=0;uint32_t bcolor=0;
 void merge(const BoxP& o){
  const uint32_t m=o.set;
  if(m&ML){ml=o.ml;set&=~uint32_t(AUTO_L);}
  if(m&MR){mr=o.mr;set&=~uint32_t(AUTO_R);}
  if(m&MT)mt=o.mt;if(m&MB)mb=o.mb;if(m&PL)pl=o.pl;if(m&PR)pr=o.pr;if(m&PT)pt=o.pt;if(m&PB)pb=o.pb;
  if(m&H)h=o.h;if(m&MINH)minh=o.minh;if(m&FLOAT)flt=o.flt;
  if(m&W){w=o.w;w_pct=o.w_pct;}if(m&MAXW){maxw=o.maxw;maxw_pct=o.maxw_pct;}
  if(m&BT)bt=o.bt;if(m&BB)bb=o.bb;if(m&BL)bl=o.bl;if(m&BR)br=o.br;if(m&BCOLOR)bcolor=o.bcolor;
  set|=m;
 }
};
struct Props{
 enum : uint32_t{FG=1,BG=2,BOLD=4,ITALIC=8,UNDER=16,SIZE=32,DISPLAY=64,ALIGN=128,MONO=256,LISTNONE=512,TRANSFORM=1024};
 BoxP box;
 int8_t list_none=0,transform=0;          // list-style: none ; text-transform: 1 upper, 2 lower, 3 capitalize, 0 none
 uint32_t mask=0,fg=0,bg=0;
 bool bg_none=false;                    // background: transparent / none
 int32_t size_pt10=0,size_mul=0;        // font-size: points times 10, or a multiple (times 1000) of the surrounding size
 int8_t bold=0,italic=0,under=0,mono=0; // 1 yes, 0 no
 int8_t display=0;                      // 1 none, 2 block, 3 inline
 int8_t align=0;                        // 0 left, 1 center, 2 right
 // The values of `o` replace this one's.
 void merge(const Props& o){
  if(o.mask&FG)fg=o.fg;
  if(o.mask&BG){bg=o.bg;bg_none=o.bg_none;}
  if(o.mask&BOLD)bold=o.bold;if(o.mask&ITALIC)italic=o.italic;if(o.mask&UNDER)under=o.under;if(o.mask&MONO)mono=o.mono;
  if(o.mask&SIZE){size_pt10=o.size_pt10;size_mul=o.size_mul;}
  if(o.mask&DISPLAY)display=o.display;if(o.mask&ALIGN)align=o.align;
  if(o.mask&LISTNONE)list_none=o.list_none;if(o.mask&TRANSFORM)transform=o.transform;
  box.merge(o.box);
  mask|=o.mask;
 }
};
inline bool word_is(const char* s,uint32_t n,const char* lit){return is(s,n,lit);}
// font-size: 14px 10pt 1.2em 120% large ...
inline bool font_size(const char* s,uint32_t n,Props& p){
 while(n&&space(*s)){++s;--n;}
 while(n&&space(s[n-1]))--n;
 if(!n)return false;
 struct K{const char* name;int32_t pt10;int32_t mul;};
 static const K kw[]={{"xx-small",60,0},{"x-small",75,0},{"small",100,0},{"medium",120,0},{"large",140,0},{"x-large",180,0},
  {"xx-large",240,0},{"xxx-large",360,0},{"larger",0,1200},{"smaller",0,833}};
 for(const K& k:kw)if(is(s,n,k.name)){p.size_pt10=k.pt10;p.size_mul=k.mul;p.mask|=Props::SIZE;return true;}
 const char* q=s;const char* e=s+n;int32_t v;bool pc;
 if(!number(q,e,v,pc))return false;
 const uint32_t ul=uint32_t(e-q);
 if(pc){p.size_pt10=0;p.size_mul=v/100;}
 else if(is(q,ul,"px")){p.size_pt10=v*3/4/100;p.size_mul=0;}                        // 1 px = 0.75 pt
 else if(is(q,ul,"pt")){p.size_pt10=v/100;p.size_mul=0;}
 else if(is(q,ul,"em")){p.size_pt10=0;p.size_mul=v;}
 else if(is(q,ul,"rem")){p.size_pt10=v*12/100;p.size_mul=0;}
 else return false;
 if(p.size_pt10<=0&&p.size_mul<=0)return false;
 p.mask|=Props::SIZE;return true;
}
// A length: 12px 1.5em 50% 0 auto. kind 0 none/bad, 1 pixels, 2 percent, 3 auto.
inline int length(const char* s,uint32_t n,int32_t& v,int& kind){
 while(n&&space(*s)){++s;--n;}
 while(n&&space(s[n-1]))--n;
 kind=0;v=0;
 if(!n)return 0;
 if(is(s,n,"auto")){kind=3;return 3;}
 const char* q=s;const char* e=s+n;int32_t x;bool pc;
 if(!number(q,e,x,pc))return 0;
 const uint32_t ul=uint32_t(e-q);
 if(pc){kind=2;v=x/1000;return 2;}
 if(!ul){if(x==0){kind=1;v=0;return 1;}return 0;}
 if(is(q,ul,"px")){v=(x+500)/1000;kind=1;}
 else if(is(q,ul,"pt")){v=(x*4/3+500)/1000;kind=1;}
 else if(is(q,ul,"in")){v=int32_t((int64_t(x)*96+500)/1000);kind=1;}
 else if(is(q,ul,"cm")){v=int32_t((int64_t(x)*37795/1000+500)/1000);kind=1;}
 else if(is(q,ul,"mm")){v=int32_t((int64_t(x)*3780/1000+500)/1000);kind=1;}
 else if(is(q,ul,"em")||is(q,ul,"rem")){v=(x*16+500)/1000;kind=1;}
 else return 0;
 return kind;
}
inline int16_t clamp_px(int32_t v){return int16_t(v<-2000?-2000:v>2000?2000:v);}
// Up to four values split at spaces (not inside parentheses): top right bottom left.
inline uint32_t split_values(const char* s,uint32_t n,const char** a,uint32_t* l,uint32_t max){
 uint32_t k=0;const char* e=s+n;
 while(s<e&&k<max){
  while(s<e&&space(*s))++s;
  if(s>=e)break;
  const char* w=s;int pr=0;while(s<e&&(pr||!space(*s))){if(*s=='(')++pr;else if(*s==')'&&pr)--pr;++s;}
  a[k]=w;l[k]=uint32_t(s-w);++k;
 }
 return k;
}
// margin / padding shorthand and single sides. margin: true for margins (auto allowed).
inline void box_sides(const char* val,uint32_t vl,Props& out,bool margin,int only){   // only: -1 all four, 0 top 1 right 2 bottom 3 left
 const char* a[4];uint32_t l[4];uint32_t k=split_values(val,vl,a,l,only>=0?1:4);
 if(!k)return;
 int32_t v[4];int kd[4];
 for(uint32_t i=0;i<k;++i){length(a[i],l[i],v[i],kd[i]);if(!kd[i])return;if(kd[i]==3&&!margin)return;}
 int idx[4];   // top right bottom left -> which value
 if(only>=0){idx[0]=idx[1]=idx[2]=idx[3]=0;}
 else if(k==1){idx[0]=idx[1]=idx[2]=idx[3]=0;}
 else if(k==2){idx[0]=idx[2]=0;idx[1]=idx[3]=1;}
 else if(k==3){idx[0]=0;idx[1]=idx[3]=1;idx[2]=2;}
 else{idx[0]=0;idx[1]=1;idx[2]=2;idx[3]=3;}
 BoxP& b=out.box;
 for(int side=0;side<4;++side){
  if(only>=0&&side!=only)continue;
  const int i=idx[side];
  int32_t px=kd[i]==2?v[i]*8:v[i];       // a percentage of a typical 800 px page
  if(kd[i]==3){px=0;}
  const int16_t c=clamp_px(px);
  if(margin){
   if(side==0){b.mt=c;b.set|=BoxP::MT;}
   else if(side==2){b.mb=c;b.set|=BoxP::MB;}
   else if(side==3){b.ml=c;b.set|=BoxP::ML;b.set&=~uint32_t(BoxP::AUTO_L);if(kd[i]==3)b.set|=BoxP::AUTO_L;}
   else{b.mr=c;b.set|=BoxP::MR;b.set&=~uint32_t(BoxP::AUTO_R);if(kd[i]==3)b.set|=BoxP::AUTO_R;}
  }else{
   if(side==0){b.pt=c;b.set|=BoxP::PT;}else if(side==2){b.pb=c;b.set|=BoxP::PB;}else if(side==3){b.pl=c;b.set|=BoxP::PL;}else{b.pr=c;b.set|=BoxP::PR;}
  }
 }
}
// border shorthands: "1px solid #ccc". side: -1 all, 0 top, 1 right, 2 bottom, 3 left.
inline void border_side(const char* val,uint32_t vl,Props& out,int side){
 const char* a[6];uint32_t l[6];uint32_t k=split_values(val,vl,a,l,6);
 int32_t w=-1;bool none=false;uint32_t c=0;bool has_c=false,tr=false;
 for(uint32_t i=0;i<k;++i){
  int32_t v;int kd;
  if(is(a[i],l[i],"none")||is(a[i],l[i],"hidden")){none=true;continue;}
  if(is(a[i],l[i],"thin")){w=1;continue;}if(is(a[i],l[i],"medium")){w=3;continue;}if(is(a[i],l[i],"thick")){w=5;continue;}
  if(is(a[i],l[i],"solid")||is(a[i],l[i],"dotted")||is(a[i],l[i],"dashed")||is(a[i],l[i],"double")||is(a[i],l[i],"groove")||is(a[i],l[i],"ridge")||is(a[i],l[i],"inset")||is(a[i],l[i],"outset"))continue;
  if(length(a[i],l[i],v,kd)==1){w=v;continue;}
  if(color(a[i],l[i],c,tr)){has_c=true;}
 }
 BoxP& b=out.box;
 if(none)w=0;else if(w<0)w=has_c?1:1;
 if(w>8)w=8;
 if(tr&&has_c)w=0;
 if(side<0||side==0){b.bt=uint8_t(w);b.set|=BoxP::BT;}
 if(side<0||side==2){b.bb=uint8_t(w);b.set|=BoxP::BB;}
 if(side<0||side==1){b.br=uint8_t(w);b.set|=BoxP::BR;}
 if(side<0||side==3){b.bl=uint8_t(w);b.set|=BoxP::BL;}
 if(has_c&&!tr){b.bcolor=c;b.set|=BoxP::BCOLOR;}
}
// The declarations between { and } (or in a style="" attribute). Declarations marked !important go to `imp`.
inline void declarations(const char* s,uint32_t n,Props& p,Props& imp){
 const char* e=s+n;
 while(s<e){
  while(s<e&&(space(*s)||*s==';'))++s;
  const char* name=s;while(s<e&&*s!=':'&&*s!=';')++s;
  if(s>=e||*s!=':'){continue;}
  uint32_t nl=uint32_t(s-name);while(nl&&space(name[nl-1]))--nl;
  ++s;
  const char* val=s;int paren=0;char quote=0;
  while(s<e){
   if(quote){if(*s==quote)quote=0;}
   else if(*s=='"'||*s=='\'')quote=*s;
   else if(*s=='(')++paren;else if(*s==')'){if(paren)--paren;}
   else if(*s==';'&&!paren)break;
   ++s;
  }
  uint32_t vl=uint32_t(s-val);
  while(vl&&space(val[vl-1]))--vl;
  while(vl&&space(*val)){++val;--vl;}
  bool important=false;
  { // "!important"
   uint32_t k=vl;while(k&&space(val[k-1]))--k;
   if(k>=10&&is(val+k-10,10,"!important")){important=true;vl=k-10;while(vl&&space(val[vl-1]))--vl;}
   else if(k>=11){for(uint32_t i=0;i+10<=k;++i)if(val[i]=='!'&&is(val+i+1,k-i-1,"important")){important=true;vl=i;while(vl&&space(val[vl-1]))--vl;break;}}
  }
  Props& out=important?imp:p;
  if(!vl)continue;
  if(is(name,nl,"color")){uint32_t c;bool t;if(color(val,vl,c,t)&&!t){out.fg=c;out.mask|=Props::FG;}}
  else if(is(name,nl,"background-color")||is(name,nl,"background")){
   uint32_t c;bool t;bool found=false;
   if(color(val,vl,c,t)){found=true;}
   else{   // a background shorthand: the first part that is a color ("#fff url(x) no-repeat", "linear-gradient(...)" has none)
    const char* q=val;const char* ve=val+vl;
    while(q<ve){
     while(q<ve&&space(*q))++q;
     const char* w=q;int pr=0;while(q<ve&&(pr||!space(*q))){if(*q=='(')++pr;else if(*q==')'&&pr)--pr;++q;}
     if(q>w&&!starts(w,uint32_t(q-w),"url(")&&!starts(w,uint32_t(q-w),"linear-")&&!starts(w,uint32_t(q-w),"radial-")&&color(w,uint32_t(q-w),c,t)){found=true;break;}
    }
   }
   if(found){out.bg=c;out.bg_none=t;out.mask|=Props::BG;}
   else if(is(val,vl,"none")){out.bg_none=true;out.mask|=Props::BG;}
  }
  else if(is(name,nl,"font-weight")){
   if(is(val,vl,"bold")||is(val,vl,"bolder")){out.bold=1;out.mask|=Props::BOLD;}
   else if(is(val,vl,"normal")||is(val,vl,"lighter")){out.bold=0;out.mask|=Props::BOLD;}
   else{const char* q=val;int32_t v;bool pc;if(number(q,val+vl,v,pc)){out.bold=v>=600000?1:0;out.mask|=Props::BOLD;}}
  }
  else if(is(name,nl,"font-style")){
   if(is(val,vl,"italic")||is(val,vl,"oblique")){out.italic=1;out.mask|=Props::ITALIC;}
   else if(is(val,vl,"normal")){out.italic=0;out.mask|=Props::ITALIC;}
  }
  else if(is(name,nl,"text-decoration")||is(name,nl,"text-decoration-line")){
   if(starts(val,vl,"none")){out.under=0;out.mask|=Props::UNDER;}
   else{for(uint32_t i=0;i+9<=vl;++i)if(is(val+i,9,"underline")){out.under=1;out.mask|=Props::UNDER;break;}}
  }
  else if(is(name,nl,"font-size")){font_size(val,vl,out);}
  else if(is(name,nl,"font-family")){
   bool m=false;
   for(uint32_t i=0;i<vl;++i){if(starts(val+i,vl-i,"monospace")||starts(val+i,vl-i,"courier")||starts(val+i,vl-i,"consolas")||starts(val+i,vl-i,"menlo")){m=true;break;}}
   out.mono=m?1:0;out.mask|=Props::MONO;
  }
  else if(is(name,nl,"text-align")){
   if(is(val,vl,"center")){out.align=1;out.mask|=Props::ALIGN;}
   else if(is(val,vl,"right")||is(val,vl,"end")){out.align=2;out.mask|=Props::ALIGN;}
   else if(is(val,vl,"left")||is(val,vl,"start")||is(val,vl,"justify")){out.align=0;out.mask|=Props::ALIGN;}
  }
  else if(is(name,nl,"display")){
   if(is(val,vl,"none")){out.display=1;out.mask|=Props::DISPLAY;}
   else if(is(val,vl,"inline")||is(val,vl,"inline-block")||is(val,vl,"inline-flex")||is(val,vl,"contents")){out.display=3;out.mask|=Props::DISPLAY;}
   else if(is(val,vl,"block")||is(val,vl,"flex")||is(val,vl,"grid")||is(val,vl,"list-item")){out.display=2;out.mask|=Props::DISPLAY;}
  }
  else if(is(name,nl,"margin")){box_sides(val,vl,out,true,-1);}
  else if(is(name,nl,"margin-top")){box_sides(val,vl,out,true,0);}
  else if(is(name,nl,"margin-right")){box_sides(val,vl,out,true,1);}
  else if(is(name,nl,"margin-bottom")){box_sides(val,vl,out,true,2);}
  else if(is(name,nl,"margin-left")){box_sides(val,vl,out,true,3);}
  else if(is(name,nl,"padding")){box_sides(val,vl,out,false,-1);}
  else if(is(name,nl,"padding-top")){box_sides(val,vl,out,false,0);}
  else if(is(name,nl,"padding-right")){box_sides(val,vl,out,false,1);}
  else if(is(name,nl,"padding-bottom")){box_sides(val,vl,out,false,2);}
  else if(is(name,nl,"padding-left")){box_sides(val,vl,out,false,3);}
  else if(is(name,nl,"width")||is(name,nl,"max-width")){
   int32_t v;int kd;length(val,vl,v,kd);
   if(kd==1||kd==2){
    const bool mx=is(name,nl,"max-width");
    if(v<0)v=0;if(v>60000)v=60000;
    if(mx){out.box.maxw=uint16_t(v);out.box.maxw_pct=kd==2;out.box.set|=BoxP::MAXW;}
    else{out.box.w=uint16_t(v);out.box.w_pct=kd==2;out.box.set|=BoxP::W;}
   }
  }
  else if(is(name,nl,"height")||is(name,nl,"min-height")){
   int32_t v;int kd;length(val,vl,v,kd);
   if(kd==1){
    if(v<0)v=0;if(v>6000)v=6000;
    if(is(name,nl,"min-height")){out.box.minh=uint16_t(v);out.box.set|=BoxP::MINH;}
    else{out.box.h=uint16_t(v);out.box.set|=BoxP::H;}
   }
  }
  else if(is(name,nl,"float")){
   out.box.flt=is(val,vl,"left")?1:is(val,vl,"right")?2:0;out.box.set|=BoxP::FLOAT;
  }
  else if(is(name,nl,"border")){border_side(val,vl,out,-1);}
  else if(is(name,nl,"border-top")){border_side(val,vl,out,0);}
  else if(is(name,nl,"border-bottom")){border_side(val,vl,out,2);}
  else if(is(name,nl,"border-left")){border_side(val,vl,out,3);}
  else if(is(name,nl,"list-style")||is(name,nl,"list-style-type")){
   if(starts(val,vl,"none")){out.list_none=1;out.mask|=Props::LISTNONE;}
  }
  else if(is(name,nl,"text-transform")){
   if(is(val,vl,"uppercase")){out.transform=1;out.mask|=Props::TRANSFORM;}
   else if(is(val,vl,"lowercase")){out.transform=2;out.mask|=Props::TRANSFORM;}
   else if(is(val,vl,"capitalize")){out.transform=3;out.mask|=Props::TRANSFORM;}
   else if(is(val,vl,"none")){out.transform=0;out.mask|=Props::TRANSFORM;}
  }
  else if(is(name,nl,"visibility")){
   if(is(val,vl,"hidden")||is(val,vl,"collapse")){out.display=1;out.mask|=Props::DISPLAY;}
  }
 }
}

// ---- selectors and rules -----------------------------------------------------------------------------------------
struct Node{uint32_t tag=0,id=0;uint32_t cls[6]={};uint8_t ncls=0;};   // an element, as selectors see it
struct Simple{uint32_t tag=0,id=0;uint32_t cls[3]={};uint8_t ncls=0;uint8_t child=0;};   // child: 1 if joined to the part before with ">"
struct Rule{Simple part[4];uint8_t nparts=0;uint16_t spec=0,order=0;Props p;};

inline bool part_matches(const Simple& s,const Node& n){
 if(s.tag&&s.tag!=n.tag)return false;
 if(s.id&&s.id!=n.id)return false;
 for(uint8_t i=0;i<s.ncls;++i){bool f=false;for(uint8_t k=0;k<n.ncls;++k)if(n.cls[k]==s.cls[i]){f=true;break;}if(!f)return false;}
 return true;
}
// stack[top] is the element itself, stack[0] the outermost.
inline bool matches(const Rule& r,const Node* stack,int top){
 int i=int(r.nparts)-1;
 if(i<0||!part_matches(r.part[i],stack[top]))return false;
 int pos=top;
 while(i>0){
  const uint8_t child=r.part[i].child;
  --i;
  if(child){if(pos==0||!part_matches(r.part[i],stack[pos-1]))return false;--pos;}
  else{int q=pos-1;while(q>=0&&!part_matches(r.part[i],stack[q]))--q;if(q<0)return false;pos=q;}
 }
 return true;
}

struct Sheet{
 static constexpr uint32_t max_rules=3000;
 Rule rules[max_rules];uint32_t n=0;uint16_t next_order=0;
 void clear(){n=0;next_order=0;}

 // One selector (no commas). False if it uses something this reader ignores.
 static bool compile(const char* s,uint32_t len,Rule& r){
  r.nparts=0;
  uint32_t i=0;bool pending_child=false;bool any=false;
  uint32_t ids=0,classes=0,tags=0;
  while(i<len){
   while(i<len&&space(s[i]))++i;
   if(i>=len)break;
   if(s[i]=='>'){if(!any)return false;pending_child=true;++i;continue;}
   if(s[i]=='+'||s[i]=='~'||s[i]==',')return false;
   // one compound selector: tag? (.class | #id)*
   if(r.nparts>=4)return false;
   Simple sp;sp.child=pending_child?1:0;pending_child=false;
   bool got=false;
   while(i<len&&!space(s[i])&&s[i]!='>'){
    const char c=s[i];
    if(c=='*'){++i;got=true;continue;}
    if(c=='.'||c=='#'){
     ++i;const uint32_t a=i;
     while(i<len&&(s[i]=='-'||s[i]=='_'||(s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||uint8_t(s[i])>=0x80||s[i]=='\\'))++i;
     if(i==a)return false;
     const uint32_t h=hash(s+a,i-a,false);
     if(c=='#'){if(sp.id)return false;sp.id=h;++ids;}
     else{if(sp.ncls>=3)return false;sp.cls[sp.ncls++]=h;++classes;}
     got=true;continue;
    }
    if((c>='a'&&c<='z')||(c>='A'&&c<='Z')){
     const uint32_t a=i;
     while(i<len&&(s[i]=='-'||s[i]=='_'||(s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')))++i;
     if(sp.tag||got)return false;
     sp.tag=hash(s+a,i-a,true);++tags;got=true;continue;
    }
    if(c==':'){   // a few harmless ones are accepted; hover, before, after and the rest drop the rule
     const uint32_t a=i+1;uint32_t j=a;while(j<len&&((s[j]>='a'&&s[j]<='z')||(s[j]>='A'&&s[j]<='Z')||s[j]=='-'))++j;
     if(is(s+a,j-a,"link")||is(s+a,j-a,"visited")||is(s+a,j-a,"root")){i=j;got=true;if(is(s+a,j-a,"root")){sp.tag=hash("html",4,true);}continue;}
     return false;
    }
    return false;   // [attr] and anything else
   }
   if(!got)return false;
   r.part[r.nparts++]=sp;any=true;
  }
  if(!r.nparts||pending_child)return false;
  r.part[0].child=0;
  uint32_t spec=ids*100+classes*10+tags;if(spec>900)spec=900;
  r.spec=uint16_t(spec);
  return true;
 }
 void add_rule(const char* sel,uint32_t sl,const Props& p,const Props& imp){
  // a comma-separated list of selectors
  uint32_t a=0;
  for(uint32_t i=0;i<=sl;++i){
   if(i==sl||sel[i]==','){
    Rule r;
    if(i>a&&compile(sel+a,i-a,r)){
     if((p.mask||p.box.set)&&n<max_rules){Rule& o=rules[n++];o=r;o.p=p;o.order=next_order++;}
     if((imp.mask||imp.box.set)&&n<max_rules){Rule& o=rules[n++];o=r;o.p=imp;o.spec=uint16_t(o.spec+1000);o.order=next_order++;}
    }
    a=i+1;
   }
  }
 }
 // Reads style sheet text: rules, skipping comments and at-rules.
 void add_text(const char* s,uint32_t len){
  const char* p=s;const char* e=s+len;
  auto skip_ws=[&]{
   for(;;){
    while(p<e&&space(*p))++p;
    if(p+1<e&&p[0]=='/'&&p[1]=='*'){p+=2;while(p+1<e&&!(p[0]=='*'&&p[1]=='/'))++p;p=p+1<e?p+2:e;continue;}
    if(p+3<e&&p[0]=='<'&&p[1]=='!'&&p[2]=='-'&&p[3]=='-'){p+=4;continue;}
    if(p+2<e&&p[0]=='-'&&p[1]=='-'&&p[2]=='>'){p+=3;continue;}
    break;
   }
  };
  // past the block that starts at the "{" p points to; p ends after the matching "}"
  auto skip_block=[&]{
   int depth=0;char quote=0;
   while(p<e){
    const char c=*p++;
    if(quote){if(c==quote)quote=0;else if(c=='\\'&&p<e)++p;continue;}
    if(c=='"'||c=='\''){quote=c;continue;}
    if(c=='/'&&p<e&&*p=='*'){++p;while(p+1<e&&!(p[0]=='*'&&p[1]=='/'))++p;p=p+1<e?p+2:e;continue;}
    if(c=='{')++depth;else if(c=='}'){if(--depth<=0)return;}
   }
  };
  while(p<e){
   skip_ws();
   if(p>=e)break;
   if(*p=='@'){   // @import, @charset: up to ";". @media, @font-face, @keyframes: skipped with their block
    while(p<e&&*p!=';'&&*p!='{')++p;
    if(p<e&&*p==';'){++p;continue;}
    skip_block();continue;
   }
   const char* sel=p;
   while(p<e&&*p!='{'&&*p!='}')++p;
   if(p>=e)break;
   if(*p=='}'){++p;continue;}   // a stray "}"
   uint32_t sl=uint32_t(p-sel);
   // strip comments inside the selector by copying
   char clean[512];uint32_t cl=0;
   for(uint32_t i=0;i<sl&&cl+1<sizeof clean;++i){
    if(i+1<sl&&sel[i]=='/'&&sel[i+1]=='*'){i+=2;while(i+1<sl&&!(sel[i]=='*'&&sel[i+1]=='/'))++i;++i;continue;}
    clean[cl++]=sel[i];
   }
   const char* body=p+1;
   const char* start=p;skip_block();
   const char* body_end=p>start+1?p-1:body;
   if(body_end<body)body_end=body;
   if(*body_end!='}'&&p>=e)body_end=e;
   Props pr,imp;declarations(body,uint32_t(body_end-body),pr,imp);
   add_rule(clean,cl,pr,imp);
  }
 }
};

} // namespace css
#pragma GCC diagnostic pop
