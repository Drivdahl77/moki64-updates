// 0.50.0: shakes the browser's page engine with thousands of damaged and random pages. Each page
// must parse and lay out within a short time (a page that loops forever freezes the whole computer,
// mouse included). Build: g++ -std=c++20 -O2 -Iinclude tests/html_fuzz.cpp -o build/html-fuzz
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <csignal>
#include <unistd.h>
#include "html.hpp"
static html::Doc doc;static html::Layout lay;
struct Fake{int width(uint8_t size,uint8_t,const char*,uint32_t n){return int(n)*(size+4);}int ascent(uint8_t size,uint8_t){return 6+size*2;}int descent(uint8_t,uint8_t){return 3;}};
static std::string current;static unsigned long iteration=0;
static void stuck(int){fprintf(stderr,"HUNG on iteration %lu (page of %zu bytes); saved to /tmp/claude-0/s/hang.html\n",iteration,current.size());
 FILE* f=fopen("/tmp/claude-0/s/hang.html","wb");if(f){fwrite(current.data(),1,current.size(),f);fclose(f);}_exit(2);}
static uint32_t seed=12345;static uint32_t rnd(){seed=seed*1664525u+1013904223u;return seed>>8;}
static const char* pieces[]={"<table>","</table>","<tr>","</tr>","<td>","</td>","<th>","<ul>","</ul>","<ol>","<li>","</li>","<p>","</p>","<br>","<hr>","<b>","</b>","<i>","<a href=\"x\">","</a>","<h1>","</h1>","<pre>","</pre>","<div>","</div>","<script>","</script>","<style>","</style>","<!--","-->","&amp;","&#x1F600;","&#99999999;","&bogus","<","<<",">","\"","'","word ","longlonglonglonglonglonglonglonglonglonglonglonglonglonglonglong","<img src=a>","<form>","<input>","<textarea>","</textarea>","<blockquote>","<center>","<font size=7>","<frameset>","<![CDATA[","<?xml ?>","\xff\xfe","\x01\x02","\n","  ","<td colspan=99999>","<table><tr><td><table><tr><td>"};
int main(int argc,char** argv){
 const unsigned long total=argc>1?strtoul(argv[1],nullptr,10):20000;signal(SIGALRM,stuck);Fake m;
 std::vector<std::string> bases;
 for(int i=1;i<argc-1;++i){}
 for(iteration=0;iteration<total;++iteration){
  current.clear();const unsigned n=1+rnd()%400;
  for(unsigned i=0;i<n;++i){if(rnd()%7==0){current+=char(rnd());}else current+=pieces[rnd()%(sizeof pieces/sizeof *pieces)];}
  if(rnd()%5==0)current.resize(current.size()/2);
  alarm(5);
  doc.parse(current.c_str(),uint32_t(current.size()));
  lay.run(doc,40+int(rnd()%800),m);
  alarm(0);
 }
 printf("Page engine fuzz: %lu damaged pages parsed and laid out, none hung\n",total);return 0;
}
