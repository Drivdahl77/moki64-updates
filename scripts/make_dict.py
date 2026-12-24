#!/usr/bin/env python3
"""Builds assets/dict/english.bin, the word list Wordsmith's spell check uses (MOKI 64 0.66.22).
Source: the English (US) Hunspell dictionary built from SCOWL (Kevin Atkinson; permissive licence, see assets/dict/LICENSE-SCOWL.txt).
The affix rules (re-, un-, -ing, -ed, -s ...) are expanded here, so the program only has to look words up.
Format: 'MKDC' u32 main_len u32 nosuggest_len, then two sorted lists of NUL-terminated words (ASCII, as in the dictionary:
lower case words match in any case, Capitalised words match Capitalised or ALL CAPS). The second list holds words that must never be suggested."""
import re,struct,sys
dic=sys.argv[1] if len(sys.argv)>1 else '/usr/share/hunspell/en_US.dic'
aff=sys.argv[2] if len(sys.argv)>2 else '/usr/share/hunspell/en_US.aff'
out=sys.argv[3] if len(sys.argv)>3 else 'assets/dict/english.bin'
pfx={};sfx={};cross={}
for line in open(aff,encoding='utf-8'):
    p=line.split()
    if len(p)>=4 and p[0] in('PFX','SFX') and p[2] in('Y','N') and len(p)==4:
        cross[(p[0],p[1])]=p[2]=='Y';continue
    if len(p)>=5 and p[0] in('PFX','SFX'):
        kind,flag,strip,add,cond=p[0],p[1],p[2],p[3],p[4]
        if strip=='0':strip=''
        cont=''
        if '/' in add:add,cont=add.split('/',1)
        if add=='0':add=''
        rx=re.compile(('^'+cond+'.*$') if kind=='PFX' else ('^.*'+cond+'$')) if cond!='.' else None
        (pfx if kind=='PFX' else sfx).setdefault(flag,[]).append((strip,add,rx,cont))
def apply(word,rules,is_pfx):
    res=[]
    for strip,add,rx,cont in rules:
        if rx and not rx.match(word):continue
        if is_pfx:
            if strip and not word.startswith(strip):continue
            res.append((add+word[len(strip):],cont))
        else:
            if strip and not word.endswith(strip):continue
            res.append((word[:len(word)-len(strip)]+add,cont))
    return res
main=set();nosug=set()
lines=open(dic,encoding='utf-8').read().split('\n')[1:]
for line in lines:
    if not line.strip():continue
    w,_,flags=line.partition('/')
    flags=flags.strip()
    if '\t' in w:w=w.split('\t')[0]
    if 'c' in flags and w[:1].isdigit():continue        # 1th 2th: only inside ordinals
    ns='!' in flags
    forms={w}
    ps=[f for f in flags if f in pfx];ss=[f for f in flags if f in sfx]
    sfx_forms=[(w,'')]
    for f in ss:
        for nw,cont in apply(w,sfx[f],False):
            forms.add(nw);sfx_forms.append((nw,f))
    for f in ps:
        for nw,cont in apply(w,pfx[f],True):
            forms.add(nw)
        if cross.get(('PFX',f),False):
            for sw,sf in sfx_forms:
                if sf and cross.get(('SFX',sf),False):
                    for nw,cont in apply(sw,pfx[f],True):forms.add(nw)
    for x in forms:
        x=x.replace('’',"'")
        if not x or not all(32<ord(c)<127 for c in x) or ' ' in x or '_' in x:continue
        (nosug if ns else main).add(x)
nosug-=main
mb=b''.join(w.encode()+b'\0' for w in sorted(main,key=lambda s:s.encode()))
nb=b''.join(w.encode()+b'\0' for w in sorted(nosug,key=lambda s:s.encode()))
open(out,'wb').write(b'MKDC'+struct.pack('<II',len(mb),len(nb))+mb+nb)
print(len(main),'words',len(nosug),'never suggested',len(mb)+len(nb)+12,'bytes')
