// Host tests for the browser's page engine (include/html.hpp, 0.21.0): HTML reading,
// text decoding, layout and address resolution. Build: see test-net.sh.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#include "html.hpp"

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
#define CHECK_EQ(a,b) do{++checks;const std::string _a=(a),_b=(b);if(_a!=_b){fprintf(stderr,"FAILED line %d: %s\n  got      [%s]\n  expected [%s]\n",__LINE__,#a,_a.c_str(),_b.c_str());abort();}}while(0)

static html::Doc doc;
static html::Layout lay;

// A simple text rendering of the parsed items: words, _ for spaces, | for breaks, # gaps...
static std::string items(){
 std::string s;
 for(uint32_t i=0;i<doc.count;++i){const html::Item& it=doc.items[i];
  switch(it.kind){
   case html::K_WORD:{std::string w(doc.pool+it.text,it.len);
    if(it.flags&html::F_BOLD)w="*"+w+"*";if(it.flags&html::F_ITALIC)w="/"+w+"/";if(it.flags&html::F_MONO)w="`"+w+"`";
    if(it.link)w="{"+w+"}";if(it.size!=html::body_size&&!(it.flags&html::F_MONO))w+="@"+std::to_string(it.size);s+=w;break;}
   case html::K_SPACE:s+="_";break;case html::K_BREAK:s+="|";break;case html::K_NEWLINE:s+="\\n";break;case html::K_GAP:s+="#";break;
   case html::K_INDENT:s+=">";break;case html::K_OUTDENT:s+="<";break;case html::K_HR:s+="--";break;case html::K_CELL:s+="+";break;
   case html::K_BULLET:s+=it.len?"("+std::string(doc.pool+it.text,it.len)+")":"(o)";break;
  }}
 return s;
}
static std::string parse(const char* h){doc.parse(h,uint32_t(strlen(h)));return items();}

struct Fake{   // every character 7 px (x size factor), ascent 10, descent 3
 int width(uint8_t size,uint8_t,const char*,uint32_t n){return int(n)*(size+4);}
 int ascent(uint8_t size,uint8_t){return 6+size*2;}
 int descent(uint8_t,uint8_t){return 3;}
};
static std::vector<std::string> lines(int width){
 Fake m;lay.run(doc,width,m);std::vector<std::string> out;
 for(uint32_t l=0;l<lay.nline;++l){const html::Line& L=lay.lines[l];std::string s;
  if(L.rule){out.push_back("----");continue;}
  for(uint32_t k=L.first;k<L.first+L.count;++k){const html::Frag& f=lay.frags[k];if(!s.empty())s+=" ";s+=std::to_string(f.x)+":"+std::string(doc.pool+f.text,f.len);}
  out.push_back(s);}
 return out;
}
static std::string res(const char* base,const char* href){char out[2048];const bool ok=html::resolve(base,href,out,sizeof out);return ok?std::string(out):"!"+std::string(out);}

int main(){
 alarm(20);   // 0.50.0: a page that makes the engine loop must fail the test, not hang it
 // ---- reading ----
 CHECK_EQ(parse("Hello   world"),"Hello_world");
 CHECK_EQ(parse("  <p>One</p><p>Two</p>  "),"One#Two");
 CHECK_EQ(parse("a<b>b</b>c d"),"a*b*c_d");                              // no space between a, b and c
 CHECK_EQ(parse("a <b>b</b> c"),"a_*b*_c");
 CHECK_EQ(parse("<h1>Title</h1>Body"),"*Title*@6#Body");
 CHECK_EQ(parse("<h2>Two</h2><h3>Three</h3><h6>Six</h6>"),"*Two*@5#*Three*@4#*Six*@1");
 CHECK_EQ(parse("x<br>y<br><br>z"),"x\\ny\\n\\nz");
 CHECK_EQ(parse("<i>it</i> <em>em</em> <code>c</code>"),"/it/_/em/_`c`");
 CHECK_EQ(parse("<a href=\"/x\">go there</a> now"),"{go}_{there}_now");
 CHECK(doc.links==1&&std::string(doc.link_address(1))=="/x");
 CHECK_EQ(parse("<a href='a.htm'>A</a><a>no href</a><a href=b.htm>B</a>"),"{A}no_href{B}");
 CHECK(doc.links==2&&std::string(doc.link_address(2))=="b.htm");
 CHECK_EQ(parse("<ul><li>one<li>two</ul>after"),">(o)one|(o)two#<after");
 CHECK_EQ(parse("<ol><li>a</li><li>b</li></ol>"),">(1.)a|(2.)b<");
 CHECK_EQ(parse("<ol start=\"7\"><li>x<li>y</ol>"),">(7.)x|(8.)y<");
 CHECK_EQ(parse("<ul><li>a<ul><li>b</ul><li>c</ul>"),">(o)a|>(o)b|<(o)c<");
 CHECK_EQ(parse("<blockquote>q</blockquote>x"),">q#<x");
 CHECK_EQ(parse("<dl><dt>Term<dd>Meaning<dt>T2<dd>M2</dl>"),"Term|>Meaning<|T2|>M2<");
 CHECK_EQ(parse("a<hr>b"),"a|--b");
 CHECK_EQ(parse("<table><tr><th>A</th><td>B</td></tr><tr><td>C<td>D</table>"),"*A*+B|C+D");
 CHECK_EQ(parse("<pre>\n  line 1\n\tline 2\n</pre>after"),"`  line 1`\\n`    line 2`\\n#after");
 // 0.50.0: a lone "&" followed by a space or a symbol froze the computer (the old-style-name search counted down from 4 billion)
 CHECK_EQ(parse("<p>R & D, Q&A, AT&T, a &\xe2\x82\xac b, x & </p>"),"R_&_D,_Q&A,_AT&T,_a_&EUR_b,_x_&");
 CHECK_EQ(parse("<p>caf&eacute; &amp; &lt;tag&gt; &#169; &#x2014; &copy2 &bogus; a&b</p>"),"cafe_&_<tag>_(c)_--_(c)2_&bogus;_a&b");
 CHECK_EQ(parse("\xE2\x80\x9CSmart\xE2\x80\x9D \xC3\xA9" "t\xC3\xA9 na\xC3\xAF" "ve \xE2\x82\xAC" "5 \xE6\x97\xA5"),"\"Smart\"_ete_naive_EUR5_?");
 CHECK_EQ(parse("Latin-1 \xE9" "t\xE9"),"Latin-1_ete");                 // not UTF-8: read as Latin-1
 CHECK_EQ(parse("&#150; &#8217;"),"-_'");                              // Windows-1252 numbers
 CHECK_EQ(parse("<head><title> My  &amp; Page </title><style>p{x}</style><script>if(a<b)alert(1)</script></head><body>Hi</body>"),"Hi");
 CHECK_EQ(std::string(doc.title),"My & Page");
 CHECK_EQ(parse("<script>document.write('<p>no</p>')</script>yes<style>.x{}</style><!-- <p>hidden</p> -->!"),"yes!");
 CHECK_EQ(parse("<SCRIPT type=x>bad</SCRIPT><svg><text>no</text></svg>ok"),"ok");
 CHECK_EQ(parse("<noscript>Turn on JavaScript</noscript>"),"Turn_on_JavaScript");
 CHECK_EQ(parse("<img src=a.png alt=\"A cat\"> <a href=x><img src=b.png></a>"),"[A_cat]_{[image]}");
 CHECK_EQ(parse("<input type=submit value=Search><input type=text value=no><button>Go</button>"),"[Search][Go]");
 CHECK_EQ(parse("1 < 2 and 3 > 2 <3"),"1_<_2_and_3_>_2_<3");
 CHECK_EQ(parse("bell\x07 nul"),"bell_nul");
 CHECK_EQ(parse("<p title=\"a>b\">x</p>"),"x");                          // > inside a quoted value
 CHECK_EQ(parse("<!DOCTYPE html><html><body><p>x"),"x");
 CHECK_EQ(parse("unclosed <b>bold"),"unclosed_*bold*");
 CHECK_EQ(parse("<b>"),"");
 CHECK_EQ(parse(""),"");
 CHECK_EQ(parse("<"),"<");
 CHECK_EQ(parse("<a href=\"x\" "),"");
 CHECK_EQ(parse("No head<title>T</title> here"),"No_head_here");
 CHECK_EQ(std::string(doc.title),"T");
 doc.plain("line 1\n  line 2\n",16);CHECK_EQ(items(),"`line 1`\\n`  line 2`");
 // ---- random input never crashes, and items stay consistent ----
 srand(3);
 const char* bits[]={"<p>","</p>","<b>","</b>","<a href=x>","</a>","<ul>","<li>","</ul>","<ol>","</ol>","<pre>","</pre>","text ","&amp;","&#","<br>","<table>","<tr>","<td>","<blockquote>","</blockquote>","<dl>","<dd>","<dt>","</dl>","<h1>","</h1>","<script>","</script>","\xE2\x80","<!--","-->","\n"," ","<","\"","'","="};
 for(int k=0;k<3000;++k){std::string s;const int n=rand()%120;for(int i=0;i<n;++i)s+=bits[rand()%(sizeof bits/sizeof *bits)];
  doc.parse(s.data(),uint32_t(s.size()));
  for(uint32_t i=0;i<doc.count;++i){const html::Item& it=doc.items[i];CHECK(it.kind<=html::K_CELL);if(it.kind==html::K_WORD){CHECK(it.len&&it.text+it.len<doc.used);for(uint32_t c=0;c<it.len;++c)CHECK(doc.pool[it.text+c]>=32&&doc.pool[it.text+c]<127);}CHECK(it.link<=doc.links);}
  int depth=0;for(uint32_t i=0;i<doc.count;++i){if(doc.items[i].kind==html::K_INDENT)++depth;if(doc.items[i].kind==html::K_OUTDENT){CHECK(depth>0);--depth;}}CHECK(depth==0);
  Fake m;lay.run(doc,300+rand()%600,m);
  for(uint32_t l=0;l<lay.nline;++l){const html::Line& L=lay.lines[l];if(l)CHECK(L.y>=lay.lines[l-1].y+lay.lines[l-1].h);}
 }
 // ---- huge pages are cut, not overrun ----
 { std::string big;for(int i=0;i<400000;++i)big+="<b>w</b> ";doc.parse(big.data(),uint32_t(big.size()));CHECK(doc.truncated&&doc.count<=html::Doc::max_items&&doc.used<=html::Doc::pool_size);
   Fake m;lay.run(doc,800,m);CHECK(lay.nfrag<=html::Layout::max_frags&&lay.nline<=html::Layout::max_lines);}
 // ---- layout ----
 parse("<p>The quick brown fox jumps over the lazy dog</p>");
 { auto L=lines(16+16+7*20);                                           // 20 characters wide
   CHECK(L.size()==3);CHECK_EQ(L[0],"16:The 44:quick 86:brown 128:fox");CHECK_EQ(L[1],"16:jumps 58:over 93:the 121:lazy");CHECK_EQ(L[2],"16:dog");}
 parse("a<b>b</b>c d");{auto L=lines(16+16+7*3);CHECK(L.size()==2);CHECK_EQ(L[0],"16:a 23:b 30:c");CHECK_EQ(L[1],"16:d");}   // abc stays together
 parse("Supercalifragilistic");{auto L=lines(32+7*8);CHECK(L.size()==3);CHECK_EQ(L[0],"16:Supercal");CHECK_EQ(L[1],"16:ifragili");CHECK_EQ(L[2],"16:stic");}   // split by letters
 parse("<ul><li>one<li>two</ul>");{auto L=lines(400);CHECK(L.size()==2);CHECK_EQ(L[0],"30: 44:one");}   // dot at 44-14, text indented 28
 parse("<ol><li>a</ol>");{auto L=lines(400);CHECK_EQ(L[0],"24:1. 44:a");}
 parse("x<hr>y");{auto L=lines(400);CHECK(L.size()==3&&L[1]=="----");}
 parse("x<br><br>y");{auto L=lines(400);CHECK(L.size()==3&&L[1].empty());}
 parse("<p>a</p><p>b</p>");{Fake m;lay.run(doc,400,m);CHECK(lay.nline==2&&lay.lines[1].y>lay.lines[0].y+lay.lines[0].h);}
 parse("<h1>Big</h1>small");{Fake m;lay.run(doc,400,m);CHECK(lay.lines[0].h>lay.lines[1].h);CHECK(lay.lines[0].base<lay.lines[0].h);}
 parse("<a href=one>first link</a> text <a href=two>second</a>");
 { Fake m;lay.run(doc,400,m);const html::Line& L=lay.lines[0];
   CHECK(lay.link_at(20,L.y+2)==1);CHECK(lay.link_at(16+7*5+3,L.y+2)==1);   // the underlined space between "first" and "link"
   CHECK(lay.link_at(16+7*11+3,L.y+2)==0);CHECK(lay.link_at(16+7*17+2,L.y+2)==2);CHECK(lay.link_at(20,L.y+L.h+5)==0);
   CHECK(lay.line_at(-5)==0&&lay.line_at(100000)==lay.nline);}
 // ---- addresses ----
 const char* base="http://example.com/docs/guide/page.html?x=1#top";
 CHECK_EQ(res(base,"other.html"),"http://example.com/docs/guide/other.html");
 CHECK_EQ(res(base,"../up.html"),"http://example.com/docs/up.html");
 CHECK_EQ(res(base,"../../../../root.html"),"http://example.com/root.html");
 CHECK_EQ(res(base,"./same.html"),"http://example.com/docs/guide/same.html");
 CHECK_EQ(res(base,"sub/./x/../y.html?q=2#f"),"http://example.com/docs/guide/sub/y.html?q=2#f");
 CHECK_EQ(res(base,"/abs/path"),"http://example.com/abs/path");
 CHECK_EQ(res(base,"//other.org/z"),"http://other.org/z");
 CHECK_EQ(res(base,"?page=2"),"http://example.com/docs/guide/page.html?page=2");
 CHECK_EQ(res(base,"#section"),"http://example.com/docs/guide/page.html?x=1#section");
 CHECK_EQ(res(base,"http://elsewhere.net/"),"http://elsewhere.net/");
 CHECK_EQ(res(base,"HTTPS://secure.net/"),"HTTPS://secure.net/");
 CHECK_EQ(res(base,"mailto:me@x.com"),"!mailto");CHECK_EQ(res(base,"javascript:void(0)"),"!javascript");
 CHECK_EQ(res("http://h.com","x.html"),"http://h.com/x.html");
 CHECK_EQ(res("http://h.com:8080/a/","b/"),"http://h.com:8080/a/b/");
 CHECK_EQ(res("http://h.com/a/b","."),"http://h.com/a/");
 CHECK_EQ(res("http://h.com/a/b",".."),"http://h.com/");
 CHECK_EQ(res("http://h.com/a/b","  spaced.html"),"http://h.com/a/spaced.html");
 printf("Browser page engine tests passed: %u checks\n",checks);
 return 0;
}
