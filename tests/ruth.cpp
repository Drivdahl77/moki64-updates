// Host tests for Ruth's understanding (include/ruth.hpp, 0.27.0). No VM needed.
#include "ruth.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace ruth;
static unsigned checks=0,failures=0;
#define CHECK(x) do{++checks;if(!(x)){++failures;fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);}}while(0)
// Sunday, November 22, 2026, 11:47 in the morning.
static const int64_t today=days_from_civil(2026,11,22);
static const int now_min=11*60+47;
static Intent u(const char* s){return understand(s,today,now_min);}
static int64_t D(int y,unsigned m,unsigned d){return days_from_civil(y,m,d);}
static std::string dict(const char* s,bool& cap,bool fresh){char out[512];dictate(s,out,sizeof out,cap,fresh);return out;}
#include <string>
int main(){
 CHECK(weekday(today)==0);
 // letters, memos, dictation
 {auto i=u("Ruth, take a letter.");CHECK(i.kind==K_LETTER&&!i.text[0]);}
 {auto i=u("Hey Ruth, please take a letter to John Smith");CHECK(i.kind==K_LETTER&&!strcmp(i.text,"john smith"));}
 {auto i=u("write a letter to the Denver water board");CHECK(i.kind==K_LETTER&&!strcmp(i.text,"the denver water board"));}
 {auto i=u("take a memo");CHECK(i.kind==K_MEMO);}
 {auto i=u("Take dictation");CHECK(i.kind==K_DICTATE);}
 {auto i=u("that's all");CHECK(i.kind==K_DICTATE_STOP);}
 {auto i=u("new document");CHECK(i.kind==K_NEW_DOC);}


 // the user's own lexicon (0.28.5)
 {auto i=u("open your lexicon");CHECK(i.kind==K_LEXICON);}
 {auto i=u("Ruth, I want to teach you something");CHECK(i.kind==K_LEXICON);}
 {auto i=u("edit my lexicon");CHECK(i.kind==K_LEXICON);}
 {static UserLex L;
  char text[]="# comment\nsay: What's the wifi password? | The wifi password is on the fridge.\n\nSAY = where are my glasses | Probably on your head.\n"
   "define: Serendipity | Finding something good by happy accident.\njoke: Why did the scarecrow win an award? He was outstanding in his field.\n"
   "nonsense line\nsay: only a phrase\nsay: | no phrase\nwave: hello | hi\n  say :  hello there  |  Well, hello!  \r\n";
  CHECK(L.parse(text)==5);CHECK(L.bad==4);CHECK(L.count('s')==3&&L.count('d')==1&&L.count('j')==1);
  {auto* e=L.find('s',"whats the wifi password");CHECK(e&&!strcmp(e->text,"The wifi password is on the fridge."));}
  {auto* e=L.find('s',"Ruth, what's the WiFi password, please?");CHECK(e);}
  {auto* e=L.find('s',"where are my glasses");CHECK(e&&!strcmp(e->text,"Probably on your head."));}
  {auto* e=L.find('s',"hello there");CHECK(e&&!strcmp(e->text,"Well, hello!"));}
  CHECK(!L.find('s',"where are my keys")&&!L.find('s',"wifi")&&!L.find('s',""));
  {auto i=u("define serendipity");CHECK(i.kind==K_DEFINE);auto* e=L.find('d',i.text);CHECK(e&&!strncmp(e->text,"Finding something",17));}
  {auto* e=L.nth('j',0);CHECK(e&&strstr(e->text,"scarecrow"));CHECK(!L.nth('j',1));}
  // 0.28.10: the same main words are enough, and do: lines
  {auto* e=L.find('s',"what is the Wi-Fi password");CHECK(e&&!strcmp(e->text,"The wifi password is on the fridge."));}
  {auto* e=L.find('s',"tell me the wi fi password");CHECK(e);}
  {auto* e=L.find('d',"Serendipity?");CHECK(e);}
  CHECK(!L.find('s',"where are your glasses")&&!L.find('s',"what is the router password"));
  {static UserLex M;char mt[]="\xEF\xBB\xBF" "do: print my letter | print it\nDo: finish up | save it; print it\nrun: tidy | replace all  with x\nsay: hi | hello\ndo: nothing |\n";
   CHECK(M.parse(mt)==4&&M.bad==1&&M.count('a')==3);
   {auto* e=M.find('a',"print my letter please");CHECK(e&&!strcmp(e->text,"print it"));}
   {auto* e=M.find('a',"Finish up");CHECK(e&&!strcmp(e->text,"save it; print it"));}
   CHECK(!M.find('s',"print my letter")&&!M.find('a',"hi"));}
  char t2[]="";CHECK(L.parse(t2)==0&&L.n==0);
  char big[40000];unsigned o=0;for(int k=0;k<400&&o<39000;++k)o+=unsigned(snprintf(big+o,sizeof big-o,"say: phrase %d | answer %d\n",k,k));
  CHECK(L.parse(big)==UserLex::max_entries&&L.bad>0);
  CHECK(!strstr(lexicon_template,"\nsay:")&&strstr(lexicon_template,"# say:"));
  char tpl[1200];strcpy(tpl,lexicon_template);CHECK(L.parse(tpl)==0&&L.bad==0);}      // the template itself adds nothing
 // Wordsmith commands (0.28.4)
 {auto i=u("undo");CHECK(i.kind==K_EDIT&&i.edit==E_UNDO&&i.number==1);}
 {auto i=u("Ruth, please undo that.");CHECK(i.kind==K_EDIT&&i.edit==E_UNDO);}
 {auto i=u("undo three times");CHECK(i.kind==K_EDIT&&i.edit==E_UNDO&&i.number==3);}
 {auto i=u("redo");CHECK(i.kind==K_EDIT&&i.edit==E_REDO);}
 {auto i=u("put that back");CHECK(i.kind==K_EDIT&&i.edit==E_REDO);}
 {auto i=u("find next");CHECK(i.kind==K_EDIT&&i.edit==E_FIND_NEXT);}
 {auto i=u("find the previous one");CHECK(i.kind==K_EDIT&&i.edit==E_FIND_PREV);}
 {auto i=u("find Smith in the document");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"Smith"));}
 {auto i=u("Search for Dear Mr. Jones in this letter.");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"Dear Mr. Jones"));}
 {auto i=u("search the document for budget");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"budget"));}
 {auto i=u("find the word Tuesday");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"Tuesday"));}
 {auto i=u("find my letter to Bob");CHECK(i.kind!=K_EDIT);}
 {auto i=u("find documents created yesterday");CHECK(i.kind==K_FIND);}
 {auto i=u("replace cat with dog");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE&&!strcmp(i.text,"cat")&&!strcmp(i.name,"dog"));}
 {auto i=u("replace all Smith with Jones");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE_ALL&&!strcmp(i.text,"Smith")&&!strcmp(i.name,"Jones"));}
 {auto i=u("replace every teh with the");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE_ALL&&!strcmp(i.text,"teh")&&!strcmp(i.name,"the"));}
 {auto i=u("replace Monday with Tuesday everywhere");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE_ALL&&!strcmp(i.text,"Monday")&&!strcmp(i.name,"Tuesday"));}
 {auto i=u("sort a to z");CHECK(i.kind==K_EDIT&&i.edit==E_SORT_UP);}
 {auto i=u("Sort this column z to a.");CHECK(i.kind==K_EDIT&&i.edit==E_SORT_DOWN);}
 {auto i=u("sort descending");CHECK(i.kind==K_EDIT&&i.edit==E_SORT_DOWN);}
 {auto i=u("sort the sheet");CHECK(i.kind==K_EDIT&&i.edit==E_SORT_UP);}
 {auto i=u("insert a row");CHECK(i.kind==K_EDIT&&i.edit==E_INS_ROW&&i.number==1);}
 {auto i=u("insert three rows");CHECK(i.kind==K_EDIT&&i.edit==E_INS_ROW&&i.number==3);}
 {auto i=u("add 2 columns");CHECK(i.kind==K_EDIT&&i.edit==E_INS_COL&&i.number==2);}
 {auto i=u("delete this row");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_ROW&&i.number==1);}
 {auto i=u("remove the column");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_COL&&i.number==1);}
 {auto i=u("delete 4 rows in the sheet");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_ROW&&i.number==4);}
 {auto i=u("insert a new column here");CHECK(i.kind==K_EDIT&&i.edit==E_INS_COL);}
 {auto i=u("find Stamps in the sheet");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"Stamps"));}
 {auto i=u("search the spreadsheet for ink");CHECK(i.kind==K_EDIT&&i.edit==E_FIND&&!strcmp(i.text,"ink"));}
 {auto i=u("replace all Ink with Toner in the spreadsheet");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE_ALL&&!strcmp(i.text,"Ink")&&!strcmp(i.name,"Toner"));}
 {auto i=u("delete the last word");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_BACK);}   // still Wordsmith's
 {auto i=u("go to B7");CHECK(i.kind==K_EDIT&&i.edit==E_GOTO&&i.has_range&&i.r1==6&&i.c1==1&&i.r2==6&&i.c2==1);}
 {auto i=u("go to cell b seven");CHECK(i.kind==K_EDIT&&i.edit==E_GOTO&&i.r1==6&&i.c1==1);}
 {auto i=u("select B2 to C5");CHECK(i.kind==K_EDIT&&i.edit==E_GOTO&&i.r1==1&&i.c1==1&&i.r2==4&&i.c2==2);}
 {auto i=u("select column C");CHECK(i.kind==K_EDIT&&i.edit==E_GOTO&&i.c1==2&&i.c2==2&&i.r1==0&&i.r2==sheet_rows-1);}
 {auto i=u("put 50 in B3");CHECK(i.kind==K_EDIT&&i.edit==E_PUT&&!strcmp(i.text,"50")&&i.r1==2&&i.c1==1);}
 {auto i=u("type Hello there in A1");CHECK(i.kind==K_EDIT&&i.edit==E_PUT&&!strcmp(i.text,"Hello there")&&i.r1==0&&i.c1==0);}
 {auto i=u("set B3 to 12.50");CHECK(i.kind==K_EDIT&&i.edit==E_PUT&&!strcmp(i.text,"12.50")&&i.r1==2&&i.c1==1);}
 {auto i=u("clear B3");CHECK(i.kind==K_EDIT&&i.edit==E_CLEAR_CELLS&&i.r1==2&&i.c1==1);}
 {auto i=u("clear this cell");CHECK(i.kind==K_EDIT&&i.edit==E_CLEAR_CELLS&&!i.has_range);}
 {auto i=u("clear my search path");CHECK(i.kind==K_PATH_CLEAR);}   // still hers
 {auto i=u("total column B");CHECK(i.kind==K_EDIT&&i.edit==E_TOTAL&&i.has_range&&i.c1==1);}
 {auto i=u("total this column");CHECK(i.kind==K_EDIT&&i.edit==E_TOTAL&&!i.has_range);}
 {auto i=u("add up B2 to B5");CHECK(i.kind==K_EDIT&&i.edit==E_TOTAL&&i.r1==1&&i.r2==4);}
 {auto i=u("what's in B3");CHECK(i.kind==K_EDIT&&i.edit==E_READ_CELL&&i.r1==2&&i.c1==1);}
 {auto i=u("format as currency");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_CURRENCY);}
 {auto i=u("format B2 to B5 as percent");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_PERCENT&&i.r1==1&&i.r2==4);}
 {auto i=u("more decimals");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_MORE_DEC);}
 {auto i=u("center it");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_CENTER);}
 {auto i=u("make column B wider");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_WIDER&&i.c1==1);}
 {auto i=u("make it red");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_TEXT_COLOR&&i.arg==2);}
 {auto i=u("fill with yellow");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_FILL_COLOR&&i.arg==1);}
 {auto i=u("clear the formatting");CHECK(i.kind==K_EDIT&&i.edit==E_FORMAT&&i.sub==SF_CLEAR_FMT);}
 {auto i=u("make a note to call Bob");CHECK(i.kind!=K_EDIT);}
 {auto i=u("set the volume to five");CHECK(i.kind!=K_EDIT);}
 {auto i=u("go to sleep");CHECK(i.kind!=K_EDIT);}
 {auto i=u("ask ChatGPT what is the capital of France");CHECK(i.kind==K_ASK_AI&&!strcmp(i.text,"what is the capital of france"));}
 {auto i=u("Ask chat G P T, who wrote Hamlet?");CHECK(i.kind==K_ASK_AI&&!strcmp(i.text,"who wrote hamlet"));}
 {auto i=u("please ask open AI how far away the moon is");CHECK(i.kind==K_ASK_AI&&!strcmp(i.text,"how far away the moon is"));}
 {auto i=u("ask chat gpt to tell me about volcanoes");CHECK(i.kind==K_ASK_AI&&!strcmp(i.text,"about volcanoes"));}
 {auto i=u("ask chatgpt");CHECK(i.kind!=K_ASK_AI);}
 {auto i=u("ask Bob what time the meeting is");CHECK(i.kind!=K_ASK_AI);}
 {auto i=u("remember that");CHECK(i.kind==K_REMEMBER);}
 {auto i=u("keep that answer");CHECK(i.kind==K_REMEMBER);}
 {auto i=u("remember that the meeting is at noon");CHECK(i.kind!=K_REMEMBER);}   // still a note
 {auto i=u("change all colour to color");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE_ALL&&!strcmp(i.text,"colour")&&!strcmp(i.name,"color"));}
 {auto i=u("replace the word cat with the word dog in the document");CHECK(i.kind==K_EDIT&&i.edit==E_REPLACE&&!strcmp(i.text,"cat")&&!strcmp(i.name,"dog"));}
 {auto i=u("change the volume to five");CHECK(i.kind!=K_EDIT);}
 {auto i=u("erase the line");CHECK(i.kind==K_EDIT&&i.edit==E_ERASE_LINE&&i.number==1);}
 {auto i=u("delete the last line");CHECK(i.kind==K_EDIT&&i.edit==E_ERASE_LINE);}
 {auto i=u("delete this line");CHECK(i.kind==K_EDIT&&i.edit==E_ERASE_LINE);}
 {auto i=u("erase the last two lines");CHECK(i.kind==K_EDIT&&i.edit==E_ERASE_LINE&&i.number==2);}
 {auto i=u("delete the last word");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_BACK&&i.number==1);}
 {auto i=u("delete last word");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_BACK&&i.number==1);}
 {auto i=u("erase the last three words");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_BACK&&i.number==3);}
 {auto i=u("delete the last 5 words");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_BACK&&i.number==5);}
 {auto i=u("delete the next word");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_FWD&&i.number==1);}
 {auto i=u("delete the next two words");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_WORDS_FWD&&i.number==2);}
 {auto i=u("delete the last sentence");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_SENTENCE);}
 {auto i=u("erase this paragraph");CHECK(i.kind==K_EDIT&&i.edit==E_DEL_PARAGRAPH);}
 {auto i=u("select all");CHECK(i.kind==K_EDIT&&i.edit==E_SELECT_ALL);}
 {auto i=u("copy that");CHECK(i.kind==K_EDIT&&i.edit==E_COPY);}
 {auto i=u("cut");CHECK(i.kind==K_EDIT&&i.edit==E_CUT);}
 {auto i=u("paste");CHECK(i.kind==K_EDIT&&i.edit==E_PASTE);}
 {auto i=u("make it bold");CHECK(i.kind==K_EDIT&&i.edit==E_BOLD);}
 {auto i=u("italic");CHECK(i.kind==K_EDIT&&i.edit==E_ITALIC);}
 {auto i=u("underline that");CHECK(i.kind==K_EDIT&&i.edit==E_UNDERLINE);}
 {auto i=u("make the text bigger");CHECK(i.kind==K_EDIT&&i.edit==E_BIGGER);}
 {auto i=u("make it smaller");CHECK(i.kind==K_EDIT&&i.edit==E_SMALLER);}
 {auto i=u("go to the top");CHECK(i.kind==K_EDIT&&i.edit==E_TOP);}
 {auto i=u("go to the end of the document");CHECK(i.kind==K_EDIT&&i.edit==E_END);}
 // things that must still mean what they meant before
 {auto i=u("delete the budget spreadsheet");CHECK(i.kind!=K_EDIT);}
 {auto i=u("copy budget.bks to drive B");CHECK(i.kind==K_COPY_TO_B);}
 {auto i=u("take a letter");CHECK(i.kind==K_LETTER);}
 // while dictating, editing commands are commands, not text
 CHECK(dictation_command("delete the last word")==D_COMMAND);
 CHECK(dictation_command("erase the line")==D_COMMAND);
 CHECK(dictation_command("redo")==D_COMMAND);
 CHECK(dictation_command("replace cat with dog")==D_COMMAND);
 CHECK(dictation_command("undo")==D_SCRATCH);
 CHECK(dictation_command("the last word was said by Tom")==D_TEXT);
 CHECK(dictation_command("I will replace the old roof with a new one next week")==D_TEXT);
 // finding documents by date
 {auto i=u("Find all the documents created on November 3rd");CHECK(i.kind==K_FIND&&i.field==DF_CREATED&&i.when.set&&i.when.from==D(2026,11,3)&&i.when.to==D(2026,11,4));}
 {auto i=u("show all documents created on 11/3");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,3));}
 {auto i=u("show me the letters I wrote yesterday");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,21)&&i.field==DF_CREATED);}
 {auto i=u("what did I work on last week");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,15)&&i.when.to==D(2026,11,22)&&i.field==DF_MODIFIED);}
 {auto i=u("list the files from Friday");CHECK(i.kind==K_FIND&&i.type==DT_ALL&&i.when.from==D(2026,11,20));}
 {auto i=u("find spreadsheets changed since November 1");CHECK(i.kind==K_FIND&&i.type==DT_SHEETS&&i.when.from==D(2026,11,1)&&i.when.to==today+1);}
 {auto i=u("find documents from December 25");CHECK(i.kind==K_FIND&&i.when.from==D(2025,12,25));}   // no year: the last one
 {auto i=u("show documents created in October");CHECK(i.kind==K_FIND&&i.when.from==D(2026,10,1)&&i.when.to==D(2026,11,1));}
 {auto i=u("find documents created on the 3rd of November 2025");CHECK(i.kind==K_FIND&&i.when.from==D(2025,11,3));}
 {auto i=u("show documents from 2026-11-03");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,3));}
 {auto i=u("find documents saved 3 days ago");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,19));}
 {auto i=u("find documents from the past 7 days");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,16)&&i.when.to==today+1);}
 {auto i=u("find documents between November 1 and November 10");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,1)&&i.when.to==D(2026,11,11));}
 {auto i=u("find letters to Smith");CHECK(i.kind==K_FIND&&!strcmp(i.contains,"smith"));}
 {auto i=u("find documents named budget on drive B");CHECK(i.kind==K_FIND&&!strcmp(i.name,"budget")&&i.drive=='B');}
 {auto i=u("find documents containing water bill created this month");CHECK(i.kind==K_FIND&&!strcmp(i.contains,"water bill")&&i.when.from==D(2026,11,1));}
 {auto i=u("show documents created on the twenty first");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,21));}
 {auto i=u("find documents from last monday");CHECK(i.kind==K_FIND&&i.when.from==D(2026,11,16));}
 {auto i=u("find documents created before November");CHECK(i.kind==K_FIND&&i.when.to==D(2026,11,1));}
 // opening
 {auto i=u("open number 2");CHECK(i.kind==K_OPEN_RESULT&&i.number==2);}
 {auto i=u("open the second one");CHECK(i.kind==K_OPEN_RESULT&&i.number==2);}
 {auto i=u("number three");CHECK(i.kind==K_OPEN_RESULT&&i.number==3);}
 {auto i=u("open 12");CHECK(i.kind==K_OPEN_RESULT&&i.number==12);}
 {auto i=u("open my last letter");CHECK(i.kind==K_OPEN_LAST);}
 {auto i=u("continue where I left off");CHECK(i.kind==K_OPEN_LAST);}
 {auto i=u("open Wordsmith");CHECK(i.kind==K_LAUNCH&&i.app==APP_WORDSMITH);}
 {auto i=u("start the calculator");CHECK(i.kind==K_LAUNCH&&i.app==APP_CALCULATOR);}
 {auto i=u("open the control panel");CHECK(i.kind==K_LAUNCH&&i.app==APP_CONTROL);}
 {auto i=u("open the spreadsheet");CHECK(i.kind==K_LAUNCH&&i.app==APP_BOOKKEEPER);}
 {auto i=u("open budget 2026");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"budget 2026"));}
 {auto i=u("open drive B");CHECK(i.kind==K_OPEN_NAME&&i.drive=='B'&&!i.name[0]);}
 {auto i=u("close the calculator");CHECK(i.kind==K_CLOSE&&i.app==APP_CALCULATOR);}
 // time, date, math
 {auto i=u("What time is it?");CHECK(i.kind==K_TIME);}
 {auto i=u("what's today's date");CHECK(i.kind==K_DATE);}
 {auto i=u("what is 12 times 7");CHECK(i.kind==K_MATH&&i.math_n==3&&i.math[1].kind=='*');}
 {auto i=u("what's 15 percent of 80");CHECK(i.kind==K_MATH&&i.math_n==5);}   // 15 / 100 * 80
 {auto i=u("calculate the square root of 144");CHECK(i.kind==K_MATH&&i.math_n==2&&i.math[1].kind=='f');}
 {auto i=u("what is twenty five plus seventeen");CHECK(i.kind==K_MATH&&!strcmp(i.math[0].text,"25")&&!strcmp(i.math[2].text,"17"));}
 {auto i=u("1,250 divided by 5");CHECK(i.kind==K_MATH&&!strcmp(i.math[0].text,"1250"));}
 {auto i=u("what is 3 squared plus 4 squared");CHECK(i.kind==K_MATH&&i.math_n==5);}
 {auto i=u("what is the capital of France");CHECK(i.kind==K_QUESTION&&!strcmp(i.text,"what is the capital of france"));}
 // web
 {auto i=u("search the web for apple pie recipes");CHECK(i.kind==K_WEB_SEARCH&&!strcmp(i.text,"apple pie recipes"));}
 {auto i=u("look up the weather in Denver");CHECK(i.kind==K_WEB_SEARCH);}
 {auto i=u("go to wikipedia.org");CHECK(i.kind==K_WEB_GO&&!strcmp(i.text,"wikipedia.org"));}
 {auto i=u("open frogfind dot com");CHECK(i.kind==K_WEB_GO&&!strcmp(i.text,"frogfind.com"));}
 // reminders, notes
 {auto i=u("remind me in 10 minutes to call Bob");CHECK(i.kind==K_REMIND&&i.delay==600&&!strcmp(i.text,"call bob"));}
 {auto i=u("remind me to take my pills in an hour and a half");CHECK(i.kind==K_REMIND&&i.delay==5400&&!strcmp(i.text,"take my pills"));}
 {auto i=u("remind me at 3 pm to call the doctor");CHECK(i.kind==K_REMIND&&i.at_day==today&&i.at_minute==15*60&&!strcmp(i.text,"call the doctor"));}
 {auto i=u("remind me at 9 to feed the cat");CHECK(i.kind==K_REMIND&&i.at_minute==21*60);}   // 9 a.m. is past: 9 p.m. today
 {auto i=u("remind me tomorrow at 9 am to mail the letter");CHECK(i.kind==K_REMIND&&i.at_day==today+1&&i.at_minute==9*60);}
 {auto i=u("remind me at 3:30 to leave");CHECK(i.kind==K_REMIND&&i.at_minute==15*60+30);}
 {auto i=u("set a timer for 5 minutes");CHECK(i.kind==K_REMIND&&i.delay==300);}
 {auto i=u("remind me to call Bob");CHECK(i.kind==K_NONE&&!strcmp(i.text,"when"));}
 {auto i=u("cancel my reminders");CHECK(i.kind==K_CANCEL_REMINDERS);}
 {auto i=u("make a note that the furnace filter was changed");CHECK(i.kind==K_NOTE&&!strcmp(i.text,"the furnace filter was changed"));}
 {auto i=u("show my notes");CHECK(i.kind==K_SHOW_NOTES);}
 // save, print, sign, backup, copy
 {auto i=u("save it as Smith letter");CHECK(i.kind==K_SAVE&&!strcmp(i.name,"smith letter"));}
 {auto i=u("save the letter as Smith letter on drive B");CHECK(i.kind==K_SAVE&&!strcmp(i.name,"smith letter")&&i.drive=='B');}
 {auto i=u("save it");CHECK(i.kind==K_SAVE&&!i.name[0]);}
 {auto i=u("print it");CHECK(i.kind==K_PRINT);}
 {auto i=u("read it back");CHECK(i.kind==K_READ_BACK);}
 {auto i=u("sign it Joe");CHECK(i.kind==K_SIGN&&!strcmp(i.text,"joe"));}
 {auto i=u("back up my documents to drive B");CHECK(i.kind==K_BACKUP&&i.type==DT_DOCUMENTS);}
 {auto i=u("copy budget.bks to drive B");CHECK(i.kind==K_COPY_TO_B&&!strcmp(i.name,"budget.bks"));}
 {auto i=u("how much space is left");CHECK(i.kind==K_FREE_SPACE);}
 {auto i=u("find my printer");CHECK(i.kind==K_SCAN_NETWORK);}
 // conversation
 {auto i=u("thank you Ruth");CHECK(i.kind==K_THANKS);}
 {auto i=u("who are you");CHECK(i.kind==K_WHO);}
 {auto i=u("what can you do");CHECK(i.kind==K_HELP);}
 {auto i=u("never mind");CHECK(i.kind==K_STOP);}
 {auto i=u("Ruth, voice off");CHECK(i.kind==K_VOICE_OFF);}
 {auto i=u("turn on your voice");CHECK(i.kind==K_VOICE_ON);}
 {auto i=u("mute");CHECK(i.kind==K_VOICE_OFF);}
 {auto i=u("my name is Joe Smith");CHECK(i.kind==K_MY_NAME&&!strcmp(i.text,"joe smith"));}
 {auto i=u("Ruth, open your settings");CHECK(i.kind==K_RUTH_SETTINGS);}
 {auto i=u("open the control panel");CHECK(i.kind==K_LAUNCH&&i.app==APP_CONTROL);}
 {auto i=u("call me Joe");CHECK(i.kind==K_MY_NAME&&!strcmp(i.text,"joe"));}
 {auto i=u("blah blah");CHECK(i.kind==K_NONE);}
 // ---- the 0.27.0 lexicon ----
 auto unit=[](int k){return units[k].one;};
 {auto i=u("convert 5 miles to kilometers");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"5")&&!strcmp(unit(i.unit_from),"mile")&&!strcmp(unit(i.unit_to),"kilometer"));}
 {auto i=u("how many ounces in a pound");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"1")&&!strcmp(unit(i.unit_from),"pound")&&!strcmp(unit(i.unit_to),"ounce"));}
 {auto i=u("how many tablespoons are in 2 cups");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"2")&&!strcmp(unit(i.unit_from),"cup"));}
 {auto i=u("what's 72 degrees fahrenheit in celsius");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"72")&&units[i.unit_from].factor[0]=='F'&&units[i.unit_to].factor[0]=='C');}
 {auto i=u("what is minus 40 celsius in fahrenheit");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"-40"));}
 {auto i=u("convert two and a half pounds to kilograms");CHECK(i.kind==K_CONVERT&&!strcmp(i.value,"2.5"));}
 {auto i=u("10 km in miles");CHECK(i.kind==K_CONVERT&&!strcmp(unit(i.unit_from),"kilometer"));}
 {auto i=u("60 mph in kilometers per hour");CHECK(i.kind==K_CONVERT&&units[i.unit_to].kind==4);}
 {auto i=u("convert 5 miles to pounds");CHECK(i.kind!=K_CONVERT);}
 {auto i=u("how many days until Christmas");CHECK(i.kind==K_DAYS_UNTIL&&i.day==D(2026,12,25)&&!strcmp(i.what,"Christmas"));}
 {auto i=u("how many days till new year's");CHECK(i.kind==K_DAYS_UNTIL&&i.day==D(2027,1,1));}
 {auto i=u("how many days until July 4th");CHECK(i.kind==K_DAYS_UNTIL&&i.day==D(2027,7,4));}
 {auto i=u("how many days until December 1");CHECK(i.kind==K_DAYS_UNTIL&&i.day==D(2026,12,1));}
 {auto i=u("how many days until Friday");CHECK(i.kind==K_DAYS_UNTIL&&i.day==D(2026,11,27));}
 {auto i=u("what day is Thanksgiving");CHECK(i.kind==K_DAY_OF&&i.day==D(2026,11,26));}
 {auto i=u("when is Easter");CHECK(i.kind==K_DAY_OF&&i.day==D(2027,3,28));}
 {auto i=u("when is mother's day");CHECK(i.kind==K_DAY_OF&&i.day==D(2027,5,9));}
 {auto i=u("what day of the week is December 25");CHECK(i.kind==K_DAY_OF&&i.day==D(2026,12,25));}
 {auto i=u("what day was July 4");CHECK(i.kind==K_DAY_OF&&i.day==D(2026,7,4));}
 {auto i=u("what day was last Halloween");CHECK(i.kind==K_DAY_OF&&i.day==D(2026,10,31));}
 {auto i=u("what's the date in 3 weeks");CHECK(i.kind==K_DATE_OFFSET&&i.day==today+21);}
 {auto i=u("what was the date 10 days ago");CHECK(i.kind==K_DATE_OFFSET&&i.day==today-10);}
 {auto i=u("what's the date 2 months from now");CHECK(i.kind==K_DATE_OFFSET&&i.day==D(2027,1,22));}
 {auto i=u("how long until 5 pm");CHECK(i.kind==K_TIME_UNTIL&&i.at_minute==17*60&&i.at_day==today);}
 {auto i=u("how long until noon");CHECK(i.kind==K_TIME_UNTIL&&i.at_minute==12*60);}
 {auto i=u("what's a 20 percent tip on 45 dollars");CHECK(i.kind==K_TIP&&!strcmp(i.value,"45")&&!strcmp(i.text,"20"));}
 {auto i=u("how much should I tip on 80 dollars");CHECK(i.kind==K_TIP&&!strcmp(i.value,"80")&&!strcmp(i.text,"20"));}
 {auto i=u("split 120 dollars 4 ways");CHECK(i.kind==K_SPLIT&&!strcmp(i.value,"120")&&i.hi==4);}
 {auto i=u("split 90 between 3 people");CHECK(i.kind==K_SPLIT&&i.hi==3);}
 {auto i=u("how many words are in my letter");CHECK(i.kind==K_WORD_COUNT);}
 {auto i=u("word count");CHECK(i.kind==K_WORD_COUNT);}
 {auto i=u("insert today's date");CHECK(i.kind==K_INSERT&&!strcmp(i.text,"date"));}
 {auto i=u("insert my address");CHECK(i.kind==K_INSERT&&!strcmp(i.text,"address"));}
 {auto i=u("put in the time");CHECK(i.kind==K_INSERT&&!strcmp(i.text,"time"));}
 {auto i=u("tell me a joke");CHECK(i.kind==K_JOKE);}
 {auto i=u("flip a coin");CHECK(i.kind==K_COIN);}
 {auto i=u("roll a die");CHECK(i.kind==K_DICE&&i.hi==1);}
 {auto i=u("roll the dice");CHECK(i.kind==K_DICE&&i.hi==2);}
 {auto i=u("roll three dice");CHECK(i.kind==K_DICE&&i.hi==3);}
 {auto i=u("pick a number between 1 and 100");CHECK(i.kind==K_PICK_NUMBER&&i.lo==1&&i.hi==100);}
 {auto i=u("what's my name");CHECK(i.kind==K_WHAT_NAME);}
 {auto i=u("what version is this");CHECK(i.kind==K_VERSION);}
 {auto i=u("what's my IP address");CHECK(i.kind==K_IP);}
 {auto i=u("define ubiquitous");CHECK(i.kind==K_DEFINE&&!strcmp(i.text,"ubiquitous"));}
 {auto i=u("what does serendipity mean");CHECK(i.kind==K_DEFINE&&!strcmp(i.text,"serendipity"));}
 {auto i=u("yes please");CHECK(i.kind==K_YES);}
 {auto i=u("no thanks");CHECK(i.kind==K_NO);}
 {auto i=u("Yes, please look it up.");CHECK(i.kind==K_YES);}
 {auto i=u("sure, go ahead");CHECK(i.kind==K_YES);}
 {auto i=u("Okay, look it up");CHECK(i.kind==K_YES);}
 {auto i=u("yeah");CHECK(i.kind==K_YES);}
 {auto i=u("nah, don't bother");CHECK(i.kind==K_NO);}
 {auto i=u("no, don't look it up");CHECK(i.kind==K_NO);}
 {auto i=u("yes, take a letter to John");CHECK(i.kind==K_LETTER&&!strcmp(i.text,"john"));}
 {auto i=u("good night Ruth");CHECK(i.kind==K_BYE);}
 {auto i=u("who was the first president");CHECK(i.kind==K_QUESTION);}
 // the old commands still win where they should
 {auto i=u("what time is it");CHECK(i.kind==K_TIME);}
 {auto i=u("what's the date");CHECK(i.kind==K_DATE);}
 {auto i=u("what is 12 times 7");CHECK(i.kind==K_MATH);}
 {auto i=u("show the documents I created on November 3rd");CHECK(i.kind==K_FIND);}
 {auto i=u("remind me in 10 minutes to call Bob");CHECK(i.kind==K_REMIND);}
 CHECK(dictation_command("insert today's date")==D_COMMAND);
 CHECK(dictation_command("I will insert the key")==D_TEXT);
 // holidays
 CHECK(easter(2026)==D(2026,4,5)&&easter(2025)==D(2025,4,20)&&easter(2027)==D(2027,3,28));
 CHECK(nth_weekday(2026,11,4,4)==D(2026,11,26)&&nth_weekday(2026,5,1,5)==D(2026,5,25)&&nth_weekday(2026,9,1,1)==D(2026,9,7));
 // dictation commands
 CHECK(dictation_command("New paragraph.")==D_NEW_PARAGRAPH);
 CHECK(dictation_command("scratch that")==D_SCRATCH);
 CHECK(dictation_command("That's all.")==D_STOP);
 CHECK(dictation_command("save it as smith letter")==D_COMMAND);
 CHECK(dictation_command("I am writing about the new paragraph in the contract")==D_TEXT);
 // dictated text
 {bool cap=true;CHECK(dict("dear john comma",cap,true)=="Dear john,");}
 {bool cap=true;std::string a=dict("i hope this finds you well period",cap,true);CHECK(a=="I hope this finds you well.");CHECK(cap);
  std::string b=dict("we arrived on tuesday exclamation point",cap,false);CHECK(b==" We arrived on Tuesday!");}
 {bool cap=false;CHECK(dict("see you in march or may on friday",cap,false)==" see you in march or may on Friday");}
 {bool cap=true;CHECK(dict("Thank you for your letter. I'm glad you wrote.",cap,true)=="Thank you for your letter. I'm glad you wrote.");}
 {bool cap=false;CHECK(dict("and i think so",cap,false)==" and I think so");}
 {bool cap=false;CHECK(dict("he said open quote hello close quote",cap,false)==" he said \"hello\"");}
 {bool cap=false;CHECK(dict("first new line second",cap,false)==" first\nsecond");}
 {bool cap=false;CHECK(dict("the end period new paragraph next",cap,false)==" the end.\n\nNext");}
 // range text
 {char t[80];Range r;r.from=D(2026,11,3);r.to=r.from+1;range_text(r,today,t,sizeof t);CHECK(!strcmp(t,"Tuesday, November 3, 2026"));}
 {char t[80];Range r;r.from=D(2026,10,1);r.to=D(2026,11,1);range_text(r,today,t,sizeof t);CHECK(!strcmp(t,"October 2026"));}

 // ---- 0.28.1: file names with a type, and the search path ----
 {auto i=u("open guitars.bks");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("Ruth, open Guitars.BKS.");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open guitars dot bks");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open guitars dot b k s");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open guitars bks");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open the file guitars dot BKS please");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open my guitar's dot bks");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars.bks"));}
 {auto i=u("open the smith letter dot tui");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"smith letter.tui"));}
 {auto i=u("open notes dot txt");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"notes.txt"));}
 {auto i=u("open guitars");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"guitars"));}            // no type: as before
 {auto i=u("open budget 2026");CHECK(i.kind==K_OPEN_NAME&&!strcmp(i.name,"budget 2026"));}
 {auto i=u("what's my search path");CHECK(i.kind==K_PATH_SHOW);}
 {auto i=u("show me my search path");CHECK(i.kind==K_PATH_SHOW);}
 {auto i=u("where do you look for files?");CHECK(i.kind==K_PATH_SHOW);}
 {auto i=u("add C:\\GUITARS to my search path");CHECK(i.kind==K_PATH_ADD&&!strcmp(i.text,"C:\\GUITARS"));}
 {auto i=u("Ruth, please add the guitars folder to my search path.");CHECK(i.kind==K_PATH_ADD&&!strcmp(i.text,"guitars"));}
 {auto i=u("put B:\\ in the search path");CHECK(i.kind==K_PATH_ADD&&!strcmp(i.text,"B:\\"));}
 {auto i=u("add my music folder to the path");CHECK(i.kind==K_PATH_ADD&&!strcmp(i.text,"music"));}
 {auto i=u("remove music from my search path");CHECK(i.kind==K_PATH_REMOVE&&!strcmp(i.text,"music"));}
 {auto i=u("take C:\\OLD out of my search path");CHECK(i.kind==K_PATH_REMOVE&&!strcmp(i.text,"C:\\OLD"));}
 {auto i=u("reset my search path");CHECK(i.kind==K_PATH_RESET);}
 {auto i=u("clear the search path");CHECK(i.kind==K_PATH_CLEAR);}
 {auto i=u("open search path settings");CHECK(i.kind==K_PATH_SETTINGS);}
 {auto i=u("set up my search path");CHECK(i.kind==K_PATH_SETTINGS);}
 {auto i=u("search the web for guitar dot com");CHECK(i.kind==K_WEB_SEARCH);}                 // other sentences are untouched
 {auto i=u("take a letter to John");CHECK(i.kind==K_LETTER);}
 // 0.28.11: "explain MOKI 64" and friends
 {struct A{const char* s;int topic;};static const A as[]={
  {"Ruth, explain Moki 64",AB_OVERVIEW},{"explain the operating system",AB_OVERVIEW},{"what is MOKI 64",AB_OVERVIEW},
  {"tell me about moki 64",AB_OVERVIEW},{"tell me everything about the operating system",AB_EVERYTHING},
  {"Ruth, tell me all about Moki 64 in detail",AB_EVERYTHING},{"who made moki 64",AB_MAKER},{"who wrote this operating system",AB_MAKER},
  {"explain multitasking in moki 64",AB_MULTITASK},{"explain wordsmith",AB_WORDSMITH},{"what is bookkeeper",AB_BOOKKEEPER},
  {"describe the navigator",AB_NAVIGATOR},{"explain the console",AB_CONSOLE},{"explain the browser",AB_BROWSER},
  {"explain how ruth works",AB_RUTH},{"what programs come with moki 64",AB_PROGRAMS},{"what drives does moki 64 have",AB_FILES},
  {"how does moki 64 work",AB_INSIDE},{"how do i run moki 64",AB_RUNNING},{"what keys does moki 64 use",AB_KEYS},
  {"explain moki 64 networking",AB_NETWORKING},{"what does moki 64 stand for",AB_NAME}};
  for(const auto& a:as){auto i=u(a.s);if(i.kind!=K_ABOUT||i.sub!=a.topic){printf("about: '%s' kind %d sub %d want %d\n",a.s,int(i.kind),int(i.sub),a.topic);++failures;}}
  for(const char* s:{"what is the time","what is 12 times 7","what's the date today","give me a joke","what can you do","tell me about yourself","who are you","who is ruth","what version is this","what is serendipity","what is a spreadsheet","what version of moki is this","what is the weather"}){auto i=u(s);if(i.kind==K_ABOUT){printf("about: '%s' wrongly K_ABOUT\n",s);++failures;}}
  for(unsigned t=0;t<AB_TOPIC_COUNT;++t)if(t!=AB_EVERYTHING&&!about_count(t)){printf("about: topic %u has no text\n",t);++failures;}
  for(unsigned i=0;i<about_part_count;++i)if(strlen(about_parts[i].text)>340){printf("about: part %u too long\n",i);++failures;}
  CHECK(about_count(AB_EVERYTHING)==about_part_count);CHECK(about_get(AB_OVERVIEW,99)==nullptr);}
 // 0.28.12: print names its program
 {auto i=u("print it");CHECK(i.kind==K_PRINT&&i.app==APP_NONE);}
 {auto i=u("print the spreadsheet");CHECK(i.kind==K_PRINT&&i.app==APP_BOOKKEEPER);}
 {auto i=u("print this sheet please");CHECK(i.kind==K_PRINT&&i.app==APP_BOOKKEEPER);}
 {auto i=u("print my letter");CHECK(i.kind==K_PRINT&&i.app==APP_WORDSMITH);}
 {auto i=u("print the document");CHECK(i.kind==K_PRINT&&i.app==APP_WORDSMITH);}
 printf("%s ruth: %u checks, %u failed\n",failures?"FAIL":"PASS",checks,failures);

 return failures?1:0;
}
