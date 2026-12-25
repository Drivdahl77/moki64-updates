// Moki Studio mastering (0.29.1): the chain the stereo mix goes through on its way out.
//
//   input gain > low cut > 5-band EQ > 3-band compressor > stereo width > limiter > dither
//
// plus a loudness meter (EBU R128 / ITU BS.1770: momentary, short-term and integrated LUFS) and
// the EQ's response curve for the screen. Like the rest of the engine there is no floating point
// (the kernel is built with -mgeneral-regs-only): filters are biquads with 28-bit fractions and
// error feedback, filter design is done in 56-bit fixed point, and levels for the compressor and
// limiter are worked on as log2 values with 16-bit fractions. tests/studio_master.cpp checks all
// of it against a floating-point reference.
//
// Samples here are int32 with 8 extra fraction bits: full scale (a 16-bit 32767) is about 1<<23.
#pragma once
#include <stdint.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

namespace studio {
namespace mfx {

constexpr int32_t fs_rate=48000;
constexpr int32_t full=1<<23;                  // full scale in Q8 samples
constexpr int32_t limit=1<<27;                 // samples are kept within +-16x full scale (+24 dB)
inline int32_t clip(int64_t v){return int32_t(v>limit?limit:v<-limit?-limit:v);}
inline int64_t abs64(int64_t v){return v<0?-v:v;}

// ---- fixed-point maths -------------------------------------------------------------------------------
using i128=__int128;
constexpr int64_t one56=int64_t(1)<<56;
constexpr int64_t two_pi56=452751216129820160LL,pi56=226375608064910080LL;
constexpr int64_t ln2_56=49946518145322872LL,log2_10_56=239370146084580896LL;
inline int64_t mul56(int64_t a,int64_t b){return int64_t((i128(a)*b)>>56);}
// sin(x) for 0 <= x <= pi/2, all Q56 (Taylor series; error below 1e-15).
inline int64_t sin56(int64_t x){
 const int64_t x2=mul56(x,x);int64_t term=x,sum=x;
 for(int k=1;k<12;++k){term=-mul56(term,x2)/((2*k)*(2*k+1));sum+=term;if(!term)break;}
 return sum;
}
// sin and cos of w = 2 pi f / 48000. cos is made as 1 - 2 sin^2(w/2), which keeps its precision
// at low frequencies where cos is very nearly 1.
inline void sincos56(int64_t hz,int64_t& s,int64_t& c){
 if(hz<1)hz=1;if(hz>23900)hz=23900;
 const int64_t w=two_pi56/fs_rate*hz;
 s=sin56(w>pi56/2?pi56-w:w);
 const int64_t h=sin56(w/2);c=one56-2*mul56(h,h);
}
// e^y for |y| < about 2, Q56.
inline int64_t exp56(int64_t y){int64_t term=one56,sum=one56;for(int k=1;k<30;++k){term=mul56(term,y)/k;sum+=term;if(!term)break;}return sum;}
// 10^(tenths/400): the A of the cookbook filters for a gain in tenths of a dB (|gain| <= 24 dB).
inline int64_t db_a56(int tenths){return exp56(mul56(log2_10_56/400*tenths,ln2_56));}
inline int64_t db_lin56(int tenths){return exp56(mul56(log2_10_56/200*tenths,ln2_56));}  // 10^(tenths/200)
inline int64_t db_sqrt_a56(int tenths){return exp56(mul56(log2_10_56/800*tenths,ln2_56));} // 10^(tenths/800)

constexpr int32_t log2_tab[257]={0,369,736,1102,1466,1829,2190,2551,2909,3267,3623,3978,4331,4683,5034,5384,5732,6079,6425,6769,7112,7454,7795,8134,8473,8810,9146,9480,9814,10146,10477,10807,11136,11464,11791,12116,12440,12764,13086,13407,13727,14046,14363,14680,14996,15310,15624,15937,16248,16559,16868,17177,17484,17791,18096,18401,18704,19007,19308,19609,19909,20207,20505,20802,21098,21393,21687,21980,22272,22564,22854,23144,23433,23720,24007,24293,24579,24863,25146,25429,25711,25992,26272,26551,26830,27108,27384,27660,27936,28210,28484,28757,29029,29300,29571,29840,30109,30378,30645,30912,31178,31443,31707,31971,32234,32496,32758,33019,33279,33538,33797,34055,34312,34569,34825,35080,35334,35588,35841,36094,36346,36597,36847,37097,37346,37595,37842,38090,38336,38582,38827,39072,39316,39559,39802,40044,40286,40527,40767,41006,41246,41484,41722,41959,42196,42432,42667,42902,43137,43370,43603,43836,44068,44300,44530,44761,44990,45220,45448,45676,45904,46131,46357,46583,46809,47034,47258,47482,47705,47928,48150,48372,48593,48813,49034,49253,49472,49691,49909,50127,50344,50560,50776,50992,51207,51422,51636,51850,52063,52276,52488,52700,52911,53122,53332,53542,53751,53960,54169,54377,54584,54791,54998,55204,55410,55615,55820,56025,56229,56432,56635,56838,57040,57242,57443,57644,57845,58045,58245,58444,58643,58841,59039,59237,59434,59631,59827,60023,60219,60414,60609,60803,60997,61190,61384,61576,61769,61961,62152,62343,62534,62725,62915,63104,63294,63483,63671,63859,64047,64234,64421,64608,64794,64980,65166,65351,65536};
constexpr uint32_t exp2_tab[257]={1073741824,1076653033,1079572136,1082499153,1085434106,1088377016,1091327906,1094286796,1097253708,1100228665,1103211687,1106202798,1109202018,1112209370,1115224875,1118248556,1121280436,1124320536,1127368878,1130425485,1133490379,1136563583,1139645120,1142735011,1145833280,1148939949,1152055042,1155178580,1158310587,1161451085,1164600099,1167757650,1170923762,1174098458,1177281762,1180473697,1183674286,1186883552,1190101520,1193328213,1196563654,1199807867,1203060876,1206322705,1209593378,1212872918,1216161350,1219458698,1222764986,1226080238,1229404479,1232737732,1236080024,1239431376,1242791816,1246161366,1249540052,1252927899,1256324931,1259731174,1263146652,1266571390,1270005413,1273448747,1276901417,1280363448,1283834865,1287315695,1290805962,1294305692,1297814910,1301333643,1304861917,1308399756,1311947188,1315504238,1319070932,1322647296,1326233356,1329829140,1333434672,1337049980,1340675091,1344310030,1347954824,1351609500,1355274085,1358948606,1362633090,1366327563,1370032052,1373746586,1377471191,1381205894,1384950723,1388705706,1392470869,1396246240,1400031848,1403827719,1407633882,1411450365,1415277195,1419114401,1422962010,1426820052,1430688553,1434567544,1438457051,1442357104,1446267730,1450188960,1454120821,1458063343,1462016553,1465980482,1469955159,1473940611,1477936870,1481943963,1485961921,1489990772,1494030547,1498081275,1502142985,1506215708,1510299473,1514394310,1518500250,1522617322,1526745556,1530884983,1535035634,1539197537,1543370725,1547555228,1551751076,1555958300,1560176931,1564406999,1568648537,1572901575,1577166143,1581442275,1585730000,1590029350,1594340357,1598663052,1602997467,1607343634,1611701585,1616071351,1620452965,1624846459,1629251865,1633669214,1638098541,1642539877,1646993254,1651458706,1655936265,1660425963,1664927835,1669441912,1673968228,1678506817,1683057710,1687620943,1692196547,1696784557,1701385007,1705997930,1710623359,1715261330,1719911875,1724575029,1729250827,1733939301,1738640488,1743354420,1748081133,1752820662,1757573041,1762338305,1767116489,1771907628,1776711757,1781528911,1786359126,1791202437,1796058879,1800928489,1805811301,1810707353,1815616678,1820539314,1825475297,1830424663,1835387448,1840363688,1845353420,1850356681,1855373507,1860403934,1865448001,1870505744,1875577199,1880662405,1885761398,1890874216,1896000896,1901141476,1906295993,1911464486,1916646992,1921843549,1927054196,1932278970,1937517909,1942771053,1948038440,1953320108,1958616096,1963926443,1969251188,1974590370,1979944027,1985312200,1990694927,1996092249,2001504204,2006930832,2012372174,2017828268,2023299156,2028784876,2034285470,2039800978,2045331439,2050876895,2056437387,2062012954,2067603638,2073209480,2078830522,2084466803,2090118366,2095785251,2101467502,2107165158,2112878262,2118606857,2124350982,2130110682,2135885998,2141676973,2147483648};
// log2(v) with a 16-bit fraction, for v >= 1.
inline int32_t log2q16(uint64_t v){
 if(!v)return -1<<30;
 const int p=63-__builtin_clzll(v);
 const uint64_t m=p>=16?v>>(p-16):v<<(16-p);         // 1.16 mantissa, 65536..131071
 const unsigned i=unsigned(m>>8)&255,f=unsigned(m&255);
 return p*65536+log2_tab[i]+int32_t((int64_t(log2_tab[i+1]-log2_tab[i])*f)>>8);
}
inline int32_t log2q16_128(i128 v){
 if(v<=0)return -1<<30;
 const uint64_t hi=uint64_t(v>>64);
 if(!hi)return log2q16(uint64_t(v));
 const int p=63-__builtin_clzll(hi);                  // v has 64+p+1 bits; keep the top 63
 return log2q16(uint64_t(v>>(p+1)))+(p+1)*65536;
}
// 2^(x/65536) as a 2.30 gain, for x <= 1 (i.e. at most +6 dB).
inline int64_t pow2q16(int32_t x){
 if(x<-30*65536)return 0;
 if(x>65536)x=65536;
 const int32_t i=x>>16;const unsigned f=unsigned(x&0xffff),k=f>>8,r=f&255;
 const int64_t m=int64_t(exp2_tab[k])+((int64_t(exp2_tab[k+1])-int64_t(exp2_tab[k]))*r>>8);
 return i>=0?m<<i:m>>(-i);
}
// tenths of a dB <-> log2 with a 16-bit fraction (6.0206 dB to the doubling).
inline int32_t db_to_l2(int tenths){return int32_t(int64_t(tenths)*1088512/1000);}
inline int l2_to_db(int32_t l2){return int((int64_t(l2)*1000+(l2>=0?544256:-544256))/1088512);}

// ---- biquads -------------------------------------------------------------------------------------------
// Coefficients 4.28 (a0 divided out). All zero (active false) is a filter that does nothing: the
// engine's big objects must start as zero so the kernel keeps them out of its image.
struct Bq{int32_t b0,b1,b2,a1,a2;bool active;};
struct BqState{int32_t x1,x2,y1,y2;int64_t err;};
inline int32_t run(const Bq& c,BqState& s,int32_t x){
 if(!c.active)return x;
 const int64_t acc=int64_t(c.b0)*x+int64_t(c.b1)*s.x1+int64_t(c.b2)*s.x2-int64_t(c.a1)*s.y1-int64_t(c.a2)*s.y2+s.err;
 const int64_t y=acc>>28;s.err=acc-(y<<28);                 // error feedback: the remainder goes into the next sample
 s.x2=s.x1;s.x1=x;s.y2=s.y1;s.y1=clip(y);return s.y1;
}
// From Q56 sums (a0 not yet divided out) to the 4.28 form.
inline Bq bq_make(int64_t b0,int64_t b1,int64_t b2,int64_t a0,int64_t a1,int64_t a2){
 const int64_t d=a0>>28;Bq q{};q.active=true;
 q.b0=int32_t(b0/d);q.b1=int32_t(b1/d);q.b2=int32_t(b2/d);q.a1=int32_t(a1/d);q.a2=int32_t(a2/d);return q;
}
// The "Audio EQ Cookbook" filters (R. Bristow-Johnson). Gain in tenths of a dB.
constexpr int butterworth=7071;   // stands for Q = 1/sqrt(2) exactly
enum Shape:uint8_t{LOWPASS,HIGHPASS,ALLPASS,PEAK,LOWSHELF,HIGHSHELF,BANDPASS};   // 0.32.0: BANDPASS, 0 dB at the centre
inline Bq design(Shape t,int64_t hz,int q10,int tenths=0){
 int64_t s,c;sincos56(hz,s,c);
 // q10 is Q in tenths (3 = 0.3); butterworth (7071) is the exact 1/sqrt(2), in ten-thousandths
 const int64_t alpha=q10==butterworth?mul56(s,50952413380206184LL):s*10/(2*int64_t(q10));
 const int64_t one=one56;
 switch(t){
 case LOWPASS:{const int64_t b=(one-c)/2;return bq_make(b,one-c,b,one+alpha,-2*c,one-alpha);}
 case HIGHPASS:{const int64_t b=(one+c)/2;return bq_make(b,-(one+c),b,one+alpha,-2*c,one-alpha);}
 case ALLPASS:return bq_make(one-alpha,-2*c,one+alpha,one+alpha,-2*c,one-alpha);
 case BANDPASS:return bq_make(alpha,0,-alpha,one+alpha,-2*c,one-alpha);
 case PEAK:{
  if(!tenths)return Bq{};
  const int64_t A=db_a56(tenths);const int64_t aA=mul56(alpha,A),aoA=mul56(alpha,db_a56(-tenths));
  return bq_make(one+aA,-2*c,one-aA,one+aoA,-2*c,one-aoA);}
 case LOWSHELF:case HIGHSHELF:{
  if(!tenths)return Bq{};
  const int64_t A=db_a56(tenths);
  // S = 1: alpha = sin(w)/2 * sqrt(2); 2 sqrt(A) alpha
  const int64_t sa=db_sqrt_a56(tenths);                      // sqrt(A)
  const int64_t sh=mul56(s,50952413380206184LL);              // sin(w) * sqrt(2)/2
  const int64_t k=2*mul56(sa,sh);                            // 2 sqrt(A) alpha
  const int64_t Ap=A+one,Am=A-one;
  const int64_t Amc=mul56(Am,c),Apc=mul56(Ap,c);
  if(t==LOWSHELF)
   return bq_make(mul56(A,Ap-Amc+k),2*mul56(A,Am-Apc),mul56(A,Ap-Amc-k),Ap+Amc+k,-2*(Am+Apc),Ap+Amc-k);
  return bq_make(mul56(A,Ap+Amc+k),-2*mul56(A,Am+Apc),mul56(A,Ap+Amc-k),Ap-Amc+k,2*(Am-Apc),Ap-Amc-k);}
 }
 return Bq{};
}
// |H| in hundredths of a dB at frequency hz (for drawing).
inline int32_t bq_db100(const Bq& q,int64_t hz){
 if(!q.active)return 0;
 int64_t s,c;sincos56(hz,s,c);
 // cos w and cos 2w at full (Q56) precision: near 0 Hz the terms nearly cancel
 const int64_t c1=c,c2=2*mul56(c,c)-one56;
 auto mag=[&](int64_t x0,int64_t x1,int64_t x2){
  const i128 sq=i128(x0)*x0+i128(x1)*x1+i128(x2)*x2;          // Q56
  const i128 cr1=(i128(x0)*x1+i128(x1)*x2)*2,cr2=i128(x0)*x2*2;
  return (sq<<56)+cr1*c1+cr2*c2;                               // Q112
 };
 const i128 n=mag(q.b0,q.b1,q.b2),d=mag(int64_t(1)<<28,q.a1,q.a2);   // (a0 is 1)
 const int32_t l=log2q16_128(n)-log2q16_128(d);               // log2 |H|^2
 return int32_t(int64_t(l)*30103/6553600);                      // 10 log10 |H|^2, hundredths
}

// ---- the settings -------------------------------------------------------------------------------------
// Every control is a small number (an index): its meaning comes from the table below, so the
// screen, the presets and the song file all treat them alike.
enum Param:uint8_t{
 P_INPUT,P_LOWCUT,
 P_EQF,P_EQG,P_EQQ,                    // + 3 * band (5 bands: low shelf, 3 bells, high shelf)
 P_XLOW=P_EQF+15,P_XHIGH,              // compressor crossovers
 P_CT,P_CR,P_CA,P_CL,P_CM,             // + 5 * band (3 bands): threshold, ratio, attack, release, makeup
 P_WIDTH=P_CT+15,P_LGAIN,P_CEIL,P_LREL,
 P_COUNT
};
constexpr Param eq_param(int band,int what){return Param(P_EQF+3*band+what);}   // what: 0 freq, 1 gain, 2 Q
constexpr Param comp_param(int band,int what){return Param(P_CT+5*band+what);}  // what: 0..4 as above
enum Kind:uint8_t{K_DB,K_HZ,K_LIST,K_PCT};
enum Unit:uint8_t{U_NONE,U_HZ,U_Q,U_RATIO,U_MS10,U_MS};
struct Info{const char* name;Kind kind;int16_t min,step;uint8_t count,def;const int16_t* list;Unit unit;};
constexpr int16_t lowcut_hz[11]={0,20,25,30,35,40,50,60,80,100,120};
constexpr int16_t q_list[10]={3,5,7,10,14,20,28,40,56,80};                 // tenths
constexpr int16_t ratio_list[12]={10,12,15,20,25,30,40,50,60,80,100,200};  // tenths
constexpr int16_t attack_list[12]={1,3,5,10,20,30,50,100,200,300,500,1000};// tenths of a ms
constexpr int16_t release_list[13]={10,20,30,50,80,100,150,200,300,500,800,1000,2000};
constexpr int16_t lrel_list[11]={10,20,30,50,80,100,150,200,300,500,1000};
// Frequencies on 1/12-octave steps from 20 Hz: index i is 20 * 2^(i/12) Hz (0..120: 20 Hz to 20.5 kHz).
constexpr uint32_t semitone[12]={65536,69433,73562,77936,82570,87480,92682,98193,104032,110218,116772,123715};
inline int32_t step_hz(int i){return int32_t(((uint64_t(20)*semitone[i%12]<<(i/12))+32768)>>16);}
inline const Info& info(int p){
 static const Info eq_f[5]={{"Freq",K_HZ,0,1,121,0,nullptr,U_HZ},{"Freq",K_HZ,0,1,121,0,nullptr,U_HZ},{"Freq",K_HZ,0,1,121,0,nullptr,U_HZ},{"Freq",K_HZ,0,1,121,0,nullptr,U_HZ},{"Freq",K_HZ,0,1,121,0,nullptr,U_HZ}};
 static const uint8_t eq_def_f[5]={24,44,68,89,111};           // 80, 254, 1016, 3417, 12177 Hz
 static Info table[P_COUNT];static bool made=false;
 if(!made){
  made=true;
  table[P_INPUT]={"Input",K_DB,-120,5,49,24,nullptr,U_NONE};
  table[P_LOWCUT]={"Low cut",K_LIST,0,1,11,0,lowcut_hz,U_HZ};
  for(int b=0;b<5;++b){
   table[eq_param(b,0)]=eq_f[b];table[eq_param(b,0)].def=eq_def_f[b];
   table[eq_param(b,1)]={"Gain",K_DB,-120,5,49,24,nullptr,U_NONE};
   table[eq_param(b,2)]={"Q",K_LIST,0,1,10,2,q_list,U_Q};
  }
  table[P_XLOW]={"Low/mid",K_HZ,0,1,121,40,nullptr,U_HZ};       // 200 Hz
  table[P_XHIGH]={"Mid/high",K_HZ,0,1,121,88,nullptr,U_HZ};     // 3.2 kHz
  for(int b=0;b<3;++b){
   table[comp_param(b,0)]={"Thresh",K_DB,-400,5,81,80,nullptr,U_NONE};
   table[comp_param(b,1)]={"Ratio",K_LIST,0,1,12,0,ratio_list,U_RATIO};
   table[comp_param(b,2)]={"Attack",K_LIST,0,1,12,6,attack_list,U_MS10};
   table[comp_param(b,3)]={"Release",K_LIST,0,1,13,7,release_list,U_MS};
   table[comp_param(b,4)]={"Makeup",K_DB,0,5,25,0,nullptr,U_NONE};
  }
  table[P_WIDTH]={"Width",K_PCT,0,5,41,20,nullptr,U_NONE};
  table[P_LGAIN]={"Limiter gain",K_DB,0,1,241,0,nullptr,U_NONE};
  table[P_CEIL]={"Ceiling",K_DB,-60,1,61,50,nullptr,U_NONE};
  table[P_LREL]={"Release",K_LIST,0,1,11,4,lrel_list,U_MS};
 }
 return table[p];
}
// The number behind an index: tenths of a dB, Hz, tenths of Q or ratio, tenths of a ms, ms, percent.
inline int value(int p,int idx){
 const Info& in=info(p);if(idx<0)idx=0;if(idx>=in.count)idx=in.count-1;
 switch(in.kind){case K_DB:case K_PCT:return in.min+in.step*idx;case K_HZ:return step_hz(idx);case K_LIST:return in.list[idx];}
 return 0;
}
// The index nearest to a value (for presets written in plain numbers).
inline int index_of(int p,int v){
 const Info& in=info(p);int best=0,d0=1<<30;
 for(int i=0;i<in.count;++i){int d=value(p,i)-v;if(d<0)d=-d;if(in.kind==K_HZ)d=d*1000/(v>0?v:1);if(d<d0){d0=d;best=i;}}
 return best;
}
constexpr int band_count=5,comp_bands=3;
constexpr const char* eq_names[band_count]={"Low","Low mid","Mid","High mid","High"};
constexpr const char* comp_names[comp_bands]={"Low","Mid","High"};
constexpr int16_t targets[7]={-230,-180,-160,-140,-110,-90,-80};  // LUFS, tenths
constexpr const char* target_names[7]={"-23 LUFS (TV)","-18 LUFS (quiet)","-16 LUFS (podcast)","-14 LUFS (streaming)","-11 LUFS (loud)","-9 LUFS (CD)","-8 LUFS (very loud)"};

struct Settings{
 uint8_t v[P_COUNT];
 bool on,eq_on,comp_on,lim_on,dither;
 int8_t solo;                  // a compressor band heard on its own, or -1
 uint8_t target;               // index into targets
 void neutral(){for(int p=0;p<P_COUNT;++p)v[p]=info(p).def;eq_on=comp_on=lim_on=true;dither=true;solo=-1;}
 void defaults(){apply_into(*this,1);on=false;target=3;}   // "Gentle polish", switched off, aiming at -14 LUFS
 static void apply_into(Settings& s,int preset);
 void set(Param p,int val){v[p]=uint8_t(index_of(p,val));}
};

// ---- presets -----------------------------------------------------------------------------------------
struct PresetLine{uint8_t p;int16_t v;};
struct Preset{const char* name;const char* about;PresetLine line[40];};
// Values: dB and LUFS in tenths, Hz, Q and ratio in tenths, attack in tenths of a ms, release in ms.
#define EQ(b,f,g,q) {uint8_t(P_EQF+3*(b)),f},{uint8_t(P_EQG+3*(b)),g},{uint8_t(P_EQQ+3*(b)),q}
#define CB(b,t,r,a,l,m) {uint8_t(P_CT+5*(b)),t},{uint8_t(P_CR+5*(b)),r},{uint8_t(P_CA+5*(b)),a},{uint8_t(P_CL+5*(b)),l},{uint8_t(P_CM+5*(b)),m}
constexpr int preset_count=7;
inline const Preset* presets(){
 static const Preset list[preset_count]={
  {"Flat","Nothing changed but a safety limiter at -1 dB.",{{P_LOWCUT,0},EQ(0,80,0,7),EQ(1,250,0,7),EQ(2,1000,0,7),EQ(3,3400,0,7),EQ(4,12000,0,7),
   CB(0,-200,10,300,200,0),CB(1,-200,10,200,150,0),CB(2,-200,10,100,100,0),{P_WIDTH,100},{P_LGAIN,0},{P_CEIL,-10},{P_LREL,80},{255,0}}},
  {"Gentle polish","A light touch: a little air and weight, soft compression, a bit louder.",{{P_LOWCUT,30},EQ(0,80,10,7),EQ(1,250,-5,10),EQ(2,1000,0,7),EQ(3,3400,5,10),EQ(4,12000,15,7),
   CB(0,-200,15,300,200,10),CB(1,-180,15,200,150,10),CB(2,-180,15,100,100,10),{P_WIDTH,100},{P_LGAIN,30},{P_CEIL,-10},{P_LREL,80},{255,0}}},
  {"Punchy","Tighter low end and drums that hit, for rock and pop.",{{P_LOWCUT,35},EQ(0,60,15,7),EQ(1,300,-15,14),EQ(2,1000,0,7),EQ(3,3400,10,10),EQ(4,10000,10,7),
   CB(0,-220,30,300,100,20),CB(1,-200,25,100,80,15),CB(2,-200,20,50,50,10),{P_WIDTH,110},{P_LGAIN,50},{P_CEIL,-10},{P_LREL,50},{255,0}}},
  {"Warm","Rounder and smoother: more body, softer top.",{{P_LOWCUT,25},EQ(0,100,20,7),EQ(1,250,10,7),EQ(2,1000,0,7),EQ(3,3400,-15,10),EQ(4,12000,-10,7),
   CB(0,-200,20,300,200,10),CB(1,-200,15,200,200,10),CB(2,-220,20,100,150,0),{P_WIDTH,95},{P_LGAIN,30},{P_CEIL,-10},{P_LREL,100},{255,0}}},
  {"Bright and airy","Clearer and more open, for acoustic music and vocals.",{{P_LOWCUT,30},EQ(0,80,0,7),EQ(1,300,-10,10),EQ(2,1000,0,7),EQ(3,4000,15,10),EQ(4,12000,30,7),
   CB(0,-200,15,300,200,10),CB(1,-180,15,200,150,10),CB(2,-200,20,50,100,5),{P_WIDTH,115},{P_LGAIN,30},{P_CEIL,-10},{P_LREL,80},{255,0}}},
  {"Loud","As loud as it goes without falling apart: firm compression and limiting.",{{P_LOWCUT,35},EQ(0,70,10,7),EQ(1,250,-10,10),EQ(2,1000,0,7),EQ(3,3400,10,10),EQ(4,12000,15,7),
   CB(0,-240,30,300,100,30),CB(1,-240,30,100,80,30),CB(2,-240,30,30,50,20),{P_WIDTH,105},{P_LGAIN,80},{P_CEIL,-10},{P_LREL,50},{255,0}}},
  {"Voice and podcast","Clear, even speech: low rumble out, presence up, steady level.",{{P_LOWCUT,80},EQ(0,120,-20,7),EQ(1,300,-20,10),EQ(2,1000,0,7),EQ(3,3400,30,10),EQ(4,10000,10,7),
   CB(0,-250,30,100,150,0),CB(1,-280,30,50,100,30),CB(2,-280,30,10,50,10),{P_WIDTH,0},{P_LGAIN,40},{P_CEIL,-10},{P_LREL,100},{255,0}}},
 };
 return list;
}
#undef EQ
#undef CB
inline void apply_preset(Settings& s,int n){
 const bool on=s.on;const uint8_t target=s.target;
 s.neutral();s.on=on;s.target=target;
 const Preset& pr=presets()[n<0?0:n>=preset_count?preset_count-1:n];
 for(const PresetLine& l:pr.line){if(l.p==255)break;s.set(Param(l.p),l.v);}
}
inline void Settings::apply_into(Settings& s,int preset){apply_preset(s,preset);}

// ---- loudness (ITU-R BS.1770-4 / EBU R128) --------------------------------------------------------------
// K-weighting at 48 kHz, then mean square in 100 ms pieces: momentary is the last 400 ms,
// short-term the last 3 s, and integrated is gated (-70 LUFS absolute, then 10 LU below the
// ungated level) over every 400 ms block, kept as a histogram in 0.1 LU steps.
struct Loudness{
 static constexpr int sub=4800;                 // 100 ms
 static constexpr int bins=800;                 // -70.0 .. +9.9 LUFS
 static constexpr Bq k1{412081942,-722546694,321691121,-453832898,196623811,true};   // the "head" shelf
 static constexpr Bq k2{268435456,-536870912,268435456,-534199296,265770496,true};    // the high-pass
 // 0.88.0: the same two at 44100 a second, for mastering a CD's songs as they are (Studio itself always works at 48000)
 static constexpr Bq c1{410932064,-711617024,313822276,-446584019,191285879,true};
 static constexpr Bq c2{268435456,-536870912,268435456,-533963668,265536094,true};
 bool cd;
 BqState s[2][2];
 int64_t acc;int n;
 int64_t piece[30];int pieces,head;             // the last 30 pieces of 100 ms
 uint32_t count[bins];uint64_t energy[bins];
 int32_t momentary,short_term;                  // tenths of LUFS; -1000: nothing yet
 static constexpr int history=300;              // the last 30 s of momentary loudness, for the graph
 int16_t hist[history];int hist_head,hist_n;
 void reset(){for(auto& a:s)for(auto& b:a)b={};acc=0;n=0;for(auto& p:piece)p=0;pieces=head=0;for(auto& c:count)c=0;for(auto& e:energy)e=0;momentary=short_term=-1000;hist_head=hist_n=0;}
 // Mean square (in units where full scale is 2^30) to tenths of LUFS.
 static int32_t lufs10(uint64_t ms){
  if(!ms)return -1000;
  const int64_t l=log2q16(ms)-30*65536;
  return int32_t((l*30103/65536-6910+(l>=0?500:-500))/1000);
 }
 void add(int32_t l,int32_t r){
  const Bq &q1=cd?c1:k1,&q2=cd?c2:k2;const int sub=cd?4410:Loudness::sub;
  const int64_t a=run(q2,s[0][1],run(q1,s[0][0],l)),b=run(q2,s[1][1],run(q1,s[1][0],r));
  acc+=(a*a+b*b)>>16;
  if(++n<sub)return;
  piece[head]=acc;head=(head+1)%30;if(pieces<30)++pieces;acc=0;n=0;
  uint64_t m=0,st=0;for(int i=0;i<pieces;++i){const uint64_t v=uint64_t(piece[(head+29-i)%30]);if(i<4)m+=v;st+=v;}
  if(pieces>=4){
   const uint64_t ms=m/(4*sub);momentary=lufs10(ms);
   hist[hist_head]=int16_t(momentary<-1000?-1000:momentary);hist_head=(hist_head+1)%history;if(hist_n<history)++hist_n;
   const int bin=momentary+700;
   if(momentary>-700&&bin<bins){++count[bin];energy[bin]+=ms;}
   else if(bin>=bins){++count[bins-1];energy[bins-1]+=ms;}
  }
  if(pieces>=30)short_term=lufs10(st/(30*sub));
 }
 int32_t integrated()const{
  uint64_t c=0;uint64_t e=0;
  for(int i=0;i<bins;++i){c+=count[i];e+=energy[i];}
  if(!c)return -1000;
  const int32_t gate=lufs10(e/c)-100;
  c=0;e=0;
  for(int i=gate+700<0?0:gate+700;i<bins;++i){c+=count[i];e+=energy[i];}
  return c?lufs10(e/c):-1000;
 }
};

// ---- the chain -----------------------------------------------------------------------------------------
struct Mastering{
 static constexpr int look=96;                  // the limiter looks 2 ms ahead
 // Every member starts as zero (see Bq); init() gives the real start.
 Settings set;
 bool changed;
 // designed from the settings
 int64_t in_gain;Bq cut;Bq eq[band_count];
 Bq xlo_lp,xlo_hp,xhi_lp,xhi_hp,xhi_ap;
 int32_t thr[comp_bands],slope[comp_bands],knee,makeup[comp_bands];int64_t att[comp_bands],rel[comp_bands];
 int32_t width;int64_t drive;int32_t ceil_l2,ceil_lin;int64_t lrel;
 // running state
 BqState cs[2],es[2][band_count];
 BqState lo_lp[2][2],lo_hp[2][2],hi_lp[2][2],hi_hp[2][2],lo_ap[2];
 int64_t gr[comp_bands];                        // gain reduction now, log2 with a 32-bit fraction
 int64_t level[comp_bands];                     // each band's peak level (Q8 sample << 16), falling at the release rate
 int32_t dl[look],dr[look],req[look];int64_t env_sum;int32_t env_ring[look];int pos;int64_t env;
 int dq[look];int dq_head,dq_len;               // the sliding maximum of req: a queue of indices
 uint32_t seed;
 // meters (the screen takes the largest since it last looked); log2 Q16 and Q8 samples
 int32_t gr_show[comp_bands],lim_show;int32_t peak_in,peak_out,peak_hold;
 Loudness loud;                                 // loud.cd: 44100 a second instead of 48000 (0.88.0)
 int64_t hz(int f)const{return loud.cd?(int64_t(f)*480+220)/441:f;}
 void init(){set.defaults();changed=true;seed=0x2545f491;reset();reset_meters();}

 // From the settings to filter coefficients and gains.
 void design_all(){
  const Settings& s=set;
  in_gain=db_lin56(value(P_INPUT,s.v[P_INPUT]))>>26;
  const int lc=value(P_LOWCUT,s.v[P_LOWCUT]);
  cut=lc?design(HIGHPASS,hz(lc),butterworth):Bq{};
  for(int b=0;b<band_count;++b){
   const int f=value(eq_param(b,0),s.v[eq_param(b,0)]),g=value(eq_param(b,1),s.v[eq_param(b,1)]),q=value(eq_param(b,2),s.v[eq_param(b,2)]);
   eq[b]=design(b==0?LOWSHELF:b==4?HIGHSHELF:PEAK,hz(f),q,g);
  }
  int f1=value(P_XLOW,s.v[P_XLOW]),f2=value(P_XHIGH,s.v[P_XHIGH]);
  if(f2<f1*2)f2=f1*2;                           // the mid band is at least an octave wide
  xlo_lp=design(LOWPASS,hz(f1),butterworth);xlo_hp=design(HIGHPASS,hz(f1),butterworth);
  xhi_lp=design(LOWPASS,hz(f2),butterworth);xhi_hp=design(HIGHPASS,hz(f2),butterworth);xhi_ap=design(ALLPASS,hz(f2),butterworth);
  knee=db_to_l2(60);
  for(int b=0;b<comp_bands;++b){
   thr[b]=db_to_l2(value(comp_param(b,0),s.v[comp_param(b,0)]))+23*65536;   // relative to full scale (2^23)
   const int ratio=value(comp_param(b,1),s.v[comp_param(b,1)]);
   slope[b]=int32_t(65536-int64_t(65536)*10/ratio);                          // 1 - 1/ratio
   att[b]=smooth(value(comp_param(b,2),s.v[comp_param(b,2)]),10,loud.cd);
   rel[b]=smooth(value(comp_param(b,3),s.v[comp_param(b,3)]),1,loud.cd);
   makeup[b]=db_to_l2(value(comp_param(b,4),s.v[comp_param(b,4)]));
  }
  width=value(P_WIDTH,s.v[P_WIDTH]);
  drive=db_lin56(value(P_LGAIN,s.v[P_LGAIN]))>>26;
  const int c=value(P_CEIL,s.v[P_CEIL]);
  ceil_l2=db_to_l2(c)+23*65536;ceil_lin=int32_t((db_lin56(c)>>33)*(full-1)>>23);
  lrel=smooth(value(P_LREL,s.v[P_LREL]),1,loud.cd);
  changed=false;
 }
 // A one-pole smoothing coefficient (2.30) for a time constant: time is in ms * per.
 static int64_t smooth(int time,int per,bool cd=false){
  if(time<1)time=1;
  const int64_t x=cd?one56*10/(int64_t(time)*441)*per:one56/(int64_t(time)*48)*per;               // 1/(t fs), Q56
  int64_t c=(one56-exp56(-x))>>26;if(c<1)c=1;return c;         // 1 - e^-x, 2.30
 }
 void reset(){
  for(auto& a:cs)a={};for(auto& a:es)for(auto& b:a)b={};
  for(int c=0;c<2;++c){for(int i=0;i<2;++i){lo_lp[c][i]={};lo_hp[c][i]={};hi_lp[c][i]={};hi_hp[c][i]={};}lo_ap[c]={};}
  for(auto& g:gr)g=0;for(auto& v:level)v=0;
  for(int i=0;i<look;++i){dl[i]=dr[i]=req[i]=env_ring[i]=0;dq[i]=0;}
  env_sum=0;env=0;pos=0;dq_head=dq_len=0;
 }
 void reset_meters(){loud.reset();peak_hold=0;for(auto& g:gr_show)g=0;lim_show=0;peak_in=peak_out=0;}
 static int32_t mag(int32_t v){return v<0?-v:v;}
 // The gain reduction (log2 Q16, >= 0) the compressor wants for a level (log2 Q16) in band b.
 int32_t computer(int b,int32_t level)const{
  const int32_t over=level-thr[b];
  if(2*over<=-knee)return 0;
  if(2*over>=knee)return int32_t(int64_t(over)*slope[b]>>16);
  const int64_t x=over+knee/2;                                 // soft knee: a parabola across 6 dB
  return int32_t(x*x/(2*int64_t(knee))*slope[b]>>16);
 }
 // One stereo frame, in place.
 void process(int32_t& L,int32_t& R){
  if(changed)design_all();
  int32_t l=clip(int64_t(L)*in_gain>>30),r=clip(int64_t(R)*in_gain>>30);
  if(mag(l)>peak_in)peak_in=mag(l);if(mag(r)>peak_in)peak_in=mag(r);
  if(set.eq_on){
   l=run(cut,cs[0],l);r=run(cut,cs[1],r);
   for(int b=0;b<band_count;++b){l=run(eq[b],es[0][b],l);r=run(eq[b],es[1][b],r);}
  }
  if(set.comp_on){
   int32_t band[2][3];
   for(int c=0;c<2;++c){
    const int32_t x=c?r:l;
    const int32_t lo=run(xhi_ap,lo_ap[c],run(xlo_lp,lo_lp[c][1],run(xlo_lp,lo_lp[c][0],x)));
    const int32_t rest=run(xlo_hp,lo_hp[c][1],run(xlo_hp,lo_hp[c][0],x));
    band[c][0]=lo;
    band[c][1]=run(xhi_lp,hi_lp[c][1],run(xhi_lp,hi_lp[c][0],rest));
    band[c][2]=run(xhi_hp,hi_hp[c][1],run(xhi_hp,hi_hp[c][0],rest));
   }
   int64_t ol=0,orr=0;
   for(int b=0;b<comp_bands;++b){
    // The level: the louder channel's peak, which falls away at the release rate between peaks.
    // The reduction it calls for comes in at the attack rate and goes as the level falls.
    const int64_t m=int64_t(mag(band[0][b])>mag(band[1][b])?mag(band[0][b]):mag(band[1][b]))<<16;
    level[b]-=int64_t(i128(level[b])*rel[b]>>30);if(m>level[b])level[b]=m;
    const int64_t w=int64_t(computer(b,log2q16(uint64_t(level[b]>>16)+1)))<<16;
    if(w>gr[b])gr[b]+=int64_t(i128(w-gr[b])*att[b]>>30);else gr[b]=w;
    const int32_t now=int32_t(gr[b]>>16);
    if(now>gr_show[b])gr_show[b]=now;
    const int64_t g=pow2q16(makeup[b]-now);
    if(set.solo>=0&&set.solo!=b)continue;
    ol+=int64_t(band[0][b])*g>>30;orr+=int64_t(band[1][b])*g>>30;
   }
   l=clip(ol);r=clip(orr);
  }
  if(width!=100){
   const int64_t m=(int64_t(l)+r)/2,sd=(int64_t(l)-r)/2*width/100;
   l=clip(m+sd);r=clip(m-sd);
  }
  if(set.lim_on){
   l=clip(int64_t(l)*drive>>30);r=clip(int64_t(r)*drive>>30);
   const int32_t pk=mag(l)>mag(r)?mag(l):mag(r);
   int32_t need=log2q16(uint64_t(pk)+1)-ceil_l2;if(need<0)need=0;
   // Lookahead: sample n goes in, sample n-(look-1) comes out. Its gain is the average of the
   // last `look` envelope values, each at least the reduction needed anywhere in the `look`
   // samples before it, so every one of them covers the sample coming out: nothing passes the
   // ceiling, and the gain still moves smoothly. The ceiling is enforced at the end as well.
   const int slot=pos;
   if(dq_len&&dq[dq_head]==slot){dq_head=(dq_head+1)%look;--dq_len;}   // the sample from `look` ago leaves the window
   dl[slot]=l;dr[slot]=r;req[slot]=need;
   while(dq_len&&req[dq[(dq_head+dq_len-1)%look]]<=need)--dq_len;
   dq[(dq_head+dq_len)%look]=slot;++dq_len;
   const int64_t held=int64_t(req[dq[dq_head]])<<16;
   if(held>env)env=held;else env+=int64_t(i128(held-env)*lrel>>30);
   const int32_t e16=int32_t((env+65535)>>16);
   env_sum+=e16-env_ring[slot];env_ring[slot]=e16;
   const int32_t avg=int32_t((env_sum+look-1)/look);
   if(avg>lim_show)lim_show=avg;
   const int64_t g=pow2q16(-avg);
   const int oldest=(slot+1)%look;
   int32_t ol=int32_t(int64_t(dl[oldest])*g>>30),orr=int32_t(int64_t(dr[oldest])*g>>30);
   if(ol>ceil_lin)ol=ceil_lin;if(ol<-ceil_lin)ol=-ceil_lin;if(orr>ceil_lin)orr=ceil_lin;if(orr<-ceil_lin)orr=-ceil_lin;
   pos=oldest;
   l=ol;r=orr;
  }
  L=l;R=r;
 }
 // The 16-bit sample a Q8 sample becomes: rounded, with triangular dither when asked.
 int16_t out16(int32_t v){
  int32_t d=128;
  if(set.dither){seed=seed*1664525u+1013904223u;const int32_t a=int32_t(seed>>24);seed=seed*1664525u+1013904223u;d+=a-int32_t(seed>>24);}
  const int64_t y=(int64_t(v)+d)>>8;
  return int16_t(y>32767?32767:y<-32768?-32768:y);
 }
 // After the chain: meters.
 void measure(int32_t l,int32_t r){
  loud.add(l,r);
  const int32_t m=mag(l)>mag(r)?mag(l):mag(r);
  if(m>peak_out)peak_out=m;if(m>peak_hold)peak_hold=m;
 }
 // The EQ section's response at hz, hundredths of a dB (low cut included).
 int32_t eq_db100(int64_t hz){
  if(changed)design_all();
  int32_t t=bq_db100(cut,hz);for(const Bq& q:eq)t+=bq_db100(q,hz);return t;
 }
 // The samples the limiter holds back.
 static constexpr int latency(){return look-1;}
};

} // namespace mfx
} // namespace studio
#pragma GCC diagnostic pop
