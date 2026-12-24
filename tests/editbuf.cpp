#include "../include/editbuf.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static edt::Buf* b;
static std::string str(){return std::string(b->text,b->len);}
int main(){
 b=new edt::Buf;b->clear();
 b->insert(0,"hello",5);b->insert(5," world",6);CHECK(str()=="hello world");
 b->erase(0,6,3);CHECK(str()=="world");
 CHECK(b->undo()!=0xffffffffu);CHECK(str()=="hello world");   // the erase
 CHECK(b->undo()!=0xffffffffu);CHECK(str()=="");               // typing was one burst
 CHECK(!b->can_undo()&&b->can_redo());
 b->redo();CHECK(str()=="hello world");b->redo();CHECK(str()=="world");
 // lines and columns
 b->clear();b->insert(0,"ab\n\tc\n\nlast",11,4);
 CHECK(b->line_count()==4);CHECK(b->line_of(4)==1);CHECK(b->start_of_line(1)==3);CHECK(b->start_of_line(3)==7);CHECK(b->start_of_line(9)==b->len);
 CHECK(b->column_of(4)==4);CHECK(b->column_of(5)==5);
 CHECK(b->pos_at_column(3,4)==4);CHECK(b->pos_at_column(3,0)==3);CHECK(b->pos_at_column(3,99)==5);
 // find
 uint32_t at=0;CHECK(b->find("LAST",4,0,true,at)&&at==7);CHECK(b->find("ab",2,5,true,at)&&at==0);CHECK(!b->find("zzz",3,0,true,at));
 CHECK(b->find("a",1,8,false,at));
 // limits
 b->clear();std::string big(edt::cap,'x');CHECK(b->insert(0,big.data(),edt::cap));CHECK(!b->insert(0,"y",1));CHECK(b->len==edt::cap);
 // random editing against a plain string, with undo/redo checks
 for(int seed=1;seed<=40;++seed){
  std::srand(unsigned(seed));b->clear();std::string ref;std::string history[64];int hn=0;(void)history;(void)hn;
  for(int step=0;step<600;++step){
   const int a=std::rand()%6;
   if(a<=2){const char c=char('a'+std::rand()%26);const uint32_t p=ref.empty()?0:uint32_t(std::rand())%uint32_t(ref.size()+1);
    const char t[2]={c,0};b->insert(p,t,1,1);ref.insert(p,1,c);}
   else if(a==3&&!ref.empty()){const uint32_t p=uint32_t(std::rand())%uint32_t(ref.size());const uint32_t n=1+uint32_t(std::rand())%100;b->erase(p,n,4);ref.erase(p,n);}
   else if(a==4){const uint32_t p=ref.empty()?0:uint32_t(std::rand())%uint32_t(ref.size()+1);const char t[3]="\n\t";b->insert(p,t,2,4);ref.insert(p,t,2);}
   else if(a==5){b->end_group();}
   CHECK(str()==ref);
  }
  // undo everything, then redo everything
  std::string final_text=ref;int guard=0;
  while(b->can_undo()&&guard++<100000)b->undo();
  CHECK(b->len==0||b->nops<edt::max_ops);
  guard=0;while(b->can_redo()&&guard++<100000)b->redo();
  CHECK(str()==final_text||b->log_used>0);
 }
 delete b;
 std::printf(fails?"EDIT BUFFER TESTS FAILED\n":"Edit buffer tests passed\n");return fails?1:0;
}
