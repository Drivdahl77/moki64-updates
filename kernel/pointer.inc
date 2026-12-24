// Polling i8042 auxiliary device with optional IntelliMouse wheel packets.
int pointer_speed_halves=2,pointer_rem_x=0,pointer_rem_y=0;
int pointer_x=160,pointer_y=160;unsigned pointer_buttons=0,pointer_generation=0;
bool key_held[256]{};   // 0.74.0: which keys are down now (scan code, +128 for the grey ones); the games ask for it (call 107)
bool pointer_ready=false,key_ctrl=false,key_alt=false,key_shift=false;
unsigned pointer_packet_size=3;
int pointer_wheel=0;
bool pointer_reverse_wheel=false;   // the Control Panel's "Reverse the scroll wheel"
void pointer_byte(uint8_t b){
 static uint8_t packet[4];static unsigned at=0;
 if(!at&&!(b&8))return;
 packet[at++]=b;if(at!=pointer_packet_size)return;at=0;
 if(pointer_packet_size==4){
  // Standard IntelliMouse (ID 3) reports a signed wheel byte, negative when the wheel turns
  // up (away from you). MOKI uses positive for up everywhere, so flip it here, once.
  const int raw=packet[3]<128?int(packet[3]):int(packet[3])-256;
  pointer_wheel=pointer_reverse_wheel?raw:-raw;
 }
 // Motion overflow invalidates the deltas, but the buttons are still valid.
 pointer_buttons=packet[0]&7;++pointer_generation;
 if(packet[0]&0xc0)return;
 int dx=int(packet[1])-((packet[0]&16)?256:0);
 int dy=int(packet[2])-((packet[0]&32)?256:0);
 // The Control Panel's pointer speed, in halves (2 = as the mouse reports), keeping the remainders.
 const int sx=dx*pointer_speed_halves+pointer_rem_x,sy=dy*pointer_speed_halves+pointer_rem_y;
 dx=sx/2;dy=sy/2;pointer_rem_x=sx-dx*2;pointer_rem_y=sy-dy*2;
 pointer_x+=dx;pointer_y-=dy;
 if(pointer_x<0)pointer_x=0;if(pointer_y<0)pointer_y=0;
 if(pointer_x>=int(fb->width))pointer_x=int(fb->width)-1;
 if(pointer_y>=int(fb->height))pointer_y=int(fb->height)-1;
}
int mouse_reply(){
 for(unsigned n=0;n<1000000;++n){
  const uint8_t status=in(0x64);
  if((status&0x21)==0x21){
   const uint8_t reply=in(0x60);
   return status&0xc0?-1:reply;
  }
  // Keyboard scanning is paused while we negotiate with the auxiliary device.
  if(status&1)(void)in(0x60);
 }
 return -1;
}
bool mouse_ack(uint8_t value){
 if(!wait_input())return false;out(0x64,0xd4);
 if(!wait_input())return false;out(0x60,value);
 return mouse_reply()==0xfa;
}
void pointer_init(){
 kbd_command(0xad);
 if(wait_input()){out(0x64,0xa8);}
 if(mouse_ack(0xf6)){
  int id=-1;
  if(mouse_ack(0xf3)&&mouse_ack(200)&&mouse_ack(0xf3)&&mouse_ack(100)&&
     mouse_ack(0xf3)&&mouse_ack(80)&&mouse_ack(0xf2))id=mouse_reply();
  if(id==3)pointer_packet_size=4;
  // After an incomplete negotiation, reset before assuming standard framing.
  const bool known_format=id==3||id==0||
      (mouse_ack(0xff)&&mouse_reply()==0xaa&&mouse_reply()==0);
  pointer_ready=known_format&&mouse_ack(0xf4);
 }
 kbd_command(0xae);
 log(pointer_ready?"POINTER: PS/2 ready\n":"POINTER: unavailable; keyboard recovery enabled\n");
 if(pointer_ready&&pointer_packet_size==4)log("POINTER: PS/2 wheel enabled\n");
}

// The pointer's hotspot is the upper-left tip.
constexpr unsigned pointer_width=19,pointer_height=21;
constexpr const char* pointer_shape[]={
 "W",
 "WW",
 "WBW",
 "WBBW",
 "WBBBW",
 "WBBBBW",
 "WBBBBBW",
 "WBBBBBBW",
 "WBBBBBBBW",
 "WBBBBBBBBW",
 "WBBBBBBBBBW",
 "WBBBBBBBBBBW",
 "WBBBBBBBBBBBW",
 "WBBBBBBWWWWWWW",
 "WBBBWBBW",
 "WBBW.WBBW",
 "WBW..WBBW",
 "WW....WBBW",
 "W.....WBBW",
 ".......WW",
 ""
};
// 0.66.37: over a misspelled word in Wordsmith the pointer is a paw (a pad and four toes), centered on the pointer. The Wordsmith program says
// so (the hover answer has bit 2 set; kernel/ws.inc sets this flag).
unsigned pointer_paw_bits=0;   // bit 0 Wordsmith, bit 1 the Browser (over a link)
constexpr int paw_reach=10;   // how far the paw reaches from the pointer on every side (kernel/desktop.inc restores that much)
void paint_paw(){
 struct Blob{int x,y,r;};
 constexpr Blob blobs[]={{0,2,4},{-6,-2,2},{-3,-6,2},{3,-6,2},{6,-2,2}};
 for(int dy=-paw_reach;dy<=paw_reach;++dy)for(int dx=-paw_reach;dx<=paw_reach;++dx){
  int level=0;   // 2 = fill, 1 = outline
  for(const Blob& b:blobs){const int ex=dx-b.x,ey=dy-b.y,d=ex*ex+ey*ey;if(d<=b.r*b.r){level=2;break;}if(d<=(b.r+1)*(b.r+1))level=1;}
  const int px=pointer_x+dx,py=pointer_y+dy;
  if(level&&px>=0&&py>=0)rect(unsigned(px),unsigned(py),1,1,level==2?0x000000:0xffffff);
 }
}
// 0.66.66: over the page in a print preview the pointer is a magnifying glass (bit 1 = Wordsmith, bit 2 = Bookkeeper). The lens is
// centered on the pointer, so a click lands in the middle of it.
unsigned pointer_lens_bits=0;
void paint_lens(){
 for(int dy=-8;dy<=12;++dy)for(int dx=-8;dx<=12;++dx){
  const int d2=dx*dx+dy*dy;
  int level=0;                                     // 2 = black, 1 = white halo, 0 = leave the page showing through
  if(d2>=25&&d2<=36)level=2;                       // the rim
  else if(d2>36&&d2<=49)level=1;                   // halo outside the rim
  else if(d2>=16&&d2<25)level=1;                   // halo inside the rim
  const int t=dx-dy;                               // the handle: a diagonal from the rim to the lower right
  if(dx>=4&&dy>=4&&dx<=12&&dy<=12){if(t>=-1&&t<=1)level=2;else if(t>=-2&&t<=2&&level!=2)level=1;}
  const int px=pointer_x+dx,py=pointer_y+dy;
  if(px<0||py<0)continue;
  if(level==2)rect(unsigned(px),unsigned(py),1,1,0x000000);
  else if(level==1)rect(unsigned(px),unsigned(py),1,1,0xffffff);
 }
}
void paint_pointer(){
 if(pointer_lens_bits){paint_lens();return;}
 if(pointer_paw_bits){paint_paw();return;}
 for(unsigned y=0;y<pointer_height;++y){
  for(unsigned x=0;pointer_shape[y][x];++x){
   const char pixel=pointer_shape[y][x];
   if(pixel!='.')rect(unsigned(pointer_x)+x,unsigned(pointer_y)+y,1,1,
                      pixel=='W'?0xffffff:0x000000);
  }
 }
}
