#!/usr/bin/env python3
# 0.66.52: reads every program's source (with the headers it pulls in) and checks that each kernel call it can make is one the program
# is allowed to make by include/permissions.hpp. Also lists permissions a program has but its code never uses (candidates to take away).
import re,glob,os,subprocess,sys
def table():
    src=open('include/permissions.hpp').read()
    kinds={}
    for m in re.finditer(r'^\s*(\w+)=1u<<(\d+)',src,re.M):kinds[m.group(1)]=1<<int(m.group(2))
    kinds['None']=0
    ent={}
    t=src[src.index('constexpr Entry table[]'):src.index('constexpr unsigned table_count')]
    for m in re.finditer(r'\{"(\w+)",([^}]*)\}',t):
        mask=0
        for part in m.group(2).split('|'):mask|=kinds[part.strip()]
        ent[m.group(1)]=mask
    # for_call(): evaluate by transcribing the function with python
    body=src[src.index('constexpr uint32_t for_call'):src.index('struct Entry')]
    return kinds,ent,body
kinds,ent,body=table()
def for_call(n):
    # tiny interpreter for the for_call function above
    for m in re.finditer(r'if\((.*?)\)return (\w+);',body):
        cond,kind=m.groups()
        c=re.sub(r'\bn\b',str(n),cond)
        if eval(c.replace('&&',' and ').replace('||',' or ')):return kinds.get(kind,0xffffffff if kind=='unknown' else 0)
    return 0xffffffff
names={'calc_app.cpp':'CALC','solitaire_app.cpp':'SOLITAIRE','blackjack_app.cpp':'SOLITAIRE','bowling_app.cpp':'SOLITAIRE','console_app.cpp':'CONSOLE','edit_app.cpp':'EDIT','wordsmith_app.cpp':'WORDSMITH','bookkeeper_app.cpp':'BOOKKEEPER','player_app.cpp':'PLAYER','studio_app.cpp':'STUDIO','web_app.cpp':'BROWSER','files_app.cpp':'FILES','lan_app.cpp':'LAN','settings_app.cpp':'SETTINGS','saver_app.cpp':'SAVER','dell_app.cpp':'DELL'}
def enums(text):
    d={}
    for m in re.finditer(r'enum\s*(?:\w+\s*)?(?::\s*\w+\s*)?\{([^}]*)\}',text):
        cur=-1
        for item in m.group(1).split(','):
            item=re.sub(r'//.*','',item).strip()
            if not item:continue
            if '=' in item:
                n,v=[x.strip() for x in item.split('=',1)]
                try:cur=int(v,0)
                except:continue
            else:n=item;cur+=1
            if re.match(r'^SYS_[A-Z_0-9]+$',n):d[n]=cur
    return d
bad=0
for f,prog in sorted(names.items()):
    p='apps/user/'+f
    pre=subprocess.run(['g++','-E','-P','-std=c++20','-DMAIL_ADDR=0x1000ul','-Iinclude',p],capture_output=True,text=True).stdout or open(p).read()
    e=enums(pre)
    used=set()
    code=re.sub(r'enum\s*(?:\w+\s*)?(?::\s*\w+\s*)?\{[^}]*\}','',pre)   # the lists that only name the calls are not uses
    for m in re.finditer(r'\bSYS_[A-Z_0-9]+\b',code):
        if m.group(0) in e:used.add(e[m.group(0)])
    # numbers used straight in sys3/sys5 calls
    for m in re.finditer(r'\bsys[35]\s*\(\s*(\d+)\s*[,)]',code):used.add(int(m.group(1)))
    need=0;bad_calls=[]
    for n in sorted(used):
        k=for_call(n)
        if k==0xffffffff:bad_calls.append((n,'no kind'));continue
        need|=k
        if k&~ent[prog]:bad_calls.append((n,[kn for kn,kv in kinds.items() if kv==k]))
    extra=ent[prog]&~need
    if bad_calls:bad+=1;print('FAIL %-10s uses calls it is not allowed: %s'%(prog,bad_calls))
    else:print('ok   %-10s uses %2d calls%s'%(prog,len(used),('; allowed but never called: '+', '.join(kn for kn,kv in kinds.items() if kv and kv&extra)) if extra else ''))
print('permissions check: %s'%('FAILED' if bad else 'passed'))
sys.exit(1 if bad else 0)
