// Moki Studio 0.29.9: effects on the tracks.
//
// Each track has its own   noise gate > 3-band EQ > compressor   and two send amounts, Reverb and
// Delay, that feed effects shared by the whole song (one reverb and one echo, as on a mixing desk).
// What is recorded stays dry: the effects are heard on playback and in Mix down, and saved with
// the song (FX lines in SONG.MST). Everything is fixed point like master.hpp, whose filters and
// helpers this uses. Samples are Q8 (a 16-bit sample << 8), as in the mastering chain.
#pragma once
#include <stdint.h>
#include "master.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

namespace studio {
namespace tfx {
using mfx::Info;using mfx::K_DB;using mfx::K_LIST;using mfx::K_PCT;using mfx::U_NONE;using mfx::U_HZ;using mfx::U_MS;using mfx::U_MS10;using mfx::U_RATIO;
using mfx::clip;

// ---- the settings of one track ----------------------------------------------------------------------
enum TParam:uint8_t{
 T_GTHR,T_GREL,                              // gate: threshold, release
 T_ELOW,T_EMIDF,T_EMID,T_EHIGH,              // EQ: low shelf (100 Hz), mid bell (frequency, gain), high shelf (8 kHz)
 T_CTHR,T_CRATIO,T_CATT,T_CREL,T_CMAKE,      // compressor
 T_REV,T_DLY,                                // sends to the shared reverb and delay
 T_COUNT
};
// ---- the shared reverb and delay ----------------------------------------------------------------------
enum SParam:uint8_t{S_RTYPE,S_RDECAY,S_RTONE,S_RPRE,S_RLEVEL,S_DNOTE,S_DFB,S_DTONE,S_DLEVEL,S_COUNT};

constexpr int16_t mid_hz[13]={150,200,300,400,500,700,1000,1500,2000,3000,4000,5000,7000};
constexpr int16_t type_list[3]={0,1,2};
constexpr const char* type_names[3]={"Room","Hall","Plate"};
constexpr int16_t pre_ms[9]={0,5,10,20,30,40,60,80,100};
constexpr int16_t note_twelfths[6]={3,6,9,12,18,24};        // of a beat: 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4, 1/2
constexpr const char* note_names[6]={"1/16","1/8","1/8 dotted","1/4","1/4 dotted","1/2"};

inline const Info& tinfo(int p){
 static Info t[T_COUNT];static bool made=false;
 if(!made){made=true;
  t[T_GTHR]={"Threshold",K_DB,-800,10,61,20,nullptr,U_NONE};           // -80 .. -20 dB, starts at -60
  t[T_GREL]={"Release",K_LIST,0,1,13,7,mfx::release_list,U_MS};         // 200 ms
  t[T_ELOW]={"Low",K_DB,-120,5,49,24,nullptr,U_NONE};
  t[T_EMIDF]={"Mid freq",K_LIST,0,1,13,6,mid_hz,U_HZ};                  // 1 kHz
  t[T_EMID]={"Mid",K_DB,-120,5,49,24,nullptr,U_NONE};
  t[T_EHIGH]={"High",K_DB,-120,5,49,24,nullptr,U_NONE};
  t[T_CTHR]={"Threshold",K_DB,-400,5,81,40,nullptr,U_NONE};             // -20 dB
  t[T_CRATIO]={"Ratio",K_LIST,0,1,12,5,mfx::ratio_list,U_RATIO};        // 3:1
  t[T_CATT]={"Attack",K_LIST,0,1,12,5,mfx::attack_list,U_MS10};         // 3 ms
  t[T_CREL]={"Release",K_LIST,0,1,13,6,mfx::release_list,U_MS};         // 150 ms
  t[T_CMAKE]={"Makeup",K_DB,0,5,25,0,nullptr,U_NONE};
  t[T_REV]={"Reverb",K_PCT,0,2,51,0,nullptr,U_NONE};
  t[T_DLY]={"Delay",K_PCT,0,2,51,0,nullptr,U_NONE};
 }
 return t[p];
}
inline const Info& sinfo(int p){
 static Info t[S_COUNT];static bool made=false;
 if(!made){made=true;
  t[S_RTYPE]={"Type",K_LIST,0,1,3,1,type_list,U_NONE};
  t[S_RDECAY]={"Decay",K_PCT,0,5,21,10,nullptr,U_NONE};
  t[S_RTONE]={"Tone",K_PCT,0,5,21,12,nullptr,U_NONE};
  t[S_RPRE]={"Pre-delay",K_LIST,0,1,9,2,pre_ms,U_MS};
  t[S_RLEVEL]={"Level",K_PCT,0,5,21,20,nullptr,U_NONE};
  t[S_DNOTE]={"Time",K_LIST,0,1,6,1,note_twelfths,U_NONE};
  t[S_DFB]={"Repeats",K_PCT,0,5,19,7,nullptr,U_NONE};
  t[S_DTONE]={"Tone",K_PCT,0,5,21,12,nullptr,U_NONE};
  t[S_DLEVEL]={"Level",K_PCT,0,5,21,20,nullptr,U_NONE};
 }
 return t[p];
}
inline int value_of(const Info& in,int idx){
 if(idx<0)idx=0;if(idx>=in.count)idx=in.count-1;
 return in.kind==K_LIST?in.list[idx]:in.min+in.step*idx;
}
inline int index_near(const Info& in,int v){int best=0,d0=1<<30;for(int i=0;i<in.count;++i){int d=value_of(in,i)-v;if(d<0)d=-d;if(d<d0){d0=d;best=i;}}return best;}

// ---- one track's chain ----------------------------------------------------------------------------------
// Like the mastering chain, every member starts as zero; defaults() gives the real start.
struct Strip{
 uint8_t v[T_COUNT];
 bool gate_on,eq_on,comp_on;
 bool changed;
 // designed
 mfx::Bq low,mid,high;
 int32_t g_thr;int64_t g_rel,g_att;
 int32_t c_thr,c_slope,c_knee,c_make;int64_t c_att,c_rel;
 int32_t rev,dly;                                // send amounts, 0..100
 // running
 mfx::BqState s_low,s_mid,s_high;
 int64_t g_level,g_gain;int32_t g_hold;
 int64_t c_level,c_gr;
 int32_t gr_show;bool gate_shut;                 // for the screen
 void defaults(){for(int p=0;p<T_COUNT;++p)v[p]=tinfo(p).def;gate_on=eq_on=comp_on=false;changed=true;clear();}
 void clear(){s_low={};s_mid={};s_high={};g_level=0;g_gain=int64_t(1)<<30;g_hold=0;c_level=0;c_gr=0;}
 int val(int p)const{return value_of(tinfo(p),v[p]);}
 bool active()const{return gate_on||eq_on||comp_on;}
 bool sends()const{return v[T_REV]||v[T_DLY];}
 void design(){
  low=mfx::design(mfx::LOWSHELF,100,mfx::butterworth,val(T_ELOW));
  mid=mfx::design(mfx::PEAK,val(T_EMIDF),10,val(T_EMID));
  high=mfx::design(mfx::HIGHSHELF,8000,mfx::butterworth,val(T_EHIGH));
  g_thr=mfx::db_to_l2(val(T_GTHR))+23*65536;
  g_rel=mfx::Mastering::smooth(val(T_GREL),5);   // closed (about -40 dB) by the release time
  g_att=mfx::Mastering::smooth(10,10);            // opens in about 1 ms
  c_thr=mfx::db_to_l2(val(T_CTHR))+23*65536;
  c_slope=int32_t(65536-int64_t(65536)*10/val(T_CRATIO));c_knee=mfx::db_to_l2(60);
  c_att=mfx::Mastering::smooth(val(T_CATT),10);c_rel=mfx::Mastering::smooth(val(T_CREL),1);
  c_make=mfx::db_to_l2(val(T_CMAKE));
  rev=val(T_REV);dly=val(T_DLY);
  changed=false;
 }
 int32_t computer(int32_t level)const{
  const int32_t over=level-c_thr;
  if(2*over<=-c_knee)return 0;
  if(2*over>=c_knee)return int32_t(int64_t(over)*c_slope>>16);
  const int64_t x=over+c_knee/2;
  return int32_t(x*x/(2*int64_t(c_knee))*c_slope>>16);
 }
 static int32_t mag(int32_t x){return x<0?-x:x;}
 // One Q8 sample through the gate, EQ and compressor.
 int32_t process(int32_t x){
  if(changed)design();
  if(gate_on){
   // open at once when the level passes the threshold; after 50 ms below it, close at the release rate
   g_level-=g_level>>9;const int64_t m=int64_t(mag(x));if(m>g_level)g_level=m;
   const bool over=mfx::log2q16(uint64_t(g_level)+1)>=g_thr;
   if(over)g_hold=2400;else if(g_hold)--g_hold;
   const int64_t want=over||g_hold?int64_t(1)<<30:0;
   g_gain+=int64_t(mfx::i128(want-g_gain)*(want>g_gain?g_att:g_rel)>>30);
   gate_shut=g_gain<(int64_t(1)<<29);
   x=g_gain<(int64_t(1)<<16)?0:int32_t(int64_t(x)*g_gain>>30);   // shut (below -84 dB) is silence
  }
  if(eq_on){x=mfx::run(low,s_low,x);x=mfx::run(mid,s_mid,x);x=mfx::run(high,s_high,x);}
  if(comp_on){
   const int64_t m=int64_t(mag(x))<<16;
   c_level-=int64_t(mfx::i128(c_level)*c_rel>>30);if(m>c_level)c_level=m;
   const int64_t w=int64_t(computer(mfx::log2q16(uint64_t(c_level>>16)+1)))<<16;
   if(w>c_gr)c_gr+=int64_t(mfx::i128(w-c_gr)*c_att>>30);else c_gr=w;
   const int32_t now=int32_t(c_gr>>16);if(now>gr_show)gr_show=now;
   x=clip(int64_t(x)*mfx::pow2q16(c_make-now)>>30);
  }
  return x;
 }
};

// ---- the shared reverb (Schroeder-Moorer, after "Freeverb": 8 damped combs and 4 all-passes per side) ----
constexpr int combs=8,allpasses=4;
constexpr int comb_len[combs]={1215,1293,1390,1476,1548,1623,1695,1760};   // Freeverb's, at 48 kHz
constexpr int ap_len[allpasses]={605,480,371,245};
constexpr int spread=25;                         // the right side's lines are this much longer
constexpr int comb_max=2700,ap_max=700,pre_max=4800+1,delay_max=48000*3;   // samples
struct Shared{
 uint8_t v[S_COUNT];
 bool changed;
 // designed
 int len[2][combs];int ap[2][allpasses];int32_t fb,damp,level;int pre;
 int32_t d_fb,d_damp,d_level;uint32_t d_frames,d_beat;
 // running
 int32_t cbuf[2][combs][comb_max];int cpos[2][combs];int32_t cfilt[2][combs];
 int32_t abuf[2][allpasses][ap_max];int apos[2][allpasses];
 int32_t pbuf[pre_max];int ppos;
 int32_t dbuf[2][delay_max];uint32_t dpos;int32_t dfilt[2];
 void defaults(){for(int p=0;p<S_COUNT;++p)v[p]=sinfo(p).def;changed=true;d_beat=0;clear();}
 void clear(){
  for(auto& a:cbuf)for(auto& b:a)for(auto& c:b)c=0;for(auto& a:cpos)for(auto& b:a)b=0;for(auto& a:cfilt)for(auto& b:a)b=0;
  for(auto& a:abuf)for(auto& b:a)for(auto& c:b)c=0;for(auto& a:apos)for(auto& b:a)b=0;
  for(auto& p:pbuf)p=0;ppos=0;
  for(auto& a:dbuf)for(auto& b:a)b=0;dpos=0;dfilt[0]=dfilt[1]=0;
 }
 int val(int p)const{return value_of(sinfo(p),v[p]);}
 void design(uint32_t beat_frames){
  // Room: shorter lines, quicker; Hall: longer lines, a longer tail; Plate: dense and bright.
  const int type=val(S_RTYPE);
  static const int scale[3]={85,140,100};        // percent of the comb lengths
  static const int base_fb[3]={700,780,760};     // feedback at Decay 0, thousandths
  static const int top_fb[3]={900,975,960};      // and at Decay 100
  for(int c=0;c<2;++c){
   for(int i=0;i<combs;++i){int n=comb_len[i]*scale[type]/100+(c?spread:0);len[c][i]=n<comb_max?n:comb_max;}
   for(int i=0;i<allpasses;++i){int n=ap_len[i]*scale[type]/100+(c?spread:0);ap[c][i]=n<ap_max?n:ap_max;}
  }
  fb=(base_fb[type]+(top_fb[type]-base_fb[type])*val(S_RDECAY)/100)*32768/1000;
  damp=(type==2?100:400-val(S_RTONE)*3)*32768/1000;     // Tone 100%: little damping (bright); plates stay bright
  if(damp<0)damp=0;
  level=val(S_RLEVEL)*32768/100;
  pre=val(S_RPRE)*48;if(pre>=pre_max)pre=pre_max-1;
  d_beat=beat_frames;
  uint32_t f=uint32_t(uint64_t(beat_frames)*uint32_t(val(S_DNOTE))/12);if(f<48)f=48;if(f>uint32_t(delay_max))f=delay_max;
  d_frames=f;
  d_fb=val(S_DFB)*32768/100;d_damp=(600-val(S_DTONE)*6)*32768/1000;if(d_damp<0)d_damp=0;
  d_level=val(S_DLEVEL)*32768/100;
  changed=false;
 }
 // One frame: the reverb and delay sends in (Q8 mono), their stereo returns added to l and r (Q8).
 void process(int32_t rin,int32_t din,int64_t& l,int64_t& r,bool rev_on,bool dly_on){
  if(rev_on){
   // pre-delay
   int32_t x=rin;
   if(pre){const int rd=(ppos+pre_max-pre)%pre_max;pbuf[ppos]=rin;x=pbuf[rd];ppos=(ppos+1)%pre_max;}
   const int32_t in=x>>4;                                  // Freeverb's input gain (0.015 x 4)
   for(int c=0;c<2;++c){
    int64_t acc=0;
    for(int i=0;i<combs;++i){
     int32_t* b=cbuf[c][i];int& p=cpos[c][i];
     const int32_t out=b[p];
     cfilt[c][i]=int32_t((int64_t(out)*(32768-damp)+int64_t(cfilt[c][i])*damp)>>15);
     b[p]=clip(int64_t(in)+(int64_t(cfilt[c][i])*fb>>15));
     if(++p>=len[c][i])p=0;
     acc+=out;
    }
    int32_t y=clip(acc);
    for(int i=0;i<allpasses;++i){
     int32_t* b=abuf[c][i];int& p=apos[c][i];
     const int32_t bo=b[p];
     b[p]=clip(int64_t(y)+(bo>>1));
     y=clip(int64_t(bo)-y);
     if(++p>=ap[c][i])p=0;
    }
    const int64_t w=int64_t(y)*level>>15;
    if(c)r+=w;else l+=w;
   }
  }
  if(dly_on){
   // ping-pong: the left line hears the send and the right line's repeat; the right hears the left's
   const uint32_t rd=(dpos+delay_max-d_frames)%delay_max;
   const int32_t ol=dbuf[0][rd],orr=dbuf[1][rd];
   dfilt[0]=int32_t((int64_t(ol)*(32768-d_damp)+int64_t(dfilt[0])*d_damp)>>15);
   dfilt[1]=int32_t((int64_t(orr)*(32768-d_damp)+int64_t(dfilt[1])*d_damp)>>15);
   dbuf[0][dpos]=clip(int64_t(din)+(int64_t(dfilt[1])*d_fb>>15));
   dbuf[1][dpos]=clip(int64_t(dfilt[0])*d_fb>>15);
   dpos=(dpos+1)%delay_max;
   l+=int64_t(ol)*d_level>>15;r+=int64_t(orr)*d_level>>15;
  }
 }
};

}  // namespace tfx
}  // namespace studio
#pragma GCC diagnostic pop
