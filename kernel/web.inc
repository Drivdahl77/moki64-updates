// The MOKI 64 Browser (0.21.0): a window that shows web pages from the network (http://) and
// HTML files from drive C:. Included inside namespace gui by kernel/desktop.inc, after
// settings.inc. The page engine (reading HTML and laying out lines) is include/html.hpp;
// this file draws it, handles the mouse and keyboard, and loads pages without stopping the
// desktop: web_tick(), called from the desktop loop, moves a load along step by step.
extern "C" const uint8_t web_icon_48[],web_icon_16[];
// 0.66.28: the Browser can run as a program (kernel/wbp.inc, apps/user/web_app.cpp). These are its window host; without a program the built-in code below is used.
#if defined(MOKI_USERLAND)&&!defined(WEB_PROGRAM)
bool wbp_on(int id=-1);bool wbp_launch(const char* address);void wbp_go(const char* address);void wbp_close(int id=-1);void wbp_paint(const Window& w);void wbp_key(char c);
void wbp_press(const Window& w);bool wbp_mouse_active();void wbp_mouse(bool held);void wbp_wheel(int ticks);bool wbp_hover();void wbp_tick();void wbp_command(int cmd);
bool wbp_context(const Window& w);void wbp_frame(const Window& w);
#else
inline bool wbp_on(int=-1){return false;}inline bool wbp_launch(const char*){return false;}inline void wbp_go(const char*){}inline void wbp_close(int=-1){}inline void wbp_paint(const Window&){}
inline void wbp_key(char){}inline void wbp_press(const Window&){}inline bool wbp_mouse_active(){return false;}inline void wbp_mouse(bool){}inline void wbp_wheel(int){}
inline bool wbp_hover(){return false;}inline void wbp_tick(){}inline void wbp_command(int){}inline bool wbp_context(const Window&){return false;}inline void wbp_frame(const Window&){}
#endif

#ifndef MOKI_USERLAND   // 0.66.64: the old built-in Browser is not in the kernel any more (the program and host tests still build it)
constexpr int web_toolbar=42,web_status=24,web_sb=14,web_btn=34;
constexpr uint32_t web_page_bg=0xffffff,web_ink=0x1b1f23,web_link_ink=0x1a4fd6,web_gray_ink=0x6b7680;
constexpr uint32_t web_history_max=40;
const char web_home[]="about:home";

struct WebEntry{char address[1024];int scroll;};
enum class WebLoad:uint8_t{Idle,Address,Lookup,Receive,Sheet,Pic};
struct WebState{
 char address[1024];                 // the page on screen
 char target[1024];                  // the page being loaded
 net::Url url;                       // target, split up
 WebLoad load=WebLoad::Idle;
 uint32_t started=0,progress_at=0,last_len=0;int hops=0;bool push=false;int restore_scroll=-1;
 tuey::Field field;bool editing=false,fresh=false;
 int scroll=0;                       // pixels from the top of the page
 uint16_t hover_link=0;int hover_control=-1,hover_button=-1;
 char status[300];
 WebEntry back[web_history_max];uint32_t nback=0;
 WebEntry fwd[web_history_max];uint32_t nfwd=0;
 bool thumb_drag=false;int thumb_grab=0;
 int laid_width=0;                   // the width the page was laid out for
 char title_text[200];
};
WebState web{};
// ---- style sheets in separate files (0.66.73): the page shows at once, then is read again with them ----
struct WebSheets{
 uint32_t n=0,idx=0,page_off=0,page_len=0,all_len=0,started=0,progress=0,last=0;int phase=0;   // phase 0 start the next, 1 name lookup, 2 download
 net::Url cur;
 char url[html::Doc::max_sheet_links][1024];
};
WebSheets web_sheet;
uint8_t web_css_buf[768u<<10];      // one sheet as it arrives
char web_css_all[768u<<10];         // every sheet's text, in the page's order
// ---- pictures (0.66.75): PNG and JPEG, fetched after the page is shown, shrunk if very large -------------------------------------
// A program may hold 16000 pages (62 MB) and the Browser needs most of them, so the picture buffers are small:
// a picture is shrunk (every second, third... pixel block averaged) until it fits web_pic_tmp, and a file that would need more work space is left as its description.
constexpr uint32_t web_pic_max=html::Doc::max_imgs,web_pic_pixels=5u<<18,web_pic_tmp_pixels=3u<<18;
struct WebPic{char url[1024];uint8_t state;uint32_t off;uint16_t w,h,sw,sh;};    // state: 0 to fetch, 1 ready, 2 failed
struct WebPicLoad{uint32_t idx=0,started=0,progress=0,last=0;int phase=0;net::Url cur;};   // phase 0 start the next, 1 name lookup, 2 download
WebPic web_pic[web_pic_max];uint32_t web_npic=0,web_pic_used=0;
uint8_t web_pic_of[html::Doc::max_imgs];            // for each <img> of the page: its entry in web_pic (255: none)
WebPicLoad web_picload;
uint32_t web_pic_px[web_pic_pixels];                // the decoded pictures, 0xAARRGGBB
uint32_t web_pic_tmp[web_pic_tmp_pixels];
uint8_t web_pic_file[3u<<20];                       // one picture file as it arrives (PNG: its data chunks are joined in place)
alignas(16) uint8_t web_pic_raw[6u<<20];            // decoder work (PNG: inflated data; JPEG: coefficients)
uint8_t web_pic_strip[1u<<19];
uint32_t web_pic_acc[1u<<15];
uint8_t web_pic_row[1u<<16];
void web_no_helper(const char* address);
html::Doc web_doc;
html::Layout web_layout;
// ---- Find on page (0.66.70) ---------------------------------------------------------------------
constexpr uint32_t web_find_max=4000;
struct WebFind{bool on=false;tuey::Field field;uint32_t n=0,cur=0;uint32_t fa[web_find_max];bool more=false;};
WebFind web_find;
uint8_t web_find_mark[html::Layout::max_frags];   // per word on the page: 0 none, 1 a match, 2 the match shown now
#endif
#ifndef WEB_PROGRAM
uint8_t web_buffer[4u<<20];
#endif

#ifndef MOKI_USERLAND   // 0.66.64: the old built-in Browser is not in the kernel any more (the program and host tests still build it)
// ---- fonts for the page -------------------------------------------------------------------------
tuey::Style web_style(uint8_t size,uint8_t flags){
 tuey::Style st=tuey::with_family(tuey::with_size(0,size),(flags&html::F_MONO)?tuey::family_mono:tuey::family_sans);
 if(flags&html::F_BOLD)st|=tuey::st_bold;
 if(flags&html::F_ITALIC)st|=tuey::st_italic;
 return st;
}
struct WebMeasure{
 int width(uint8_t size,uint8_t flags,const char* s,uint32_t n){
  const tuey::Style st=web_style(size,flags);uint32_t x=0;
  for(uint32_t i=0;i<n;++i)x+=tfonts.glyph(st,uint8_t(s[i])).advance;
  return int((x+32)/tuey::px64);
 }
 int ascent(uint8_t size,uint8_t flags){return tfonts.ascent(web_style(size,flags));}
 int descent(uint8_t size,uint8_t flags){return tfonts.descent(web_style(size,flags));}
};

// ---- geometry -----------------------------------------------------------------------------------
struct WebView{int tx,ty,tw;int px,py,pw,ph;int sb_x;int sy;};
WebView web_view(const Window& w){
 WebView v{};
 v.tx=w.x+4;v.ty=w.y+31;v.tw=w.w-8;
 v.px=w.x+4;v.py=v.ty+web_toolbar;v.pw=w.w-8-web_sb;v.ph=w.h-31-web_toolbar-web_status-4;if(v.ph<40)v.ph=40;
 v.sb_x=v.px+v.pw;v.sy=v.py+v.ph;
 return v;
}
enum{WB_BACK,WB_FORWARD,WB_RELOAD,WB_HOME,WB_BOOK,WB_COUNT};
TuRect web_button_rect(const WebView& v,int i){return {v.tx+6+i*(web_btn+4),v.ty+5,web_btn,30};}
TuRect web_address_rect(const WebView& v){const int x=v.tx+6+WB_COUNT*(web_btn+4)+4;return {x,v.ty+5,v.tx+v.tw-8-x,30};}
int web_max_scroll(const WebView& v){const int m=web_layout.height-v.ph;return m>0?m:0;}
void web_clamp(const WebView& v){if(web.scroll>web_max_scroll(v))web.scroll=web_max_scroll(v);if(web.scroll<0)web.scroll=0;}

// ---- showing a page -----------------------------------------------------------------------------
char web_lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
// Looks for the typed text in the page's words (a space in it matches the gap between two words).
void web_find_mark_cur(){
 WebFind& F=web_find;
 for(uint32_t i=0;i<web_layout.nfrag;++i)web_find_mark[i]=0;
 for(uint32_t m=0;m<F.n;++m)web_find_mark[F.fa[m]]=m==F.cur?2:1;
}
void web_find_run(){
 WebFind& F=web_find;F.n=0;F.cur=0;F.more=false;
 const char* q=F.field.text;const uint32_t ql=uint32_t(jfs::length(q));
 if(ql){
  for(uint32_t k=0;k<web_layout.nfrag&&!F.more;++k){
   const html::Frag& f=web_layout.frags[k];
   for(uint32_t o=0;o<f.len;++o){
    uint32_t kk=k,oo=o,i=0;bool ok=true;
    while(i<ql){
     const html::Frag& g=web_layout.frags[kk];char ch;
     if(oo<g.len){ch=web_doc.pool[g.text+oo];++oo;}
     else{if(kk+1>=web_layout.nfrag){ok=false;break;}++kk;oo=0;ch=' ';}
     if(web_lower(ch)!=web_lower(q[i])){ok=false;break;}
     ++i;
    }
    if(ok){if(F.n<web_find_max)F.fa[F.n++]=k;else{F.more=true;break;}}
   }
  }
 }
 web_find_mark_cur();
}
void web_find_show_current(const WebView& v){
 WebFind& F=web_find;if(!F.n)return;
 const uint32_t k=F.fa[F.cur];
 for(uint32_t l=0;l<web_layout.nline;++l){const html::Line& L=web_layout.lines[l];
  if(k>=L.first&&k<L.first+L.count){
   if(L.y<web.scroll||L.y+L.h>web.scroll+v.ph){web.scroll=L.y-v.ph/3;web_clamp(v);}
   break;}}
}
void web_find_step(int d){
 WebFind& F=web_find;if(!F.n)return;
 F.cur=(F.cur+F.n+uint32_t(d>0?1:F.n-1))%F.n;
 web_find_mark_cur();web_find_show_current(web_view(windows[web_window]));dirty=true;
}
void web_relayout(int width){
 WebMeasure m;web_layout.run(web_doc,width,m);web.laid_width=width;
 if(web_find.on)web_find_run();   // the words moved: find them again
}
const char* web_title_text(){
 static char t[260];
 const char* name=web_doc.title[0]?web_doc.title:web.address[0]?web.address:"Browser";
 copystr(t,name,sizeof t-12);append(t,sizeof t," - Browser");
 return t;
}
void web_remember(){
 // the page on screen goes on the Back list
 if(!web.address[0])return;
 if(web.nback==web_history_max){for(uint32_t i=1;i<web_history_max;++i)web.back[i-1]=web.back[i];--web.nback;}
 copystr(web.back[web.nback].address,web.address,sizeof web.back[0].address);web.back[web.nback].scroll=web.scroll;++web.nback;
}
// Puts parsed content on screen as the page at `address`.
void web_show(const char* address){
 if(web.push){web_remember();web.nfwd=0;}
 web.push=false;web_find.on=false;web_find.n=0;web_npic=0;web_pic_used=0;for(uint32_t i=0;i<html::Doc::max_imgs;++i)web_pic_of[i]=255;
 copystr(web.address,address,sizeof web.address);
 if(!web.editing)web.field.set(web.address);
 web_relayout(web_view(windows[web_window]).pw);
 web.scroll=web.restore_scroll>0?web.restore_scroll:0;web.restore_scroll=-1;
 web_clamp(web_view(windows[web_window]));
 web.hover_link=0;dirty=true;
}
void web_show_html(const char* address,const char* text,uint32_t n){web_doc.parse(text,n);web_show(address);}
// A page MOKI 64 writes itself: a heading, a message and some more lines.
void web_message_page(const char* address,const char* heading,const char* message,const char* more=""){
 static char page[4096];page[0]=0;
 append(page,sizeof page,"<title>");append(page,sizeof page,heading);append(page,sizeof page,"</title><h1>");
 append(page,sizeof page,heading);append(page,sizeof page,"</h1><p>");append(page,sizeof page,message);append(page,sizeof page,"</p>");
 append(page,sizeof page,more);
 web_show_html(address,page,uint32_t(jfs::length(page)));
}
const char web_home_page[]=
 "<title>MOKI 64 Home</title>"
 "<h1>Welcome to the MOKI 64 Browser</h1>"
 "<p>Type a web address in the box above and press <b>Enter</b>, or pick a page below.</p>"
 "<h2>Places to try</h2><ul>"
 "<li><a href=\"http://info.cern.ch/hypertext/WWW/TheProject.html\">The first web site</a> - CERN, 1991, still online</li>"
 "<li><a href=\"http://frogfind.com/\">FrogFind</a> - a search engine for old computers; it turns modern sites into simple pages</li>"
 "<li><a href=\"http://68k.news/\">68k.news</a> - today's news as simple pages</li>"
 "<li><a href=\"http://wiby.me/\">Wiby</a> - a search engine for simple, classic web sites</li>"
 "<li><a href=\"https://en.wikipedia.org/wiki/Special:Random\">A random Wikipedia article</a> - a secure page</li>"
 "<li><a href=\"http://example.com/\">example.com</a></li>"
 "</ul><p><i>These sites are run by other people and may change.</i></p>"
 "<h2>Good to know</h2><ul>"
 "<li>Secure pages (addresses that start with <code>https://</code>) open through a helper on your computer, which checks each site's certificate. Many big sites need scripts MOKI 64 does not run; FrogFind can show those as simple pages.</li>"
 "<li>Pictures (PNG and JPEG) are shown. A picture that cannot be shown appears as its description in [brackets].</li>"
 "<li>Pages saved with FETCH in the Console open from drive C:, for example <code>C:\\PAGE.HTM</code>.</li>"
 "<li>Keys: <b>Backspace</b> or <b>Alt+Left</b> go back, <b>Alt+Right</b> forward, <b>F5</b> reloads, "
 "<b>Ctrl+L</b> types an address, <b>Ctrl+F</b> finds words on the page, <b>Ctrl+D</b> adds a bookmark and <b>Ctrl+B</b> or the star shows them, <b>Esc</b> stops loading, the arrows, <b>Page Up</b> and <b>Page Down</b> scroll.</li>"
 "</ul>";

bool web_is_file(const char* a);
bool web_resolve_file(const char* base,const char* href,char* out,unsigned cap);
void web_pics_begin();
void web_stop(){
 if(web.load==WebLoad::Receive||(web.load==WebLoad::Sheet&&web_sheet.phase==2)||(web.load==WebLoad::Pic&&web_picload.phase==2))net::http_cancel();
 if(web.load==WebLoad::Lookup||(web.load==WebLoad::Sheet&&web_sheet.phase==1)||(web.load==WebLoad::Pic&&web_picload.phase==1))net::lookup_abandon();
 web.load=WebLoad::Idle;dirty=true;
}
bool web_loading(){return web.load!=WebLoad::Idle;}
void web_set_status(const char* a,const char* b=""){copystr(web.status,a,sizeof web.status);append(web.status,sizeof web.status,b);dirty=true;}

// ---- Bookmarks (0.66.71): kept in C:\BOOKMARKS.TXT, one "address, tab, title" line each ------------
constexpr uint32_t web_book_max=100;
struct WebBook{char address[512];char title[100];};
WebBook web_books[web_book_max];uint32_t web_nbook=0;bool web_book_loaded=false;
bool web_starts(const char* a,const char* p){while(*p){if(*a!=*p)return false;++a;++p;}return true;}
const char web_book_path[]="C:\\BOOKMARKS.TXT";
const char* web_file_write(const char* path,const void* d,uint32_t n){
#ifdef WEB_PROGRAM
 return b_write_all(path,d,n);
#else
 int id=filesystem.resolve(path);
 if(id<0){if(!filesystem.create(path))return filesystem.error;id=filesystem.resolve(path);}
 if(id<0||!filesystem.rewrite(unsigned(id),n,0,static_cast<const uint8_t*>(d),n))return filesystem.error;
 return nullptr;
#endif
}
void web_book_save(){
 static char out[web_book_max*(512+100+4)];uint32_t n=0;
 for(uint32_t i=0;i<web_nbook;++i){
  for(const char* c=web_books[i].address;*c;++c)out[n++]=*c;
  out[n++]='\t';
  for(const char* c=web_books[i].title;*c;++c)out[n++]=*c;
  out[n++]='\n';
 }
 const char* why=web_file_write(web_book_path,out,n);
 if(why)web_set_status("Could not save the bookmarks: ",why);
}
void web_book_load(){
 if(web_book_loaded)return;
 web_book_loaded=true;web_nbook=0;
 static char in[web_book_max*(512+100+4)+4];uint64_t size=0;
#ifdef WEB_PROGRAM
 if(b_read_all(web_book_path,reinterpret_cast<uint8_t*>(in),sizeof in-1,size))return;
#else
 const int id=filesystem.resolve(web_book_path);if(id<0)return;
 size=filesystem.entries()[id].size;if(size>sizeof in-1)return;
 if(size&&!filesystem.read_at(unsigned(id),0,reinterpret_cast<uint8_t*>(in),size))return;
#endif
 in[size]=0;
 for(uint32_t i=0;i<size&&web_nbook<web_book_max;){
  WebBook& b=web_books[web_nbook];uint32_t a=0,t=0;
  while(i<size&&in[i]!='\t'&&in[i]!='\n'){if(a+1<sizeof b.address)b.address[a++]=in[i];++i;}
  b.address[a]=0;
  if(i<size&&in[i]=='\t'){++i;while(i<size&&in[i]!='\n'){if(t+1<sizeof b.title&&in[i]!='\r')b.title[t++]=in[i];++i;}}
  b.title[t]=0;if(i<size)++i;
  if(a)++web_nbook;
 }
}
bool web_book_add(){
 web_book_load();
 if(!web.address[0]||jfs::same(web.address,"about:bookmarks")){web_set_status("Open a page first, then press Ctrl+D");return false;}
 for(uint32_t i=0;i<web_nbook;++i)if(jfs::same(web_books[i].address,web.address)){web_set_status("This page is already in the bookmarks");return false;}
 if(web_nbook>=web_book_max){web_set_status("The bookmarks are full (100)");return false;}
 WebBook& b=web_books[web_nbook];
 copystr(b.address,web.address,sizeof b.address);
 const char* t=web_doc.title[0]?web_doc.title:web.address;uint32_t k=0;
 for(;t[k]&&k+1<sizeof b.title;++k)b.title[k]=(uint8_t(t[k])<32||t[k]=='\t')?' ':t[k];
 b.title[k]=0;++web_nbook;
 web_book_save();web_set_status("Added to the bookmarks (press Ctrl+B to see them)");return true;
}
void web_book_remove(uint32_t n){
 web_book_load();
 if(n>=web_nbook)return;
 for(uint32_t i=n+1;i<web_nbook;++i)web_books[i-1]=web_books[i];
 --web_nbook;web_book_save();
}
void web_esc(char* out,uint32_t cap,const char* s){
 for(;*s;++s){
  const char* r=*s=='&'?"&amp;":*s=='<'?"&lt;":*s=='>'?"&gt;":*s=='"'?"&quot;":nullptr;
  if(r)append(out,cap,r);else{char c[2]={*s,0};append(out,cap,c);}
 }
}
void web_book_page(){
 web_book_load();
 static char page[web_book_max*1800+1024];page[0]=0;
 append(page,sizeof page,"<title>Bookmarks</title><h1>Bookmarks</h1>");
 if(!web_nbook)append(page,sizeof page,"<p>There are no bookmarks yet. Open a page and press <b>Ctrl+D</b> to add it here.</p>");
 else{
  append(page,sizeof page,"<ul>");
  for(uint32_t i=0;i<web_nbook;++i){
   char num[12];uint32_t x=i,k=0;char t[12];if(!x)t[k++]='0';while(x){t[k++]=char('0'+x%10);x/=10;}for(uint32_t j=0;j<k;++j)num[j]=t[k-1-j];num[k]=0;
   append(page,sizeof page,"<li><a href=\"");web_esc(page,sizeof page,web_books[i].address);append(page,sizeof page,"\">");
   web_esc(page,sizeof page,web_books[i].title[0]?web_books[i].title:web_books[i].address);
   append(page,sizeof page,"</a> - <a href=\"about:remove?");append(page,sizeof page,num);append(page,sizeof page,"\">remove</a></li>");
  }
  append(page,sizeof page,"</ul>");
 }
 append(page,sizeof page,"<p><i>Ctrl+D adds the page you are on. The list is kept in C:\\BOOKMARKS.TXT.</i></p>");
 web_show_html("about:bookmarks",page,uint32_t(jfs::length(page)));
}
// A file on drive C:.
void web_open_file(const char* path){
 if(wbp_on()){wbp_go(path);return;}
#ifdef WEB_PROGRAM
 uint64_t size=0;
 {const char* why=web_file_read(path,size);
  if(why){web_message_page(path,jfs::same(why,"NO SUCH FILE.")?"File not found":"Cannot read the file",jfs::same(why,"NO SUCH FILE.")?"MOKI 64 could not find this file.":why);return;}}
#else
 const int id=filesystem.resolve(path);
 if(id<0){web_message_page(path,"File not found","MOKI 64 could not find this file on drive C:.");return;}
 const uint64_t size=filesystem.entries()[id].size;
 if(size>sizeof web_buffer){web_message_page(path,"File too large","The Browser opens files of up to 4 MB.");return;}
 if(size&&!filesystem.read_at(unsigned(id),0,web_buffer,size)){web_message_page(path,"Cannot read the file",filesystem.error);return;}
#endif
 // .HTM and .HTML are pages; anything else is shown as plain text
 const char* dot=nullptr;for(const char* c=path;*c;++c)if(*c=='.')dot=c;
 const bool page=dot&&(jfs::same(dot,".HTM")||jfs::same(dot,".HTML"));
 if(page){
  web_doc.parse(reinterpret_cast<const char*>(web_buffer),uint32_t(size));
  if(web_doc.nsheet_link){      // style sheets next to the page on drive C:
   uint32_t all=0;
   for(uint32_t i=0;i<web_doc.nsheet_link;++i){
    char to[1024];if(!web_resolve_file(path,web_doc.sheet_link[i],to,sizeof to)||!web_is_file(to))continue;
    uint64_t sz=0;bool ok=false;
#ifdef WEB_PROGRAM
    ok=b_read_all(to,web_css_buf,sizeof web_css_buf,sz)==nullptr;
#else
    { const int id=filesystem.resolve(to);if(id>=0){sz=filesystem.entries()[id].size;ok=sz<=sizeof web_css_buf&&(!sz||filesystem.read_at(unsigned(id),0,web_css_buf,sz));} }
#endif
    if(ok&&sz&&all+sz+1<sizeof web_css_all){for(uint64_t k=0;k<sz;++k)web_css_all[all++]=char(web_css_buf[k]);web_css_all[all++]='\n';}
   }
   if(all)web_doc.parse(reinterpret_cast<const char*>(web_buffer),uint32_t(size),web_css_all,all);
  }
 }else web_doc.plain(reinterpret_cast<const char*>(web_buffer),uint32_t(size));
 web_show(path);
 if(page)web_pics_begin();
}
// Starts loading an address typed or clicked. push: the page on screen goes on the Back list.
void web_go(const char* typed,bool push,int restore_scroll=-1){
 if(wbp_on()){wbp_go(typed);return;}
 web_stop();
 char a[1024];uint32_t n=0;while(*typed==' ')++typed;while(typed[n]&&n+1<sizeof a){a[n]=typed[n];++n;}while(n&&a[n-1]==' ')--n;a[n]=0;
 if(!n)return;
 web.push=push;web.restore_scroll=restore_scroll;web.hops=0;web.editing=false;
 log("BROWSER: go ");log(a);log("\n");
 if(jfs::same(a,web_home)||jfs::same(a,"home")){web_show_html(web_home,web_home_page,sizeof web_home_page-1);web_set_status("Done");return;}
 if(jfs::same(a,"about:bookmarks")){web_book_page();web_set_status("Done");return;}
 if(web_starts(a,"about:remove?")){
  uint32_t n=0;for(const char* c=a+13;*c>='0'&&*c<='9';++c)n=n*10+uint32_t(*c-'0');
  web.push=false;web_book_remove(n);web_book_page();web_set_status("Removed");return;
 }
 if(((a[0]>='A'&&a[0]<='Z')||(a[0]>='a'&&a[0]<='z'))&&a[1]==':'&&(a[2]=='\\'||a[2]=='/'||!a[2])){
  if(a[0]!='C'&&a[0]!='c'){web_message_page(a,"Drive not available","The Browser opens files from drive C:.");return;}
  web_open_file(a);web_set_status("Done");return;
 }
 // a web address ("http://" may be left out)
 copystr(web.target,a,sizeof web.target);
 bool scheme=false;for(uint32_t i=0;a[i]&&a[i]!='/';++i)if(a[i]==':'&&a[i+1]=='/'&&a[i+2]=='/')scheme=true;
 if(!scheme){copystr(web.target,"http://",sizeof web.target);append(web.target,sizeof web.target,a);}
 if(!net::parse_url(web.target,web.url)){
  web_message_page(web.target,"Not a web address","MOKI 64 cannot open this kind of address. Web addresses look like <code>http://example.com/</code>.");web_set_status("Done");return;
 }
 if(web.url.https&&!::net_https_port()){web_no_helper(web.target);return;}
 if(!net::started){
  web_message_page(web.target,"No network","MOKI 64 did not find a network card it can use.","<p>It works with Intel e1000 cards. In QEMU, start MOKI 64 with <code>bash run.sh</code> (it adds one).</p>");
  web_set_status("No network");return;
 }
 web.started=web.progress_at=sys_now();web.last_len=0;
 web.load=WebLoad::Address;web_set_status("Waiting for a network address...");
}
bool web_is_file(const char* a){return ((a[0]>='A'&&a[0]<='Z')||(a[0]>='a'&&a[0]<='z'))&&a[1]==':'&&(a[2]=='\\'||a[2]=='/'||!a[2]);}
// A link on a page from drive C:: relative to that page's folder.
bool web_resolve_file(const char* base,const char* href,char* out,unsigned cap){
 if(web_is_file(href)){copystr(out,href,cap);return true;}
 for(const char* c=href;*c&&*c!='/';++c)if(*c==':')return false;          // http://, mailto: ...
 out[0]=0;
 if(href[0]=='/'||href[0]=='\\'){out[0]=base[0];out[1]=':';out[2]=0;}
 else{unsigned cut=0;for(unsigned i=0;base[i];++i)if(base[i]=='\\'||base[i]=='/')cut=i+1;copystr(out,base,cut+1<cap?cut+1:cap);}
 unsigned n=unsigned(jfs::length(out));
 for(const char* c=href;*c&&*c!='#'&&*c!='?'&&n+1<cap;++c)out[n++]=*c=='/'?'\\':*c;
 out[n]=0;return true;
}
void web_follow(uint16_t link){
 const char* href=web_doc.link_address(link);
 char to[1024];
 if(href[0]=='a'&&href[1]=='b'&&href[2]=='o'&&href[3]=='u'&&href[4]=='t'&&href[5]==':'){web_go(href,true);return;}
 if(web_is_file(web.address)&&web_resolve_file(web.address,href,to,sizeof to)){web_go(to,true);return;}
 if(!html::resolve(web.address,href,to,sizeof to)){web_set_status("The Browser cannot open ",href);return;}
 // a link to a part of this page: stay here
 uint32_t i=0;while(web.address[i]&&web.address[i]!='#'&&to[i]==web.address[i])++i;
 if(to[i]=='#'&&(!web.address[i]||web.address[i]=='#')){web_set_status("Done");return;}
 web_go(to,true);
}
// Secure pages (0.25.0) go through run.sh's helper on the computer, which makes the secure
// connection and checks the site's certificate. Without it (MOKI 64 started some other way)
// they cannot open.
void web_no_helper(const char* address){
 web_message_page(address,"Secure page","This is a secure (https://) address. MOKI 64 opens secure pages with a helper on your computer, and the helper is not running.",
  "<p>Start MOKI 64 with <code>bash run.sh</code>: it starts the helper. Or try the plain <code>http://</code> address.</p>");
 web_set_status("Secure pages need bash run.sh");
}
// Starts loading web.url (https) through the helper. False when it could not start (a message is shown).
bool web_start_secure(uint32_t now){
 if(!net::http_start(net::computer(),web.url,web_buffer,sizeof web_buffer,::net_https_port())){
  web.load=WebLoad::Idle;web_message_page(web.target,"Cannot connect","MOKI 64 could not open a connection to the secure-page helper.");web_set_status("Done");return false;
 }
 web.load=WebLoad::Receive;web.started=web.progress_at=now;web.last_len=0;web_set_status("Connecting securely to ",web.url.host);
 return true;
}
// One step of loading the page's style sheets, one after the other; a sheet that cannot be had is skipped.
void web_sheet_finish(){
 web.load=WebLoad::Idle;
 if(web_sheet.all_len){
  const int top=web.scroll;
  web_doc.parse(reinterpret_cast<const char*>(web_buffer+web_sheet.page_off),web_sheet.page_len,web_css_all,web_sheet.all_len);
  const WebView v=web_view(windows[web_window]);
  web_relayout(v.pw);web.scroll=top;web_clamp(v);web.hover_link=0;
 }
web_set_status("Done");dirty=true;
 web_pics_begin();
}
void web_sheet_tick(uint32_t now){
 WebSheets& S=web_sheet;
 for(;;){
  if(S.phase==0){
   if(S.idx>=S.n){web_sheet_finish();return;}
   net::Url u;
   if(!net::parse_url(S.url[S.idx],u)||(u.https&&!::net_https_port())){++S.idx;continue;}
   S.cur=u;S.started=S.progress=now;S.last=0;
   if(u.https){if(!net::http_start(net::computer(),u,web_css_buf,sizeof web_css_buf,::net_https_port())){++S.idx;continue;}S.phase=2;return;}
   if(!net::has_address()||!net::lookup_start(u.host)){++S.idx;continue;}
   S.phase=1;return;
  }
  if(S.phase==1){
   if(net::lookup_state.done){
    if(!net::lookup_state.found||!net::http_start(net::lookup_state.addr,S.cur,web_css_buf,sizeof web_css_buf)){++S.idx;S.phase=0;continue;}
    S.phase=2;S.started=S.progress=now;return;
   }
   if(now-S.started>6000){net::lookup_abandon();++S.idx;S.phase=0;continue;}
   return;
  }
  if(net::http.len!=S.last){S.last=net::http.len;S.progress=now;}
  if(net::http.failed){++S.idx;S.phase=0;continue;}
  if(!net::http.done){if(now-S.progress>10000||now-S.started>40000){net::http_cancel();++S.idx;S.phase=0;continue;}return;}
  { net::Reply r;
    if(net::parse_reply(web_css_buf,net::http.len,r)&&r.status==200){
     const uint32_t room=uint32_t(sizeof web_css_all)-S.all_len-1;uint32_t n=r.body_len<room?r.body_len:room;
     for(uint32_t k=0;k<n;++k)web_css_all[S.all_len++]=char(web_css_buf[r.body+k]);
     if(S.all_len+1<sizeof web_css_all)web_css_all[S.all_len++]='\n';
    }
  }
  ++S.idx;S.phase=0;
 }
}
// The page is on screen; fetch the style sheets it names.
void web_sheets_begin(uint32_t body_off,uint32_t body_len){
 WebSheets& S=web_sheet;
 S.n=0;S.idx=0;S.phase=0;S.all_len=0;S.page_off=body_off;S.page_len=body_len;
 for(uint32_t i=0;i<web_doc.nsheet_link;++i){
  char to[1024];
  if(html::resolve(web.address,web_doc.sheet_link[i],to,sizeof to)){uint32_t k=0;while(to[k]&&k+1<sizeof S.url[0]){S.url[S.n][k]=to[k];++k;}S.url[S.n][k]=0;++S.n;}
 }
 if(!S.n)return;
 web.load=WebLoad::Sheet;web_set_status("Loading the page's style sheets...");
}
// ---- pictures ----------------------------------------------------------------------------------------------------------
// Gives each <img> of the page its entry in web_pic (the same address shares one) and tells the page how far each one is.
// True when any picture is known, so the page must be laid out again.
bool web_pic_sync(){
 bool any=false;
 for(uint32_t i=0;i<web_doc.nimg;++i){
  char to[1024];bool ok;
  if(web_is_file(web.address))ok=web_resolve_file(web.address,web_doc.imgs[i].src,to,sizeof to)&&web_is_file(to);
  else ok=html::resolve(web.address,web_doc.imgs[i].src,to,sizeof to);
  int e=-1;
  if(ok){
   for(uint32_t k=0;k<web_npic;++k)if(jfs::same(web_pic[k].url,to)){e=int(k);break;}
   if(e<0&&web_npic<web_pic_max){e=int(web_npic++);copystr(web_pic[e].url,to,sizeof web_pic[e].url);web_pic[e].state=0;}
  }
  web_pic_of[i]=e<0?255:uint8_t(e);
  html::Doc::ImgSlot& sl=web_doc.slot[i];
  if(e>=0&&web_pic[e].state==1){sl={1,web_pic[e].sw,web_pic[e].sh};any=true;}
  else if(e<0||web_pic[e].state==2){sl={2,0,0};any=true;}
  else sl={0,0,0};
 }
 return any;
}
void web_pic_relayout(){
 const int top=web.scroll;const WebView v=web_view(windows[web_window]);
 web_relayout(web.laid_width>0?web.laid_width:v.pw);web.scroll=top;web_clamp(v);dirty=true;
}
img::Work web_pic_setup(uint8_t* data,uint32_t n){
 img::Work w;
 w.raw=web_pic_raw;w.raw_cap=sizeof web_pic_raw;w.comp=data;w.comp_cap=n;   // the data chunks are joined where they lie (each moves toward the front)
 w.full=web_pic_tmp;w.full_cap=web_pic_tmp_pixels;   // an interlaced PNG is built in the output space: row by row it is read before it is overwritten
 w.coef=reinterpret_cast<int16_t*>(web_pic_raw);w.coef_cap=sizeof web_pic_raw/2;
 w.strip=web_pic_strip;w.strip_cap=sizeof web_pic_strip;w.acc=web_pic_acc;w.acc_cap=sizeof web_pic_acc/4;w.row=web_pic_row;w.row_cap=sizeof web_pic_row;
 return w;
}
bool web_pic_decode(WebPic& P,uint8_t* data,uint32_t n){
 img::Work w=web_pic_setup(data,n);
 img::Image im;im.px=web_pic_tmp;im.cap=web_pic_tmp_pixels;
 if(!img::decode(data,n,w,im))return false;
 const uint32_t cnt=uint32_t(im.w)*uint32_t(im.h);
 if(!cnt||web_pic_used+cnt>web_pic_pixels)return false;
 for(uint32_t k=0;k<cnt;++k)web_pic_px[web_pic_used+k]=web_pic_tmp[k];
 P.off=web_pic_used;P.w=uint16_t(im.w);P.h=uint16_t(im.h);P.sw=uint16_t(im.src_w);P.sh=uint16_t(im.src_h);web_pic_used+=cnt;
 return true;
}
void web_pic_finish(uint32_t e,bool ok){
 web_pic[e].state=ok?1:2;
 web_pic_sync();web_pic_relayout();
}
// Looks at the page's pictures and starts fetching the ones not in hand.
void web_pics_begin(){
 if(!web_doc.nimg)return;
 const bool known=web_pic_sync();
 if(known)web_pic_relayout();
 bool pending=false;for(uint32_t k=0;k<web_npic;++k)if(web_pic[k].state==0)pending=true;
 if(!pending)return;
 web_picload=WebPicLoad{};
 web.load=WebLoad::Pic;web_set_status("Loading pictures...");
}
void web_pics_tick(uint32_t now){
 WebPicLoad& S=web_picload;
 for(;;){
  if(S.phase==0){
   while(S.idx<web_npic&&web_pic[S.idx].state!=0)++S.idx;
   if(S.idx>=web_npic){web.load=WebLoad::Idle;web_set_status("Done");dirty=true;return;}
   WebPic& P=web_pic[S.idx];
   if(web_is_file(P.url)){
    uint64_t sz=0;bool ok=false;
#ifdef WEB_PROGRAM
    ok=b_read_all(P.url,web_pic_file,sizeof web_pic_file,sz)==nullptr;
#else
    { const int id=filesystem.resolve(P.url);if(id>=0){sz=filesystem.entries()[id].size;ok=sz<=sizeof web_pic_file&&(!sz||filesystem.read_at(unsigned(id),0,web_pic_file,sz));} }
#endif
    web_pic_finish(S.idx,ok&&sz&&web_pic_decode(P,web_pic_file,uint32_t(sz)));
    ++S.idx;return;                       // one at a time, so the window stays alive
   }
   net::Url u;
   if(!net::parse_url(P.url,u)||(u.https&&!::net_https_port())){P.state=2;++S.idx;continue;}
   S.cur=u;S.started=S.progress=now;S.last=0;
   if(u.https){if(!net::http_start(net::computer(),u,web_pic_file,sizeof web_pic_file,::net_https_port())){P.state=2;++S.idx;continue;}S.phase=2;return;}
   if(!net::has_address()||!net::lookup_start(u.host)){P.state=2;++S.idx;continue;}
   S.phase=1;return;
  }
  WebPic& P=web_pic[S.idx];
  if(S.phase==1){
   if(net::lookup_state.done){
    if(!net::lookup_state.found||!net::http_start(net::lookup_state.addr,S.cur,web_pic_file,sizeof web_pic_file)){P.state=2;++S.idx;S.phase=0;continue;}
    S.phase=2;S.started=S.progress=now;return;
   }
   if(now-S.started>6000){net::lookup_abandon();P.state=2;++S.idx;S.phase=0;continue;}
   return;
  }
  if(net::http.len!=S.last){S.last=net::http.len;S.progress=now;}
  if(net::http.failed){P.state=2;++S.idx;S.phase=0;continue;}
  if(!net::http.done){if(now-S.progress>10000||now-S.started>60000){net::http_cancel();P.state=2;++S.idx;S.phase=0;continue;}return;}
  { net::Reply r;bool ok=false;
    if(net::parse_reply(web_pic_file,net::http.len,r)&&r.status==200&&!net::http.truncated&&r.body_len)ok=web_pic_decode(P,web_pic_file+r.body,r.body_len);
    const uint32_t e=S.idx;++S.idx;S.phase=0;
    web_pic_finish(e,ok);return;
  }
 }
}
// Draws picture `e` scaled to w x h with its top left corner at (x,y), inside the clip.
void web_draw_pic(int x,int y,int w,int h,int e){
 int x0=x,y0=y,x1=x+w,y1=y+h;
 if(x0<tu_clip.x)x0=tu_clip.x;if(y0<tu_clip.y)y0=tu_clip.y;
 if(x1>tu_clip.x+tu_clip.w)x1=tu_clip.x+tu_clip.w;if(y1>tu_clip.y+tu_clip.h)y1=tu_clip.y+tu_clip.h;
 if(x0<0)x0=0;if(y0<0)y0=0;if(x1>width)x1=width;if(y1>height)y1=height;
 if(x1<=x0||y1<=y0||w<=0||h<=0)return;
 if(e<0||web_pic[e].state!=1){      // not here yet: an empty frame
  tu_clip_box(x,y,w,h,0xc5cdd4);if(w>2&&h>2)tu_clip_box(x+1,y+1,w-2,h-2,0xf1f4f6);return;
 }
 const WebPic& P=web_pic[e];const uint32_t* src=web_pic_px+P.off;
 const unsigned rs=fb->red_mask_shift,gs=fb->green_mask_shift,bs=fb->blue_mask_shift;
 const uint32_t keep=~((255u<<rs)|(255u<<gs)|(255u<<bs));
 for(int py=y0;py<y1;++py){
  const uint32_t* row=src+uint64_t(uint64_t(py-y)*P.h/uint32_t(h))*P.w;
  uint32_t* dst=buffer+size_t(py)*size_t(width);
  for(int px=x0;px<x1;++px){
   const uint32_t c=row[uint64_t(uint64_t(px-x)*P.w/uint32_t(w))];
   const unsigned a=c>>24;
   if(a==255)dst[px]=(dst[px]&keep)|(((c>>16)&255)<<rs)|(((c>>8)&255)<<gs)|((c&255)<<bs);
   else if(a){
    const uint32_t p=dst[px];
    const unsigned r=(((c>>16)&255)*a+((p>>rs)&255)*(255-a)+127)/255,g=(((c>>8)&255)*a+((p>>gs)&255)*(255-a)+127)/255,b=((c&255)*a+((p>>bs)&255)*(255-a)+127)/255;
    dst[px]=(p&keep)|(r<<rs)|(g<<gs)|(b<<bs);
   }
  }
 }
}
// One step of a load; called from the desktop loop.
void web_tick(){
 if(wbp_on()){wbp_tick();return;}
 if(web.load==WebLoad::Idle)return;
 const uint32_t now=sys_now();
 if(web.load==WebLoad::Sheet){web_sheet_tick(now);return;}
 if(web.load==WebLoad::Pic){web_pics_tick(now);return;}
 if(web.load==WebLoad::Address){
  if(net::has_address()){
   if(web.url.https){if(!print_busy())web_start_secure(now);return;}   // the helper looks the name up
   if(!net::lookup_start(web.url.host)){web.load=WebLoad::Idle;web_message_page(web.target,"Cannot look up the address",web.url.host);web_set_status("Done");return;}
   web.load=WebLoad::Lookup;web.started=now;web_set_status("Looking up ",web.url.host);
  }else if(now-web.started>10000){
   web.load=WebLoad::Idle;
   web_message_page(web.target,"No network address",net::link_up()?"MOKI 64 has no network address yet. Is there a DHCP server? Try IPCONFIG /RENEW in the Console.":"The network cable is not connected.");
   web_set_status("Done");
  }
  return;
 }
 if(web.load==WebLoad::Lookup){
  if(net::lookup_state.done){
   if(print_busy())return;                                      // a print job has the connection; wait
   if(!net::lookup_state.found){web.load=WebLoad::Idle;
    static char more[400];more[0]=0;append(more,sizeof more,"<p><b>");append(more,sizeof more,web.url.host);append(more,sizeof more,"</b></p><p>Check the address for typing mistakes.</p>");
    web_message_page(web.target,"Server not found","MOKI 64 could not find a computer with this name:",more);web_set_status("Done");return;}
   if(!net::http_start(net::lookup_state.addr,web.url,web_buffer,sizeof web_buffer)){web.load=WebLoad::Idle;web_message_page(web.target,"Cannot connect","MOKI 64 could not open a connection.");web_set_status("Done");return;}
   web.load=WebLoad::Receive;web.started=web.progress_at=now;web.last_len=0;web_set_status("Connecting to ",web.url.host);
  }else if(now-web.started>8000){net::lookup_abandon();web.load=WebLoad::Idle;web_message_page(web.target,"Server not found","The name server did not answer.");web_set_status("Done");}
  return;
 }
 // Receive
 if(net::http.len!=web.last_len){
  web.last_len=net::http.len;web.progress_at=now;
  char s[120];copystr(s,"Loading ",sizeof s);append(s,sizeof s,web.url.host);append(s,sizeof s," - ");char k[24];decimal(web.last_len/1024,k);append(s,sizeof s,k);append(s,sizeof s," KB");
  web_set_status(s);
 }else if(net::http.connected&&web.status[0]=='C'){web_set_status("Waiting for ",web.url.host);}
 if(net::http.failed){
  web.load=WebLoad::Idle;
  web_message_page(web.target,net::http.connected?"Connection broken":"Cannot connect",
   !net::http.connected&&net::http.error==ERR_RST?"The server refused the connection.":net::http.connected?"The connection broke before the page arrived.":"MOKI 64 could not connect to the server.");
  web_set_status("Done");return;
 }
 if(!net::http.done){
  if(now-web.progress_at>30000){net::http_cancel();web.load=WebLoad::Idle;web_message_page(web.target,"The server stopped answering","Nothing arrived for 30 seconds.");web_set_status("Done");}
  return;
 }
 web.load=WebLoad::Idle;
 net::Reply r;
 if(!net::parse_reply(web_buffer,net::http.len,r)){web_message_page(web.target,"Not a web page","The server's reply was not HTTP.");web_set_status("Done");return;}
 if((r.status==301||r.status==302||r.status==303||r.status==307||r.status==308)&&r.location[0]){
  if(++web.hops>5){web_message_page(web.target,"Too many redirects","The page kept moving to other addresses.");web_set_status("Done");return;}
  char to[1024];
  if(!html::resolve(web.target,r.location,to,sizeof to)){web_message_page(web.target,"Cannot follow","The page moved to an address MOKI 64 cannot open.");web_set_status("Done");return;}
  net::Url next;
  if(!net::parse_url(to,next)){web_message_page(to,"Cannot follow","The page moved to an address MOKI 64 cannot open.");web_set_status("Done");return;}
  if(next.https&&!::net_https_port()){web_no_helper(to);return;}
  copystr(web.target,to,sizeof web.target);web.url=next;
  if(next.https){web_start_secure(now);return;}
  if(!net::lookup_start(web.url.host)){web_message_page(web.target,"Cannot look up the address",web.url.host);web_set_status("Done");return;}
  web.load=WebLoad::Lookup;web.started=now;web_set_status("Moved; looking up ",web.url.host);return;
 }
 const char* body=reinterpret_cast<const char*>(web_buffer+r.body);
 const bool text=!r.type[0]||(r.type[0]=='t'&&r.type[1]=='e'&&r.type[2]=='x'&&r.type[3]=='t')||jfs::same(r.type,"application/xhtml+xml")||jfs::same(r.type,"application/xml");
 const bool html_page=!r.type[0]||jfs::same(r.type,"text/html")||jfs::same(r.type,"application/xhtml+xml");
 if(!text){
  static char msg[300];msg[0]=0;append(msg,sizeof msg,"This address is a file (");append(msg,sizeof msg,r.type);append(msg,sizeof msg,"), not a page. To keep it, use FETCH address FILE in the Console.");
  web_message_page(web.target,"Not a page",msg);web_set_status("Done");return;
 }
 if(html_page)web_doc.parse(body,r.body_len);else web_doc.plain(body,r.body_len);
 web_show(web.target);
 char s[80];copystr(s,"Done",sizeof s);
 if(r.status!=200){copystr(s,"Done - the server said ",sizeof s);char c[8];decimal(unsigned(r.status),c);append(s,sizeof s,c);}
 if(net::http.truncated||web_doc.truncated)append(s,sizeof s," (page cut: too long)");
 web_set_status(s);
 if(html_page&&r.status==200&&web_doc.nsheet_link&&!net::http.truncated)web_sheets_begin(r.body,r.body_len);
 if(html_page&&web.load==WebLoad::Idle)web_pics_begin();
}

// ---- opening and closing --------------------------------------------------------------------------
void web_launch(){
 if(wbp_launch(nullptr))return;
 menu=false;auto& w=windows[web_window];
 if(!w.open){
  w.open=true;w.hidden=false;log("BROWSER: opened\n");
  if(!web.address[0]){web.nback=web.nfwd=0;web_go(web_home,false);}
 }
 fit(w);focus_window(web_window);dirty=true;
}
void web_request_close(){if(wbp_on()){wbp_close();return;}web_stop();auto& w=windows[web_window];w.open=false;w.hidden=false;web.editing=false;focus_visible_window();log("BROWSER: closed\n");dirty=true;}
void web_back(){
 if(!web.nback)return;
 if(web.nfwd==web_history_max){for(uint32_t i=1;i<web_history_max;++i)web.fwd[i-1]=web.fwd[i];--web.nfwd;}
 copystr(web.fwd[web.nfwd].address,web.address,sizeof web.fwd[0].address);web.fwd[web.nfwd].scroll=web.scroll;++web.nfwd;
 --web.nback;web_go(web.back[web.nback].address,false,web.back[web.nback].scroll);
}
void web_forward(){
 if(!web.nfwd)return;
 web_remember();
 --web.nfwd;web_go(web.fwd[web.nfwd].address,false,web.fwd[web.nfwd].scroll);
}
void web_reload(){if(web.address[0])web_go(web.address,false,web.scroll);}
void web_blur(){if(wbp_on())return;if(web.editing){web.editing=false;web.field.set(web.address);dirty=true;}web.thumb_drag=false;}
void web_edit_address(){web.editing=true;web.fresh=true;web.field.set(web.address);dirty=true;}

// ---- the right-click menu's commands (the menu itself is in context_actions.inc) ----------------
enum WebCmd{WC_BACK,WC_FORWARD,WC_RELOAD,WC_STOP,WC_HOME,WC_COPY_LINK,WC_COPY_ADDRESS,WC_COPY_TEXT};
uint16_t web_menu_link=0;                    // the link that was under the pointer
// The page's text, line by line, for Copy Page Text (pastes into Wordsmith or Bookkeeper).
uint32_t web_page_text(char* out,uint32_t cap){
 uint32_t n=0;
 for(uint32_t l=0;l<web_layout.nline&&n+2<cap;++l){
  const html::Line& L=web_layout.lines[l];
  int last_end=-1;
  for(uint32_t k=L.first;k<L.first+L.count&&n+2<cap;++k){
   const html::Frag& f=web_layout.frags[k];
   if((f.flags&html::F_BULLET)&&!f.len){out[n++]='*';out[n++]=' ';last_end=-1;continue;}
   if(!f.len)continue;
   if(last_end>=0&&f.x>last_end+1&&n+1<cap)out[n++]=' ';
   for(uint32_t i=0;i<f.len&&n+1<cap;++i)out[n++]=web_doc.pool[f.text+i];
   last_end=f.x+f.width;
  }
  if(n+1<cap)out[n++]='\n';
 }
 return n;
}
void web_command(int cmd){
 switch(cmd){
  case WC_BACK:web_back();break;case WC_FORWARD:web_forward();break;case WC_RELOAD:web_reload();break;
  case WC_STOP:web_stop();web_set_status("Stopped");break;case WC_HOME:web_go(web_home,true);break;
  case WC_COPY_LINK:{char to[1024];const char* href=web_doc.link_address(web_menu_link);
   if(web_is_file(web.address)){if(!web_resolve_file(web.address,href,to,sizeof to))copystr(to,href,sizeof to);}
   else if(!html::resolve(web.address,href,to,sizeof to))copystr(to,href,sizeof to);
   clip_put(-1,to,uint32_t(jfs::length(to)));web_set_status("Link address copied");break;}
  case WC_COPY_ADDRESS:clip_put(-1,web.address,uint32_t(jfs::length(web.address)));web_set_status("Page address copied");break;
  case WC_COPY_TEXT:{static char text[clip_text_max];const uint32_t n=web_page_text(text,sizeof text);clip_put(-1,text,n);web_set_status("Page text copied");break;}
 }
 dirty=true;
}

// ---- drawing ------------------------------------------------------------------------------------
// Pages whose background we cannot draw (a picture, a gradient) may ask for pale text on what is white here: text that would
// vanish is drawn in a plain color instead.
int web_bright(uint32_t c){return int((299*((c>>16)&255)+587*((c>>8)&255)+114*(c&255))/1000);}
uint32_t web_legible(uint32_t ink,uint32_t under,bool link){
 const int d=web_bright(ink)-web_bright(under);
 if(d>=110||d<=-110)return ink;
 const bool dark=web_bright(under)<128;
 return dark?(link?0x8ab4ff:0xf0f0f0):(link?web_link_ink:web_ink);
}
void web_frag_text(int x,int base,const html::Frag& f,uint32_t ink){
 const tuey::Style st=web_style(f.size,f.flags);
 const char* s=web_doc.pool+f.text;uint32_t xx=0;
 for(uint32_t i=0;i<f.len;++i){tu_rich_glyph(x+int((xx+32)/tuey::px64),base,st,uint8_t(s[i]),ink);xx+=tfonts.glyph(st,uint8_t(s[i])).advance;}
}
void web_button_icon(const TuRect& r,int i,bool on){
 const uint32_t c=on?0xffffff:0x6d7f8b;const int cx=r.x+r.w/2,cy=r.y+r.h/2;
 switch(i){
  case WB_BACK:case WB_FORWARD:{                         // an arrow: a triangle head and a shaft
   const bool left=i==WB_BACK;
   for(int k=0;k<7;++k){const int x=left?cx-7+k:cx+6-k;box(x,cy-k,1,2*k+1,c);}
   box(left?cx:cx-8,cy-2,9,5,c);break;}
  case WB_RELOAD:
   if(web_loading()){for(int k=0;k<10;++k){box(cx-5+k,cy-5+k,2,2,c);box(cx+4-k,cy-5+k,2,2,c);}}   // X: stop
   else{for(int a=0;a<28;++a){static const int8_t ring[28][2]={{0,-7},{2,-7},{4,-6},{5,-5},{6,-4},{7,-2},{7,0},{7,2},{6,4},{5,5},{4,6},{2,7},{0,7},{-2,7},{-4,6},{-5,5},{-6,4},{-7,2},{-7,0},{-7,-2},{-6,-4},{-5,-5},{-4,-6},{-2,-7},{0,-7},{0,-7},{0,-7},{0,-7}};
     if(a<24)box(cx+ring[a][0],cy+ring[a][1],2,2,c);}
    box(cx+1,cy-9,4,2,c);box(cx+1,cy-9,2,5,c);}
   break;
  case WB_HOME:
   for(int k=0;k<8;++k)box(cx-k,cy-7+k,2*k+1,1,c);
   box(cx-6,cy+1,12,7,c);box(cx-2,cy+3,4,5,0x354452);break;
  case WB_BOOK:{                                         // a five-pointed star
   static const char* const star[13]={"......#......",".....###.....",".....###.....","....#####....","#############",".###########.","..#########..","...#######...","...#######...","..####.####..","..###...###..",".###.....###.","##.........##"};
   for(int r=0;r<13;++r)for(int q=0;q<13;++q)if(star[r][q]=='#')box(cx-6+q,cy-7+r,1,1,c);
   break;}
 }
}
void paint_web_frame(const Window& w){if(wbp_on()){wbp_frame(w);return;}tu_paint_frame(w,web_window,web_title_text(),web_icon_16,web.hover_control);}
void paint_web(const Window& w){
 if(wbp_on()){wbp_paint(w);return;}
 const WebView v=web_view(w);
 if(web.laid_width!=v.pw){const int top=web.scroll;web_relayout(v.pw);web.scroll=top;}
 web_clamp(v);
 const TuRect saved=tu_clip;
 // toolbar
 box(v.tx,v.ty,v.tw,web_toolbar,0x23303b);
 for(int i=0;i<WB_COUNT;++i){
  const TuRect r=web_button_rect(v,i);
  const bool usable=i==WB_BACK?web.nback>0:i==WB_FORWARD?web.nfwd>0:true;
  box(r.x,r.y,r.w,r.h,web.hover_button==i&&usable?0x426f87:0x354452);box(r.x,r.y,r.w,1,0x4b606d);box(r.x,r.y+r.h-1,r.w,1,0x17242d);
  web_button_icon(r,i,usable);
 }
 { const TuRect a=web_address_rect(v);
   box(a.x,a.y,a.w,a.h,0xffffff);box(a.x,a.y+a.h-1,a.w,1,web.editing?0x3d8fd1:0xc5cdd4);
   tu_clip={a.x+2,a.y,a.w-4,a.h};
   const tuey::Style st=tuey::with_size(tuey::default_style,3);
   const char* text=web.editing?web.field.text:web.address;
   if(web.editing&&web.fresh){const int tw=tu_text_width(st,text);box(a.x+6,a.y+5,tw<a.w-12?tw:a.w-12,20,0xc8dcf0);}
   // keep the caret in view: drop characters from the left if needed
   uint32_t from=0;
   if(web.editing){char pre[300];for(;;){uint32_t k=0;for(uint32_t i=from;i<web.field.cursor&&k+1<sizeof pre;++i)pre[k++]=web.field.text[i];pre[k]=0;if(tu_text_width(st,pre)<=a.w-16||from>=web.field.cursor)break;++from;}}
   tu_text(a.x+6,a.y+21,st,text+from,web_ink);
   if(web.editing&&!web.fresh){char pre[300];uint32_t k=0;for(uint32_t i=from;i<web.field.cursor&&k+1<sizeof pre;++i)pre[k++]=web.field.text[i];pre[k]=0;box(a.x+6+tu_text_width(st,pre),a.y+5,2,20,web_ink);}
   if(!web.editing&&!web.address[0])tu_text(a.x+6,a.y+21,st,"Type a web address",0x9aa5ad);
   tu_clip=saved;
 }
 // the page
 const uint32_t page_color=web_doc.has_page_bg?web_doc.page_bg:web_page_bg;
 box(v.px,v.py,v.pw,v.ph,page_color);
 tu_clip={v.px,v.py,v.pw,v.ph};
 const uint32_t first=web_layout.line_at(web.scroll);
 for(int pass=0;pass<2;++pass){      // pass 1: the lines of floated boxes, over the others
 for(uint32_t l=pass?web_layout.nmain:first;l<(pass?web_layout.nline:web_layout.nmain);++l){
  const html::Line& L=web_layout.lines[l];
  const int y=v.py+L.y-web.scroll;if(y>v.py+v.ph){if(pass)continue;break;}
  if(pass&&y+int(L.h)<v.py)continue;
  const uint32_t line_color=L.bg?web_doc.pal[L.bg]:page_color;
  if(L.bg){const int fl=L.fl<0?0:L.fl,fr=L.fr>v.pw?v.pw:L.fr;if(fr>fl)tu_clip_box(v.px+fl,y,fr-fl,L.h,line_color);}
  if(L.barr&&L.fr>L.barr)tu_clip_box(v.px+L.fr-L.barr,y,L.barr,L.h,web_doc.pal[L.bar]);
  if(L.barw)tu_clip_box(v.px+L.barx,y,L.barw,L.h,web_doc.pal[L.bar]);
  if(L.rule){tu_clip_box(v.px+html::margin,y+L.h/2,v.pw-2*html::margin,1,0xc5cdd4);continue;}
  const int base=y+L.base;
  for(uint32_t k=L.first;k<L.first+L.count;++k){
   const html::Frag& f=web_layout.frags[k];
   const uint32_t under=f.bg?web_doc.pal[f.bg]:line_color;
   uint32_t ink=(f.flags&html::F_LINK)?(f.link==web.hover_link?0x0b2f9a:web_link_ink):(f.flags&html::F_GRAY)?web_gray_ink:web_ink;
   if(f.fg)ink=web_doc.pal[f.fg];
   ink=web_legible(ink,under,(f.flags&html::F_LINK)!=0);
   const int x=v.px+f.x;
   if(f.bg){int bw=f.width;if(k+1<L.first+L.count&&web_layout.frags[k+1].bg==f.bg)bw=web_layout.frags[k+1].x-f.x;tu_clip_box(x,y,bw,L.h,under);}
   if(web_find.on&&web_find_mark[k])tu_clip_box(x-1,y,f.width+2,L.h,web_find_mark[k]==2?0xffb347:0xfff176);
   if(f.flags&html::F_BULLET){
    if(f.len)web_frag_text(x,base,f,web_ink);
    else{tu_clip_box(x+1,base-8,5,5,web_ink);tu_clip_box(x+2,base-9,3,7,web_ink);tu_clip_box(x,base-7,7,3,web_ink);}
    continue;
   }
   if(f.flags&html::F_IMG){web_draw_pic(x,base-int(f.height),int(f.width),int(f.height),f.text<html::Doc::max_imgs&&web_pic_of[f.text]!=255?int(web_pic_of[f.text]):-1);continue;}
   if(f.len)web_frag_text(x,base,f,ink);
   if(f.flags&html::F_UNDER)tu_clip_box(x,base+2,f.width,1,ink);
  }
 }
 }
 tu_clip=saved;
 // scroll bar
 box(v.sb_x,v.py,web_sb,v.ph,0xe4e9ed);
 { const int total=web_layout.height>v.ph?web_layout.height:v.ph;
   int th=int(int64_t(v.ph)*v.ph/total);if(th<24)th=24;if(th>v.ph)th=v.ph;
   const int ms=web_max_scroll(v);const int ty=v.py+(ms?int(int64_t(v.ph-th)*web.scroll/ms):0);
   box(v.sb_x+3,ty+2,web_sb-6,th-4,web.thumb_drag?0x6f8796:0x9aabb6);}
 // status bar
 box(v.tx,v.sy,v.tw,web_status,0x29353f);
 if(web_find.on){
   const WebFind& F=web_find;char line[200];copystr(line,"Find: ",sizeof line);
   tu_label(v.tx+8,v.sy+2,line,0xd5dde3,8);
   const tuey::Style st=tuey::with_size(tuey::default_style,3);
   box(v.tx+68,v.sy+2,220,web_status-4,0xffffff);
   tu_clip={v.tx+70,v.sy+2,216,web_status-4};
   tu_text(v.tx+72,v.sy+18,st,F.field.text,web_ink);
   { char pre[300];uint32_t k=0;for(uint32_t i=0;i<F.field.cursor&&k+1<sizeof pre;++i)pre[k++]=F.field.text[i];pre[k]=0;box(v.tx+72+tu_text_width(st,pre),v.sy+4,2,web_status-8,web_ink);}
   tu_clip=saved;
   char info[120];info[0]=0;
   if(!F.field.len)copystr(info,"Type what to find",sizeof info);
   else if(!F.n)copystr(info,"Not found",sizeof info);
   else{char nb[16];copystr(info,"",sizeof info);
    auto num=[&](uint32_t x){uint32_t k=0;char t[12];if(!x)t[k++]='0';while(x){t[k++]=char('0'+x%10);x/=10;}for(uint32_t i=0;i<k;++i)nb[i]=t[k-1-i];nb[k]=0;append(info,sizeof info,nb);};
    num(F.cur+1);append(info,sizeof info," of ");num(F.n);if(F.more)append(info,sizeof info,"+");append(info,sizeof info,"   Enter: next  Up: back  Esc: close");}
   tu_label(v.tx+300,v.sy+2,info,0xd5dde3,(v.tw-308)/10);
 }else
 { const char* s=web.hover_link?web_doc.link_address(web.hover_link):web.status;
   char line[300];
   if(web.hover_link){char to[1024];if(html::resolve(web.address,s,to,sizeof to))s=to;copystr(line,s,sizeof line);}else copystr(line,s,sizeof line);
   tu_label(v.tx+8,v.sy+2,line,0xd5dde3,(v.tw-16)/10);}
}

// ---- mouse and keyboard ---------------------------------------------------------------------------
void web_scroll_by(int dy){const WebView v=web_view(windows[web_window]);web.scroll+=dy;web_clamp(v);dirty=true;}
uint16_t web_link_under_pointer(const WebView& v){
 if(!hit(v.px,v.py,v.pw,v.ph))return 0;
 return web_layout.link_at(pointer_x-v.px,pointer_y-v.py+web.scroll);
}
void web_click(const Window& w){
 if(wbp_on()){wbp_press(w);return;}
 const WebView v=web_view(w);dirty=true;
 for(int i=0;i<WB_COUNT;++i){const TuRect r=web_button_rect(v,i);if(hit(r.x,r.y,r.w,r.h)){
  web_blur();
  if(i==WB_BACK)web_back();else if(i==WB_FORWARD)web_forward();else if(i==WB_RELOAD){if(web_loading()){web_stop();web_set_status("Stopped");}else web_reload();}else if(i==WB_BOOK)web_go("about:bookmarks",true);else web_go(web_home,true);
  return;}}
 { const TuRect a=web_address_rect(v);if(hit(a.x,a.y,a.w,a.h)){if(!web.editing)web_edit_address();else web.fresh=false;return;}}
 web_blur();
 if(hit(v.sb_x,v.py,web_sb,v.ph)){
  const int total=web_layout.height>v.ph?web_layout.height:v.ph;
  int th=int(int64_t(v.ph)*v.ph/total);if(th<24)th=24;if(th>v.ph)th=v.ph;
  const int ms=web_max_scroll(v);const int ty=v.py+(ms?int(int64_t(v.ph-th)*web.scroll/ms):0);
  if(pointer_y<ty)web_scroll_by(-(v.ph-40));else if(pointer_y>=ty+th)web_scroll_by(v.ph-40);
  else{web.thumb_drag=true;web.thumb_grab=pointer_y-ty;}
  return;
 }
 const uint16_t link=web_link_under_pointer(v);
 if(link)web_follow(link);
}
bool web_mouse_active(){return wbp_on()?wbp_mouse_active():web.thumb_drag;}
void web_mouse(bool held){
 if(wbp_on()){wbp_mouse(held);return;}
 if(!held){web.thumb_drag=false;dirty=true;return;}
 const WebView v=web_view(windows[web_window]);
 const int total=web_layout.height>v.ph?web_layout.height:v.ph;
 int th=int(int64_t(v.ph)*v.ph/total);if(th<24)th=24;if(th>v.ph)th=v.ph;
 const int range=v.ph-th;if(range<=0)return;
 int ty=pointer_y-web.thumb_grab-v.py;if(ty<0)ty=0;if(ty>range)ty=range;
 web.scroll=int(int64_t(ty)*web_max_scroll(v)/range);dirty=true;
}
void web_wheel(int ticks){
 if(wbp_on()){wbp_wheel(ticks);return;}
 const auto& w=windows[web_window];
 if(!w.open||w.hidden||window_at_pointer()!=web_window)return;
 web_scroll_by(-ticks*60);
}
bool web_hover(){
 if(wbp_on())return wbp_hover();
 const auto& w=windows[web_window];
 int control=-1,button=-1;uint16_t link=0;
 if(w.open&&!w.hidden&&window_at_pointer()==web_window){
  control=tu_control_under_pointer(web_window);
  const WebView v=web_view(w);
  for(int i=0;i<WB_COUNT;++i){const TuRect r=web_button_rect(v,i);if(hit(r.x,r.y,r.w,r.h))button=i;}
  link=web_link_under_pointer(v);
 }
 if(control==web.hover_control&&button==web.hover_button&&link==web.hover_link)return false;
 web.hover_control=control;web.hover_button=button;web.hover_link=link;return true;
}
void web_key(char c){
 if(wbp_on()){wbp_key(c);return;}
 dirty=true;
 if(web.editing){
  if(c=='\n'){char a[1024];copystr(a,web.field.text,sizeof a);web.editing=false;web_go(a,true);return;}
  if(c==27){web_blur();return;}
  if(web.fresh&&(c==8||c==7||(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&!key_alt))){web.field.set("");}
  web.fresh=false;
  if(key_ctrl&&(c=='v'||c=='V')){if(clip_has())for(uint32_t i=0;i<clip_text_len&&clip_text[i]!='\n'&&clip_text[i]!='\r';++i)web.field.insert(clip_text[i]);return;}
  if(key_ctrl&&(c=='a'||c=='A')){web.fresh=true;return;}
  switch(c){
   case 8:web.field.backspace();break;case 7:web.field.del();break;
   case 3:web.field.left();break;case 4:web.field.right();break;case 5:web.field.home();break;case 6:web.field.end();break;
   default:if(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&!key_alt)web.field.insert(c);
  }
  return;
 }
 const WebView v=web_view(windows[web_window]);
 if(key_ctrl&&(c=='f'||c=='F')){web_find.on=true;web_find.field.set(web_find.field.len?web_find.field.text:"");web_find_run();web_find_show_current(v);return;}
 if(web_find.on){
  WebFind& F=web_find;
  switch(c){
   case 27:F.on=false;return;
   case '\n':web_find_step(key_shift?-1:1);return;
   case 1:web_find_step(-1);return;case 2:web_find_step(1);return;
   case 12:web_scroll_by(-(v.ph-40));return;case 13:web_scroll_by(v.ph-40);return;
   case 8:F.field.backspace();break;case 7:F.field.del();break;
   case 3:F.field.left();return;case 4:F.field.right();return;case 5:F.field.home();return;case 6:F.field.end();return;
   default:if(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&!key_alt)F.field.insert(c);else return;
  }
  web_find_run();web_find_show_current(v);return;
 }
 if(key_ctrl&&(c=='l'||c=='L')){web_edit_address();return;}
 if(key_ctrl&&(c=='d'||c=='D')){web_book_add();return;}
 if(key_ctrl&&(c=='b'||c=='B')){web_go("about:bookmarks",true);return;}
 if(key_alt&&c==3){web_back();return;}
 if(key_alt&&c==4){web_forward();return;}
 switch(c){
  case 1:web_scroll_by(-40);break;case 2:web_scroll_by(40);break;
  case 12:web_scroll_by(-(v.ph-40));break;case 13:case ' ':web_scroll_by(v.ph-40);break;
  case 5:web.scroll=0;break;case 6:web.scroll=web_max_scroll(v);break;
  case 8:web_back();break;
  case 17:web_reload();break;
  case 27:if(web_loading()){web_stop();web_set_status("Stopped");}break;
  default:break;
 }
}
#else
// ---- what the kernel keeps of the Browser: the window, handed to the program (kernel/wbp.inc) ----
const char* wbp_title(int id=web_window);
bool web_loading(){return false;}
void web_launch(){
 if(wbp_launch(nullptr))return;
 menu=false;show_dialog("Browser","The Browser program did not load. In the Console type APP INSTALL, then restart.");
}
void web_go(const char* typed,bool,int=-1){if(wbp_on())wbp_go(typed);}
void web_open_file(const char* path){web_launch();if(wbp_on())wbp_go(path);}
void web_request_close(int id=web_window){if(wbp_on(id)){wbp_close(id);return;}auto& w=windows[id];w.open=false;w.hidden=false;focus_visible_window();dirty=true;}
void web_blur(){}
void web_tick(){wbp_tick();}
const char* web_title_text(int id=web_window){return wbp_on(id)?wbp_title(id):"Browser";}
void paint_web_frame(const Window& w){if(wbp_on(int(&w-windows))){wbp_frame(w);return;}tu_paint_frame(w,int(&w-windows),"Browser",web_icon_16,-1);}
void paint_web(const Window& w){
 if(wbp_on(int(&w-windows))){wbp_paint(w);return;}
 tu_clip_box(w.x+1,w.y+31,w.w-2,w.h-32,0xffffff);
 tu_label(w.x+20,w.y+60,"The Browser program is not running.",0x1b1f23,(w.w-40)/10);
}
void web_click(const Window& w){if(wbp_on(int(&w-windows)))wbp_press(w);}
bool web_mouse_active(){return wbp_mouse_active();}
void web_mouse(bool held){wbp_mouse(held);}
void web_wheel(int ticks){wbp_wheel(ticks);}
bool web_hover(){return wbp_hover();}
void web_key(char c){wbp_key(c);}
#endif
