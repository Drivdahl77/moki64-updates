#include "../include/version.hpp"
void display_name(const char* p){const char* hex="0123456789ABCDEF";while(*p){unsigned c=uint8_t(*p++);if(c>=32&&c<127){char b[2]={char(c),0};say(b);}else {char b[5]={'[',hex[c>>4],hex[c&15],']',0};say(b);}}}
#include "pattern.hpp"
// CMOS RTC is interpreted as UTC. Two stable samples; reject invalid calendar dates.
uint8_t rtc_register(uint8_t index){out(0x70,index);return in(0x71);}
uint64_t clock_now(){
 uint8_t a[7],b[7];const uint8_t regs[]={0,2,4,7,8,9,11};bool stable=false;
 for(unsigned attempt=0;attempt<10;++attempt){for(unsigned wait=0;wait<20000&&(rtc_register(10)&128);++wait)asm volatile("pause");   // 0.90.0: the clock is busy for up to 2 ms every second; ten quick looks could all fall in it
  if(rtc_register(10)&128)continue;for(unsigned i=0;i<7;++i)a[i]=rtc_register(regs[i]);if(rtc_register(10)&128)continue;for(unsigned i=0;i<7;++i)b[i]=rtc_register(regs[i]);stable=true;for(unsigned i=0;i<7;++i)if(a[i]!=b[i])stable=false;if(stable)break;}
 if(!stable)return 0;bool pm=a[2]&128;a[2]&=127;for(unsigned i=0;i<6;++i)if(!(a[6]&4)){if((a[i]&15)>9||(a[i]>>4)>9)return 0;a[i]=(a[i]>>4)*10+(a[i]&15);}
 if(!(a[6]&2)){if(a[2]<1||a[2]>12)return 0;a[2]=a[2]%12+(pm?12:0);}
 unsigned year=2000+a[5],month=a[4],day=a[3];if(year<2020||year>2099||month<1||month>12||a[0]>59||a[1]>59||a[2]>23)return 0;
 const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};unsigned max=lengths[month-1]+(month==2&&year%4==0);if(day<1||day>max)return 0;
 uint64_t days=0;for(unsigned y=1970;y<year;++y)days+=365+(y%4==0&&(y%100!=0||y%400==0));for(unsigned m=1;m<month;++m)days+=lengths[m-1]+(m==2&&year%4==0);days+=day-1;
 return days*86400+a[2]*3600+a[1]*60+a[0];
}
void two_digits(unsigned n){if(n<10)say("0");number(n);}
void timestamp(uint64_t t){
 uint64_t days=t/86400;unsigned year=1970;for(;;){unsigned n=365+(year%4==0&&(year%100!=0||year%400==0));if(days<n)break;days-=n;++year;}
 const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};unsigned month=1;while(month<12){unsigned n=lengths[month-1]+(month==2&&year%4==0&&(year%100!=0||year%400==0));if(days<n)break;days-=n;++month;}
 number(year);say("-");two_digits(month);say("-");two_digits(unsigned(days)+1);say(" ");two_digits(unsigned(t/3600%24));say(":");two_digits(unsigned(t/60%60));say(":");two_digits(unsigned(t%60));say(" UTC");
}
bool recovery_answer(const char* message,char* result,unsigned limit){say(message);unsigned n=0;bool overflow=false;for(;;){char c=key();if(!c){asm volatile("pause");continue;}if(c==27){say("\nCANCELLED.\n");return false;}if(c=='\n')break;if(c==8||c==127){if(n)--n;continue;}if(c>=32&&c<127){char one[2]={c,0};say(one);if(n+1<limit)result[n++]=c;else overflow=true;}}result[n]=0;say("\n");return n&&!overflow;}

ata::Disk data_disk;
jfs::Fs filesystem;
bool ahci_storage_init();uint64_t ahci_blocks();const char* ahci_why();bool ahci_active();jfs::Device ahci_device();const char* ahci_model();bool ahci_esp_find();fat32::Device esp_device();void ahci_esp_window(bool on);
// Drive C is either the emulator's IDE disk or, on real hardware, the "MOKI64" partition on a SATA drive.
jfs::Device data_device(){if(ahci_active())return ahci_device();return {&data_disk,ata::Disk::read,ata::Disk::write,ata::Disk::flush};}
bool data_present(){return ahci_active()||data_disk.present;}
bool data_flush(){if(ahci_active()){const jfs::Device d=ahci_device();return d.flush(d.context);}return ata::Disk::flush(&data_disk);}
bool pattern_command(int,char**);
void history_save();
void power_off();void power_reboot();
// Saves what must be saved before power goes. nullptr = ready; otherwise the reason it is not.
extern bool history_dirty;
bool b_settle();                                                    // exchange.inc: an exFAT drive is put away properly
const char* power_prepare(){filesystem.frozen=false;history_save();if(!b_settle())return "The thumb drive did not answer. Wait a moment and try again, or pull it out.";if(history_dirty&&filesystem.mounted)return "The command history could not be saved. Nothing was changed.";if(data_present()&&!data_flush())return "The disk could not be flushed. Nothing was changed.";return nullptr;}
void exchange_init();
bool exchange_prompt_active();
bool exchange_command(int,char**);namespace optical{bool command(int,char**);}namespace burner{bool busy();}
uint64_t joefs_clock();
void storage_init(){
 exchange_init();
 filesystem.clock=joefs_clock;
 if(!data_disk.init()){
  if(ahci_storage_init()){
   say("STORAGE: C: IS THE \"MOKI64\" PARTITION ON ");say(ahci_model());say(". ONLY THAT PARTITION IS EVER WRITTEN.\n");
   if(filesystem.mount(data_device())){say(filesystem.error);say("\n");}
   else {say(filesystem.error);say("\nDISK LEFT UNCHANGED.\n");}
   return;
  }
  say("STORAGE: NO SUPPORTED 128 MIB IDE DISK AND NO \"MOKI64\" PARTITION. SHELL STILL AVAILABLE.\n");return;}
 log(data_disk.multi?"ATA: C: moves 4 KB per command\n":"ATA: C: moves one sector per command\n");
 say("STORAGE: ATA PIO DISK IDENTIFIED; FLUSH SUPPORTED.\n");
 if(filesystem.mount(data_device())){say(filesystem.error);say("\n");}
 else {say(filesystem.error);say("\nDISK LEFT UNCHANGED.\n");}
}
bool z_drive_current=false;char z_drive_cwd[256]="";   // 0.51.1: Z: is the current drive (kept by smb_shell.inc)
void prompt(){if(z_drive_current){say("Z:\\");say(z_drive_cwd);say("> ");return;}if(exchange_prompt_active())return;if(filesystem.mounted){char path[1024];if(filesystem.path(filesystem.cwd,path,sizeof path)){say(path);say("> ");return;}}say("C:\\> ");}
bool confirm(const char* message){say(message);say(" TYPE YES TO CONTINUE: ");char reply[8];unsigned n=0;bool overflow=false;
 for(;;){char c=key();if(!c){asm volatile("pause");continue;}if(c==27){say("\nCANCELLED.\n");return false;}if(c=='\n')break;if(c==8||c==127){if(n)--n;else if(overflow)overflow=false;continue;}if(c>=32&&c<127){char one[2]={c,0};say(one);if(n<7)reply[n++]=c;else overflow=true;}}
 reply[n]=0;say("\n");if(!overflow&&jfs::same(reply,"YES"))return true;say("CANCELLED.\n");return false;
}
#include "arguments.hpp"
void storage_error(){say(filesystem.error);say("\n");}
struct HelpItem {const char* name;const char* description;const char* example;};
const HelpItem help_items[]={
 {"TYPE","Display file text","TYPE C:\\DOCS\\notes.txt"},
 {"COPY","Copy files","COPY *.TXT C:\\TEMP"},
 {"MOVE","Move files or folders","MOVE *.TXT C:\\TEMP"},
 {"REN/RENAME","Rename files","REN *.TXT *.BAK"},
 {"DELETE/DEL","Delete; /P permanent","DELETE notes.txt"},
 {"UNDELETE","List or restore files","UNDELETE notes.txt   (UNDELETE /OLD for older ones)"},
 {"TOUCH","Create empty file","TOUCH notes.txt"},
 {"WRITE","Replace file text","WRITE notes.txt \"Hello\""},
 {"APPEND","Add file text","APPEND notes.txt \" More\""},
 {"TRUNCATE","Set file length","TRUNCATE notes.txt 100"},
 {"DIR","List files; DIR /?","DIR C:\\DOCS\\*.TXT /S /W"},
 {"LS","Coloured file list","LS -LA"},
 {"CD/CHDIR","Change directory","CD C:\\DOCS"},
 {"PWD","Show current path","PWD"},
 {"MD/MKDIR","Create directory","MKDIR C:\\TEMP\\NEW"},
 {"RD/RMDIR","Remove empty folder","RMDIR C:\\TEMP\\NEW"},
 {"PATH","Folders to search","PATH C:\\DOCS;C:\\MUSIC;B:\\"},
 {"RUN","Run a script","RUN HELLO Joe"},
 {"SERVICE","Services: start, stop","SERVICE RESTART WIFI"},
 {"HELP","Command reference","HELP DELETE"},
 {"VER","Version","VER"},
 {"ABOUT","About MOKI 64","ABOUT"},
 {"CLS","Clear screen","CLS"},
 {"MEM","Memory and self-tests","MEM"},
 {"DRIVE","List volumes","DRIVE"},
 {"SHUTDOWN","Save and power off","SHUTDOWN"},
 {"REBOOT","Save and restart","REBOOT"},
 {"APP","Run a program outside the kernel","APP TEST 0"},{"CORES","Show or test the processor cores","CORES"},{"TASKS","Show or stop running programs","TASKS"},{"TICKS","Show the timer tick counter","TICKS"},{"EDIT","Edit a text file in a window","EDIT NOTES.TXT"},{"FREE","Disk space details","FREE"},{"GROW","Longer drive, or room for more files","GROW FILES"},
 {"CHECKDISK","Check disk; /F fixes","CHECKDISK /F"},
 {"ATTRIB","File attributes","ATTRIB +R a.txt"},
 {"SPARE","Spare system copies","SPARE FIX"},
 {"RETENTION","Future delete days","RETENTION 10"},
 {"BURN","Write a music CD or a disc with files","BURN MUSIC FOLDER"},
 {"FORMAT","Format blank disk","FORMAT YES"},
 {"PERF","Toggle serial timing","PERF"},
 {"MORE","Page output: | MORE","DIR /S | MORE"},
 {"IPCONFIG","Network address","IPCONFIG /RENEW"},
 {"PING","Test a connection","PING 10.0.2.2"},
 {"NSLOOKUP","Look up a name","NSLOOKUP example.com"},
 {"FETCH","Get a web page","FETCH http://example.com/"},
 {"HTTPS","Get a secure web page","HTTPS https://github.com/"},
 {"SSH","Log in to another computer","SSH user@computer [command]"},
 {"DELL","Start the helper on the Dell","DELL"},
 {"BACKUP","Copy your folder to the Dell","BACKUP"},
 {"NIGHTLY","Back up drive C to the Dell every night","NIGHTLY 3:00 AM"},
 {"IMAGE","Save the whole drive C on the Dell, or make the rescue thumb drive","IMAGE NOW"},
 {"LAG","Longest pauses in the system","LAG"},
 {"BATTERY","How full the battery is, and how long it lasts","BATTERY"},
 {"BRIGHT","Screen brightness, 5 to 100","BRIGHT 60"},
 {"EJECT","Before pulling out a thumb drive","EJECT"},
 {"JS","Run a JavaScript file","JS SCRIPT.JS"},
 {"NETTIME","Time of the last secure pages","NETTIME"},
 {"SPEED","Measure network speed","SPEED http://ADDRESS/big.bin"},
 {"SMB","Files on the Dell/Samba","SMB CONNECT ip share user"},
 {"PCI","List hardware","PCI"},
 {"NETSCAN","Devices at home","NETSCAN"},
 {"USB","USB controller","USB"},
 {"TOUCHPAD","Look at the touchpad","TOUCHPAD"},
 {"AIC","USB Wi-Fi card: wake, scan, join","AIC"},
 {"UPDATE","Look for a newer MOKI 64; UPDATE ALL installs it","UPDATE [ALL|GET|INSTALL|KERNEL]"},
 {"BT","Bluetooth: start the radio, list devices","BT"},
 {"DISKS","Look at drives","DISKS"},
 {"DISKINFO","Ask drives who they are","DISKINFO"},
 {"PARTITIONS","Show drive partitions","PARTITIONS"},
 {"HDA","The sound chip: look, or try a microphone","HDA MIC"},
 {"MASTER","Master songs, all equally loud","MASTER FOLDER"},
 {"MP3","Make an MP3 of a WAV song","MP3 SONG.WAV"},
 {"PLAY","Play a song (WAV or MP3)","PLAY Z:\\MUSIC\\SONG.WAV"}
};
void help_item(const HelpItem& item){say("  ");say(item.name);unsigned n=unsigned(jfs::length(item.name));while(n++<14)say(" ");say(item.description);}
void help_group(const char* title,unsigned begin,unsigned end){
 say(title);say("\n");
 for(unsigned i=begin;i<end;){unsigned used=16+unsigned(jfs::length(help_items[i].description));help_item(help_items[i++]);
 if(cols>=80&&i<end){while(used++<40)say(" ");help_item(help_items[i++]);}say("\n");}
}
void help_overview(){
 say("MOKI 64 COMMAND REFERENCE\n");for(unsigned i=0;i<(cols<73?cols-1:72);++i)say("-");say("\nHELP <command> gives syntax and an example.\n");
 help_group("File",0,10);help_group("Directory",10,16);help_group("System",16,24);help_group("Utility",24,30);help_group("Network",30,40);
 say("C: JoeFS | B: THUMB DRIVE (FAT32 OR EXFAT), READ AND WRITE (NO UNDELETE). HELP DRIVE.\n");
 say("PgUp/PgDn: scrollback | Up/Down: recall | HELP PATTERNS: * and ?\n");
}
void help_example(const char* topic){
 for(const auto& item:help_items){const char* p=item.name;char alias[24];unsigned n=0;
 for(;;){if(*p=='/'||!*p){alias[n]=0;if(jfs::same(alias,topic)){say("Example: ");say(item.example);say("\n");return;}n=0;if(!*p)break;++p;}else alias[n++]=*p++;}}
 if(jfs::same(topic,"PATTERNS"))say("Example: DIR C:\\DOCS\\*.TXT\n");
}
void checkdisk_help();namespace attribx{void attrib_help();}
void filesystem_help(const char* topic){
 if(topic&&jfs::same(topic,"DEL"))topic="DELETE";
 if(!topic||jfs::same(topic,"HELP")){help_overview();return;}
 help_example(topic);
 if(jfs::same(topic,"PATTERNS"))say("* MATCHES ZERO OR MORE CHARACTERS; ? MATCHES ONE CHARACTER.\nASCII CASE INSENSITIVE; STORED NAME CASE IS PRESERVED.\n* AND *.* MATCH ALL NAMES, INCLUDING EXTENSIONLESS NAMES.\nEXPLICIT DIRECTORY PATHS ONLY; NO WILDCARD DIRECTORY TRAVERSAL.\nQUOTE PATHS CONTAINING SPACES. OTHER COMMANDS REFUSE PATTERNS.\nB: SUPPORTS DIR/TYPE AND COPY IMPORTS TO C: ONLY.\nCOPY/MOVE BATCHES REQUIRE AN EXISTING DESTINATION DIRECTORY.\nBATCHES STOP ON FIRST ERROR; REPORT COMPLETED/SKIPPED/FAILED.\nB: SNAPSHOT LIMIT 256 MATCHES; NO ACTION IF EXCEEDED.\n");
 else if(jfs::same(topic,"VER")||jfs::same(topic,"ABOUT"))say("MOKI 64 " MOKI_VERSION " - No Windows. No Gates. No Problems.\n");
 else if(jfs::same(topic,"HISTORY"))say("LAST 50 COMMANDS; UP/DOWN RECALL, DOWN RESTORES YOUR DRAFT.\nSAVED AT SHUTDOWN; NO DISK WRITES DURING INPUT OR IDLE.\nABRUPT POWER LOSS CAN LOSE THE UNSAVED BATCH. USE SHUTDOWN.\n");
 else if(jfs::same(topic,"MORE"))say("COMMAND | MORE SHOWS ANY COMMAND'S OUTPUT A SCREEN AT A TIME.\nMORE FILE (OR MORE < FILE) DOES THE SAME FOR A FILE.\nAT -- MORE --: SPACE NEXT SCREEN, ENTER NEXT LINE, Q OR ESC STOP.\n");
 else if(jfs::same(topic,"DRIVE"))say("C: SELECTS JOEFS; B: SELECTS THE THUMB DRIVE, FAT32 OR EXFAT (READ AND WRITE). DRIVE LISTS VOLUMES.\nB: HAS NO UNDELETE: DELETE ON B: ASKS FIRST AND IS PERMANENT.\n");
 else if(jfs::same(topic,"DIR"))say("DIR [PATH OR PATTERN] [SWITCHES] - FOLDERS FIRST, THEN FILES, BY NAME.\nSWITCHES: /P PAUSE  /W WIDE  /D WIDE BY COLUMN  /S SUBFOLDERS  /B BARE\n/L LOWERCASE  /X SHORT NAMES  /-C NO COMMAS  /A ATTRIBUTES  /O ORDER  /T DATE\nTYPE DIR /? FOR THE DETAILS. NON-ASCII NAME BYTES DISPLAY AS [HH].\n");
 else if(jfs::same(topic,"COPY")||jfs::same(topic,"MOVE"))say("COPY/MOVE SOURCE DEST - FILE COPY OR FILE/DIRECTORY MOVE.\nEXISTING FILES REQUIRE YES CONFIRMATION. DIRECTORIES ARE NOT COPIED.\nCOPY/MOVE *.TXT TEMP USES AN EXISTING C: DIRECTORY.\nSAME-PATH FILES ARE SKIPPED. FAILURES STOP THE BATCH.\nCOPY B:\\FILE C:\\DOCS IMPORTS FROM FAT32. B: IS READ-ONLY.\n");
 else if(jfs::same(topic,"DELETE"))say("DELETE FILE - PROTECTED DELETE, NO CONFIRMATION.\nDELETE FILE /P - CONFIRMED PERMANENT REMOVAL AND VERIFIED ZERO FILL.\nNO SECURE ERASURE GUARANTEE. NO DIRECTORY DELETE.\nDELETE PATTERN: MULTIPLE MATCHES REQUIRE Y/N; ESC CANCELS.\nRECOVERY CAPACITY IS CHECKED BEFORE PROTECTED BATCH DELETION.\n");
 else if(jfs::same(topic,"UNDELETE"))say("UNDELETE LISTS ID, PATH, BYTES, DELETION/EXPIRY UTC DATES.\nUNDELETE NAME OR FULL ORIGINAL PATH RESTORES; AMBIGUITY REQUIRES ID.\nUNDELETE ID NEWPATH RESOLVES A COLLISION OR MISSING PARENT.\nUNDELETE /OLD LISTS FILES WHOSE PROTECTION ENDED BUT WHOSE SPACE IS UNUSED; UNDELETE /OLD ID TRIES TO RECOVER ONE.\nNO OVERWRITES. 8 RECOVERY RECORDS; FULL CATALOG REFUSES DELETE.\nINVALID/BACKWARDS CLOCK RETAINS PROTECTION.\n");
 else if(jfs::same(topic,"RETENTION"))say("RETENTION [1..3650] - DAYS FOR FUTURE DELETIONS ONLY; DEFAULT 10.\nEXISTING EXPIRATION TIMES DO NOT CHANGE.\n");
 else if(jfs::same(topic,"REN")||jfs::same(topic,"RENAME"))say("REN SOURCE NEWNAME - RENAME IN THE SOURCE DIRECTORY.\nUSE MOVE TO CHANGE DIRECTORIES.\nREN *.TXT *.BAK PRESERVES STEMS; ALL COLLISIONS CHECKED FIRST.\nOTHER WILDCARD REN FORMS ARE REFUSED WITHOUT CHANGES.\n");
 else if(jfs::same(topic,"WRITE")||jfs::same(topic,"APPEND"))say("WRITE FILE \"TEXT\" REPLACES CONTENTS AFTER CONFIRMING AN OVERWRITE.\nAPPEND FILE \"TEXT\" ADDS TEXT. NO NEWLINE IS ADDED.\nWRITE [FILE] FILENAME \"TEXT\": BOTH FORMS ACCEPTED.\nEMPTY QUOTES SAVE ZERO BYTES; DOUBLE A QUOTE INSIDE QUOTED TEXT.\nUNMATCHED QUOTES REJECTED. WHOLE COMMAND LIMIT: 1023 CHARACTERS.\n");
 else if(jfs::same(topic,"TRUNCATE"))say("TRUNCATE FILE BYTES - SET LENGTH; GROWTH ADDS ZERO BYTES.\nSHRINKING REQUIRES YES CONFIRMATION.\n");
 else if(jfs::same(topic,"FORMAT"))say("FORMAT B: [NAME] - SETS UP THE THUMB DRIVE AS FAT32 AND ERASES EVERYTHING ON IT. IT ASKS FIRST.\nFORMAT YES - (DRIVE C:) ONLY FORMATS A COMPLETELY ZERO-FILLED DISK.\nFOR AN EXISTING DISK, CLOSE QEMU AND USE ./reset-disk.sh.\nRESET MAKES A VERIFIED BACKUP BEFORE CREATING A NEW DISK.\n");
 else if(jfs::same(topic,"GROW"))say("GROW - DRIVE C USES THE WHOLE MOKI64 PARTITION. NO FILE MOVES.\nGROW FILES - ROOM FOR 8191 FILES AND FOLDERS INSTEAD OF 255, AND 64 DELETED ONES KEPT INSTEAD OF 8.\nMOKI 64 0.89.1 AND OLDER CANNOT OPEN DRIVE C AFTER THAT. GROW FILES BACK UNDOES IT.\n");
 else if(jfs::same(topic,"FREE"))say("FREE - TOTAL, LIVE, UNDELETE-PROTECTED, METADATA, FALLBACK AND AVAILABLE.\nCOPY-ON-WRITE NEEDS A FREE CONTIGUOUS EXTENT FOR A WHOLE FILE.\nON B:, FREE REPORTS THE ROOM ON THE THUMB DRIVE.\n");
 else if(jfs::same(topic,"CHECKDISK"))checkdisk_help();
 else if(jfs::same(topic,"ATTRIB")||jfs::same(topic,"ATTR"))attribx::attrib_help();
 else if(jfs::same(topic,"SPARE"))say("SPARE - CHECK THE SPARE COPIES OF SYSTEM FILES. SPARE FIX PUTS DAMAGED OR LOST SYSTEM FILES BACK FROM THEIR SPARES.\nATTRIB +S NAME MAKES A FILE A SYSTEM FILE AND TAKES ITS SPARE COPY (IN THE HIDDEN SPARE FOLDER). MOKI 64 CHECKS THEM AT EVERY START.\nA SPARE LIVES ON THE SAME DISK, SO IT PROTECTS AGAINST A DAMAGED OR DELETED FILE, NOT A DEAD DISK; KEEP BACKUPS TOO.\n");
 else if(jfs::same(topic,"SERVICE")||jfs::same(topic,"SERVICES"))say("SERVICE - LIST THE SERVICES (C: DRIVE, WI-FI, ACCOUNTS, Z: THE DELL...) AND WHETHER EACH IS RUNNING.\nSERVICE START|STOP|RESTART NAME WORKS ON THOSE THAT CAN. SERVICE ON|OFF NAME CHOOSES WHETHER IT STARTS AT BOOT (SAVED IN C:\\SYSTEM\\SERVICES.TXT).\n");
 else if(jfs::same(topic,"RUN")||jfs::same(topic,"SCRIPT"))say("RUN NAME [WORDS] - RUN THE SCRIPT C:\\SCRIPTS\\NAME.MOKI: A TEXT FILE OF COMMANDS, ONE PER LINE. RUN /SAMPLE WRITES A SAMPLE.\n# OR REM STARTS A COMMENT. ECHO TEXT SAYS TEXT. REPEAT 3 ... END REPEATS THE LINES BETWEEN. IF EXISTS PATH COMMAND (OR IF NOT EXISTS)\nRUNS THE COMMAND ONLY THEN. STOP ENDS THE SCRIPT. %1 TO %9 ARE THE WORDS TYPED AFTER THE NAME. A MISTAKE STOPS THE SCRIPT AND SAYS THE LINE.\n");
 else if(jfs::same(topic,"PATH"))say("PATH - SHOW THE SEARCH PATH. PATH C:\\DOCS;B:\\ SETS IT (UP TO 8 FOLDERS).\nPATH ; EMPTIES IT. PATH /D PUTS BACK C:\\DOCS;C:\\DOCS\\TUEY;C:\\.\nRUTH (\"OPEN GUITARS.BKS\") AND THE OPEN BOXES LOOK THERE FIRST.\n");
 else if(jfs::same(topic,"CD")||jfs::same(topic,"CHDIR")||jfs::same(topic,"PWD"))say("CD [PATH] - CHANGE OR DISPLAY CURRENT DIRECTORY. PWD DISPLAYS IT.\nABSOLUTE C:\\PATH, /PATH, RELATIVE PATH, . AND .. ARE SUPPORTED.\nA: IS NOT AVAILABLE. B: SELECTS FAT32; B:\\PATH ADDRESSES ITS ROOT.\n");
 else if(jfs::same(topic,"MD")||jfs::same(topic,"MKDIR")||jfs::same(topic,"RD")||jfs::same(topic,"RMDIR"))say("MD/MKDIR PATH CREATES ONE DIRECTORY. RD/RMDIR PATH REMOVES AN EMPTY ONE.\n");
 else if(jfs::same(topic,"TYPE"))say("TYPE FILE/PATTERN - DISPLAY TEXT; NON-TEXT BYTES APPEAR AS DOTS.\nBATCHES HAVE FILENAME SEPARATORS. ESC STOPS BETWEEN READ BLOCKS.\n");
 else if(jfs::same(topic,"TOUCH"))say("TOUCH FILE - CREATE AN EMPTY FILE; EXISTING NAMES ARE REFUSED.\n");
 else if(jfs::same(topic,"PERF"))say("PERF - TOGGLE SERIAL COMMAND TIMING DIAGNOSTICS.\n");
 else if(jfs::same(topic,"SHUTDOWN"))say("SHUTDOWN - SAVE COMMAND HISTORY, FLUSH THE DATA DISK AND POWER OFF THE MACHINE.\n");
 else if(jfs::same(topic,"REBOOT"))say("REBOOT - SAVE COMMAND HISTORY, FLUSH THE DATA DISK AND RESTART THE MACHINE.\n");
 else if(jfs::same(topic,"IPCONFIG"))say("IPCONFIG SHOWS THE NETWORK CARD, CABLE, ADDRESS, GATEWAY AND NAME SERVERS.\nIPCONFIG /RENEW ASKS THE DHCP SERVER FOR AN ADDRESS AGAIN.\n");
 else if(jfs::same(topic,"PING"))say("PING [-N COUNT] [-T] HOST - SEND ECHO REQUESTS AND TIME THE REPLIES.\nHOST IS A NAME OR AN ADDRESS. -N SETS HOW MANY (4); -T KEEPS GOING.\nESC OR CTRL+C STOPS. IN QEMU, 10.0.2.2 (THE VIRTUAL ROUTER) ALWAYS ANSWERS.\n");
 else if(jfs::same(topic,"NSLOOKUP"))say("NSLOOKUP NAME - ASK THE NAME SERVER FOR A NAME'S ADDRESS.\n");
 else if(jfs::same(topic,"SMB"))say("SMB - FILES ON THE DELL (SAMBA / WINDOWS SHARE). TYPE SMB FOR THE FULL LIST.\nEXAMPLE: SMB CONNECT 192.168.1.50 \"Moki Studio\" joe\n");
 else if(jfs::same(topic,"SPEED"))say("SPEED ADDRESS - DOWNLOAD A FILE AND REPORT KB/S AND DROPPED FRAMES.\n");
 else if(jfs::same(topic,"SSH"))say("SSH - WORK ON ANOTHER COMPUTER OVER AN ENCRYPTED LINK. SSH USER@COMPUTER LOGS IN (ESC ENDS IT); SSH USER@COMPUTER COMMAND RUNS ONE COMMAND.\nTHE FIRST TIME YOU ARE SHOWN THAT COMPUTER'S KEY AND ASKED TO TRUST IT; IT IS KEPT IN C:\\SSH\\KNOWN.TXT. PASSWORDS ARE NEVER KEPT.\n");
 else if(jfs::same(topic,"DELL"))say("DELL - START THE HELPER ON THE DELL, WHEN IT IS NOT RUNNING. IT LOGS IN WITH SSH AND ASKS FOR THE DELL'S PASSWORD.\n");
 else if(jfs::same(topic,"BACKUP"))say("BACKUP [FOLDER] - COPY A FOLDER (YOUR OWN WHEN NONE IS NAMED) AND EVERYTHING IN IT TO THE DELL: Z:\\BACKUP\\NAME-YEAR-MONTH-DAY.\nZ: MUST BE CONNECTED. NOTHING IS DELETED. A SECOND BACKUP ON THE SAME DAY WRITES OVER THE FIRST. ESC STOPS IT.\n");
 else if(jfs::same(topic,"NIGHTLY"))say("NIGHTLY 3:00 AM - EVERY NIGHT AT THAT TIME, COPY WHAT IS NEW ON DRIVE C TO THE DELL. IF THE COMPUTER WAS OFF, IT HAPPENS AFTER YOU NEXT LOG IN.\nZ:\\BACKUP\\NIGHTLY\\LATEST IS DRIVE C AS IT WAS THEN. WHAT YOU CHANGED OR DELETED SINCE IS KEPT IN Z:\\BACKUP\\NIGHTLY\\OLDER, BY DATE.\nNIGHTLY - HOW IT WENT. NIGHTLY NOW - ONE RIGHT AWAY. NIGHTLY STOP. NIGHTLY OFF.\nAFTER AN IMAGE WAS PUT BACK IT MAY WAIT: NIGHTLY SAYS WHY, NIGHTLY RESUME LETS IT GO ON.\nPASSWORDS, SAVED LOGINS AND C:\\TEMP ARE NOT COPIED.\n");
 else if(jfs::same(topic,"IMAGE"))say("IMAGE NOW - SAVE THE WHOLE DRIVE C AS ONE FILE IN Z:\\BACKUP\\IMAGES, AND CHECK IT. NOTHING CAN BE SAVED ON DRIVE C MEANWHILE.\nIMAGE STICK - MAKE A THUMB DRIVE THAT STARTS THE COMPUTER AND PUTS AN IMAGE BACK. IMAGE - THE IMAGES ON THE DELL.\nAN IMAGE HOLDS EVERYTHING, ALSO ACCOUNTS AND SAVED LOGINS. KEEP IT PRIVATE.\n");
 else if(jfs::same(topic,"FETCH"))say("FETCH ADDRESS [FILE] - GET A WEB PAGE AND SHOW IT, OR SAVE IT.\nSECURE https:// PAGES TOO: THE SITE HAS TO PROVE WHO IT IS.\nFOLLOWS UP TO 5 REDIRECTS. UP TO 4 MB. ESC STOPS. FETCH URL | MORE PAGES IT.\n");
 else if(jfs::same(topic,"NETSCAN"))say("NETSCAN [ADDRESS/BITS] - FIND THE DEVICES ON YOUR HOME NETWORK: PRINTERS, PHONES,\nCOMPUTERS, TVS. IT PINGS EVERY ADDRESS, CHECKS COMMON SERVICES, AND READS NAMES.\nIN QEMU, RUN.SH TELLS MOKI WHICH NETWORK IS YOURS; OR GIVE IT: NETSCAN 192.168.1.0/24.\nTHE DESKTOP'S MY NETWORK WINDOW DOES THE SAME. ESC STOPS.\n");
 else if(jfs::same(topic,"PARTITIONS"))say("PARTITIONS (OR PARTS) - SHOW THE PARTITION TABLE OF EACH SATA DRIVE (GPT OR MBR): WHAT WINDOWS OR LINUX PUT ON IT.\nREAD-ONLY: IT READS A FEW SECTORS AND WRITES NOTHING. THIRD STEP OF DISK SUPPORT.\n");
 else if(jfs::same(topic,"DISKINFO"))say("DISKINFO - ASK EACH SATA DRIVE WHO IT IS (ATA IDENTIFY): MODEL, SIZE AND KIND.\nIT READS NOTHING YOU STORED AND WRITES NOTHING. SECOND STEP OF DISK SUPPORT.\n");
 else if(jfs::same(topic,"DISKS"))say("DISKS - LOOK AT THE COMPUTER'S STORAGE CONTROLLERS (SATA AND NVME) AND LIST THE DRIVES THEY REPORT.\nA READ-ONLY LOOK: NOTHING IS READ FROM OR WRITTEN TO ANY DRIVE. FIRST STEP OF DISK SUPPORT.\n");
 else if(jfs::same(topic,"UPDATE"))say("UPDATE - LOOK ON GITHUB FOR A NEWER MOKI 64. IT ONLY LOOKS. UPDATE ALL DOWNLOADS IT, CHECKS IT, ASKS YES ONCE, INSTALLS IT AND RESTARTS (NOTHING NEW: NOTHING HAPPENS). STEP BY STEP: UPDATE GET ALSO DOWNLOADS IT, CHECKS IT AND SAVES IT IN C:\\UPDATE; UPDATE INSTALL PUTS THE DOWNLOADED PROGRAMS IN C:\\APPS (OLD COPIES GO TO C:\\UPDATE\\OLD); UPDATE KERNEL PUTS THE DOWNLOADED KERNEL ON THE BOOT PARTITION (THE OLD ONE IS KEPT AS kernel.old); RESTART AFTERWARDS.\n");
 else if(jfs::same(topic,"BT"))say("BT - START THE LAPTOP'S BLUETOOTH RADIO (IT SENDS THE RADIO ITS FIRMWARE) AND LIST THE BLUETOOTH DEVICES NEARBY. PUT THE SPEAKER IN PAIRING MODE FIRST. BT PAIR ALSO CONNECTS TO THE STRONGEST AUDIO DEVICE AND PAIRS WITH IT. BT TONE DOES THAT AND THEN PLAYS A 5 SECOND TEST TONE ON IT.\n");
 else if(jfs::same(topic,"AIC"))say("AIC - WAKE THE USB WI-FI CARD (AFTER USB SWITCH) AND LIST THE NETWORKS IT SEES.\nAIC WAKE ONLY WAKES IT. AIC SCAN SCANS AGAIN. AIC JOIN JOINS A WPA2 NETWORK (IT ASKS FOR THE NUMBER AND THE PASSWORD) AND THEN USES THE CARD FOR THE NETWORK.\nAIC WIRED GOES BACK TO THE CABLE.\nWIFI START DOES THE WHOLE JOB (USB SWITCH, AIC, AIC JOIN) AND USES A SAVED NETWORK WITHOUT ASKING. AFTER A GOOD JOIN IT OFFERS TO SAVE THE NETWORK SO WI-FI STARTS BY ITSELF AT BOOT (A CABLE THAT IS PLUGGED IN WINS). WIFI FORGET ERASES THE SAVED NETWORK.\n");
 else if(jfs::same(topic,"USB"))say("USB - LOOK AT THE USB CONTROLLER: TAKE IT FROM THE FIRMWARE, RESET IT AND LIST THE DEVICES ON ITS PORTS.\nTHIS IS A TEST FOR USB MOUSE AND KEYBOARD SUPPORT, WHICH IS NOT FINISHED.\n");
 else if(jfs::same(topic,"PCI"))say("PCI - LIST THE DEVICES ON THE PCI BUS: BUS:DEVICE.FUNCTION, IDS AND TYPE.\n");
 else if(jfs::same(topic,"VER")||jfs::same(topic,"CLS")||jfs::same(topic,"MEM"))say("VER DISPLAYS VERSION. CLS CLEARS THE SCREEN. MEM SHOWS MEMORY AND SELF-TESTS.\n");
 else say("NO HELP FOR THAT COMMAND. TYPE HELP.\n");
}
bool destination(const char* source,const char* dest,char* buffer,bool rename_only){
 auto& fs=filesystem;int src=fs.resolve(source);if(src<0)return false;
 if(rename_only){bool simple=true;for(const char* p=dest;*p;++p)if(*p=='/'||*p=='\\'||*p==':')simple=false;
 if(simple){char parent[1024];if(!fs.path(fs.entries()[src].parent,parent,sizeof parent))return false;size_t n=jfs::length(parent),m=jfs::length(dest);if(n+m+2>=1024)return fs.fail("PATH TOO LONG.");jfs::copy(buffer,parent,n);if(n>3)buffer[n++]='\\';jfs::copy(buffer+n,dest,m+1);return true;}}
 int id=fs.resolve(dest);if(id>=0&&fs.entries()[id].kind==2&&!rename_only){if(!fs.path(unsigned(id),buffer,1024))return false;size_t n=jfs::length(buffer),m=jfs::length(fs.entries()[src].name);if(n+m+2>=1024)return fs.fail("PATH TOO LONG.");if(n>3)buffer[n++]='\\';jfs::copy(buffer+n,fs.entries()[src].name,m+1);return true;}
 if(jfs::length(dest)>=1024)return fs.fail("PATH TOO LONG.");jfs::copy(buffer,dest,jfs::length(dest)+1);return true;
}
// "12" -> 11 when there can be that many; -1 for anything else.
int record_number(const char* t,unsigned most){unsigned n=0;for(unsigned i=0;t[i];++i){if(t[i]<'0'||t[i]>'9'||i>3)return -1;n=n*10+unsigned(t[i]-'0');}return n>=1&&n<=most?int(n)-1:-1;}
// 0.90.0: GROW FILES makes room on drive C for 8191 files and folders (255 before) and 64 deleted ones for UNDELETE (8 before). GROW FILES BACK undoes it.
void storage_files(jfs::Fs& fs,bool back){
 if(!fs.mounted||fs.failed){say("DRIVE C IS NOT MOUNTED.\n");return;}
 const auto a=fs.accounting();
 say("DRIVE C HAS ");number(a.files+a.directories);say(" FILES AND FOLDERS. IT HAS ROOM FOR ");number(fs.entry_limit()-1);say(".\n");
 if(back){
  if(!fs.big){say("NOTHING TO DO: IT HAS THE OLD KIND OF FILE LIST.\n");return;}
  say("BACK TO THE OLD FILE LIST: ROOM FOR 255 FILES AND FOLDERS, AND 8 DELETED ONES. NO FILE MOVES OR CHANGES.\nMOKI 64 0.89.1 AND OLDER CAN OPEN DRIVE C AGAIN AFTERWARDS.\n");
  if(!confirm("GO BACK TO THE OLD FILE LIST?")){say("NOT CHANGED.\n");return;}
 }else{
  if(fs.big){say("NOTHING TO DO: IT HAS THE BIG FILE LIST ALREADY. GROW FILES BACK GOES BACK TO THE OLD ONE.\n");return;}
  say("THE BIG FILE LIST HAS ROOM FOR 8191, AND KEEPS 64 DELETED FILES FOR UNDELETE INSTEAD OF 8. NO FILE MOVES OR CHANGES. IT TAKES 3 MB.\n");
  say("IMPORTANT: MOKI 64 0.89.1 AND OLDER CANNOT OPEN DRIVE C AFTERWARDS. THAT GOES FOR THE PREVIOUS VERSION IN THE START MENU TOO, IF IT IS THAT OLD.\nGROW FILES BACK UNDOES IT AS LONG AS THERE ARE 255 OR FEWER. MAKE A BACKUP FIRST.\n");
  if(!confirm("MAKE ROOM FOR 8191 FILES AND FOLDERS?")){say("NOT CHANGED.\n");return;}
 }
 if(!(back?fs.fewer_files():fs.more_files())){say(fs.error);say("\n");return;}
 say("DONE. DRIVE C NOW HAS ROOM FOR ");number(fs.entry_limit()-1);say(" FILES AND FOLDERS, AND KEEPS ");number(fs.recovery_limit());say(" DELETED ONES.\n");
}
void storage_bytes(const char* label,uint64_t bytes){say(label);number(bytes);say(" BYTES (");number(bytes/1024);say(" KiB)\n");}
// 0.66.11: GROW makes drive C use the whole MOKI64 partition (up to 20 GiB). Only the two superblocks change: no
// file moves. After it, an older MOKI 64 (before 0.66.11) will not mount this disk, so keep that in mind.
void storage_grow(jfs::Fs& fs){
 if(!ahci_active()){say("GROW ONLY WORKS WHEN DRIVE C IS THE MOKI64 PARTITION ON THE REAL DRIVE.\n");return;}
 if(!fs.mounted||fs.failed){say("DRIVE C IS NOT MOUNTED.\n");return;}
 const uint64_t to=ahci_blocks();
 say("DRIVE C NOW HAS ");number(fs.nb*jfs::block_size/1048576);say(" MiB. THE MOKI64 PARTITION ALLOWS ");number(to*jfs::block_size/1048576);say(" MiB.\n");
 if(to<=fs.nb){say("NOTHING TO DO: DRIVE C ALREADY USES ALL OF IT.\n");return;}
 say("NO FILE MOVES. ONLY THE DISK'S SIZE NOTE CHANGES. AN OLDER MOKI 64 (BEFORE 0.66.11) WILL NOT OPEN THIS DISK AFTERWARDS.\n");
 if(!confirm("GROW DRIVE C TO THE WHOLE PARTITION?")){say("NOT CHANGED.\n");return;}
 if(!fs.grow(to)){
  say(fs.error);say("\nTHE DRIVE SAID: ");say(ahci_why());say("\n");
  // 0.66.11: find out how far the partition can be read, and offer that much instead.
  static uint8_t probe[4096];const jfs::Device d=ahci_device();uint64_t good=fs.nb;
  for(uint64_t step=to-fs.nb;step>=256;step/=2){
   bool up=false;
   for(uint64_t at=good+step;at<=to;at+=step){
    if(!d.read(d.context,at-1,probe))break;good=at;up=true;
   }
   if(!up&&step<256)break;
  }
  say("READABLE UP TO ");number(good*jfs::block_size/1048576);say(" MiB.\n");
  if(good>fs.nb&&good<to&&confirm("GROW ONLY TO THAT SIZE?")){if(fs.grow(good)){say("DONE. DRIVE C NOW HAS ");number(fs.nb*jfs::block_size/1048576);say(" MiB.\n");}else{say(fs.error);say("\n");}}
  return;
 }
 say("DONE. DRIVE C NOW HAS ");number(fs.nb*jfs::block_size/1048576);say(" MiB. TYPE FREE TO SEE.\n");
}
void storage_accounting(jfs::Fs& fs){auto a=fs.accounting();
 storage_bytes("TOTAL: ",fs.nb*jfs::block_size);
 storage_bytes("LIVE DATA: ",a.live*jfs::block_size);
 storage_bytes("UNDELETE-PROTECTED: ",a.protected_blocks*jfs::block_size);
 storage_bytes("METADATA: ",a.metadata*jfs::block_size);
 storage_bytes("FALLBACK-HELD: ",a.fallback*jfs::block_size);
 storage_bytes("AVAILABLE: ",a.available*jfs::block_size);
 storage_bytes("LIVE FILE CONTENTS: ",a.live_bytes);
 storage_bytes("PROTECTED FILE CONTENTS: ",a.protected_bytes);
 say("FILES: ");number(a.files);say("  DIRECTORIES: ");number(a.directories);say("  RECOVERY RECORDS: ");number(a.records);say("\n"); say("ROOM FOR ");number(fs.entry_limit()-1);say(" FILES AND FOLDERS, AND ");number(fs.recovery_limit());say(" DELETED ONES.\n");
 say(a.reconciles()?"ALLOCATION TOTALS RECONCILE.\n":"ALLOCATION TOTAL MISMATCH.\n");
}
#include "attrib.inc"
void spare_boot_check(){attribx::spare_boot_check();}
// CHECKDISK [/F] [/V] [/R] [/S]. With no switch it is the old read-only check, word for word.
// /V lists every file; /R reads every block the disk uses and reports unreadable ones; /S checks the spare copies
// of system files; /F fixes what it can (a damaged snapshot or superblock is rewritten from the good one; with /S
// damaged system files are put back from their spares). Nothing is ever repaired without /F.
unsigned check_disk(bool fix,bool verbose,bool surface,bool spares,bool switches){
 if(!data_present()){say("NO SUPPORTED DATA DISK.\n");return 0;}
 static jfs::Fs check;bool ok=check.mount(data_device());unsigned issues=0;
 for(unsigned i=0;i<2;++i){say("SUPERBLOCK ");number(i+1);if(check.super_valid[i])say(": VALID\n");else {say(": INVALID - ");say(check.super_error[i]?check.super_error[i]:"UNREADABLE");say("\n");++issues;}}
 for(unsigned i=0;i<2;++i){say("SNAPSHOT ");number(i+1);say(": ");say(check.bank_error[i]);if(!check.valid[i])++issues;
 if(check.bank_record[i]>=jfs::capacity){say("; RECOVERY ID ");number(check.bank_record[i]-jfs::capacity+1);}
 else if(check.bank_record[i]){say("; ENTRY ");number(check.bank_record[i]);}
 if(check.bank_related[i]){say("; RELATED ENTRY OR BLOCK ");number(check.bank_related[i]);}say("\n");}
 if(ok){say(check.valid[0]&&check.valid[1]?"CHECKDISK: BOTH SNAPSHOTS VALID.\n":"CHECKDISK: ONE SNAPSHOT VALID; OTHER DAMAGED.\n");
 say("SELECTED GENERATION: ");number(check.banks[check.active].generation);say("\n");storage_accounting(check);
 if(verbose){
  say("FILES AND FOLDERS (ATTRIBUTES, SIZE, FIRST BLOCK, BLOCKS):\n");
  for(unsigned i=1;i<jfs::capacity;++i){const auto& e=check.entries()[i];if(!e.kind)continue;char l[5],p[1024];attribx::letters(jfs::attrs(e),l);
   if(!check.path(i,p,sizeof p))continue;say("  ");say(l);say("  ");say(p);
   if(e.kind==1){say("  ");number(e.size);say(" BYTES  BLOCK ");number(e.start);say(" +");number(e.blocks);}else say("  <DIR>");say("\n");}
 }
 if(surface){
  check.mark();unsigned long long total=0,bad=0,done=0;for(uint64_t b=0;b<check.nb;++b)if(check.used[b])++total;
  say("READING ");number(total);say(" BLOCKS IN USE...\n");unsigned step=0;
  for(uint64_t b=0;b<check.nb;++b){if(!check.used[b])continue;
   if(!check.read(b,check.scratch)){if(bad<10){say("   UNREADABLE BLOCK ");number(b);say("\n");}++bad;}
   ++done;if(total&&done*4/total>step&&step<3){++step;number(step*25);say("%...\n");}}
  if(bad){say("BLOCKS THAT COULD NOT BE READ: ");number(bad);say(". COPY YOUR FILES OFF THIS DISK SOON; /F CANNOT FIX A WORN DISK.\n");issues+=unsigned(bad);}
  else say("EVERY BLOCK IN USE WAS READ WITHOUT AN ERROR.\n");
 }
 }else {say(check.error);say("\n");}
 say("INVALID OR UNCHECKED COPIES: ");number(issues);say("\n");
 const bool damaged_meta=ok&&!(check.valid[0]&&check.valid[1]&&check.super_valid[0]&&check.super_valid[1]);
 if(fix){
  if(!ok||!filesystem.mounted)say("CANNOT FIX: BOTH COPIES ARE DAMAGED OR THE DISK IS NOT MOUNTED. RESTORE FROM A BACKUP (RESTORE-DISK.SH).\n");
  else if(!damaged_meta)say("NOTHING TO FIX IN THE SUPERBLOCKS AND SNAPSHOTS.\n");
  else if(confirm("REWRITE THE DAMAGED COPY FROM THE GOOD ONE? NO FILE CONTENTS ARE TOUCHED.")){
   unsigned fixed=0;
   if(filesystem.repair_metadata(fixed)){say("FIXED ");number(fixed);say(fixed==1?" DAMAGED COPY. TYPE CHECKDISK TO CHECK AGAIN.\n":" DAMAGED COPIES. TYPE CHECKDISK TO CHECK AGAIN.\n");issues=0;}
   else storage_error();
  }else say("NOT FIXED.\n");
 }
 if(spares){
  say("SPARE COPIES OF SYSTEM FILES:\n");
  const auto r=filesystem.check_spares(fix,attribx::spare_report);
  if(!r.checked)say("  NO SYSTEM FILES YET (ATTRIB +S NAME MAKES ONE).\n");else attribx::spare_summary(r,fix);
  issues+=r.damaged;
 }
 if(!switches)say("FIRST ERROR PER COPY REPORTED.\nREAD-ONLY CHECK; NO REPAIR OR WRITES PERFORMED.\n");
 else if(!fix)say("READ-ONLY CHECK; NOTHING WAS CHANGED. ADD /F TO FIX WHAT CAN BE FIXED.\n");
 return issues;
}
void checkdisk_help(){
 say("CHECKDISK [/F] [/V] [/R] [/S]\n");
 say("  (NO SWITCH)  READ-ONLY CHECK OF BOTH SUPERBLOCKS AND SNAPSHOTS: CRC, FOLDER TREE, SIZES, BLOCK OWNERSHIP.\n");
 say("  /F  FIX: REWRITE A DAMAGED SUPERBLOCK OR SNAPSHOT FROM THE GOOD ONE (ASKS FIRST; FILE CONTENTS ARE NEVER TOUCHED).\n");
 say("  /V  VERBOSE: LIST EVERY FILE AND FOLDER WITH ITS ATTRIBUTES AND WHERE IT LIVES ON THE DISK.\n");
 say("  /R  READ EVERY BLOCK IN USE AND REPORT ONES THE DISK CANNOT READ.\n");
 say("  /S  CHECK THE SPARE COPIES OF SYSTEM FILES (ATTRIB +S); WITH /F PUT DAMAGED OR LOST ONES BACK.\n");
 say("  /?  THIS HELP.   SWITCHES CAN BE JOINED: CHECKDISK /F/S\n");
}
bool checkdisk_command(int argc,char** a){
 bool fix=false,verbose=false,surface=false,spares=false;
 for(int i=1;i<argc;++i){const char* t=a[i];if(*t!='/'||!t[1]){say("USE CHECKDISK [/F] [/V] [/R] [/S]. TYPE CHECKDISK /? FOR HELP.\n");return true;}
  for(const char* p=t;*p;){if(*p!='/'){say("USE CHECKDISK [/F] [/V] [/R] [/S]. TYPE CHECKDISK /? FOR HELP.\n");return true;}++p;
   switch(jfs::fold(*p)){case 'F':fix=true;break;case 'V':verbose=true;break;case 'R':surface=true;break;case 'S':spares=true;break;case '?':checkdisk_help();return true;
    default:say("UNKNOWN SWITCH. TYPE CHECKDISK /? FOR HELP.\n");return true;}
   ++p;}}
 check_disk(fix,verbose,surface,spares,argc>1);return true;
}
bool app_command(int argc,char** a);bool js_command(int argc,char** a);bool tasks_command(int argc,char** a);namespace smp{bool command(int argc,char** a);}
namespace gui{bool edit_launch(const char* path);}
void timer_command();
// 0.78.0: what REBOOT does, for UPDATE ALL too.
void save_and_restart(){
 if(burner::busy()){say("A DISC IS BEING BURNED. WAIT UNTIL IT IS DONE.\n");return;}
 history_save();if(history_dirty&&filesystem.mounted){say("HISTORY FLUSH FAILED. SYSTEM LEFT RUNNING.\n");return;}
 if(data_present()&&!data_flush()){say("FLUSH FAILED. SYSTEM LEFT RUNNING.\n");return;}
 say("DISK FLUSHED. RESTARTING.\n");power_reboot();say("COULD NOT RESTART. HOLD THE POWER BUTTON FOR 5 SECONDS.\n");
}
bool storage_command(int argc,char** a){
 auto& fs=filesystem;const char* cmd=a[0];
 if((jfs::same(cmd,"WRITE")||jfs::same(cmd,"APPEND"))&&argc==4&&jfs::same(a[1],"FILE")){a[1]=a[2];a[2]=a[3];argc=3;}
 if(jfs::same(cmd,"PERF")){perf::enabled=!perf::enabled;say(perf::enabled?"TIMING ON (SERIAL TSC CYCLES).\n":"TIMING OFF.\n");return true;}
 if(jfs::same(cmd,"APP"))return app_command(argc,a);
 if(jfs::same(cmd,"JS"))return js_command(argc,a);
 if(argc==1&&(jfs::same(cmd,"HEARTS")||jfs::same(cmd,"BLACKJACK")||jfs::same(cmd,"BOWLING")||jfs::same(cmd,"FLIGHT")||jfs::same(cmd,"SOLITAIRE"))){char* b[2]={const_cast<char*>("APP"),const_cast<char*>(cmd)};return app_command(2,b);}
 if(jfs::same(cmd,"CORES"))return smp::command(argc,a);
 if(jfs::same(cmd,"TASKS"))return tasks_command(argc,a);
 if(jfs::same(cmd,"TICKS")){timer_command();return true;}
 if(jfs::same(cmd,"EDIT")){if(argc>2){say("USE EDIT OR EDIT FILENAME.\n");return true;}if(gui::edit_launch(argc==2?a[1]:nullptr))say("EDIT IS OPEN IN ITS OWN WINDOW.\n");return true;}
 {size_t n=0;while(cmd[n])++n;                                  // 0.66.11: typing NAME.APP runs the program, like APP NAME.APP
  if(n>4&&cmd[n-4]=='.'&&jfs::fold(cmd[n-3])=='A'&&jfs::fold(cmd[n-2])=='P'&&jfs::fold(cmd[n-1])=='P'&&argc<=2){
   char* b[3]={const_cast<char*>("APP"),const_cast<char*>(cmd),argc==2?a[1]:nullptr};return app_command(argc+1,b);}}
 if(jfs::same(cmd,"DEL"))cmd="DELETE";
 if(jfs::same(cmd,"A:")){say("A: IS NOT AVAILABLE. USE C: OR B:.\n");return true;}
 for(int i=1;i<argc;++i)if(!((jfs::same(cmd,"WRITE")||jfs::same(cmd,"APPEND"))&&i==2)&&a[i][0]&&a[i][1]==':'&&jfs::fold(a[i][0])=='A'){say("A: IS NOT AVAILABLE. USE C: OR B:.\n");return true;}
 a[0]=const_cast<char*>(cmd);if(optical::command(argc,a))return true;if(pattern_command(argc,a))return true;if(exchange_command(argc,a))return true;
 if(jfs::same(cmd,"HELP")){if(argc>2)say("USE HELP [COMMAND].\n");else filesystem_help(argc==2?a[1]:nullptr);return true;}
 if(jfs::same(cmd,"SHUTDOWN")||jfs::same(cmd,"REBOOT")){const bool reboot=jfs::same(cmd,"REBOOT");if(argc==1&&burner::busy()){say("A DISC IS BEING BURNED. WAIT UNTIL IT IS DONE.\n");return true;}if(argc!=1){say(reboot?"USE REBOOT.\n":"USE SHUTDOWN.\n");return true;}history_save();if(history_dirty&&filesystem.mounted){say("HISTORY FLUSH FAILED. SYSTEM LEFT RUNNING.\n");return true;}if(data_present()&&!data_flush()){say("FLUSH FAILED. SYSTEM LEFT RUNNING.\n");return true;}
  if(reboot){say("DISK FLUSHED. RESTARTING.\n");power_reboot();say("COULD NOT RESTART. HOLD THE POWER BUTTON FOR 5 SECONDS.\n");return true;}
  say("DISK FLUSHED. POWERING OFF.\n");power_off();say("COULD NOT POWER OFF. IT IS SAFE TO HOLD THE POWER BUTTON FOR 5 SECONDS.\n");return true;}
 if(jfs::same(cmd,"FORMAT")&&argc>=2&&jfs::same(a[1],"B:"))return false;                                              // the thumb drive: net_commands.inc
 if(jfs::same(cmd,"FORMAT")){if(argc!=2||!jfs::same(a[1],"YES")){filesystem_help("FORMAT");return true;}if(!data_present()){say("NO SUPPORTED DATA DISK.\n");return true;}if(confirm("FORMAT BLANK DATA DISK?")){if(fs.format_blank(data_device()))say("JOEFS 64 FORMATTED WITH DEFAULT FOLDERS.\n");else storage_error();}return true;}
 bool recognized=false;const char* names[]={"DIR","LS","CD","CHDIR","PWD","MD","MKDIR","RD","RMDIR","TYPE","COPY","MOVE","REN","RENAME","DELETE","UNDELETE","RETENTION","FREE","GROW","TOUCH","WRITE","APPEND","TRUNCATE","CHECKDISK","ATTRIB","ATTR","SPARE"};
 for(auto name:names)if(jfs::same(cmd,name))recognized=true;if(!recognized)return false;
 if(jfs::same(cmd,"CHECKDISK"))return checkdisk_command(argc,a);
 if(jfs::same(cmd,"ATTRIB")||jfs::same(cmd,"ATTR")){if(!fs.mounted){storage_error();return true;}return attribx::attrib(argc,a);}
 if(jfs::same(cmd,"SPARE"))return attribx::spare_command(argc,a);
 if(!fs.mounted){storage_error();return true;}
 bool ok=true;
 if(jfs::same(cmd,"PWD")||jfs::same(cmd,"CD")||jfs::same(cmd,"CHDIR")){
 if(argc>2||(jfs::same(cmd,"PWD")&&argc!=1)){say("USE CD [PATH] OR PWD.\n");return true;}
 if(argc==2)ok=fs.chdir(a[1]);if(ok&&argc==1){char p[1024];ok=fs.path(fs.cwd,p,sizeof p);if(ok){say(p);say("\n");}}}
 else if(jfs::same(cmd,"RETENTION")){
 if(argc==1){say("RETENTION DAYS: ");number(fs.banks[fs.active].version==2?fs.banks[fs.active].retention:10);say("\n");}
 else if(argc==2){uint64_t days=0;for(const char* p=a[1];*p;++p){if(*p<'0'||*p>'9'||days>3650){days=0;break;}days=days*10+unsigned(*p-'0');}ok=fs.retention_days(days);}else ok=fs.fail("USE RETENTION [DAYS].");}
 else if(jfs::same(cmd,"UNDELETE")){
 uint64_t now=clock_now();if(!fs.cleanup(now)){storage_error();if(!fs.mounted)return true;}
 if(argc>=2&&jfs::same(a[1],"/OLD")){   // 0.66.67: files whose 10 days ran out, but whose space has not been written over
  if(argc==2){unsigned count=0;
   for(unsigned i=0;i<jfs::tomb_capacity;++i){jfs::Tomb t;if(!fs.tomb_info(i,t))continue;if(count++)say("\n");
    say("OLD ");number(i+1);say("  ");say_path_with_bold_filename(t.path);say("  ");number(t.size);say(" BYTES\nDELETED ");timestamp(t.deleted);
    say(fs.tomb_intact(t)?"\nSPACE NOT WRITTEN OVER: CAN TRY TO RECOVER IT\n":"\nSPACE WRITTEN OVER: GONE\n");}
   say("OLD RECORDS: ");number(count);say(" OF ");number(fs.tomb_limit());say("\nUNDELETE /OLD ID [NEWPATH] TRIES TO BRING ONE BACK. IT CHECKS THAT THE SPACE IS UNUSED; IT CANNOT CHECK THE CONTENTS.\n");}
  else if(argc==3||argc==4){const int index=record_number(a[2],fs.tomb_limit());
   if(index<0)ok=fs.fail("USE UNDELETE /OLD ID [NEWPATH]. ID IS THE NUMBER IN THE LIST.");else ok=fs.restore_tomb(unsigned(index),argc==4?a[3]:nullptr);}
  else ok=fs.fail("USE UNDELETE /OLD [ID [NEWPATH]].");}
 else if(argc==1){unsigned count=0;for(unsigned i=0;i<jfs::recovery_capacity;++i){if(fs.banks[fs.active].version!=2)break;const auto& r=fs.recovery()[i];if(!r.file.kind)continue;if(count++)say("\n");
 say("ID ");number(i+1);say("  ");say_path_with_bold_filename(r.path);say("  ");number(r.file.size);say(" BYTES\nDELETED ");timestamp(r.deleted);say("\nEXPIRES ");timestamp(r.expires);say("\nREMAINING SECONDS: ");if(!now||now<fs.banks[fs.active].last_clock)say("UNKNOWN - PROTECTED");else number(now<r.expires?r.expires-now:0);say("\n");}
 say("CATALOG: ");number(count);say(" OF ");number(fs.recovery_limit());say(" RECORDS\n");}
 else if(argc==2||argc==3){int index=record_number(a[1],fs.recovery_limit());if(index<0)index=fs.recovery_match(a[1]);
 if(index<0){storage_error();char answer[8];if(!recovery_answer("RECOVERY ID FROM THE LIST, OR ENTER TO CANCEL: ",answer,sizeof answer)){say("CANCELLED.\n");return true;}index=record_number(answer,fs.recovery_limit());}
 if(index<0)ok=fs.fail("INVALID RECOVERY ID.");else {const char* dest=argc==3?a[2]:nullptr;ok=fs.restore(unsigned(index),dest);if(!ok&&fs.mounted&&argc==2){storage_error();char alternative[1024];if(!recovery_answer("NEW FULL PATH (WITHOUT QUOTES), OR ENTER TO CANCEL: ",alternative,sizeof alternative)){say("CANCELLED; ORIGINAL LEFT PROTECTED.\n");return true;}ok=fs.restore(unsigned(index),alternative);}}}
 else ok=fs.fail("USE UNDELETE [NAME | ID [NEWPATH]].");}
 else if(jfs::same(cmd,"DELETE")){
 if(argc!=2&&(argc!=3||!jfs::same(a[2],"/P")))ok=fs.fail("USE DELETE FILE [/P].");
 else if(argc==3){if(!confirm("PERMANENT DELETE AND ZERO FILL; NO UNDELETE OR SECURE ERASURE GUARANTEE."))return true;ok=fs.purge(a[1]);}
 else {uint64_t now=clock_now();ok=fs.cleanup(now);if(ok)ok=fs.protected_delete(a[1],now);}}
 else if(jfs::same(cmd,"DIR")){
 if(argc>2){say("USE DIR [PATH].\n");return true;}if(argc==2&&jfs::same(a[1],"/A")){say("DIR /A IS UNSUPPORTED. DIR LISTS ALL ENTRIES.\n");return true;}int id=fs.resolve(argc==2?a[1]:"");if(id<0)ok=false;
 else if(fs.entries()[id].kind!=2)ok=fs.fail("NOT A DIRECTORY.");
 else {static unsigned order[jfs::capacity];unsigned n=0,files=0,dirs=0;uint64_t bytes=0;for(unsigned i=1;i<jfs::capacity;++i)if(fs.entries()[i].kind&&fs.entries()[i].parent==unsigned(id))order[n++]=i;
 auto before=[&](unsigned x,unsigned y){const auto& e=fs.entries()[x];const auto& f=fs.entries()[y];if(e.kind!=f.kind)return e.kind>f.kind;unsigned k=0;while(e.name[k]&&jfs::fold(e.name[k])==jfs::fold(f.name[k]))++k;return uint8_t(jfs::fold(e.name[k]))<uint8_t(jfs::fold(f.name[k]));};
 for(unsigned i=1;i<n;++i){unsigned x=order[i],j=i;while(j&&before(x,order[j-1])){order[j]=order[j-1];--j;}order[j]=x;}
 say("DIRECTORY OF ");char p[1024];fs.path(unsigned(id),p,sizeof p);say(p);say("\n");for(unsigned k=0;k<n;++k){const auto& e=fs.entries()[order[k]];if(e.kind==2){say("<DIR>\t\t");++dirs;}else{number(e.size);say(" BYTES\t");++files;bytes+=e.size;}display_name(e.name);say("\n");}
 number(files);say(" FILES, ");number(dirs);say(" DIRECTORIES, ");number(bytes);say(" BYTES\n");}}
 else if(jfs::same(cmd,"FREE")){if(argc!=1){say("USE FREE.\n");return true;}storage_accounting(fs);}
 else if(jfs::same(cmd,"GROW")){const bool files=argc>=2&&jfs::same(a[1],"FILES"),back=argc==3&&jfs::same(a[2],"BACK");
 if(argc!=1&&!(files&&(argc==2||back))){say("USE GROW (A LONGER DRIVE), GROW FILES (ROOM FOR MORE FILES) OR GROW FILES BACK.\n");return true;}
 if(files){storage_files(fs,back);return true;}storage_grow(fs);}
 else if(jfs::same(cmd,"TYPE")){if(argc!=2){say("USE TYPE FILE.\n");return true;}jfs::File f;ok=fs.open(a[1],f);if(ok){uint64_t size=fs.entries()[f.id].size;static char buffer[4097];while(f.position<size){size_t n=size-f.position>4096?4096:size_t(size-f.position);if(!fs.read_file(f,buffer,n)){ok=false;break;}for(unsigned i=0;i<n;++i)if(buffer[i]!='\n'&&(uint8_t(buffer[i])<32||uint8_t(buffer[i])>126))buffer[i]='.';buffer[n]=0;say(buffer);}say("\n");fs.close(f);}}
 else if(jfs::same(cmd,"COPY")||jfs::same(cmd,"MOVE")||jfs::same(cmd,"REN")||jfs::same(cmd,"RENAME")){
 if(argc!=3){say("USE COMMAND SOURCE DESTINATION.\n");return true;}
 char dest[1024];bool ren=jfs::same(cmd,"REN")||jfs::same(cmd,"RENAME");ok=destination(a[1],a[2],dest,ren);
 if(ok){int exists=fs.resolve(dest),source=fs.resolve(a[1]);bool overwrite=false;if(exists>=0&&exists!=source){if(fs.entries()[exists].kind!=1){ok=fs.fail("CANNOT OVERWRITE A DIRECTORY.");}else if(!confirm("OVERWRITE DESTINATION FILE?"))return true;else overwrite=true;}
 if(ok)ok=jfs::same(cmd,"COPY")?fs.copy_file(a[1],dest,overwrite):fs.rename(a[1],dest,overwrite,ren);}}
 else if(jfs::same(cmd,"WRITE")||jfs::same(cmd,"APPEND")){
 if(argc!=3){say("USE WRITE/APPEND FILE \"TEXT\".\n");return true;}int id=fs.resolve(a[1]);if(id<0){}else if(fs.entries()[id].kind!=1)ok=fs.fail("NOT A FILE.");else if(jfs::same(cmd,"WRITE")&&!confirm("REPLACE FILE CONTENTS?"))return true;
 if(ok)ok=fs.store_text(a[1],a[2],jfs::length(a[2]),jfs::same(cmd,"APPEND"));}
 else if(jfs::same(cmd,"TRUNCATE")){
 if(argc!=3){say("USE TRUNCATE FILE BYTES.\n");return true;}uint64_t size=0;if(!*a[2])ok=fs.fail("INVALID LENGTH.");for(const char* p=a[2];ok&&*p;++p){if(*p<'0'||*p>'9'||size>(UINT64_MAX-uint64_t(*p-'0'))/10)ok=fs.fail("INVALID LENGTH.");else size=size*10+uint64_t(*p-'0');}
 jfs::File f;if(ok)ok=fs.open(a[1],f,true);if(ok){if(size<fs.entries()[f.id].size&&!confirm("SHORTEN FILE AND DISCARD ITS END?"))return true;ok=fs.truncate(f,size);fs.close(f);}}
 else {if(argc!=2){say("THIS COMMAND REQUIRES ONE PATH.\n");return true;}
 if(jfs::same(cmd,"MD")||jfs::same(cmd,"MKDIR"))ok=fs.create(a[1],true);
 else if(jfs::same(cmd,"RD")||jfs::same(cmd,"RMDIR"))ok=fs.remove(a[1],true);
 else if(jfs::same(cmd,"TOUCH"))ok=fs.create(a[1]);
 else ok=fs.fail("UNKNOWN STORAGE ACTION.");}
 if(!ok)storage_error();else if(!jfs::same(cmd,"TYPE")&&!jfs::same(cmd,"DIR")&&!jfs::same(cmd,"FREE")&&!jfs::same(cmd,"CHECKDISK")&&!jfs::same(cmd,"PWD")&&!jfs::same(cmd,"CD")&&!jfs::same(cmd,"CHDIR"))say("OK.\n");return true;
}

#include "exchange.inc"
// 0.27.0: B: is written as well as read. New and changed entries get local time from fat_stamp().
int64_t (*local_seconds_hook)()=nullptr;      // settings.inc points this at local time
int64_t (*utc_seconds_hook)()=nullptr;        // and this at UTC (the PC clock may keep local time)
uint64_t joefs_clock(){const int64_t t=utc_seconds_hook?utc_seconds_hook():int64_t(clock_now());return t>0?uint64_t(t):0;}
int64_t (*to_local_hook)(int64_t)=nullptr;    // UTC seconds -> local seconds (settings.inc)
// Local seconds since 1970 -> FAT date<<16 | time (0 when unknown).
uint32_t fat_from_seconds(int64_t t){
 if(t<=0)return 0;
 uint64_t days=uint64_t(t)/86400,secs=uint64_t(t)%86400;unsigned year=1970;
 for(;;){unsigned n=365+(year%4==0&&(year%100!=0||year%400==0));if(days<n)break;days-=n;++year;}
 const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};unsigned month=1;
 while(month<12){unsigned n=lengths[month-1]+(month==2&&year%4==0&&(year%100!=0||year%400==0));if(days<n)break;days-=n;++month;}
 if(year<1980)return 0;
 if(year>2107)year=2107;
 const uint32_t date=uint32_t((year-1980)<<9|month<<5|(unsigned(days)+1)),time=uint32_t((secs/3600)<<11|(secs/60%60)<<5|(secs%60)/2);
 return date<<16|time;
}
// A C: file date (UTC) in the same form, in local time.
uint32_t fat_from_utc(uint64_t utc){if(!utc)return 0;return fat_from_seconds(to_local_hook?to_local_hook(int64_t(utc)):int64_t(utc));}
uint32_t fat_stamp(){
 const uint32_t v=fat_from_seconds(local_seconds_hook?local_seconds_hook():int64_t(clock_now()));
 return v?v:uint32_t((2026-1980)<<9|1<<5|1)<<16;
}
void exchange_init(){if(exchange_disk.init(1)){exchange.stamp=fat_stamp;exchange.mount({&exchange_disk,exchange_disk.sectors,ata::Disk::read_sector,ata::Disk::write_sector,ata::Disk::flush,ata::Disk::read_run,ata::Disk::write_run});}say(exchange.error);say("\n");}
bool exchange_prompt_active(){if(!exchange_active)return false;say(exchange_cwd);say("> ");return true;}

#include "accounts_core.inc"
#include "history.inc"

#include "patterns.inc"
