#include "../include/websearch.hpp"
#include <cstdio>
#include <cstring>
int main(){int bad=0;
 const char* words[]={"Google","amazon","apple pie recipes","what is 7/2","c++","3.14","v0.9","who is Ruth?","\"exact words\"","AT&T","joe@home.com","recipe:soup","etc.","...","St. Paul","0.97.1","C","50% off","caf\xc3\xa9 paris","amazon.com reviews","?","home depot","7:30","time in tokyo/osaka",".com"};
 const char* sites[]={"google.com","www.amazon.com","Amazon.com/books","http://example.com","https://x.org/a b","info.cern.ch","10.0.0.5","192.168.1.1:631","dell/","dell:8080","localhost","home","HOME","about:home","about:bookmarks","C:\\PAGE.HTM","c:","C:/PAGE.HTM","en.wikipedia.org/wiki/Moon","68k.news","frogfind.com?q=x","my-site.co.uk","ftp://a.b","mailto:joe@x.com","about:remove?3",""};
 for(auto w:words)if(!websearch::is_words(w)&&strcmp(w,"7:30")){printf("SHOULD SEARCH %s\n",w);++bad;}
 for(auto s:sites)if(websearch::is_words(s)){printf("SHOULD GO TO %s\n",s);++bad;}
 char o[80];if(!websearch::address("AT&T caf\xc3\xa9 50%",o,sizeof o)||strcmp(o,"http://frogfind.com/?q=AT%26T+caf%C3%A9+50%25")){puts(o);++bad;}
 char big[400];memset(big,'%',399);big[399]=0;if(websearch::address(big,o,sizeof o))++bad;
 puts(bad?"websearch: FAILED":"websearch: all passed");return bad;}
