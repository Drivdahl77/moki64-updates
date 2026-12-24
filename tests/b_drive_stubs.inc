#include "../kernel/press.inc"   // 0.27.0: dialog buttons press in (needs box and pointer_x)
// Host GUI tests (0.27.0): drive B: is not attached. kernel/exchange.inc has the real helpers that
// Wordsmith, Bookkeeper and Files call; these stand in for them.
#include "../kernel/zhooks.inc"
inline bool is_b_path(const char* p){return p&&p[0]&&p[1]==':'&&(p[0]=='B'||p[0]=='b'||p[0]=='Z'||p[0]=='z');}
inline unsigned drive_choices(const char*,char[3][4]){return 0;}
inline int b_kind(const char*){return 0;}
inline const char* b_read_all(const char*,uint8_t*,uint64_t,uint64_t&){return "NO FAT32 EXCHANGE DISK.";}
inline const char* b_write_all(const char*,const void*,uint32_t){return "NO FAT32 EXCHANGE DISK.";}
template<class F> bool b_list(const char*,F){return false;}
inline bool any_folder(const char* p){if(is_b_path(p))return false;if(!filesystem.mounted)return false;const int id=filesystem.resolve(p);return id>=0&&filesystem.entries()[id].kind==2;}
// kernel/storage_shell.inc owns the clock hooks that settings.inc sets (0.27.0).
inline int64_t (*utc_seconds_hook)()=nullptr;inline int64_t (*local_seconds_hook)()=nullptr;inline int64_t (*to_local_hook)(int64_t)=nullptr;
#ifndef STUDIO_HOST_TEST
// Moki Studio (apps/studio, 0.29.0) is not part of these tests; the start menu still names it.
#include "../apps/studio/icon.hpp"
void studio_launch(){}
#endif
#ifndef RUTH_HOST_TEST
// Ruth (kernel/ruth.inc) is not part of these tests; the start menu still names her.
void ruth_launch(){}
extern "C" {extern const uint8_t ruth_icon_16[16*16*4];const uint8_t ruth_icon_16[16*16*4]={};}
void ruth_flush(){}
struct CpView;void cp_paint_ruth(const CpView&){}void cp_click_ruth(const CpView&){}bool cp_key_ruth(char){return false;}void cp_leave_ruth(){}
#endif
#ifndef PLAYER_HOST_TEST
// The Player (kernel/player.inc) is not part of these tests; the start menu still names it.
void player_launch(){}
extern "C" {extern const uint8_t player_icon_16[16*16*4];const uint8_t player_icon_16[16*16*4]={};}
#endif
