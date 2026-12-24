// Host test of the touchpad look/capture code (kernel/i2c.inc). A small simulated DesignWare I2C controller
// with a simulated HID-over-I2C touchpad at address 0x15 plays the hardware. It checks the driver's own logic
// (FIFO handling, NACK handling, descriptor decoding, power-on/reset, report capture); it cannot prove the
// real chip agrees with the model.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <deque>
#include "../include/perf.hpp"
#define I2C_HOST_TEST 1
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
uint64_t tsc_per_ms=300000;
std::string output;
void say(const char* s){output+=s;}
void number(uint64_t n){output+=std::to_string(n);}
void hex_text(uint32_t v,unsigned digits,char* out){for(unsigned i=0;i<digits;++i)out[i]="0123456789ABCDEF"[(v>>(4*(digits-1-i)))&15];out[digits]=0;}
uint64_t map_mmio(uint64_t phys,uint64_t){return phys;}
void log(const char*){}
struct Fb{unsigned width,height;};Fb fbs{1366,768};Fb* fb=&fbs;
int pointer_x=100,pointer_y=100,pointer_speed_halves=2;unsigned pointer_buttons=0,pointer_generation=0;
int sim_dx=-3,sim_dy=2;unsigned sim_buttons=0;

// ---- the simulated controller and touchpad ----
unsigned dev_addr=0x15;
bool enabled=false,abort_flag=false,powered=false,reset_pending=false;
uint32_t tar=0,abort_src=0;
std::deque<uint8_t> rxq;std::vector<uint8_t> wbuf,resp;unsigned resp_i=0;
unsigned pending_reports=0,gpio_calls=0,reports_sent=0;bool in_read=false;
uint8_t rdesc_bytes[64];
void build_response(){
 resp.clear();resp_i=0;
 if(wbuf.size()==2){
  const unsigned reg=wbuf[0]|(wbuf[1]<<8);
  if(reg==0x0001){const uint8_t d[30]={30,0,0x00,0x01,64,0,0x02,0,0x03,0,0x22,0,0x04,0,0x22,0,0x05,0,0x06,0,0xF3,0x04,0x00,0x30,1,0,0,0,0,0};resp.assign(d,d+30);}
  else if(reg==0x0002)resp.assign(rdesc_bytes,rdesc_bytes+64);
 }else if(wbuf.empty()){
  if(reset_pending){resp={0,0};reset_pending=false;}
  else if(pending_reports){--pending_reports;++reports_sent;resp={11,0,1,uint8_t(sim_buttons),uint8_t(sim_dx),uint8_t(sim_dy),0,0,0,0,0};resp.resize(34,0);}
  else resp.assign(32,0);
 }
}
void finish_write(){
 if(wbuf.size()==4&&wbuf[0]==0x05&&wbuf[1]==0x00){if(wbuf[3]==0x08)powered=(wbuf[2]==0);if(wbuf[3]==0x01){CHECK(powered);reset_pending=true;}}
 wbuf.clear();
}
uint32_t sim_read(uint32_t off){
 switch(off){
  case 0xFC:return 0x44570140u;case 0xF8:return 0x3230312au;case 0xF4:return (15u<<16)|(15u<<8);
  case 0x9C:return enabled?1:0;case 0x74:return 0;case 0x78:return uint32_t(rxq.size());
  case 0x34:return abort_flag?0x40u:0;case 0x80:return abort_src;case 0x54:abort_flag=false;return 0;case 0x40:return 0;case 0x70:return 0;
  case 0x00:return 0;case 0x14:case 0x18:case 0x1C:case 0x20:return 0;
  case 0x10:{CHECK(!rxq.empty());uint8_t v=rxq.front();rxq.pop_front();return v;}
 }
 return 0;
}
void sim_write(uint32_t off,uint32_t v){
 switch(off){
  case 0x6C:enabled=v&1;if(!enabled){rxq.clear();wbuf.clear();abort_flag=false;in_read=false;}break;
  case 0x04:CHECK(!enabled);tar=v;break;
  case 0x10:{
   CHECK(enabled);
   if(abort_flag)break;
   if(tar!=dev_addr){abort_flag=true;abort_src=1;break;}
   if(v&0x100){
    if(!in_read){build_response();in_read=true;}
    CHECK(rxq.size()<16);
    rxq.push_back(resp_i<resp.size()?resp[resp_i]:0);++resp_i;
    if(v&0x200)in_read=false;
   }else{
    wbuf.push_back(uint8_t(v));
    if(v&0x200)finish_write();
   }
   break;
  }
 }
}
uint32_t sim_gpio(uint32_t off){
 (void)off;++gpio_calls;
 if(gpio_calls%40==0)pending_reports=1;
 return pending_reports?0u:(1u<<16);
}
#include "../kernel/i2c.inc"

int main(){
 for(unsigned i=0;i<64;++i)rdesc_bytes[i]=uint8_t(i*3+1);
 // 1. the touchpad answers at 0x15
 cmd_touchpad();
 CHECK(output.find("TYPE 44570140")!=std::string::npos);
 CHECK(output.find("ADDRESSES THAT ANSWER: 15")!=std::string::npos);
 CHECK(output.find("HID DESCRIPTOR AT ADDRESS 15, REGISTER 0001")!=std::string::npos);
 CHECK(output.find("VENDOR 04F3, PRODUCT 3000")!=std::string::npos);
 CHECK(output.find("REPORT DESCRIPTOR 64 BYTES AT 0002, INPUT AT 0003 MAX 34, COMMAND AT 0005")!=std::string::npos);
 CHECK(output.find("REPORT DESCRIPTOR BYTES:\n01 04 07 0A")!=std::string::npos);
 CHECK(output.find("RESET ANSWER: 00 00")!=std::string::npos);
 CHECK(powered);
 CHECK(output.find("WAITING FOR THE ATTENTION LINE: REPORTS ")!=std::string::npos);
 CHECK(output.find("READING WITHOUT WAITING: REPORTS ")!=std::string::npos);
 CHECK(output.find("0B 00 01 00 FD 02")!=std::string::npos);
 CHECK(reports_sent>=2);
 CHECK(output.find("DONE. SEND PHOTOS")!=std::string::npos);
 // 1b. the look command leaves the working driver running; it moves the pointer
 CHECK(i2cx::pad.active);
 CHECK(output.find("")!=std::string::npos);
 {
  pointer_x=500;pointer_y=300;sim_dx=-3;sim_dy=2;sim_buttons=0;
  const unsigned before=pointer_generation;
  pending_reports=1;
  i2cx::pad_tick();
  CHECK(pointer_x==497);CHECK(pointer_y==302);CHECK(pointer_generation==before+1);CHECK(pointer_buttons==0);
  sim_buttons=1;sim_dx=0;sim_dy=0;pending_reports=1;
  i2cx::pad_tick();
  CHECK(pointer_buttons==1);CHECK(i2cx::pad.clicks==1);
  sim_buttons=0;pending_reports=1;i2cx::pad_tick();CHECK(pointer_buttons==0);
  // a report with a huge move stays on the screen
  pointer_x=2;pointer_y=2;sim_dx=-100;sim_dy=-100;pending_reports=1;i2cx::pad_tick();CHECK(pointer_x==0&&pointer_y==0);
  // nothing waiting: the tick does no reading
  const uint64_t seen=i2cx::pad.reports;pending_reports=0;i2cx::pad_tick();CHECK(i2cx::pad.reports==seen);
 }
 // 2. nothing answers: the code must say so and stop
 output.clear();dev_addr=0x55;i2cx::hid=i2cx::Hid();
 // 0x55 is inside the scanned range, so move the device out of it
 dev_addr=0x7E;
 cmd_touchpad();
 CHECK(output.find("ADDRESSES THAT ANSWER: NONE.")!=std::string::npos);
 // 3. the driver gives up cleanly when the touchpad is not there
 dev_addr=0x7E;
 CHECK(!i2cx::pad_init());CHECK(!i2cx::pad.active);
 touchpad_status();
 CHECK(output.find("TOUCHPAD: TOUCHPAD DID NOT ANSWER AT ADDRESS 15")!=std::string::npos);
 printf("I2C touchpad tests passed: %d checks\n",checks);
 return 0;
}
