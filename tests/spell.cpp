// Host checks for include/spell.hpp with the real word list (assets/dict/english.bin).
#include "../include/spell.hpp"
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static std::vector<uint32_t> mi(300000),ni(2000);
int main(){
 FILE* f=fopen("assets/dict/english.bin","rb");if(!f){std::printf("no word list\n");return 1;}
 std::vector<uint8_t> blob;fseek(f,0,SEEK_END);blob.resize(size_t(ftell(f)));fseek(f,0,SEEK_SET);if(fread(blob.data(),1,blob.size(),f)!=blob.size())return 1;fclose(f);
 static spell::Dict d;CHECK(d.load(blob.data(),uint32_t(blob.size()),mi.data(),uint32_t(mi.size()),ni.data(),uint32_t(ni.size())));
 std::printf("%u words\n",d.mn);
 CHECK(d.known("receive",7));CHECK(!d.known("recieve",7));CHECK(d.known("Receive",7));CHECK(d.known("Joe",3));CHECK(!d.known("joe",3));
 CHECK(d.known("NASA",4));CHECK(d.known("HTTP",4));CHECK(d.known("iPhone",6));CHECK(d.known("McNally",7));CHECK(d.known("don't",5));CHECK(!d.known("dont",4));
 CHECK(d.known("I",1));CHECK(d.known("a",1));CHECK(d.known("running",7));CHECK(d.known("unhappiness",11));
 // finding bad words in text
 const char* text="Teh quick brown fox, jumpd over 12th the lazy dog's www.example.com and e.g. a-b recieve it.";
 const uint8_t* t=(const uint8_t*)text;uint32_t len=uint32_t(strlen(text));
 spell::Span out[16];uint32_t n=d.bad_words(t,len,0,len,out,16);
 std::string got;for(uint32_t i=0;i<n;++i){got+=std::string(text+out[i].s,out[i].e-out[i].s)+"|";}
 std::printf("bad: %s\n",got.c_str());
 CHECK(got=="Teh|jumpd|recieve|");
 // a window of the text finds the same words
 n=d.bad_words(t,len,20,40,out,16);got.clear();for(uint32_t i=0;i<n;++i)got+=std::string(text+out[i].s,out[i].e-out[i].s)+"|";CHECK(got=="jumpd|");
 // next_word steps along
 spell::Span s;CHECK(spell::next_word(t,len,0,s)&&s.s==0&&s.e==3);CHECK(spell::next_word(t,len,3,s)&&s.s==4&&s.e==9);
 // suggestions
 char sug[8][spell::max_word];
 struct T{const char* w;const char* want;} tests[]={{"recieve","receive"},{"jumpd","jumped"},{"teh","the"},{"definately","definitely"},{"wierd","weird"},{"speling","spelling"},{"Recieve","Receive"},{"adress","address"},{"seperate","separate"},{"becuase","because"},{"accomodate","accommodate"},{"tommorow","tomorrow"}};
 for(auto& x:tests){
  uint32_t k=d.suggest(x.w,uint32_t(strlen(x.w)),sug,8);bool found=false;int at=-1;
  for(uint32_t i=0;i<k;++i){char c[spell::max_word];strcpy(c,sug[i]);spell::match_case(x.w,uint32_t(strlen(x.w)),c);if(!strcmp(c,x.want)){found=true;at=int(i);}}
  std::printf("%s ->",x.w);for(uint32_t i=0;i<k;++i)std::printf(" %s",sug[i]);std::printf("\n");
  CHECK(found);(void)at;
 }
 // never suggest rude words
 {uint32_t k=d.suggest("fuk",3,sug,8);for(uint32_t i=0;i<k;++i)CHECK(strcmp(sug[i],"fuck")!=0);}
 // personal and ignored words
 CHECK(!d.known("Moki",4));d.add_mine("Moki",4);CHECK(d.known("Moki",4));CHECK(d.known("moki",4));CHECK(!d.known("zzorp",5));d.ignore("zzorp",5);CHECK(d.known("zzorp",5));
 // autocorrect
 char o[64];
 CHECK(spell::autocorrect("teh",3,o,64)&&!strcmp(o,"the"));CHECK(spell::autocorrect("Teh",3,o,64)&&!strcmp(o,"The"));CHECK(spell::autocorrect("TEH",3,o,64)&&!strcmp(o,"THE"));
 CHECK(spell::autocorrect("i",1,o,64)&&!strcmp(o,"I"));CHECK(spell::autocorrect("i'm",3,o,64)&&!strcmp(o,"I'm"));CHECK(spell::autocorrect("im",2,o,64)&&!strcmp(o,"I'm"));
 CHECK(spell::autocorrect("dont",4,o,64)&&!strcmp(o,"don't"));CHECK(spell::autocorrect("alot",4,o,64)&&!strcmp(o,"a lot"));
 CHECK(!spell::autocorrect("the",3,o,64));CHECK(!spell::autocorrect("I",1,o,64));
 // every autocorrect target must itself be spelled right (apart from a lot, contractions and names)
 {uint32_t cnt;const spell::Fix* fx=spell::fixes(cnt);int bad=0;
  for(uint32_t i=0;i<cnt;++i){
   char r[64];strcpy(r,fx[i].right);
   // check each word of the correction
   char* p=r;while(*p){char* q=p;while(*q&&*q!=' ')++q;char sv=*q;*q=0;if(!d.known(p,uint32_t(strlen(p)))){std::printf("target not a word: %s (for %s)\n",p,fx[i].wrong);++bad;}
    // and the wrong form must not be a word
    *q=sv;p=*q?q+1:q;}
   if(d.known(fx[i].wrong,uint32_t(strlen(fx[i].wrong)))&&strcmp(fx[i].wrong,"wont")&&strcmp(fx[i].wrong,"cant")&&strcmp(fx[i].wrong,"im")&&strcmp(fx[i].wrong,"whats")&&strcmp(fx[i].wrong,"heres")){std::printf("is a real word: %s\n",fx[i].wrong);++bad;}
  }
  CHECK(bad==0);std::printf("%u autocorrect entries\n",cnt);}
 std::printf(fails?"SPELL TESTS FAILED\n":"Spell tests passed\n");return fails?1:0;
}
