#!/usr/bin/env python3
"""One-off used for 0.19.1: turns the original MOKIE64 artwork into MOKI 64.

Usage: respell_logo.py MOKIE64-official-logo.png MOKI64-official-logo.png 600 852 x

The E is cut out along the slanted navy gaps on either side of it, the gap left
behind becomes a word space, and the other letter gaps are each widened a little
so the lettering keeps its exact original width (the banner ends, the dog, the
mountains and the tagline are untouched). Above the letters the original art is
kept, so the dog's fur is not disturbed.
"""
import sys
from PIL import Image
import numpy as np
src,dst,ytop,ybot=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])
img=Image.open(src).convert('RGB'); a=np.asarray(img).copy()
Y0=664; A=14
def rep(r,x,n,y):
    p=r[x:x+1].copy()
    if y<664 and p.max()>75: p[:]=(6,8,14)
    return np.repeat(p,n,axis=0)
gaps=[(436,-0.27),(608,-0.24),(785,-0.21)]
c1=(851,-0.22); c2=(1010,-0.22); g6=(1208,-0.22)
S=c2[0]-c1[0]; G=S-4*A
X=lambda g,y:int(round(g[0]+g[1]*(y-Y0)))
out=a.copy()
for y in range(ytop,ybot):
    r=a[y]; parts=[]; p=0
    for g in gaps:
        x=X(g,y); parts+= [r[p:x], rep(r,x,A,y)]; p=x
    x=X(c1,y); parts+=[r[p:x], rep(r,x,G,y)]; p=x+S
    x=X(g6,y); parts+=[r[p:x], rep(r,x,A,y), r[x:]]
    row=np.concatenate(parts); assert len(row)==len(r),len(row)
    out[y]=row
Image.fromarray(out).save(dst)
# second pass: seam just above the letters' white outline, inside the black band
if len(sys.argv)>5:
    o=a.astype(int); n=out.astype(int); fin=out.copy()
    def tops(img):
        t=np.full(img.shape[1],-1)
        for x in range(img.shape[1]):
            for y in range(638,700):
                if img[y,x].min()>225 and (img[y-3:y,x].max(axis=1)<70).all(): t[x]=y;break
        return t
    to,tn=tops(o),tops(n)
    idx=np.arange(len(tn)); ok=tn>0
    t=np.interp(idx,idx[ok],tn[ok]).astype(int)-3
    for x in range(o.shape[1]):
        fin[:t[x],x]=a[:t[x],x]
        if to[x]>0:
            for y in range(max(to[x]-1,t[x]-20),t[x]): fin[y,x]=(6,8,14)
    Image.fromarray(fin).save(dst)
