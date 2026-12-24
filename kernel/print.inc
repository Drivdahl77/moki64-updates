// Printing from Wordsmith (0.23.0) and Bookkeeper (0.24.0). Included inside namespace gui by
// kernel/desktop.inc, after lan.inc.
//
// MOKI 64 runs inside QEMU, so it hands the job to the print service (CUPS) on the computer
// it runs on, which already knows the printer. In QEMU's network the computer is 10.0.2.2,
// and a connection there reaches the computer's own port 631, where CUPS listens.
//
//  1. The document or sheet becomes a PDF (include/print.hpp), at the moment Print is chosen.
//  2. CUPS-Get-Default asks which printer is the computer's default (HomePrinter if none).
//  3. Print-Job sends the PDF to it. CUPS turns it into whatever the printer needs.
// Both steps run from print_tick() in the desktop loop, so the desktop keeps working.
//
// 0.66.58: the print queue. Up to 3 finished jobs wait in line (include/printqueue.hpp keeps the list); print_tick() sends
// them one at a time, in the order they were chosen. Each job has its own copy of the file (print_slot_data). A job that could
// not be sent is kept (Failed) so it can be retried: PRINTQ in the Console lists the line, PRINTQ RETRY n, PRINTQ CANCEL n, PRINTQ CLEAR.
// Jobs live in memory only; a restart forgets them.
enum class PrintStep:uint8_t{Idle,AskDefault,Send};
// `direct` = the job goes straight to a network printer whose address PRINTER saved in C:\SYSTEM\PRINTER.CFG, as PWG raster (dots)
// because such printers often do not take PDF.
// pj = the job that is being MADE right now (generation is synchronous, one at a time); sj = the job that is being SENT.
struct PrintJob{uint32_t pages=0;bool sheet=false,direct=false,program=false;unsigned slot=0;char host[24];};
PrintJob pj{};
struct PrintSend{PrintStep step=PrintStep::Idle;int qi=-1;uint32_t progress_at=0,moved=0;char printer[64];ip_addr_t ip;};
PrintSend sj{};
printq::Queue pq;
// 0.66.17: printing for the programs. Notes and messages wait here until the program asks (call 33); pq_to = which program.
char pq_note[200],pq_msg[500];bool pq_has_note=false,pq_has_msg=false;unsigned pq_to=0;
void ws_print_wake();void bkp_print_wake();
void print_wake_owner(unsigned slot){if(slot==5)bkp_print_wake();else ws_print_wake();}
constexpr uint32_t print_head_room=4096;           // the HTTP and IPP head goes just before the PDF
constexpr uint32_t print_max_obj=16384;
constexpr uint32_t print_file_max=7u<<20;
uint8_t print_slot_data[printq::slots][print_head_room+print_file_max];   // one file per place in the queue
[[maybe_unused]] uint8_t print_gray[printdoc::ras_w*printdoc::ras_h];   // one page of dots (8.4 MB)
printdoc::Raster print_ras;
[[maybe_unused]] uint8_t print_page[256u<<10];
[[maybe_unused]] uint32_t print_obj[print_max_obj];
uint8_t print_ask[1024];
uint8_t print_reply[16384];
const char print_fallback[]="HomePrinter";

// The connection is in use by a job being sent (web pages and the LAN scan wait while this is true).
bool print_busy(){return sj.step!=PrintStep::Idle;}
// Whether another job fits in the queue (the Print menu stays on while one is being sent).
bool print_room(){return pq.room();}
// Where a note or message goes: to the program, Bookkeeper or Wordsmith that asked.
struct PrintTo{bool program,sheet;unsigned slot;};
PrintTo print_to_gen(){return {pj.program,pj.sheet,pj.slot};}
PrintTo print_to_job(int i){const printq::Job& j=pq.job[unsigned(i)];return {j.program,j.sheet,j.owner};}
void print_note_to(PrintTo t,const char* s){if(t.program){copystr(pq_note,s,sizeof pq_note);pq_has_note=true;pq_to=t.slot;print_wake_owner(t.slot);return;}
#ifndef MOKI_USERLAND
if(t.sheet)bk_note(s);else tu_note(s);
#endif
dirty=true;}
void print_message_to(PrintTo t,const char* text){if(t.program){copystr(pq_msg,text,sizeof pq_msg);pq_has_msg=true;pq_to=t.slot;print_wake_owner(t.slot);return;}
#ifndef MOKI_USERLAND
if(t.sheet)bk_message("Print",text);else tu_message("Print",text);
#endif
dirty=true;}
// A problem while the file is being made (nothing is queued yet).
void print_fail(const char* text){print_note_to(print_to_gen(),"Not printed");print_message_to(print_to_gen(),text);}
// A problem while a queued job is being sent: the job stays in the queue as Failed.
void print_job_fail(const char* text){
 const int i=sj.qi;sj.step=PrintStep::Idle;sj.qi=-1;dirty=true;
 if(i<0)return;
 const PrintTo t=print_to_job(i);
 char first[printq::note_max];unsigned k=0;for(;text[k]&&text[k]!='\n'&&k+1<sizeof first;++k)first[k]=text[k];first[k]=0;
 pq.fail(i,first);
 char m[560];copystr(m,text,sizeof m);tu_cat(m,sizeof m,"\n\nThe job is kept in the print queue. In the Console,\nPRINTQ RETRY or PRINTQ CANCEL deals with it.");
 print_note_to(t,"Not printed");print_message_to(t,m);
}
ip_addr_t print_computer(){ip_addr_t a;IP_ADDR4(&a,10,0,2,2);return a;}
bool print_post(const uint8_t* data,uint32_t len){
 sj.progress_at=sys_now();sj.moved=0;
 const bool direct=sj.qi>=0&&pq.job[unsigned(sj.qi)].direct;
 return net::http_send(direct?sj.ip:print_computer(),631,data,len,print_reply,sizeof print_reply);
}
// The printer address that the PRINTER command saved, if any (put in pj.host).
bool print_load_address(){
 const int id=filesystem.resolve("C:\\SYSTEM\\PRINTER.CFG");
 if(id<0)return false;
 const uint64_t size=filesystem.entries()[id].size;
 char t[32];if(!size||size>=sizeof t)return false;
 if(!filesystem.read_at(unsigned(id),0,reinterpret_cast<uint8_t*>(t),size))return false;
 t[size]=0;for(uint64_t k=size;k>0&&(t[k-1]=='\n'||t[k-1]=='\r'||t[k-1]==' ');--k)t[k-1]=0;
 ip4_addr_t a;if(!ip4addr_aton(t,&a))return false;
 copystr(pj.host,t,sizeof pj.host);return true;
}

// Step 2: which printer is the default?
bool print_ask_default(){
 printdoc::Buf ipp{print_ask+512,512};
 printdoc::ipp_begin(ipp,printdoc::op_cups_get_default,1);
 printdoc::ipp_attr(ipp,0x44,"requested-attributes","printer-name");
 printdoc::ipp_end(ipp);
 printdoc::Buf head{print_ask,512};printdoc::http_head(head,"/",ipp.n);
 if(ipp.full||head.full)return false;
 for(uint32_t i=0;i<ipp.n;++i)print_ask[head.n+i]=print_ask[512+i];
 sj.step=PrintStep::AskDefault;
 return print_post(print_ask,head.n+ipp.n);
}
// Step 3: the job itself. The head is written into the room left in front of the PDF.
bool print_send_job(){
 const printq::Job& jb=pq.job[unsigned(sj.qi)];
 uint8_t* data=print_slot_data[sj.qi];
 char uri[128],path[96];
 if(jb.direct){copystr(path,"/ipp/print",sizeof path);copystr(uri,"ipp://",sizeof uri);append(uri,sizeof uri,jb.host);append(uri,sizeof uri,path);}
 else{
  copystr(path,"/printers/",sizeof path);append(path,sizeof path,sj.printer);
  copystr(uri,"ipp://localhost",sizeof uri);append(uri,sizeof uri,path);
 }
 char jobname[128];copystr(jobname,jb.name,sizeof jobname);
 for(uint32_t i=0;jobname[i];++i)if(uint8_t(jobname[i])<32||uint8_t(jobname[i])>126)jobname[i]='?';
 static uint8_t ipp_d[2048];printdoc::Buf ipp{ipp_d,sizeof ipp_d};
 printdoc::ipp_begin(ipp,printdoc::op_print_job,2);
 printdoc::ipp_attr(ipp,0x45,"printer-uri",uri);
 printdoc::ipp_attr(ipp,0x42,"requesting-user-name","moki");
 printdoc::ipp_attr(ipp,0x42,"job-name",jobname);
 printdoc::ipp_attr(ipp,0x49,"document-format",jb.direct?"image/pwg-raster":"application/pdf");
 printdoc::ipp_end(ipp);
 static uint8_t head_d[512];printdoc::Buf head{head_d,sizeof head_d};
 {char hostport[40];copystr(hostport,jb.direct?jb.host:"localhost",sizeof hostport);append(hostport,sizeof hostport,":631");printdoc::http_head(head,path,ipp.n+jb.len,hostport);}
 if(ipp.full||head.full||head.n+ipp.n>print_head_room)return false;
 uint8_t* at=data+print_head_room-ipp.n-head.n;
 for(uint32_t i=0;i<head.n;++i)at[i]=head_d[i];
 for(uint32_t i=0;i<ipp.n;++i)at[head.n+i]=ipp_d[i];
 sj.step=PrintStep::Send;
 return print_post(at,head.n+ipp.n+jb.len);
}

// Whether a job can be taken now; explains why not (in the program that asked).
bool print_ready(){
 if(!pq.room()){print_note_to(print_to_gen(),"Print queue full");print_message_to(print_to_gen(),"The print queue is full (3 jobs).\n\nWait for one to finish, or in the Console use\nPRINTQ to see the line and PRINTQ CANCEL or\nPRINTQ CLEAR to remove jobs.");return false;}
 if(!net::started){print_fail("MOKI 64 has no network card, so it cannot reach the printer.\n\nStart MOKI 64 with  bash run.sh  (not with\nMOKIE64_NET=none).");return false;}
 return true;
}
// Starts sending queue place i (the network was checked by print_tick).
void print_begin_send(int i){
 dirty=true;pq.begin(i);sj=PrintSend{};sj.qi=i;copystr(sj.printer,print_fallback,sizeof sj.printer);
 const printq::Job& jb=pq.job[unsigned(i)];
 log("PRINT: bytes=");hex(jb.len);log(" pages=");hex(jb.pages);log(jb.direct?" direct\n":"\n");
 print_note_to(print_to_job(i),"Printing...");
 if(jb.direct){
  ip4_addr_t a;if(!ip4addr_aton(jb.host,&a)){print_job_fail("The printer address saved by PRINTER is not valid.");return;}
  ip_addr_copy_from_ip4(sj.ip,a);
  if(!print_send_job())print_job_fail("MOKI 64 could not open a network connection.");
  return;
 }
 if(!print_ask_default())print_job_fail("MOKI 64 could not open a network connection.");
}
// Puts the finished file (already in queue place `slot`'s buffer, pages counted in pj.pages) into the line.
void print_go(const char* name,uint32_t pdf_len,int slot){
 const int i=pq.add(name,pdf_len,pj.pages,pj.direct,pj.direct?pj.host:"",pj.sheet,pj.program,pj.slot);
 if(i!=slot){if(i>=0)pq.cancel(pq.job[unsigned(i)].id);print_fail("The print queue is full.");return;}
 char m[80];const unsigned ahead=pq.ahead(i);
 if(ahead==0)copystr(m,"Printing...",sizeof m);
 else{copystr(m,"In line: ",sizeof m);tu_cat_num(m,sizeof m,ahead);tu_cat(m,sizeof m,ahead==1?" job ahead":" jobs ahead");}
 print_note_to(print_to_gen(),m);dirty=true;
}
// Where the next file is made: the first free place.
int print_free_slot(){for(unsigned i=0;i<printq::slots;++i)if(pq.job[i].state==printq::Free)return int(i);return -1;}
[[maybe_unused]] printdoc::Buf print_out(int slot){return {print_slot_data[slot]+print_head_room,print_file_max};}
#ifndef MOKI_USERLAND   // 0.66.65: the programs print through calls 31-34
// Wordsmith: File > Print (Ctrl+P).
void print_start(){
 pj.sheet=false;pj.program=false;
 if(!tdoc.len){tu_message("Print","There is nothing to print yet.");return;}
 if(!print_ready())return;
 const int slot=print_free_slot();
 printdoc::Buf out=print_out(slot),page{print_page,sizeof print_page};
 pj.direct=print_load_address();print_ras.gray=print_gray;print_ras.fonts=&tfonts;print_ras.pages=0;
 pj.pages=pj.direct?printdoc::make_pdf(tdoc,out,page,print_obj,print_max_obj,printdoc::raster_sink,&print_ras)
                   :printdoc::make_pdf(tdoc,out,page,print_obj,print_max_obj);
 tu.follow=true;                                   // the screen layout is rebuilt on the next paint
 if(!pj.pages){print_fail("This document is too big to print in one go.");return;}
 print_go(tu.name,out.n,slot);
}

// (Bookkeeper's BkPrintSource moved to kernel/book.inc in 0.66.19 so the Bookkeeper program can print too.)
// Bookkeeper: File > Print (Ctrl+P).
void print_sheet(){
 pj.sheet=true;pj.program=false;
 int lr,lc;bsheet.extent(lr,lc);
 if(lr<0||lc<0){bk_message("Print","There is nothing on this page to print yet.");return;}
 if(!print_ready())return;
 const int slot=print_free_slot();
 bk_print_source.nr=uint32_t(lr+1);bk_print_source.nc=uint32_t(lc+1);
 printdoc::Buf out=print_out(slot),page{print_page,sizeof print_page};
 pj.direct=print_load_address();print_ras.gray=print_gray;print_ras.fonts=&tfonts;print_ras.pages=0;
 pj.pages=pj.direct?printdoc::make_sheet_pdf(bk_print_source,out,page,print_obj,print_max_obj,printdoc::raster_sink,&print_ras)
                   :printdoc::make_sheet_pdf(bk_print_source,out,page,print_obj,print_max_obj);
 if(!pj.pages){print_fail("This page is too big to print in one go.");return;}
 char name[200];copystr(name,bk.name[0]?bk.name:"Untitled",sizeof name);
 if(bsheet.pages.count>1){append(name,sizeof name," - ");append(name,sizeof name,bsheet.pages.name[bsheet.cur]);}
 print_go(name,out.n,slot);
}

#endif
void print_tick(){
 if(sj.step==PrintStep::Idle){
  // Nothing is being sent: the job that has waited longest goes next, as soon as the network is free.
  const int i=pq.next();
  if(i>=0&&net::started&&net::has_address()&&!net::http.pcb&&!web_loading())print_begin_send(i);
  return;
 }
 const uint32_t now=sys_now();
 const bool direct=pq.job[unsigned(sj.qi)].direct;
 const uint32_t moved=net::http.request_sent+net::http.len;
 if(moved!=sj.moved){sj.moved=moved;sj.progress_at=now;}
 if(net::http.failed){
  log("PRINT: connection failed\n");
  if(direct){print_job_fail(net::http.connected?"The connection to the printer broke before the job was sent.":"Could not reach the printer. Is it on? If its address\nchanged, run  PRINTER address  in the Console.");return;}
  if(!net::http.connected)
   print_job_fail("Could not reach the print service on your\ncomputer (CUPS).\n\nIn a terminal on the computer, run:\n  sudo systemctl start cups\nthen try again.");
  else print_job_fail("The connection to the print service on your\ncomputer broke before the job was sent.");
  return;
 }
 if(!net::http.done){
  if(now-sj.progress_at>30000){net::http_cancel();print_job_fail(direct?"The printer stopped answering.":"The print service on your computer stopped\nanswering.");}
  return;
 }
 net::Reply r;
 if(!net::parse_reply(print_reply,net::http.len,r)){print_job_fail("The print service sent an answer MOKI 64\ncould not read.");return;}
 const uint8_t* body=print_reply+r.body;
 const uint16_t status=r.status==200?printdoc::ipp_status(body,r.body_len):0xffff;
 if(sj.step==PrintStep::AskDefault){
  char name[64];
  if(status<0x100&&printdoc::ipp_text(body,r.body_len,"printer-name",name,sizeof name)&&printdoc::printer_name_ok(name))
   copystr(sj.printer,name,sizeof sj.printer);
  log("PRINT: printer ");log(sj.printer);log("\n");
  if(!print_send_job())print_job_fail("MOKI 64 could not open a network connection.");
  return;
 }
 char m[400];
 if(r.status!=200){
  copystr(m,"The print service on your computer refused\nthe job (HTTP error ",sizeof m);tu_cat_num(m,sizeof m,uint64_t(r.status));tu_cat(m,sizeof m,").");
  print_job_fail(m);return;
 }
 if(status==printdoc::ipp_not_found){
  copystr(m,"Your computer has no printer called\n",sizeof m);tu_cat(m,sizeof m,sj.printer);
  tu_cat(m,sizeof m,".\n\nIn a terminal on the computer, make your\nprinter the default:\n  lpoptions -d HomePrinter");
  print_job_fail(m);return;
 }
 if(status>=0x100){
  copystr(m,"The printer did not accept the job\n(IPP status ",sizeof m);char h[8];
  const char* hx="0123456789abcdef";h[0]='0';h[1]='x';for(int k=0;k<4;++k)h[2+k]=hx[(status>>(12-4*k))&15];h[6]=0;
  tu_cat(m,sizeof m,h);tu_cat(m,sizeof m,").");
  print_job_fail(m);return;
 }
 const int i=sj.qi;const printq::Job& jb=pq.job[unsigned(i)];
 copystr(m,"Sent to ",sizeof m);tu_cat(m,sizeof m,jb.direct?jb.host:sj.printer);tu_cat(m,sizeof m,": ");tu_cat_num(m,sizeof m,jb.pages);
 tu_cat(m,sizeof m,jb.pages==1?" page":" pages");
 const PrintTo t=print_to_job(i);
 sj.step=PrintStep::Idle;sj.qi=-1;dirty=true;
 pq.done(i,"Sent");
 print_note_to(t,m);log("PRINT: sent\n");
}

// ---- PRINTQ in the Console (called from main.cpp) ----
void pw_launch();
void printq_console(const char* text){
 while(*text==' ')++text;
 char b[16];
 auto num=[&](const char* p,uint32_t& v){v=0;if(*p<'0'||*p>'9')return false;for(;*p;++p){if(*p<'0'||*p>'9'||v>100000)return false;v=v*10+uint32_t(*p-'0');}return true;};
 if(*text){
  char verb[10];unsigned n=0;const char* p=text;for(;*p&&*p!=' '&&n+1<sizeof verb;++p)verb[n++]=*p;verb[n]=0;while(*p==' ')++p;
  uint32_t id=0;
  if(jfs::same(verb,"WINDOW")){pw_launch();return;}
  if(jfs::same(verb,"CLEAR")){decimal(pq.clear_failed(),b);say("REMOVED ");say(b);say(" FAILED JOB(S).\n");return;}
  if(jfs::same(verb,"CANCEL")||jfs::same(verb,"RETRY")){
   if(!num(p,id)){say("USE PRINTQ CANCEL 3 OR PRINTQ RETRY 3 (THE NUMBER FROM THE LIST).\n");return;}
   if(jfs::same(verb,"RETRY")){say(pq.retry(id)?"BACK IN LINE.\n":"NO FAILED JOB WITH THAT NUMBER.\n");return;}
   const int r=pq.cancel(id);
   if(r==2){net::http_cancel();sj.step=PrintStep::Idle;sj.qi=-1;dirty=true;}
   say(r?"CANCELLED.\n":"NO JOB WITH THAT NUMBER.\n");return;
  }
  say("USE PRINTQ, PRINTQ WINDOW, PRINTQ CANCEL N, PRINTQ RETRY N OR PRINTQ CLEAR.\n");return;
 }
 say("PRINT QUEUE (3 PLACES; JOBS ARE FORGOTTEN AT RESTART)\n");
 bool any=false;
 int order[printq::slots];unsigned n=0;
 for(unsigned i=0;i<printq::slots;++i)if(pq.job[i].state!=printq::Free)order[n++]=int(i);
 for(unsigned a=0;a<n;++a)for(unsigned c=a+1;c<n;++c)if(pq.job[order[c]].id<pq.job[order[a]].id){const int t=order[a];order[a]=order[c];order[c]=t;}
 for(unsigned k=0;k<n;++k){
  const printq::Job& j=pq.job[order[k]];any=true;
  say("  ");decimal(j.id,b);say(b);say("  ");say(j.name);say("  ");decimal(j.pages,b);say(b);say(j.pages==1?" PAGE  ":" PAGES  ");
  if(j.state==printq::Sending)say("SENDING");
  else if(j.state==printq::Waiting){decimal(pq.ahead(order[k]),b);say("WAITING (");say(b);say(" AHEAD)");}
  else{say("FAILED: ");say(j.why);}
  say("\n");
 }
 if(!any)say("  EMPTY.\n");
 if(pq.hist_n){say("RECENT:\n");for(unsigned k=0;k<pq.hist_n&&k<4;++k){const printq::Done& d=pq.hist[k];say("  ");decimal(d.id,b);say(b);say("  ");say(d.name);say("  ");say(d.result);say("\n");}}
 say("PRINTQ WINDOW OPENS THE PRINT QUEUE WINDOW. PRINTQ CANCEL N, PRINTQ RETRY N, PRINTQ CLEAR.\n");
}

// ---- 0.66.17: calls 31 to 34 for the Wordsmith and Bookkeeper programs (they make the PDF themselves; the kernel sends it) ----
// 31 begin: 0 = make a PDF, 1 = make dots for a network printer, ~0 = cannot print now (the reason waits for call 33)
// 32 send(pdf,length,pages,name): hand the finished file over. 33 poll(buf,cap): 0 nothing, 1 note, 2 message (text in buf).
// 34: 1 when no more job fits in the queue.
uint64_t ws_print_call(uint64_t* r){
 const uint64_t n=r[14];
 const unsigned me=unsigned(userland::cur-userland::procs);
 if(n==31){
  pq_has_note=false;pq_has_msg=false;pj.program=true;pj.sheet=false;pj.slot=me;
  if(!print_ready())return ~0ull;
  pj.direct=print_load_address();return pj.direct?1:0;
 }
 if(n==32){
  const uint64_t len=r[10];char name[128];
  const int slot=print_free_slot();
  if(!pj.program||me!=pj.slot||slot<0||len==0||len>print_file_max||!userland::in_program(r[9],len)||!userland::from_user(name,r[5],sizeof name))return ~0ull;
  name[sizeof name-1]=0;
  const uint8_t* src=reinterpret_cast<const uint8_t*>(r[9]);uint8_t* dst=print_slot_data[slot]+print_head_room;
  for(uint64_t i=0;i<len;++i)dst[i]=src[i];
  pj.pages=uint32_t(r[11]);print_go(name,uint32_t(len),slot);return 0;
 }
 if(n==33){
  const uint64_t cap=r[10];if(cap==0||!userland::in_program(r[9],cap))return ~0ull;
  if(me!=pq_to)return 0;                                                          // not this program's note
  const char* t=nullptr;uint64_t kind=0;
  if(pq_has_msg){t=pq_msg;kind=2;pq_has_msg=false;}else if(pq_has_note){t=pq_note;kind=1;pq_has_note=false;}
  char* d=reinterpret_cast<char*>(r[9]);uint64_t i=0;if(t){for(;t[i]&&i+1<cap;++i)d[i]=t[i];}d[i]=0;
  return kind;
 }
 return pq.room()?0:1;
}
