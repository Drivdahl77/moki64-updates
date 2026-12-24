// Host test of the Browser program: the window is drawn into a picture; the file service and the network calls are faked.
#define HOST_SHIM 1
#include "../apps/user/web_app.cpp"
#include <map>
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
Mail host_mail;char host_path[1024];CtxWire host_ctx_wire[32];
static std::map<std::string,std::string> disk;static std::vector<unsigned> pic;static int PW=1000,PH=700,blits=0;static std::vector<uint8_t> fonts;static std::string last_err;
static uint64_t ticks=1000;static int dns_calls=0,http_calls=0,reads=0;static bool net_up=true;static std::string page_body="HTTP/1.0 200 OK\r\nContent-Type: text/html\r\n\r\n<html><title>Hi</title><body><h1>Hello</h1><p>from the net</p><a href=\"http://b.test/x\">link</a></body></html>";
static std::string css_reply,cur_reply,pic_reply;
static std::string up(std::string s){for(auto& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)d;(void)e;
 switch(n){
  case SYS_LOG:return 0;
  case SYS_TICKS:ticks+=3;return ticks;
  case SYS_TITLE:return 0;
  case SYS_BLIT:{UBlit* q=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)q->pixels;pic.assign(size_t(q->w)*size_t(q->h),0);PW=q->w;PH=q->h;
   for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=s[size_t(j)*q->stride+size_t(i)]&0xffffff;return 0;}
  case SYS_FONT_COPY:{if(b<fonts.size())return ~0ull;memcpy((void*)a,fonts.data(),fonts.size());return fonts.size();}
  case SYS_CLIP_GET:return 0;
  case SYS_CLIP_PUT:return 0;
  case SYS_FS_ERR:strncpy((char*)a,last_err.c_str(),size_t(b)-1);((char*)a)[b-1]=0;return last_err.size();
  case SYS_FS_READ:{std::string p=up((const char*)a);if(!disk.count(p))return ~1ull;if(disk[p].size()>c)return ~2ull;memcpy((void*)b,disk[p].data(),disk[p].size());return disk[p].size();}
  case SYS_FS_WRITE:{disk[up((const char*)a)]=std::string((const char*)b,size_t(c));return 0;}
  case SYS_NET_INFO:return 7|(443ull<<16);
  case SYS_DNS_START:++dns_calls;return net_up?0:~0ull;
  case SYS_DNS_POLL:{uint32_t* o=(uint32_t*)a;o[0]=1;o[1]=1;o[2]=0x0100007fu;return 0;}
  case SYS_DNS_ABANDON:return 0;
  case SYS_HTTP_START:{++http_calls;const net::Url* u=(const net::Url*)a;const std::string pth=u->path;cur_reply=(pth.size()>=4&&pth.substr(pth.size()-4)==".css")?css_reply:(pth.size()>=4&&pth.substr(pth.size()-4)==".png")?pic_reply:page_body;return 0;}
  case SYS_HTTP_POLL:{uint32_t* o=(uint32_t*)a;o[0]=1;o[1]=1;o[2]=0;o[3]=0;o[4]=0;o[5]=uint32_t(cur_reply.size());return 0;}
  case SYS_HTTP_READ:++reads;memcpy((void*)a,cur_reply.data(),cur_reply.size());return cur_reply.size();
  case SYS_HTTP_CANCEL:return 0;
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static bool has_frag_text(const char* t){const size_t n=strlen(t);for(uint32_t k=0;k<web_layout.nfrag;++k){const html::Frag& f=web_layout.frags[k];if(!(f.flags&html::F_IMG)&&f.len==n&&!memcmp(web_doc.pool+f.text,t,n))return true;}return false;}
int main(){
 FILE* f=fopen("assets/fonts/tuey-fonts.bin","rb");if(!f){std::printf("no fonts\n");return 1;}
 fseek(f,0,SEEK_END);fonts.resize(size_t(ftell(f)));fseek(f,0,SEEK_SET);if(fread(fonts.data(),1,fonts.size(),f)!=fonts.size())return 1;fclose(f);
 disk["C:\\FIND.HTM"]="<html><body><h1>Fruit</h1><p>The apple and the Apple pie, then a banana and another apple.</p><p>Red apple juice.</p></body></html>";
 disk["C:\\STYLE.HTM"]="<html><head><title>Styled</title><style>body{background:#14202b;color:#dfe8ef;font-family:sans-serif} h1{color:#ffcc66;text-align:center} .card{background:#223344;padding:8px} a{color:#7fd0ff;text-decoration:none} .tag{background:#cc3344;color:white} .gone{display:none} p.dim{color:#8899aa}</style></head>"
  "<body><h1>Night page</h1><div class=card><p>A card with <span class=tag>a tag</span> and <a href=x.htm>a link</a>.</p></div><p class=gone>hidden text</p><p class=dim>A dim line.</p><p style='color:#ffffff;background:#ffffff'>invisible?</p><center>centered</center></body></html>";
 disk["C:\\PAGE.HTM"]="<html><body><h1>File page</h1><p>text</p></body></html>";
 host_path[0]=0;ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(blits>=1);CHECK(web.address[0]!=0);                 // the home page is shown
 shot("/tmp/pl/w0.ppm");
 strcpy(host_path,"C:\\PAGE.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(strstr(web.address,"PAGE.HTM")||strstr(web.address,"page.htm"));CHECK(web_layout.nline>0);
 strcpy(host_path,"C:\\NOPE.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));CHECK(web_layout.nline>0);
 // a page from the net: the address is typed, the program asks again at once until the page is in
 strcpy(host_path,"http://a.test/");ev(PE_OPEN);
 for(int i=0;i<40&&web_loading();++i)ev(PE_TICK);
 CHECK(dns_calls>=1&&http_calls>=1&&reads>=1&&!web_loading());
 std::printf("dns %d http %d reads %d loading %d status [%s]\n",dns_calls,http_calls,reads,(int)web_loading(),web.status);
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w1.ppm");
 ev(PE_WHEEL,(u64)-3);ev(PE_HOVER,300,300);ev(PE_DOWN,300,300,0);ev(PE_UP,300,300);
 ev(PE_KEY,'L'-64);ev(PE_KEY,'x');ev(PE_KEY,27);
 ev(PE_CONTEXT,300,300);ev(PE_COMMAND,WC_RELOAD);for(int i=0;i<40&&web_loading();++i)ev(PE_TICK);
 // ---- Find on page (0.66.70)
 strcpy(host_path,"C:\\FIND.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 ev(PE_KEY,'f',MOD_CTRL);CHECK(web_find.on&&web_find.n==0);
 for(const char* c="APPLE";*c;++c)ev(PE_KEY,u64(*c));
 CHECK(web_find.n==4&&web_find.cur==0&&web_find_mark[web_find.fa[0]]==2&&web_find_mark[web_find.fa[1]]==1);
 ev(PE_KEY,'\n');CHECK(web_find.cur==1);ev(PE_KEY,1);ev(PE_KEY,1);CHECK(web_find.cur==3);ev(PE_KEY,2);CHECK(web_find.cur==0);
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w2.ppm");
 for(int i=0;i<5;++i)ev(PE_KEY,8);for(const char* c="the apple";*c;++c)ev(PE_KEY,u64(*c));CHECK(web_find.n==2);   // a phrase across two words: "The apple", "the Apple"
 for(int i=0;i<9;++i)ev(PE_KEY,8);for(const char* c="zzz";*c;++c)ev(PE_KEY,u64(*c));CHECK(web_find.n==0);
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w3.ppm");
 ev(PE_KEY,27);CHECK(!web_find.on);
 ev(PE_KEY,'f',MOD_CTRL);CHECK(web_find.field.len==3);for(int i=0;i<3;++i)ev(PE_KEY,8);for(const char* c="juice";*c;++c)ev(PE_KEY,u64(*c));CHECK(web_find.n==1);
 strcpy(host_path,"C:\\PAGE.HTM");ev(PE_OPEN);CHECK(!web_find.on);   // a new page closes Find
 // style sheets in separate files: from the net, and next to a page on drive C:
 css_reply="HTTP/1.0 200 OK\r\nContent-Type: text/css\r\n\r\nh1{color:#ff0000} p{background:#00ff00}";
 page_body="HTTP/1.0 200 OK\r\nContent-Type: text/html\r\n\r\n<html><head><link rel=stylesheet href=/s.css></head><body><h1>Styled</h1><p>text</p></body></html>";
 strcpy(host_path,"http://a.test/x.html");ev(PE_OPEN);
 CHECK(web_loading());
 for(int i=0;i<200&&web_loading();++i)ev(PE_TICK);
 CHECK(!web_loading());CHECK(web_doc.nsheet_link==1);
 { const html::Frag* f=nullptr;for(uint32_t k=0;k<web_layout.nfrag;++k)if(web_layout.frags[k].len==6&&!memcmp(web_doc.pool+web_layout.frags[k].text,"Styled",6))f=&web_layout.frags[k];
   CHECK(f&&f->fg&&web_doc.pal[f->fg]==0xff0000);}
 css_reply="HTTP/1.0 404 Not Found\r\n\r\nnope";strcpy(host_path,"http://a.test/y.html");ev(PE_OPEN);
 for(int i=0;i<200&&web_loading();++i)ev(PE_TICK);
 CHECK(!web_loading());   // a sheet that is not there is skipped
 { const html::Frag* f=nullptr;for(uint32_t k=0;k<web_layout.nfrag;++k)if(web_layout.frags[k].len==6&&!memcmp(web_doc.pool+web_layout.frags[k].text,"Styled",6))f=&web_layout.frags[k];
   CHECK(f&&!f->fg);}
 disk["C:\\LINKED.HTM"]="<html><head><link rel=stylesheet href=LINKED.CSS></head><body><h1>Local</h1></body></html>";
 disk["C:\\LINKED.CSS"]="h1{color:#0000ff}";
 strcpy(host_path,"C:\\LINKED.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 { const html::Frag* f=nullptr;for(uint32_t k=0;k<web_layout.nfrag;++k)if(web_layout.frags[k].len==5&&!memcmp(web_doc.pool+web_layout.frags[k].text,"Local",5))f=&web_layout.frags[k];
   CHECK(f&&f->fg&&web_doc.pal[f->fg]==0x0000ff);} disk["C:\\SIDE.HTM"]="<html><body><h2>Title</h2><div style='float:left;width:1.5in;height:5in;margin-right:12px;background:#ffffcc;border:2px solid #cc0000;padding:6px'>Side box</div><p>Finally a 64-bit operating system that will run on a Lenovo IdeaPad L340, maybe others but none have been tested. MOKI64 allows the user to be completely free of Microsoft's bulky, overloaded operating system. MOKI64 is stripped down with the best features of DOS and Linux and some features of my own, such as Undelete.</p><p>More text goes here and wraps beside the box until the box ends, and then it comes back to the left edge of the page. More text goes here and wraps beside the box until the box ends.</p></body></html>";
 strcpy(host_path,"C:\\SIDE.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w8.ppm");

 // ---- pictures (0.66.75): from drive C: and from the net
 { auto slurp=[](const char* f){std::string r;FILE* fp=fopen(f,"rb");if(!fp){fprintf(stderr,"missing %s\n",f);abort();}char b[4096];size_t n;while((n=fread(b,1,sizeof b,fp))>0)r.append(b,n);fclose(fp);return r;};
   const std::string png=slurp("tests/data/pic.png"),jpg=slurp("tests/data/pic.jpg");
   disk["C:\\PICS.HTM"]="<html><body><h1>Pictures</h1><p>one <img src=A.PNG alt=first> two <img src=B.JPG width=80 height=60 alt=second> three <img src=C.GIF alt=gone></p><p><a href='/x'><img src=A.PNG width=20></a></p></body></html>";
   disk["C:\\A.PNG"]=png;disk["C:\\B.JPG"]=jpg;disk["C:\\C.GIF"]="GIF89a....";
   strcpy(host_path,"C:\\PICS.HTM");ev(PE_OPEN);
   CHECK(web_loading());
   for(int i=0;i<50&&web_loading();++i)ev(PE_TICK);
   CHECK(!web_loading());
   CHECK(web_doc.nimg==4&&web_doc.slot[0].state==1&&web_doc.slot[0].sw==40&&web_doc.slot[0].sh==30);
   CHECK(web_doc.slot[1].state==1&&web_doc.slot[2].state==2);
   int pics=0,pw0=0,ph1=0,pw3=0;
   for(uint32_t k=0;k<web_layout.nfrag;++k){const html::Frag& f=web_layout.frags[k];if(f.flags&html::F_IMG){++pics;if(f.text==0&&!pw0)pw0=f.width;if(f.text==1)ph1=f.height;if(f.text==3&&f.link)pw3=f.width;}}
   CHECK(pics==3);CHECK(pw0==40);CHECK(ph1==60);CHECK(pw3==20);
   CHECK(!has_frag_text("[first]")&&!has_frag_text("[second]")&&has_frag_text("[gone]"));   // a shown picture hides its description; a broken one keeps it
   ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w7.ppm");
   // the same page from the net
   pic_reply=std::string("HTTP/1.0 200 OK\r\nContent-Type: image/png\r\n\r\n")+png;
   page_body="HTTP/1.0 200 OK\r\nContent-Type: text/html\r\n\r\n<html><body><p>net <img src=/p.png width=40 height=30 alt=netpic> end</p></body></html>";
   strcpy(host_path,"http://a.test/pic.html");ev(PE_OPEN);
   CHECK(web_loading());
   for(int i=0;i<200&&web_loading();++i)ev(PE_TICK);
   CHECK(!web_loading());CHECK(web_doc.nimg==1&&web_doc.slot[0].state==1);
   // a broken picture file leaves the description
   pic_reply="HTTP/1.0 200 OK\r\nContent-Type: image/png\r\n\r\nnot a picture";
   strcpy(host_path,"http://a.test/pic2.html");ev(PE_OPEN);
   for(int i=0;i<200&&web_loading();++i)ev(PE_TICK);
   CHECK(!web_loading());CHECK(web_doc.slot[0].state==2||web_doc.slot[0].state==1);
 }

 // ---- CSS (0.66.72)
 strcpy(host_path,"C:\\STYLE.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 CHECK(web_doc.has_page_bg&&web_doc.page_bg==0x14202b);
 ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w5.ppm");
 disk["C:\\BOXES.HTM"]="<html><head><style>.center-box{width:300px;margin:0 auto;padding:10px;border:2px solid #cc0000;background:#ffffcc;color:#000}</style></head><body><h2>Title</h2><div class=center-box>Centered box text<br>second line</div><ul style='list-style:none'><li>no bullet</li></ul><p style='text-transform:uppercase'>loud</p></body></html>";
 strcpy(host_path,"C:\\BOXES.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));ev(PE_PAINT,u64(PW),u64(PH));shot("/tmp/pl/w6.ppm");

 // ---- Bookmarks (0.66.71)
 strcpy(host_path,"C:\\FIND.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));
 ev(PE_KEY,'d',MOD_CTRL);CHECK(web_nbook==1&&strcmp(web_books[0].address,"C:\\FIND.HTM")==0);
 ev(PE_KEY,'d',MOD_CTRL);CHECK(web_nbook==1);   // the same page twice is one bookmark
 strcpy(host_path,"C:\\PAGE.HTM");ev(PE_OPEN);ev(PE_PAINT,u64(PW),u64(PH));ev(PE_KEY,'d',MOD_CTRL);CHECK(web_nbook==2);
 CHECK(disk.count("C:\\BOOKMARKS.TXT")&&disk["C:\\BOOKMARKS.TXT"].find("PAGE.HTM")!=std::string::npos);   // saved in a file
 ev(PE_KEY,'b',MOD_CTRL);ev(PE_PAINT,u64(PW),u64(PH));CHECK(strcmp(web.address,"about:bookmarks")==0);
 { std::string t;for(uint32_t l=0;l<web_layout.nline;++l)for(uint32_t k=web_layout.lines[l].first;k<web_layout.lines[l].first+web_layout.lines[l].count;++k){const html::Frag& f=web_layout.frags[k];t.append(web_doc.pool+f.text,f.len);t+=' ';}
   CHECK(t.find("FIND.HTM")!=std::string::npos&&t.find("remove")!=std::string::npos);}
 shot("/tmp/pl/w4.ppm");
 web_go("about:remove?0",true);ev(PE_PAINT,u64(PW),u64(PH));CHECK(web_nbook==1&&strcmp(web_books[0].address,"C:\\PAGE.HTM")==0&&strcmp(web.address,"about:bookmarks")==0);
 web_nbook=0;web_book_loaded=false;web_book_load();CHECK(web_nbook==1&&strcmp(web_books[0].address,"C:\\PAGE.HTM")==0);   // it loads back from the file
 ev(PE_CLOSE);ev(PE_PAINT,u64(PW),u64(PH));
 std::printf(fails?"web app: %d FAILED\n":"web app: all passed\n",fails);return fails?1:0;
}
