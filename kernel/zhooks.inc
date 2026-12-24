// 0.52.0: Z: (the Dell) goes through these hooks, which smb_shell.inc fills in; until then Z: is simply not there.
struct ZHooks{
 bool (*mounted)()=nullptr;
 int (*kind)(const char*)=nullptr;                                                    // 0 nothing, 1 file, 2 folder
 const char* (*read_all)(const char*,uint8_t*,uint64_t,uint64_t&)=nullptr;
 const char* (*write_all)(const char*,const void*,uint32_t)=nullptr;
 bool (*list)(const char*,void*,bool(*)(void*,const char*,bool,uint32_t))=nullptr;
 const char* (*remove)(const char*,bool)=nullptr;                                     // file or empty folder
 const char* (*make_dir)(const char*)=nullptr;
 const char* (*rbegin)(const char*,uint64_t&)=nullptr;                                    // 0.66.45: a file read in pieces
 const char* (*rchunk)(uint8_t*,uint32_t,uint32_t&)=nullptr;
 const char* (*rend)()=nullptr;
 uint64_t (*size)(const char*)=nullptr;                                                  // 0.66.44: how big a file on Z: is (0 if it cannot be opened)
 const char* (*wbegin)(const char*)=nullptr;                                          // 0.66.41: a file written in pieces (Studio saves to Z: in the background)
 const char* (*wchunk)(const void*,uint32_t)=nullptr;
 const char* (*wend)()=nullptr;
};
ZHooks zhooks;
ZHooks dhooks;                                                                        // 0.84.2: the same calls for D:, the disc drive (kernel/optical.inc). is_z_path is true for both.
bool is_d_path(const char* p){return p&&p[0]&&p[1]==':'&&jfs::fold(p[0])=='D';}
bool is_z_path(const char* p){return p&&p[0]&&p[1]==':'&&(jfs::fold(p[0])=='Z'||jfs::fold(p[0])=='D');}
ZHooks& hooks(const char* p){return is_d_path(p)?dhooks:zhooks;}
bool z_mounted(){return zhooks.mounted&&zhooks.mounted();}
bool d_mounted(){return dhooks.mounted&&dhooks.mounted();}
bool hook_up(const char* p){return is_d_path(p)?d_mounted():z_mounted();}
const char* hook_off(const char* p){return is_d_path(p)?"There is no disc in D:.":"Z: is not connected.";}
// The top of the drive a path is on: "B:\\" or "Z:\\".
inline const char* drive_root(const char* p){return is_d_path(p)?"D:\\":is_z_path(p)?"Z:\\":"B:\\";}
