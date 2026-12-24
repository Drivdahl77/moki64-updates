// Moki Studio: driver for AC'97 sound (Intel ICH and compatibles; QEMU's "-device AC97").
// Plays and records 48 kHz 16-bit stereo through the card's bus-master DMA rings.
//
// MOKI 64 runs with interrupts masked, so nothing here waits for an interrupt: the card's
// DMA runs by itself through a ring of 32 buffers, and pump_out()/pump_in(), called often
// from the desktop loop, refill (or empty) the buffers the card has finished with. A ring
// holds about a third of a second, so the desktop may be busy that long without a gap.
//
// The register access goes through `Io` (a template parameter) so the same code runs in the
// kernel (port instructions) and on the host against a simulated card (tests/studio_ac97.cpp).
#pragma once
#include <stdint.h>
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

namespace ac97 {

// Native audio bus master (NABM) registers: three boxes (PCM in, PCM out, mic) and globals.
constexpr uint16_t box_in=0x00,box_out=0x10;
constexpr uint16_t r_bdbar=0x00,r_civ=0x04,r_lvi=0x05,r_sr=0x06,r_picb=0x08,r_cr=0x0b;
constexpr uint16_t r_glob_cnt=0x2c,r_glob_sta=0x30;
constexpr uint16_t sr_dch=1,sr_celv=2,sr_lvbci=4,sr_bcis=8,sr_fifoe=16;
constexpr uint8_t cr_run=1,cr_reset=2;
constexpr uint32_t sta_codec_ready=0x100;
// Native audio mixer (NAM) registers of the codec.
constexpr uint16_t m_reset=0x00,m_master=0x02,m_headphone=0x04,m_mic=0x0e,m_line=0x10,m_pcm_out=0x18,
 m_rec_select=0x1a,m_rec_gain=0x1c,m_ext_id=0x28,m_ext_ctrl=0x2a,m_front_rate=0x2c,m_adc_rate=0x32;

constexpr unsigned ring=32;                 // buffer descriptors per direction (the hardware's limit)
constexpr unsigned buffer_frames=512;       // stereo frames per buffer: 2 KB, 10.7 ms
constexpr unsigned buffer_bytes=buffer_frames*4;

struct [[gnu::packed]] Descriptor {uint32_t address;uint16_t samples;uint16_t flags;};
static_assert(sizeof(Descriptor)==8);

// DMA memory, given by the kernel: physical addresses below 4 GB.
struct Ring {
 Descriptor* list=nullptr;uint32_t list_phys=0;            // 32 descriptors (256 bytes)
 int16_t* buffer[ring]{};uint32_t buffer_phys[ring]{};      // 32 buffers of buffer_bytes
};

// Which PCI devices this drives (class 04 subclass 01 with I/O BARs is also accepted).
inline bool known(uint16_t vendor,uint16_t device){
 if(vendor==0x8086)switch(device){case 0x2415:case 0x2425:case 0x2445:case 0x2485:case 0x24c5:case 0x24d5:case 0x266e:case 0x27de:case 0x7195:return true;default:return false;}
 if(vendor==0x10de)return device==0x01b1||device==0x006a||device==0x00da||device==0x00ea||device==0x0059;
 if(vendor==0x1022)return device==0x746d||device==0x7445;
 return false;
}

enum Input:uint8_t{input_line=0,input_mic=1};

template<class Io> struct Card {
 Io io{};
 uint16_t nam=0,nabm=0;
 bool ready=false,variable_rate=false;
 const char* error="No sound card was found.";
 Ring out{},in{};
 uint8_t out_head=0,in_head=0;              // the next buffer to refill / to take
 bool out_running=false,in_running=false;
 uint64_t out_done=0,in_done=0;             // buffers handled since the ring started
 unsigned underruns=0,overruns=0;

 // ---- setting up ----------------------------------------------------------------------------
 bool wait(auto done,unsigned tries=200000){for(unsigned n=0;n<tries;++n){if(done())return true;io.pause();}return false;}
 // nam/nabm: the I/O ports from PCI BAR0 and BAR1. The rings must already be filled in.
 bool init(uint16_t mixer,uint16_t bus_master,Input source=input_line){
  nam=mixer;nabm=bus_master;ready=false;
  if(!out.list||!in.list){error="No memory for sound buffers.";return false;}
  // Take the codec out of cold reset, interrupts off, 2 channels, 16 bits.
  io.out32(nabm+r_glob_cnt,0x00000002u);
  if(!wait([&]{return (io.in32(nabm+r_glob_sta)&sta_codec_ready)!=0;})){error="The sound card's codec did not answer.";return false;}
  io.out16(nam+m_reset,0x0000);
  for(unsigned n=0;n<2000;++n)io.pause();
  io.out16(nam+m_master,0x0000);            // 0 dB, unmuted
  io.out16(nam+m_headphone,0x0000);
  io.out16(nam+m_pcm_out,0x0808);           // 0 dB
  select_input(source);
  const uint16_t ext=io.in16(nam+m_ext_id);
  variable_rate=ext&1;
  if(variable_rate){
   io.out16(nam+m_ext_ctrl,uint16_t(io.in16(nam+m_ext_ctrl)|1));
   io.out16(nam+m_front_rate,48000);io.out16(nam+m_adc_rate,48000);
  }
  // Without variable rate the codec runs at 48 kHz, which is what Moki Studio uses.
  for(unsigned i=0;i<ring;++i){
   out.list[i]={out.buffer_phys[i],uint16_t(buffer_frames*2),0};
   in.list[i]={in.buffer_phys[i],uint16_t(buffer_frames*2),0};
  }
  reset_box(box_out);reset_box(box_in);
  ready=true;error=nullptr;return true;
 }
 // Recording source and level: line in (QEMU feeds the computer's input here) or microphone.
 void select_input(Input source){
  io.out16(nam+m_rec_select,source==input_mic?0x0000:0x0404);
  io.out16(nam+m_rec_gain,0x0000);           // 0 dB, unmuted
  io.out16(nam+m_line,0x0808);               // 0 dB, unmuted
  io.out16(nam+m_mic,0x0008);                // 0 dB, unmuted, no +20 dB boost
 }
 void reset_box(uint16_t box){
  io.out8(nabm+box+r_cr,0);
  wait([&]{return (io.in16(nabm+box+r_sr)&sr_dch)!=0;},20000);
  io.out8(nabm+box+r_cr,cr_reset);
  wait([&]{return (io.in8(nabm+box+r_cr)&cr_reset)==0;},20000);
  io.out16(nabm+box+r_sr,uint16_t(sr_lvbci|sr_bcis|sr_fifoe));
 }
 void run_box(uint16_t box,const Ring& r){
  io.out32(nabm+box+r_bdbar,r.list_phys);
  io.out8(nabm+box+r_lvi,uint8_t(ring-1));
  io.out8(nabm+box+r_cr,cr_run);
 }

 // ---- playing -----------------------------------------------------------------------------------
 // fill(int16_t* stereo,unsigned frames) supplies the next audio each time a buffer is free.
 template<class Fill> void start_out(Fill fill){
  if(!ready)return;
  reset_box(box_out);
  for(unsigned i=0;i<ring;++i)fill(out.buffer[i],buffer_frames);
  out_head=0;out_done=0;run_box(box_out,out);out_running=true;
 }
 void stop_out(){if(out_running){reset_box(box_out);out_running=false;}}
 // Returns false when the card ran dry (an underrun); the caller decides how to restart.
 template<class Fill> bool pump_out(Fill fill){
  if(!out_running)return true;
  if(io.in16(nabm+box_out+r_sr)&sr_dch){++underruns;out_running=false;return false;}
  const uint8_t civ=io.in8(nabm+box_out+r_civ)&(ring-1);
  while(out_head!=civ){
   fill(out.buffer[out_head],buffer_frames);
   io.out8(nabm+box_out+r_lvi,out_head);
   out_head=uint8_t((out_head+1)&(ring-1));++out_done;
  }
  io.out16(nabm+box_out+r_sr,uint16_t(sr_lvbci|sr_bcis|sr_fifoe));
  return true;
 }
 // Stereo frames the card has played since start_out (to the nearest few samples).
 uint64_t out_position(){
  if(!out_running)return out_done*buffer_frames;
  const uint8_t civ=io.in8(nabm+box_out+r_civ)&(ring-1);
  const uint16_t left=io.in16(nabm+box_out+r_picb);       // samples still to play in buffer civ
  const unsigned waiting=(civ-out_head)&(ring-1);          // finished, not yet refilled
  const unsigned inside=left/2>buffer_frames?0:buffer_frames-left/2;
  return (out_done+waiting)*buffer_frames+inside;
 }

 // ---- recording ---------------------------------------------------------------------------------
 void start_in(){
  if(!ready)return;
  reset_box(box_in);in_head=0;in_done=0;run_box(box_in,in);in_running=true;
 }
 void stop_in(){if(in_running){reset_box(box_in);in_running=false;}}
 // take(const int16_t* stereo,unsigned frames) gets each filled buffer, in order.
 // Returns false when the card overran the ring (audio was lost).
 template<class Take> bool pump_in(Take take){
  if(!in_running)return true;
  if(io.in16(nabm+box_in+r_sr)&sr_dch){++overruns;in_running=false;return false;}
  const uint8_t civ=io.in8(nabm+box_in+r_civ)&(ring-1);
  while(in_head!=civ){
   take(static_cast<const int16_t*>(in.buffer[in_head]),buffer_frames);
   io.out8(nabm+box_in+r_lvi,in_head);
   in_head=uint8_t((in_head+1)&(ring-1));++in_done;
  }
  io.out16(nabm+box_in+r_sr,uint16_t(sr_lvbci|sr_bcis|sr_fifoe));
  return true;
 }
 // Both directions from the same instant, so recorded frame k lines up with played frame k.
 template<class Fill> void start_both(Fill fill){
  if(!ready)return;
  reset_box(box_out);reset_box(box_in);
  for(unsigned i=0;i<ring;++i)fill(out.buffer[i],buffer_frames);
  out_head=in_head=0;out_done=in_done=0;
  io.out32(nabm+box_out+r_bdbar,out.list_phys);io.out8(nabm+box_out+r_lvi,uint8_t(ring-1));
  io.out32(nabm+box_in+r_bdbar,in.list_phys);io.out8(nabm+box_in+r_lvi,uint8_t(ring-1));
  io.out8(nabm+box_out+r_cr,cr_run);io.out8(nabm+box_in+r_cr,cr_run);
  out_running=in_running=true;
 }
 void stop(){stop_out();stop_in();}
};

} // namespace ac97
#pragma GCC diagnostic pop
