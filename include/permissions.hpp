// MOKI 64 0.66.54 (step 3: the list can also come from the file C:\APPS\PERMS.TXT, see parse() below). 0.66.52: what each program may ask the kernel for.
// Every call a program makes (int 0x80, see apps/user/sys.h) belongs to one kind of permission, or to none: the calls every program needs
// to draw its window, ask the time of day in ticks, and leave. A program is allowed some kinds, and no others. In this release the table is
// only written down and checked by the tests (tests/check_permissions.py: every call a program's code can make must be one it is allowed).
// The next step is for the kernel to refuse the rest.
#pragma once
#include <stdint.h>
namespace perm{
enum Kind:uint32_t{
 None=0,
 Clipboard=1u<<0,      // 7, 8, 35, 36: copy and paste
 Files=1u<<1,          // 11, 12, 20 to 29, 53, 54, 83: read, write, list, make and remove files and folders (the kernel still applies the person's own file rules)
 FileManager=1u<<2,    // 64 to 69, 82: drives, selecting and copying, labels: the Files program
 Print=1u<<3,          // 31 to 34: printing
 Network=1u<<4,        // 56 to 63: names, web pages
 HomeNetwork=1u<<5,    // 70 to 75: devices at home
 ServerFiles=1u<<6,    // 91 to 96: files on the Z: server
 Sound=1u<<7,          // 38 to 43, 49 to 52, 117, 118: the sound card
 Memory=1u<<8,         // 44 to 48, 55: big blocks of memory for sound
 Settings=1u<<9,       // 76 to 81, 84 to 87, 102 to 104: the settings pages and Ruth
 Background=1u<<10,    // 88 to 90: a second thread that runs while the window waits
 Console=1u<<11,       // 97 to 101: the Console window's commands
 Clock=1u<<12,         // 105: the time of day
 DellLink=1u<<13       // 119: 0.108.0: the Dell Browser's one connection, which MOKI makes for it (it cannot choose where to)
};
constexpr unsigned kind_count=14;
constexpr const char* kind_names[kind_count]={"Clipboard","Files","File manager","Print","Internet","Home network","Server files (Z:)","Sound","Big memory","Settings","Background thread","Console","Clock","Dell Browser link"};
constexpr uint32_t unknown=0xffffffffu;   // a call number nobody has been given
// The kind a call needs: None for the calls every program may make.
constexpr uint32_t for_call(unsigned n){
 if(n<=6||n==9||n==10||(n>=13&&n<=18)||n==30||n==37||(n>=107&&n<=110)||n==112||n==113||n==120||n==121)return None;   // 107, 108: a held key and the engine sound, for games; 120, 121: a game's own score file
 if(n==7||n==8||n==35||n==36)return Clipboard;
 if(n==11||n==12||(n>=20&&n<=29)||n==53||n==54||n==83)return Files;
 if((n>=64&&n<=69)||n==82||n==115||n==116)return FileManager;
 if(n>=31&&n<=34)return Print;
 if((n>=56&&n<=63)||n==106)return Network;
 if(n>=70&&n<=75)return HomeNetwork;
 if(n>=91&&n<=96)return ServerFiles;
 if((n>=38&&n<=43)||(n>=49&&n<=52)||n==117||n==118)return Sound;   // 117, 118: the Player's equalizer
 if((n>=44&&n<=48)||n==55)return Memory;
 if((n>=76&&n<=81)||(n>=84&&n<=87)||(n>=102&&n<=104))return Settings;
 if(n>=88&&n<=90)return Background;
 if(n>=97&&n<=101)return Console;
 if(n==105||n==111)return Clock;
 if(n==119)return DellLink;
 return unknown;
}
struct Entry{const char* name;uint32_t allowed;};
// One line per program (the names are the program file names without .APP; a program's slot is where the kernel runs it).
constexpr Entry table[]={
 {"CALC",Clipboard},
 {"SOLITAIRE",None},
 {"CONSOLE",Clipboard|Console},
 {"EDIT",Clipboard|Files},
 {"WORDSMITH",Clipboard|Files|Print},
 {"BOOKKEEPER",Clipboard|Files|Print},
 {"PLAYER",Files|Sound},
 {"STUDIO",Clipboard|Files|Sound|Memory|Background|ServerFiles},
 {"BROWSER",Clipboard|Files|Network},
 {"BROWSER2",Clipboard|Files|Network},   // the second Browser window
 {"FILES",Files|FileManager},
 {"LAN",Clipboard|Files|HomeNetwork},
 {"SETTINGS",Clipboard|Files|Settings},
 {"SAVER",Clock},
 {"MOKICODE",Clipboard|Files|Clock},      // 0.95.0: 112 and 113 are only for it (kernel/myprog.inc)
 {"DELL",Background|DellLink},             // 0.108.0: the Dell Browser (kernel/remote.inc)
 {"PROGRAM",Clipboard|Files|Clock},       // 0.93.0: any program made with the toolkit (kernel/myprog.inc)
};
constexpr unsigned table_count=sizeof table/sizeof table[0];
constexpr unsigned slot_count=19;
// Which program lives in which slot (kernel/userland.inc: the order the programs were added). The slots with no name (the two test programs
// that count in the background) may only draw, log and quit.
constexpr const char* slot_names[slot_count]={"CALC","SOLITAIRE","","EDIT","WORDSMITH","BOOKKEEPER","PLAYER","STUDIO","BROWSER","FILES","LAN","SETTINGS","","CONSOLE","SAVER","BROWSER2","PROGRAM","MOKICODE","DELL"};
constexpr bool same_name(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
// The built-in list for a slot (the table above).
constexpr uint32_t builtin_in_slot(unsigned slot){
 if(slot>=slot_count||!slot_names[slot][0])return None;
 for(unsigned i=0;i<table_count;++i)if(same_name(table[i].name,slot_names[slot]))return table[i].allowed;
 return None;
}
// 0.66.54: the file C:\APPS\PERMS.TXT, one line per program: NAME=KIND,KIND   (# starts a comment). A program named in the file uses the file's list
// in place of the built-in one; a program not named keeps the built-in list. Words are not case sensitive.
constexpr const char* kind_words[kind_count]={"CLIPBOARD","FILES","FILEMANAGER","PRINT","INTERNET","HOMENETWORK","SERVERFILES","SOUND","BIGMEMORY","SETTINGS","BACKGROUND","CONSOLE","CLOCK","DELLLINK"};
inline uint32_t file_allowed[slot_count]={};
inline bool file_set[slot_count]={};
inline unsigned file_programs=0,file_bad=0;     // how many lines took effect, how many were not understood (and ignored)
inline char file_first_bad[48]={};
inline char up(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool word_is(const char* a,unsigned n,const char* w){unsigned i=0;for(;i<n;++i)if(!w[i]||up(a[i])!=w[i])return false;return !w[i];}
inline void note_bad(const char* line,unsigned n){++file_bad;if(!file_first_bad[0]){unsigned i=0;for(;i<n&&i+1<sizeof file_first_bad;++i)file_first_bad[i]=line[i]=='\r'?' ':line[i];file_first_bad[i]=0;}}
// Reads the text of the file. Anything that is not understood (an unknown program, an unknown word) leaves that whole line out.
inline void parse(const char* t,unsigned n){
 for(unsigned i=0;i<slot_count;++i){file_set[i]=false;file_allowed[i]=0;}
 file_programs=file_bad=0;file_first_bad[0]=0;
 unsigned at=0;
 while(at<n){
  unsigned e=at;while(e<n&&t[e]!='\n')++e;
  const char* line=t+at;unsigned len=e-at;at=e+1;
  while(len&&(line[len-1]=='\r'||line[len-1]==' '))--len;
  unsigned h=0;while(h<len&&line[h]==' ')++h;
  if(h==len||line[h]=='#')continue;
  unsigned eq=h;while(eq<len&&line[eq]!='=')++eq;
  if(eq==len){note_bad(line+h,len-h);continue;}
  unsigned ne=eq;while(ne>h&&line[ne-1]==' ')--ne;
  int slot=-1;for(unsigned s=0;s<slot_count;++s)if(slot_names[s][0]&&word_is(line+h,ne-h,slot_names[s]))slot=int(s);
  if(slot<0){note_bad(line+h,len-h);continue;}
  uint32_t k=0;bool ok=true;unsigned p=eq+1;
  while(p<len&&ok){
   while(p<len&&(line[p]==' '||line[p]==','))++p;
   unsigned q=p;while(q<len&&line[q]!=','&&line[q]!=' ')++q;
   if(q>p){bool f=false;for(unsigned b=0;b<kind_count;++b)if(word_is(line+p,q-p,kind_words[b])){k|=1u<<b;f=true;}if(!f)ok=false;}
   p=q;
  }
  if(!ok){note_bad(line+h,len-h);continue;}
  file_allowed[slot]=k;file_set[slot]=true;++file_programs;
 }
}
// 0.83.0: the first line says which kind of list it is. One without it was written for programs that asked for other things.
constexpr const char* list_mark="# MOKI 64 PROGRAM LIST 2";
inline bool current(const char* t,unsigned n){for(unsigned i=0;list_mark[i];++i)if(i>=n||t[i]!=list_mark[i])return false;return true;}
inline void forget_file(){parse("",0);}
inline uint32_t allowed_in_slot(unsigned slot){
 if(slot>=slot_count||!slot_names[slot][0])return None;
 return file_set[slot]?file_allowed[slot]:builtin_in_slot(slot);
}
// The text of the built-in list as a file (what APP INSTALL writes). Returns the length.
inline unsigned render(char* out,unsigned cap){
 unsigned l=0;auto put=[&](const char* x){while(*x&&l+1<cap)out[l++]=*x++;};
 put(list_mark);put("\n");
 put("# What each program may ask the kernel for. One line per program:  NAME=WORD,WORD\n");
 put("# Words: CLIPBOARD FILES FILEMANAGER PRINT INTERNET HOMENETWORK SERVERFILES SOUND BIGMEMORY SETTINGS BACKGROUND CONSOLE CLOCK\n");
 put("# Every program may always draw, read keys and the mouse, and quit. A program not listed here keeps its built-in list.\n");
 put("# After editing, type APP PERMISSIONS RELOAD (or restart). APP PERMISSIONS RESET writes this file again.\n");
 for(unsigned s=0;s<slot_count;++s){if(!slot_names[s][0])continue;put(slot_names[s]);put("=");bool first=true;const uint32_t a=builtin_in_slot(s);
  for(unsigned b=0;b<kind_count;++b){if(a&(1u<<b)){if(!first)put(",");put(kind_words[b]);first=false;}}
  put("\n");}
 out[l]=0;return l;
}
// True if the program in this slot may make call n. Unknown call numbers are never allowed.
inline bool allows(unsigned slot,uint64_t n){
 if(n>=1000)return false;
 const uint32_t k=for_call(unsigned(n));
 return k!=unknown&&(k&~allowed_in_slot(slot))==0;
}
// The kind a refused call needed, for the message.
constexpr const char* kind_name(uint32_t k){for(unsigned b=0;b<kind_count;++b)if(k==(1u<<b))return kind_names[b];return "an unknown call";}
}
