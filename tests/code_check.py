# Right and wrong programs for Moki Code's compiler (test-code.sh)
import subprocess,os,re,sys
D='build/code/t/';os.makedirs(D,exist_ok=True);H='build/code_host';n=0
W='#include "moki.h"\nvoid app_start(void){mk_window("T",300,200);}\n'
def run(*a):
    p=subprocess.run([H,*a],capture_output=True,text=True,timeout=60);return p.returncode,p.stdout+p.stderr
def case(name,src,*want,made=False,files={}):
    global n;n+=1
    for k,v in files.items():open(D+k,'w').write(v)
    open(D+'T.C','w').write(src);c,o=run('build',D+'T.C',D+'T.APP')
    bad=[w for w in want if w not in o]
    if bad or ('NOT MADE' in o)==made or (c!=0)==made:print('FAILED',name,'\n',o,'wanted',want);sys.exit(1)
    return o
case('fine',W+'void app_draw(void){mk_text(1,1,"x");}\n',made=True)
case('semicolon',W+'void app_draw(void){\n mk_text(1,1,"x")\n mk_quit();\n}\n','T.C:5: error',"';' expected")
case('spelling',W+'void app_draw(void){\n mk_txt(1,1,"x");\n}\n','T.C:4:','mk_txt')
case('variable',W+'void app_draw(void){\n int a=b+1;\n}\n','T.C:4: error',"'b' undeclared")
case('brace',W+'void app_draw(void){\n if(1){\n mk_quit();\n}\n','error')
case('text',W+'void app_draw(void){\n mk_text(1,1,"x);\n}\n','T.C:4: error')
case('include',W+'#include "nothere.h"\nvoid app_draw(void){}\n','T.C:3: error','nothere.h')
case('own include',W+'#include "mine.h"\nvoid app_draw(void){mine();}\n',made=True,files={'mine.h':'static void mine(void){mk_quit();}\n'})
case('mistake in own include',W+'#include "mine.h"\nvoid app_draw(void){mine();}\n','mine.h:2: error',files={'mine.h':'static void mine(void){\n int 3;}\n'})
case('include itself',W+'#include "mine.h"\nvoid app_draw(void){}\n','error',files={'mine.h':'#include "mine.h"\n'})
case('no draw',W,'There is no app_draw')
case('nothing','','There is no app_')
case('garbage',''.join(chr(33+i*7%90) for i in range(5000)),'error')
case('main','#include <stdio.h>\nint main(){printf("hi %d\\n",3);return 0;}\n','main',made=True)
case('main only in a remark',W+'/* main() */ void app_draw(void){mk_text(1,1,"main()");}\n',made=True)
case('few arguments',W+'void app_draw(void){\n mk_button(1);\n}\n','T.C:4:')
case('pointer',W+'void app_draw(void){\n int* p=5; char* q=p;\n mk_text(1,1,q);}\n','T.C:4: warning',made=True)
case('all headers','#include <moki.h>\n#include <string.h>\n#include <stdlib.h>\n#include <stdio.h>\n#include <math.h>\n#include <ctype.h>\n#include <assert.h>\n#include <stdint.h>\n#include <limits.h>\n#include <stddef.h>\n#include <stdarg.h>\n#include <stdbool.h>\n#include <float.h>\nstatic int add(int n,...){va_list a;va_start(a,n);int s=0;while(n--)s+=va_arg(a,int);va_end(a);return s;}\nstruct big{double d[9];};static struct big f(struct big b){b.d[1]=2;return b;}\nint main(void){bool b=true;uint8_t u=UINT8_MAX;struct big x={{1}};x=f(x);long double l=3.5L;unsigned long long q=l;double dd=(double)~0ul;printf("%d %d %f %d %llu %f",b,u,x.d[1],add(3,1,2,3),q,dd);assert(b);FILE*g=fopen("X","r");if(!g)puts(mk_error());fprintf(stdout,"%c\\n",toupper(97));switch(u){case 1 ... 9:return 1;}int v[add(1,4)];v[0]=1;return v[0]-1;}\n',made=True)
# a big program
case('big',W+''.join(f'static int f{i}(int a){{int s=0;for(int k=0;k<a;++k)s+=k*{i};return s;}}\n' for i in range(4000))+'void app_draw(void){mk_text(1,1,"%d",'+'+'.join(f'f{i}(3)' for i in range(0,4000,8))+');}\n',made=True)
# 300 times in a row, right and wrong in turn: nothing is lost on the way
open(D+'A.C','w').write(W+'void app_draw(void){mk_quit();}\n');open(D+'B.C','w').write(W+'void app_draw(void){\n mk_quit()\n}\n')
c,o=run(*(['build',D+'A.C',D+'A.APP','build',D+'B.C',D+'B.APP']*300))
if o.count('MADE ')!=300 or o.count('NOT MADE')!=300:print('FAILED in a row',o[-500:]);sys.exit(1)
n+=600
# where a crash was: the address of a line, from TinyCC's own -run of objdump
open(D+'C.C','w').write(W+'static int bad(int a){\n int* p=0;\n if(a)a=2;\n return *p+a;\n}\nvoid app_draw(void){\n mk_text(1,1,"%d",bad(1));\n}\n')
run('build',D+'C.C',D+'C.APP');d=open(D+'C.APP','rb').read()
import struct
off,va=struct.unpack_from('<QQ',d,64+8)
code=d[:struct.unpack_from('<Q',d,64+32)[0]]
seen={}
for a in range(0x2b0,0x700):
    c,o=run('build',D+'C.C',D+'C.APP','where','%x'%(va+a)) if a%5==0 else (0,'')
    m=re.search(r'WHERE (\d+) (\w*)',o)
    if m:seen.setdefault((int(m[1]),m[2]),0)
want={(5,'bad'),(6,'bad'),(9,'app_draw')}
if not want<=set(seen) or (0,'mk_box') and any(l>10 for l,_ in seen):print('FAILED where',seen);sys.exit(1)
n+=1
print('PASS Moki Code compiler:',n,'programs')
