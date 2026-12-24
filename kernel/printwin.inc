// The Print Queue window (0.66.59): the jobs waiting to print, with Cancel, Retry and Clear failed.
// The queue itself is in print.inc (include/printqueue.hpp). Included inside namespace gui by kernel/desktop.inc, after print.inc.
constexpr int pw_toolbar=44,pw_row=56,pw_status=24;
extern "C" const uint8_t info_icon_16[];
struct PrintWinState{uint32_t sel=0;char note[120];int last_sig=0;};   // sel = the id of the selected job (0 = none)
PrintWinState pw{};
// The jobs in the order they were chosen. Returns how many.
unsigned pw_sorted(int* out){
 unsigned n=0;for(unsigned i=0;i<printq::slots;++i)if(pq.job[i].state!=printq::Free)out[n++]=int(i);
 for(unsigned a=0;a<n;++a)for(unsigned c=a+1;c<n;++c)if(pq.job[out[c]].id<pq.job[out[a]].id){const int t=out[a];out[a]=out[c];out[c]=t;}
 return n;
}
struct PwView{int tx,ty,tw,lx,ly,lw,sy;};
PwView pw_view(const Window& w){PwView v{};v.tx=w.x+4;v.ty=w.y+31;v.tw=w.w-8;v.lx=v.tx;v.ly=v.ty+pw_toolbar;v.lw=v.tw;v.sy=w.y+w.h-pw_status-4;return v;}
TuRect pw_button(const PwView& v,int k){const int xs[3]={8,112,216},ws[3]={96,96,128};return {v.tx+xs[k],v.ty+6,ws[k],32};}
void pw_launch(){
 menu=false;auto& w=windows[printq_window];
 if(!w.open){w.open=true;w.hidden=false;pw.note[0]=0;log("PRINT QUEUE: opened\n");}
 fit(w);focus_window(printq_window);dirty=true;
}
void paint_printq(const Window& w){
 const PwView v=pw_view(w);
 int ord[printq::slots];const unsigned n=pw_sorted(ord);
 const TuRect saved=tu_clip;
 box(v.tx,v.ty,v.tw,pw_toolbar,0x23303b);
 const printq::Job* sj_sel=nullptr;for(unsigned k=0;k<n;++k)if(pq.job[ord[k]].id==pw.sel)sj_sel=&pq.job[ord[k]];
 const char* names[3]={"Cancel","Retry","Clear failed"};
 bool failed_any=false;for(unsigned k=0;k<n;++k)if(pq.job[ord[k]].state==printq::Failed)failed_any=true;
 for(int b=0;b<3;++b){
  const bool on=b==0?sj_sel!=nullptr:b==1?(sj_sel&&sj_sel->state==printq::Failed):failed_any;
  const TuRect r=pw_button(v,b);box(r.x,r.y,r.w,r.h,on?(b==0?0x8a4b4b:0x3d718a):0x3a4650);if(on)box(r.x,r.y,r.w,1,0x6f9bb3);
  const tuey::Style st=tuey::Style(tuey::with_size(tuey::default_style,3)|tuey::st_bold);
  tu_text(r.x+(r.w-tu_text_width(st,names[b]))/2,r.y+22,st,names[b],on?0xffffff:0x8a97a1);
 }
 box(v.lx,v.ly,v.lw,v.sy-v.ly,0xf4f6f8);
 tu_clip={v.lx,v.ly,v.lw,v.sy-v.ly};
 const tuey::Style name_st=tuey::Style(tuey::with_size(tuey::default_style,4)|tuey::st_bold),info_st=tuey::with_size(tuey::default_style,3);
 if(!n){
  const char* a="Nothing is waiting to print.";
  tu_text(v.lx+(v.lw-tu_text_width(name_st,a))/2,v.ly+34,name_st,a,0x3d5566);
 }
 for(unsigned k=0;k<n;++k){
  const printq::Job& j=pq.job[ord[k]];const int y=v.ly+int(k)*pw_row;const bool sel=j.id==pw.sel;
  tu_clip_box(v.lx,y,v.lw,pw_row-1,sel?0x3d718a:(k&1)?0xffffff:0xf4f6f8);
  tu_clip_box(v.lx,y+pw_row-1,v.lw,1,0xdde3e8);
  // a little page, red-edged when the job failed
  const uint32_t edge=j.state==printq::Failed?0xc0392b:j.state==printq::Sending?0x2e9e57:0x7d8b96;
  box(v.lx+14,y+10,26,34,edge);box(v.lx+16,y+12,22,30,0xffffff);for(int l=0;l<4;++l)box(v.lx+19,y+17+l*6,16,2,0xc9d6df);
  tu_text(v.lx+54,y+24,name_st,j.name,sel?0xffffff:0x1b1f23,v.lw-66);
  char info[120];decimal(j.pages,info);append(info,sizeof info,j.pages==1?" page - ":" pages - ");
  if(j.state==printq::Sending)append(info,sizeof info,"sending now");
  else if(j.state==printq::Waiting){char b[12];const unsigned a=pq.ahead(ord[k]);if(a){decimal(a,b);append(info,sizeof info,"waiting, ");append(info,sizeof info,b);append(info,sizeof info,a==1?" job ahead":" jobs ahead");}else append(info,sizeof info,"next");}
  else{append(info,sizeof info,"FAILED: ");append(info,sizeof info,j.why);}
  tu_text(v.lx+54,y+45,info_st,info,sel?0xd5e6ee:(j.state==printq::Failed?0xb03a2e:0x6b7680),v.lw-66);
 }
 // recent results
 const int ry=v.ly+int(printq::slots)*pw_row+6;
 if(pq.hist_n&&ry+20<v.sy){
  tu_text(v.lx+14,ry+14,tuey::Style(tuey::with_size(tuey::default_style,3)|tuey::st_bold),"Recent",0x3d5566);
  for(unsigned k=0;k<pq.hist_n&&k<4;++k){
   const int y=ry+22+int(k)*20;if(y+18>v.sy)break;
   char t[100];copystr(t,pq.hist[k].name,sizeof t);append(t,sizeof t,"  -  ");append(t,sizeof t,pq.hist[k].result);
   tu_text(v.lx+14,y+14,tuey::with_size(tuey::default_style,2),t,0x6b7680,v.lw-28);
  }
 }
 tu_clip=saved;
 box(v.tx,v.sy,v.tw,pw_status,0x29353f);
 { char s[160];
   if(pw.note[0])copystr(s,pw.note,sizeof s);
   else if(!n)copystr(s,"Print from Wordsmith or Bookkeeper; jobs show up here.",sizeof s);
   else{char b[12];decimal(n,b);copystr(s,b,sizeof s);append(s,sizeof s,n==1?" job. ":" jobs. ");append(s,sizeof s,"Click one, then Cancel or Retry. Jobs are forgotten at restart.");}
   tu_label(v.tx+8,v.sy+2,s,0xd5dde3,(v.tw-16)/10);}
}
void paint_printq_frame(const Window& w){tu_paint_frame(w,printq_window,"Print Queue",info_icon_16,-1);}
// Cancel the selected job. Works on a waiting, sending or failed job.
void pw_cancel(){
 if(!pw.sel){copystr(pw.note,"Click a job first.",sizeof pw.note);return;}
 const int r=pq.cancel(pw.sel);
 if(r==2){net::http_cancel();sj.step=PrintStep::Idle;sj.qi=-1;}
 copystr(pw.note,r?"Cancelled.":"That job is already gone.",sizeof pw.note);pw.sel=0;
}
void pw_retry(){
 if(!pw.sel){copystr(pw.note,"Click a failed job first.",sizeof pw.note);return;}
 if(pq.retry(pw.sel)){const int i=pq.find(pq.next_id-1);if(i>=0)pw.sel=pq.job[i].id;copystr(pw.note,"Back in line.",sizeof pw.note);}
 else copystr(pw.note,"Only a failed job can be tried again.",sizeof pw.note);
}
void printq_click(const Window& w){
 const PwView v=pw_view(w);dirty=true;pw.note[0]=0;
 if(hit(v.tx,v.ty,v.tw,pw_toolbar)){
  if(hit(pw_button(v,0).x,pw_button(v,0).y,pw_button(v,0).w,pw_button(v,0).h))pw_cancel();
  else if(hit(pw_button(v,1).x,pw_button(v,1).y,pw_button(v,1).w,pw_button(v,1).h))pw_retry();
  else if(hit(pw_button(v,2).x,pw_button(v,2).y,pw_button(v,2).w,pw_button(v,2).h)){const unsigned c=pq.clear_failed();char b[12];decimal(c,b);copystr(pw.note,b,sizeof pw.note);append(pw.note,sizeof pw.note,c==1?" failed job removed.":" failed jobs removed.");pw.sel=0;}
  return;
 }
 int ord[printq::slots];const unsigned n=pw_sorted(ord);
 if(hit(v.lx,v.ly,v.lw,int(printq::slots)*pw_row)){
  const int k=(pointer_y-v.ly)/pw_row;
  pw.sel=(k>=0&&unsigned(k)<n)?pq.job[ord[k]].id:0;
 }
}
void printq_key(char c){
 int ord[printq::slots];const unsigned n=pw_sorted(ord);dirty=true;pw.note[0]=0;
 int cur=-1;for(unsigned k=0;k<n;++k)if(pq.job[ord[k]].id==pw.sel)cur=int(k);
 switch(c){
  case 1:if(cur>0)pw.sel=pq.job[ord[cur-1]].id;else if(n)pw.sel=pq.job[ord[0]].id;break;
  case 2:if(cur+1<int(n))pw.sel=pq.job[ord[cur+1]].id;else if(n&&cur<0)pw.sel=pq.job[ord[0]].id;break;
  case 7:pw_cancel();break;                       // Delete
  case '\n':pw_retry();break;
  default:break;
 }
}
