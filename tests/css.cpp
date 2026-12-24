// Host tests for the Browser's style sheets (include/css.hpp and the style parts of include/html.hpp, 0.66.72).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "html.hpp"

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)

static html::Doc doc;
static html::Layout lay;
struct Fake{int width(uint8_t size,uint8_t,const char*,uint32_t n){return int(n)*(5+size);}int ascent(uint8_t size,uint8_t){return 8+size;}int descent(uint8_t size,uint8_t){return 3+size/2;}};

static bool col(const char* s,uint32_t& c,bool& t){return css::color(s,uint32_t(strlen(s)),c,t);}
static uint32_t rgb_of(uint8_t idx){return idx?doc.pal[idx]:0xffffffffu;}
// the first word with this text
static const html::Item* word(const char* t){
 for(uint32_t i=0;i<doc.count;++i){const html::Item& it=doc.items[i];if(it.kind==html::K_WORD&&it.len==strlen(t)&&memcmp(doc.pool+it.text,t,it.len)==0)return &it;}
 return nullptr;
}
static bool has_word(const char* t){return word(t)!=nullptr;}
static const html::Frag* frag(const char* t){
 for(uint32_t k=0;k<lay.nfrag;++k){const html::Frag& f=lay.frags[k];if(f.len==strlen(t)&&memcmp(doc.pool+f.text,t,f.len)==0)return &f;}
 return nullptr;
}
static uint32_t line_bg(const char* t){const html::Frag* f=frag(t);if(!f)return 0;for(uint32_t l=0;l<lay.nline;++l){const html::Line& L=lay.lines[l];if(f>=&lay.frags[L.first]&&f<&lay.frags[L.first]+L.count)return L.bg?doc.pal[L.bg]:0xffffffffu;}return 0;}
static void page(const std::string& h){doc.parse(h.data(),uint32_t(h.size()));Fake m;lay.run(doc,600,m);}

int main(){
 // ---- colors
 { uint32_t c;bool t;
   CHECK(col("#f00",c,t)&&c==0xff0000&&!t);
   CHECK(col("#336699",c,t)&&c==0x336699);
   CHECK(col("rgb(10, 20, 30)",c,t)&&c==0x0a141e);
   CHECK(col("rgb(100%,0%,0%)",c,t)&&c==0xff0000);
   CHECK(col("rgba(0,0,0,0)",c,t)&&t);
   CHECK(col("rgba(0,0,0,.5)",c,t)&&!t);
   CHECK(col(" Navy ",c,t)&&c==0x000080);
   CHECK(col("transparent",c,t)&&t);
   CHECK(!col("nonsense",c,t));CHECK(!col("#12",c,t));CHECK(!col("",c,t));
 }
 // ---- a style sheet: tag, class, id, descendant, child, lists, specificity, !important
 page("<style>p{color:red} .note{color:#00ff00} #big{color:blue;font-weight:bold} div p{color:gray}\n"
      "ul > li{color:navy} h1,h2{color:maroon} p.note{background:yellow}</style>"
      "<p>plain</p><p class=note>note</p><p id=big>big</p><div><p>inner</p></div><ul><li>kid</li></ul><h2>head</h2>");
 CHECK(rgb_of(word("plain")->pad)==0xff0000);
 CHECK(rgb_of(word("note")->pad)==0x00ff00);                       // .note beats p
 CHECK(rgb_of(word("big")->pad)==0x0000ff&&(word("big")->flags&html::F_BOLD));   // #id beats everything here
 CHECK(rgb_of(word("inner")->pad)==0x808080);                      // div p (two tags) beats p
 CHECK(rgb_of(word("kid")->pad)==0x000080);                        // child combinator
 CHECK(rgb_of(word("head")->pad)==0x800000);                       // selector list
 CHECK(line_bg("note")==0xffff00);    // p.note: a block, so its line is filled
 CHECK(line_bg("plain")==0xffffffffu&&word("note")->extra==0);
 // inheritance and restoring
 page("<style>div{color:red}</style><div>in <b>bold</b> <span style='color:blue'>blue</span> still</div><p>after</p>");
 CHECK(rgb_of(word("in")->pad)==0xff0000);
 CHECK(rgb_of(word("bold")->pad)==0xff0000&&(word("bold")->flags&html::F_BOLD));   // a color passes into a child
 CHECK(rgb_of(word("blue")->pad)==0x0000ff);                                       // style="" on the child
 CHECK(rgb_of(word("still")->pad)==0xff0000);                                      // restored when the span ends
 CHECK(word("after")->pad==0);                                                     // and when the div ends
 // style="" beats a rule; !important beats style=""
 page("<style>p{color:red} p.x{color:green !important}</style><p style='color:blue'>a</p><p class=x style='color:blue'>b</p>");
 CHECK(rgb_of(word("a")->pad)==0x0000ff);CHECK(rgb_of(word("b")->pad)==0x008000);
 // text-decoration, font style, weight, size
 page("<style>a{text-decoration:none} em{font-style:normal} h1{font-weight:normal;font-size:12pt} .small{font-size:80%}</style>"
      "<a href=x>link</a> <em>em</em> <h1>h</h1> <span class=small>sm</span>");
 CHECK(word("link")->link&&!(word("link")->flags&html::F_UNDER));
 CHECK(!(word("em")->flags&html::F_ITALIC));
 CHECK(!(word("h")->flags&html::F_BOLD)&&word("h")->size==3);
 CHECK(word("sm")->size<html::body_size);
 page("<p style='font-size:24pt'>big</p><p style='font-size:200%'>twice</p><p style='font-size:8px'>tiny</p><p style='font-size:larger'>lg</p>");
 CHECK(word("big")->size==6);CHECK(word("twice")->size==6);CHECK(word("tiny")->size==0);CHECK(word("lg")->size==html::body_size+1||word("lg")->size==html::body_size+2);
 // display:none hides, even with open elements inside, and the page goes on after it
 page("<style>.hid{display:none}</style>one <div class=hid>secret <b>very</b><ul><li>x</li></ul></div> two <span style='display:none'>gone</span> three");
 CHECK(has_word("one")&&has_word("two")&&has_word("three"));
 CHECK(!has_word("secret")&&!has_word("very")&&!has_word("x")&&!has_word("gone"));
 CHECK(doc.hide==0&&doc.sp==0);
 page("<p style='visibility:hidden'>ghost</p><p>real</p>");CHECK(!has_word("ghost")&&has_word("real"));
 // the page background and the old attributes
 page("<style>body{background:#101820;color:#eee}</style><body><p>night</p></body>");
 CHECK(doc.has_page_bg&&doc.page_bg==0x101820);CHECK(rgb_of(word("night")->pad)==0xeeeeee);
 page("<body bgcolor=#ffeecc text=#223344>old</body>");
 CHECK(doc.has_page_bg&&doc.page_bg==0xffeecc);CHECK(rgb_of(word("old")->pad)==0x223344);
 page("<font color=red size=5>r</font><font size=1>s</font>");
 CHECK(rgb_of(word("r")->pad)==0xff0000&&word("r")->size==5);CHECK(word("s")->size==0);
 // a block's background fills its lines; a word's background marks the word
 page("<style>.bar{background:#223344}</style>before<div class=bar>inside</div>after <span style='background:#ff0'>mark</span>");
 { const html::Frag* a=frag("before");const html::Frag* b=frag("inside");const html::Frag* c=frag("after");const html::Frag* m=frag("mark");
   uint32_t la=0,lb=0,lc=0;for(uint32_t l=0;l<lay.nline;++l){const html::Line& L=lay.lines[l];for(uint32_t k=L.first;k<L.first+L.count;++k){if(&lay.frags[k]==a)la=l+1;if(&lay.frags[k]==b)lb=l+1;if(&lay.frags[k]==c)lc=l+1;}}
   CHECK(la&&lb&&lc);CHECK(lay.lines[la-1].bg==0&&lay.lines[lb-1].bg!=0&&lay.lines[lc-1].bg==0);
   CHECK(doc.pal[lay.lines[lb-1].bg]==0x223344);
   CHECK(m->bg&&doc.pal[m->bg]==0xffff00);CHECK(b->bg==0);}
 // centered text moves to the middle; right-aligned to the edge
 page("<p>left</p><p style='text-align:center'>mid</p><p align=right>end</p><center>ctr</center><p>left2</p>");
 { const html::Frag* l=frag("left");const html::Frag* m=frag("mid");const html::Frag* e=frag("end");const html::Frag* c=frag("ctr");const html::Frag* l2=frag("left2");
   CHECK(l->x==html::margin);CHECK(m->x>html::margin+100&&m->x+m->width<600-html::margin);
   CHECK(e->x+e->width==600-html::margin);CHECK(c->x>html::margin+100);CHECK(l2->x==html::margin);
   CHECK(abs((m->x+m->width/2)-(html::margin+600-html::margin)/2)<=2);}
 // things that are ignored on purpose
 page("<style>a:hover{color:red} p::before{color:red} [x]{color:red} @media print{p{color:red}} @font-face{font-family:x} p{color:green}</style><p>ok</p><a href=y>l</a>");
 CHECK(rgb_of(word("ok")->pad)==0x008000);CHECK(word("l")->pad==0);
 // implicit ends: list items and table cells without closing tags keep their own colors
 page("<style>li{color:red}</style><ul><li>one<li>two</ul><p>after</p>");
 CHECK(rgb_of(word("one")->pad)==0xff0000&&rgb_of(word("two")->pad)==0xff0000&&word("after")->pad==0);
 // a link to a style sheet is noted for the Browser to fetch
 page("<link rel=stylesheet href=/a.css><link rel='stylesheet' href='b.css' media=print><link rel=icon href=i.png><p>x</p>");
 CHECK(doc.nsheet_link==1&&strcmp(doc.sheet_link[0],"/a.css")==0);
 // a sheet handed in from outside is applied first
 { const char* css="p{color:red}";const char* h="<style>p.b{color:blue}</style><p>a</p><p class=b>b</p>";
   doc.parse(h,uint32_t(strlen(h)),css,uint32_t(strlen(css)));
   CHECK(rgb_of(word("a")->pad)==0xff0000&&rgb_of(word("b")->pad)==0x0000ff);}
 // plenty of nesting and unbalanced tags do not break anything
 { std::string h="<style>div{color:red}</style>";for(int i=0;i<300;++i)h+="<div>";h+="deep";page(h);CHECK(has_word("deep"));CHECK(doc.sp<=html::Doc::stack_max);}
 { std::string h="</div></span></p></b>stray<div style='display:none'></p>x</div>y";page(h);CHECK(has_word("stray")&&has_word("y")&&!has_word("x"));}
 // many colors: the palette stops at 255 and the text is still there
 { std::string h;char b[64];for(int i=0;i<400;++i){snprintf(b,sizeof b,"<span style='color:#%06x'>w%d</span> ",i*1000+1,i);h+=b;}page(h);CHECK(has_word("w399")&&doc.npal<=256);}
 // a huge sheet is cut off without trouble
 { std::string h="<style>";for(int i=0;i<6000;++i)h+="p.c"+std::to_string(i)+"{color:red}\n";h+="</style><p class=c5999>z</p><p class=c10>y</p>";page(h);CHECK(has_word("z")&&has_word("y"));CHECK(doc.sheet.n<=css::Sheet::max_rules);}
 // damaged pages with style sheets: nothing crashes or hangs
 { const char* base="<html><head><style>body{background:#fff;color:rgb(1,2,3)} p.a,div>b{font-size:1.2em;text-align:center} #x ul li{display:none}</style></head>"
   "<body bgcolor=red><div class=a id=x style='color:blue;background:url(a.png) #ccc'><p class=a>text <b>bold</b> <font color=green size=5>f</font></p><ul><li>a<li>b</ul></div></body></html>";
   const size_t bl=strlen(base);srand(7);
   for(int round=0;round<6000;++round){
    std::string h(base);
    const int edits=1+rand()%6;
    for(int k=0;k<edits;++k){const size_t at=size_t(rand())%h.size();const int kind=rand()%3;
     if(kind==0)h[at]=char(rand()%256);else if(kind==1)h.erase(at,size_t(rand()%8));else h.insert(at,std::string(1,"<>{}:;\"'/*&#()!"[rand()%16]));
     if(h.empty())h="x";}
    page(h);CHECK(doc.sp>=0&&doc.sp<=html::Doc::stack_max&&doc.hide>=0);
   }
   (void)bl;}
 // the box model: centered column, padding, borders, list-style, text-transform
 { page("<style>.c{width:300px;margin:0 auto}</style><div class=c>hello</div>");
   const html::Frag* f=frag("hello");CHECK(f);CHECK(f->x>=600/2-150-2&&f->x<=600/2-150+12);}
 { page("<div style='width:200px'>hello</div>");const html::Frag* f=frag("hello");CHECK(f&&f->x<30);}
 { page("<div style='max-width:100px;margin:0 auto'>hello</div>");const html::Frag* f=frag("hello");CHECK(f&&f->x>200);}
 { page("<p>one</p><div style='padding:20px;background:#112233'>mid</div><p>two</p>");
   const html::Frag* a=frag("one");const html::Frag* b=frag("mid");CHECK(a&&b);
   CHECK(b->x>=a->x+20);
   uint32_t pads=0;for(uint32_t l=0;l<lay.nline;++l)if(lay.lines[l].count==0&&lay.lines[l].h==20&&lay.lines[l].bg)++pads;
   CHECK(pads==2);}
 { page("<div style='border:3px solid red;padding:5px'>box</div>");
   uint32_t bars=0;for(uint32_t l=0;l<lay.nline;++l)if(lay.lines[l].count==0&&lay.lines[l].h==3&&lay.lines[l].bg)++bars;CHECK(bars==2);}
 { page("<div style='border-left:4px solid blue;padding-left:6px'>side</div>");
   bool bar=false;for(uint32_t l=0;l<lay.nline;++l)if(lay.lines[l].barw==4)bar=true;CHECK(bar);}
 { page("<ul style='list-style:none'><li>item</li></ul>");CHECK(frag("item"));CHECK(!frag("*")&&!frag("\xe2\x80\xa2"));}
 { page("<p style='text-transform:uppercase'>shout</p>");CHECK(frag("SHOUT"));}
 { page("<div style='margin:0 auto;width:90%'><div style='width:50%'>in</div></div>after");CHECK(frag("in")&&frag("after"));}
 // boxes: nothing breaks on odd values
 { std::string h;for(int i=0;i<60;++i)h+="<div style='margin:0 auto;width:80%;padding:3px;border:1px solid red'>";h+="deep";page(h);CHECK(lay.nfrag>0&&lay.nline>0);}
 { page("<div style='width:5000px;margin-left:-40px;padding:-3px'>w</div>x");CHECK(frag("w")&&frag("x"));}
 // pictures: the page says where they are and how big; the Browser says how far they are
 { page("<p>a <img src=x.png width=100 height=50 alt=pic> b <img src=/y.jpg alt=other> c</p>");
   CHECK(doc.nimg==2&&strcmp(doc.imgs[0].src,"x.png")==0&&doc.imgs[0].w==100&&doc.imgs[0].h==50&&strcmp(doc.imgs[1].src,"/y.jpg")==0&&doc.imgs[1].w==0);
   CHECK(has_word("[pic]")&&has_word("[other]"));
   CHECK(frag("[other]")&&!frag("[pic]"));   // a sized picture keeps its place while it comes
   // a picture with a size keeps its place while it comes; the description is hidden once it is shown
   doc.slot[0]={0,0,0};Fake m;lay.run(doc,600,m);
   { bool box=false;for(uint32_t k=0;k<lay.nfrag;++k)if((lay.frags[k].flags&html::F_IMG)&&lay.frags[k].width==100&&lay.frags[k].height==50)box=true;CHECK(box);}
   CHECK(!frag("[pic]")&&frag("[other]"));
   doc.slot[0]={1,300,200};doc.slot[1]={1,50,40};lay.run(doc,600,m);
   { int n=0;for(uint32_t k=0;k<lay.nfrag;++k)if(lay.frags[k].flags&html::F_IMG)++n;CHECK(n==2);}
   CHECK(!frag("[pic]")&&!frag("[other]"));
   doc.slot[0]={2,0,0};lay.run(doc,600,m);CHECK(frag("[pic]")&&!frag("[pic]")->height);}
 { page("<img src=big.png>");doc.slot[0]={1,2000,1000};Fake m;lay.run(doc,600,m);
   const html::Frag* f=nullptr;for(uint32_t k=0;k<lay.nfrag;++k)if(lay.frags[k].flags&html::F_IMG)f=&lay.frags[k];
   CHECK(f&&f->width<=600-2*html::margin&&f->height==f->width/2);}
 { page("<img src=a.png width=50%>");doc.slot[0]={1,100,100};Fake m;lay.run(doc,600,m);
   const html::Frag* f=nullptr;for(uint32_t k=0;k<lay.nfrag;++k)if(lay.frags[k].flags&html::F_IMG)f=&lay.frags[k];
   CHECK(f&&f->width>=250&&f->width<=300&&f->height==f->width);}
 { std::string h;for(int i=0;i<100;++i)h+="<img src=p"+std::to_string(i)+".png alt=a>";page(h);CHECK(doc.nimg==html::Doc::max_imgs);}
 // float:left, height and inches (0.66.77)
 { page("<style>.side{float:left;width:1.5in;height:5in;margin-right:10px;background:#ccddee;border:2px solid #003366}</style><div class=side>Side</div><p>"
        "alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega</p>");
   const html::Frag* a=frag("alpha");const html::Frag* sd=frag("Side");CHECK(a&&sd);
   CHECK(a->x>=sd->x+144);                 // the text starts to the right of a 1.5 inch box (144 px)
   // lines of the box are the last ones; the others stay in order
   CHECK(lay.nmain<lay.nline);
   for(uint32_t l=1;l<lay.nmain;++l)CHECK(lay.lines[l].y>=lay.lines[l-1].y);
   int top=1<<30,bottom=0;for(uint32_t l=lay.nmain;l<lay.nline;++l){const html::Line& L=lay.lines[l];if(L.y<top)top=L.y;if(L.y+L.h>bottom)bottom=L.y+L.h;}
   CHECK(bottom-top>=480);                 // 5 inches tall (480 px) plus its border
   CHECK(lay.height>=bottom);
   // the text goes back to the left edge once the box ends: a long text has a line below it that starts at the margin
   bool back=false;for(uint32_t l=0;l<lay.nmain;++l){const html::Line& L=lay.lines[l];if(L.y>=bottom&&L.count){back=lay.frags[L.first].x<sd->x+10;}}
   CHECK(back||lay.height<bottom+40); }
 { page("<div style='min-height:100px;background:#112233'>x</div>y");uint32_t hh=0;for(uint32_t l=0;l<lay.nline;++l)if(lay.lines[l].bg)hh+=lay.lines[l].h;CHECK(hh>=100);}
 { page("<div style='float:left;width:80px'>a</div><div style='float:left;width:80px'>b</div>c");CHECK(frag("a")&&frag("b")&&frag("c"));}
 { std::string h;for(int i=0;i<40;++i)h+="<div style='float:left;width:30px;height:20px'>f</div>t ";page(h);CHECK(frag("t"));}
 { uint32_t n;css::Props p,imp;const char* d="width:2cm;height:10mm;float:left";css::declarations(d,uint32_t(strlen(d)),p,imp);n=p.box.w;CHECK(n>=75&&n<=76);CHECK(p.box.h>=37&&p.box.h<=38&&p.box.flt==1);}
 printf("CSS tests passed: %u checks\n",checks);
 return 0;
}
