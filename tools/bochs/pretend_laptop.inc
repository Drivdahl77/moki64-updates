// For MOKI 64's tests: the battery, the charger and the screen's brightness of Joe's laptop (Lenovo IdeaPad L340), inside Bochs. tools/bochs/laptop.patch puts it into
// bochs/iodev/devices.cc. On when MOKI_LAPTOP names a folder with:  dsdt.bin (the laptop's DSDT), ram (255 bytes, the helper chip's memory; read again at every look),
// and, when a key is to be pressed, event (one byte: 17 darker, 18 brighter).  It writes screen.log: every write to the graphics chip, and "BAD" for one that is not right.
#include <string>
static std::string pl_dir;static Bit32u pl_cntl=0xc000ca95,pl_period=0x000c0ee1,pl_lock=0;static Bit8u pl_out=0;static bool pl_full=false,pl_asked=false;static std::string pl_table;
static std::string pl_file(const char*n){std::string s;if(FILE*f=fopen((pl_dir+"/"+n).c_str(),"rb")){char b[4096];size_t k;while((k=fread(b,1,sizeof b,f))>0)s.append(b,k);fclose(f);}return s;}
static void pl_log(const char*w,Bit32u a,Bit32u v){if(FILE*f=fopen((pl_dir+"/screen.log").c_str(),"a")){fprintf(f,"%s %05x=%08x\n",w,a,v);fclose(f);}}
static bool pl_ec_read(bx_phy_address a,unsigned len,void*d,void*){std::string r=pl_file("ram");for(unsigned i=0;i<len;++i){size_t o=size_t(a-0xff000400)+i;((Bit8u*)d)[i]=o<r.size()?Bit8u(r[o]):0xff;}return true;}
static bool pl_ec_write(bx_phy_address a,unsigned,void*,void*){pl_log("BAD helper chip written",Bit32u(a),0);return true;}
static bool pl_t_read(bx_phy_address a,unsigned len,void*d,void*){for(unsigned i=0;i<len;++i){size_t o=size_t(a-0xff020000)+i;((Bit8u*)d)[i]=o<pl_table.size()?Bit8u(pl_table[o]):0;}return true;}
static bool pl_t_write(bx_phy_address,unsigned,void*,void*){return true;}
static bool pl_g_read(bx_phy_address a,unsigned len,void*d,void*){Bit32u o=Bit32u(a-0xfe900000),v=0;if(len!=4)pl_log("BAD size",o,len);if(o==0x17520)v=pl_cntl;else if(o==0x17528)v=pl_period;else if(o==0x1752c)v=pl_lock;else pl_log("BAD read",o,0);memcpy(d,&v,len<4?len:4);return true;}
static bool pl_g_write(bx_phy_address a,unsigned len,void*d,void*){Bit32u o=Bit32u(a-0xfe900000),v=0;memcpy(&v,d,len<4?len:4);
 if(o==0x17520&&(pl_lock&1)&&(v>>16)==0xc000&&(v&0xffff)<=0xee10&&(v&0xffff)>=0xbe7)pl_cntl=v,pl_log("cntl",o,v);else if(o==0x1752c)pl_lock=v;else pl_log("BAD write",o,v);return true;}
static Bit32u pl_port_read(void*,Bit32u a,unsigned){if(a==0x62){pl_full=false;return pl_out;}bool ev=!pl_file("event").empty();return (pl_full?1u:0u)|(ev?0x20u:0u);}
static void pl_port_write(void*,Bit32u a,Bit32u v,unsigned){if(a==0x66&&v==0x84){std::string e=pl_file("event");pl_out=e.empty()?0:Bit8u(e[0]);pl_full=true;remove((pl_dir+"/event").c_str());}else pl_log("BAD port",a,v);}
static bool pl_on(){return !pl_dir.empty();}
static void pl_start(void*self){const char*p=getenv("MOKI_LAPTOP");if(!p)return;pl_dir=p;pl_table=pl_file("dsdt.bin");
 DEV_register_memory_handlers(self,pl_ec_read,pl_ec_write,0xff000400,0xff0004ff);DEV_register_memory_handlers(self,pl_t_read,pl_t_write,0xff020000,0xff02ffff);DEV_register_memory_handlers(self,pl_g_read,pl_g_write,0xfe900000,0xfe97ffff);
 bx_devices.register_io_read_handler(self,pl_port_read,0x62,"pretend laptop",7);bx_devices.register_io_read_handler(self,pl_port_read,0x66,"pretend laptop",7);bx_devices.register_io_write_handler(self,pl_port_write,0x62,"pretend laptop",7);bx_devices.register_io_write_handler(self,pl_port_write,0x66,"pretend laptop",7);}
// The BIOS's own FADT is pointed at the laptop's DSDT once it is there.
static void pl_tables(){Bit32u top=Bit32u(bx_devices.mem->get_memory_len());static Bit8u b[0x20000];Bit32u at=top-0x20000;for(unsigned q=0;q<sizeof b;q+=4096)bx_devices.mem->dmaReadPhysicalPage(at+q,4096,b+q);
 for(unsigned i=0;i+256<sizeof b;i+=4)if(!memcmp(b+i,"FACP",4)){Bit32u len=b[i+4]|b[i+5]<<8;if(len<116||len>300)continue;const Bit32u d=0xff020000;memcpy(b+i+40,&d,4);if(len>=148){memcpy(b+i+140,&d,4);memset(b+i+144,0,4);}b[i+9]=0;Bit8u s=0;for(unsigned k=0;k<len;++k)s+=b[i+k];b[i+9]=Bit8u(-s);bx_devices.mem->dmaWritePhysicalPage(at+i,len,b+i);return;}}
static Bit32u pl_config(Bit8u reg,unsigned len){Bit32u v=0;const Bit8u r=reg&0xfc;if(r==0){v=0x15d81002;pl_tables();}else if(r==4)v=0x00000007;else if(r==8)v=0x030000c4;else if(r==0x24)v=0xfe900000;else if(r==0x2c)v=0x380417aa;v>>=8*(reg&3);return len==1?v&0xff:len==2?v&0xffff:v;}
