#!/usr/bin/env python3
"""The 48x48 pictures of the icon view in Files (0.97.0), our own drawings: assets/branding/fi-NAME.rgba and .png. Drawn at 8 times the size and made small."""
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import math,sys,os
S=8;N=48*S;OUT=os.path.join(os.path.dirname(__file__),'..','assets','branding')
FONT=os.path.join(OUT,'..','fonts','DejaVuSansMono.ttf')
def new():return Image.new('RGBA',(N,N),(0,0,0,0))
def c(h,a=255):return((h>>16)&255,(h>>8)&255,h&255,a)
def rr(im,x,y,w,h,r,top,bottom=None,edge=None):
    """a rounded box with a soft change of color from top to bottom"""
    m=Image.new('L',(N,N),0);ImageDraw.Draw(m).rounded_rectangle([x*S,y*S,(x+w)*S-1,(y+h)*S-1],r*S,fill=255)
    g=new();d=ImageDraw.Draw(g);b=bottom if bottom is not None else top
    for i in range(int(y*S),int((y+h)*S)):
        t=(i-y*S)/(h*S);d.line([(0,i),(N,i)],fill=tuple(int(((top>>s)&255)*(1-t)+((b>>s)&255)*t) for s in(16,8,0))+(255,))
    im.paste(g,(0,0),m)
    if edge is not None:ImageDraw.Draw(im).rounded_rectangle([x*S,y*S,(x+w)*S-1,(y+h)*S-1],r*S,outline=c(edge),width=int(S*.9))
def shade(im):
    """a soft shadow under the picture"""
    a=im.split()[3].filter(ImageFilter.GaussianBlur(S*1.1));s=new();s.putalpha(a.point(lambda v:v*90//255));o=new();o.alpha_composite(s,(0,S));o.alpha_composite(im);return o
def paper(im,top=0xffffff,bottom=0xe3e9ee):
    d=ImageDraw.Draw(im);p=[(10,3),(29,3),(38,12),(38,45),(10,45)];rr(im,10,3,28,42,2.5,top,bottom,0x9aa9b4)
    d.polygon([(29*S,2*S),(39*S,2*S),(39*S,12*S)],fill=(0,0,0,0));d.polygon([(29*S,3*S),(38*S,12*S),(31*S,12*S),(29*S,10*S)],fill=c(0xc3ced6));d.line([(29*S,3*S),(38*S,12*S)],fill=c(0x9aa9b4),width=int(S*.9))
def lines(im,ys,color,x=15,w=18):
    d=ImageDraw.Draw(im)
    for i,y in enumerate(ys):d.rounded_rectangle([x*S,y*S,(x+(w if i%3!=2 else w*.6))*S,(y+1.8)*S],S*.8,fill=c(color))
def text(im,t,x,y,size,color):
    f=ImageFont.truetype(FONT,int(size*S));d=ImageDraw.Draw(im);b=d.textbbox((0,0),t,font=f);d.text((x*S-(b[0]+b[2])/2,y*S-(b[1]+b[3])/2),t,font=f,fill=c(color))
def folder(front=0xf6cf6a,low=0xe3ab3c):
    im=new();rr(im,3,8,20,12,3,0xd99e32);rr(im,3,12,42,29,3,0xe0a83c);rr(im,6,10.5,36,8,1.5,0xffffff,0xe8edf0);rr(im,3,16,42,26,3,front,low,0xc48f2b);ImageDraw.Draw(im).line([(6*S,17.6*S),(42*S,17.6*S)],fill=c(0xffe7a6),width=S);return im
def window(bar,body,edge=0x24323d):
    im=new();rr(im,4,7,40,34,4,body[0],body[1],edge);rr(im,4,7,40,12,4,bar,bar);ImageDraw.Draw(im).rectangle([4*S,14*S,44*S-1,17*S],fill=c(body[0]));d=ImageDraw.Draw(im);d.rounded_rectangle([4*S,7*S,44*S-1,41*S-1],4*S,outline=c(edge),width=int(S*.9))
    for i,k in enumerate((0xe8edf0,0xe8edf0,0xff8a75)):d.ellipse([(31.5+i*4)*S,9*S,(34+i*4)*S,11.5*S],fill=c(k))
    return im
def note(im,x,y,k,color):
    d=ImageDraw.Draw(im);d.ellipse([(x-1)*S,(y+11*k)*S,(x+6*k)*S,(y+16*k)*S],fill=c(color));d.ellipse([(x+9*k)*S,(y+8.5*k)*S,(x+16*k)*S,(y+13.5*k)*S],fill=c(color))
    d.polygon([((x+4.4*k)*S,(y+1.8*k)*S),((x+16*k)*S,(y-1*k)*S),((x+16*k)*S,(y+2.6*k)*S),((x+4.4*k)*S,(y+5.2*k)*S)],fill=c(color));d.rectangle([(x+4.4*k)*S,(y+2*k)*S,(x+6*k)*S,(y+13.5*k)*S],fill=c(color));d.rectangle([(x+14.4*k)*S,y*S,(x+16*k)*S,(y+11*k)*S],fill=c(color))
def heart(im,cx,cy,r,color):
    p=[]
    for i in range(200):
        t=i/200*2*math.pi;p.append((cx*S+16*math.sin(t)**3*r*S/16,cy*S-(13*math.cos(t)-5*math.cos(2*t)-2*math.cos(3*t)-math.cos(4*t))*r*S/16))
    ImageDraw.Draw(im).polygon(p,fill=c(color))
I={}
I['folder']=folder()
im=new();paper(im);I['file']=im
im=new();paper(im);lines(im,(17,21,25,29,33,37),0x7b98ad);I['text']=im
im=new();paper(im,0xffffff,0xe2f1e6);d=ImageDraw.Draw(im);rr(im,14,16,20,23,1,0xffffff,None,0x3f8f5b);rr(im,14,16,20,5,1,0x4faa6e)
for y in(25,30,34.5):d.line([(14*S,y*S),(34*S,y*S)],fill=c(0x8cc7a0),width=S)
for x in(20.5,27.5):d.line([(x*S,16*S),(x*S,39*S)],fill=c(0x8cc7a0),width=S)
I['sheet']=im
im=new();paper(im,0xffffff,0xece5f7);note(im,16,20,1.0,0x7a52c7);I['music']=im
im=new();rr(im,4,8,40,32,3,0xffffff,0xe8edf0,0x9aa9b4);rr(im,7,11,34,26,1.5,0x8fd0f5,0xd9f0fb);d=ImageDraw.Draw(im);d.ellipse([29*S,14*S,36*S,21*S],fill=c(0xffd95e));d.polygon([(7*S,37*S),(18*S,20*S),(29*S,37*S)],fill=c(0x5b8f6a));d.polygon([(20*S,37*S),(30*S,25*S),(41*S,37*S)],fill=c(0x76b385));I['picture']=im
im=new();paper(im,0xffffff,0xe0edf7);text(im,'{ }',24,27,13,0x2f6f9e);I['code']=im
im=new();paper(im,0xffffff,0xfbe3df);rr(im,7,24,26,12,2,0xd8503f,0xb93b2c);text(im,'PDF',20,30,9,0xffffff);I['pdf']=im
im=window(0x3d718a,(0xeef3f6,0xcfdae2));I['program']=im
im=window(0x3d718a,(0x1b2a35,0x14202a));text(im,'</>',24,29,13,0x7fd6a0);I['mokicode']=im
im=window(0x4a5964,(0x101820,0x0b1116));text(im,'>_',18,26,11,0x9fe3a6);I['console']=im
im=new();rr(im,4,5,40,38,7,0x5a3aa5,0x36216e);d=ImageDraw.Draw(im)
for i,h in enumerate((8,16,24,14,28,18,10)):d.rounded_rectangle([(9.5+i*4.4)*S,(24-h/2)*S,(12+i*4.4)*S,(24+h/2)*S],S*1.2,fill=c(0xffd166 if i==4 else 0xe9dcff))
I['studio']=im
im=folder(0x8cc5e3,0x5495ba);d=ImageDraw.Draw(im);d.ellipse([19*S,22*S,31*S,34*S],outline=c(0xffffff),width=int(S*2.2));d.line([(29.5*S,32.5*S),(35*S,38*S)],fill=c(0xffffff),width=int(S*3));I['navigator']=im
def card(x,y,a,face):
    k=new();rr(k,14,6,22,32,3,0xffffff,0xf1f4f6,0x8a97a1);face(k);return k.rotate(a,center=(24*S,40*S),resample=Image.BICUBIC,translate=(x*S,y*S))
im=new();im.alpha_composite(card(-1,2,14,lambda k:rr(k,17,9,16,26,1.5,0x3f7fb5,0x2d5f8b)));im.alpha_composite(card(1,2,-8,lambda k:heart(k,25,22,7,0xc0392b)));I['solitaire']=im
im=new();heart(im,24,23,19,0x8f2a20);heart(im,24,22.4,17.4,0xd1412f);d=ImageDraw.Draw(im);d.ellipse([13*S,11*S,20*S,17*S],fill=c(0xee8f82));I['hearts']=im
def spade(k,x,y,r,f):
    d=ImageDraw.Draw(k);q=r*.52
    for cx in(x-q,x+q):d.ellipse([(cx-q*1.02)*S,(y+r*.02)*S,(cx+q*1.02)*S,(y+r*.02+2*q*1.02)*S],fill=c(f))
    d.polygon([(x*S,(y-r)*S),((x+r*1.0)*S,(y+r*.42)*S),((x-r*1.0)*S,(y+r*.42)*S)],fill=c(f));d.polygon([(x*S,(y+r*.4)*S),((x+r*.42)*S,(y+r*1.35)*S),((x-r*.42)*S,(y+r*1.35)*S)],fill=c(f))
im=new();im.alpha_composite(card(-1,2,14,lambda k:heart(k,25,22,7,0xc0392b)));im.alpha_composite(card(1,2,-8,lambda k:spade(k,25,21,7.5,0x1d2125)))
d=ImageDraw.Draw(im);d.ellipse([27*S,28*S,45*S,46*S],fill=c(0xf4f1e6));d.ellipse([28*S,29*S,44*S,45*S],fill=c(0xc0392b));d.ellipse([31.5*S,32.5*S,40.5*S,41.5*S],fill=c(0xf4f1e6));d.ellipse([32.5*S,33.5*S,39.5*S,40.5*S],fill=c(0xc0392b));I['blackjack']=im
# 0.114.0: a bowling pin and a ball
def pin(k,x,y,h,f):
    at=[(0,26),(19,36),(57,50),(86,57),(114,60),(149,58),(184,47),(219,32),(239,25),(254,23),(273,24),(298,28),(330,31),(350,31),(366,25),(376,15),(381,0)];q=h/381
    d=ImageDraw.Draw(k);d.polygon([((x-r*q)*S,(y-m*q)*S) for m,r in at]+[((x+r*q)*S,(y-m*q)*S) for m,r in reversed(at)],fill=c(f))
im=new();pin(im,18,45.6,43,0x7d8a94);pin(im,18,45,41.5,0xfbf8ef);d=ImageDraw.Draw(im)
for y in(18.3,21.2):d.rectangle([15.3*S,y*S,20.7*S,(y+1.5)*S],fill=c(0xd02a24))
d.ellipse([20*S,22.5*S,45*S,47.5*S],fill=c(0x123a80));d.ellipse([21*S,23*S,44.4*S,46.4*S],fill=c(0x2a6ad6));d.ellipse([24.5*S,26*S,31.5*S,31.5*S],fill=c(0xa9d0ff))
for hx,hy in((34,28.5),(38.3,30.5),(34.8,33.2)):d.ellipse([(hx-1.5)*S,(hy-1.5)*S,(hx+1.5)*S,(hy+1.5)*S],fill=c(0x0a1020))
I['bowling']=im
im=new();d=ImageDraw.Draw(im);rr(im,3,4,42,40,8,0x9fd8f5,0x4f9ccc);d.ellipse([6*S,33*S,22*S,40*S],fill=c(0xffffff,210));d.ellipse([15*S,31*S,30*S,40*S],fill=c(0xffffff,210))
p=new();q=ImageDraw.Draw(p);q.rounded_rectangle([22*S,8*S,26*S,38*S],2*S,fill=c(0xffffff));q.polygon([(24*S,16*S),(43*S,24*S),(43*S,27*S),(24*S,24*S),(5*S,27*S),(5*S,24*S)],fill=c(0xe9eef2));q.polygon([(24*S,32*S),(32*S,36.5*S),(32*S,38.5*S),(24*S,37*S),(16*S,38.5*S),(16*S,36.5*S)],fill=c(0xe9eef2));q.rounded_rectangle([22.6*S,11*S,25.4*S,14.5*S],S,fill=c(0x2f5f7d));q.polygon([(37*S,23*S),(43*S,25.6*S),(43*S,27*S),(37*S,25.8*S)],fill=c(0xd8503f));q.polygon([(11*S,23*S),(5*S,25.6*S),(5*S,27*S),(11*S,25.8*S)],fill=c(0xd8503f))
im.alpha_composite(p.rotate(-38,center=(24*S,23*S),resample=Image.BICUBIC));I['flight']=im
im=new();rr(im,3,5,42,28,3,0x2a3b47,0x1d2a33,0x101a21);rr(im,6,8,36,22,1.5,0x3f8fb8,0x23546f);d=ImageDraw.Draw(im);d.ellipse([13*S,12*S,27*S,26*S],fill=c(0xf3d283,230));d.ellipse([18*S,11*S,31*S,24*S],fill=c(0x2f6f91));rr(im,20,33,8,6,0,0x4b606d);rr(im,13,38,22,4,2,0x5e7685);I['saver']=im
for n,im in I.items():
    o=shade(im).resize((48,48),Image.LANCZOS);o.save(f'{OUT}/fi-{n}.png');open(f'{OUT}/fi-{n}.rgba','wb').write(o.tobytes())
if len(sys.argv)>1:
    W=Image.new('RGB',(len(I)//2*120+120,240),(24,34,42))
    for k,(n,im) in enumerate(I.items()):
        o=Image.open(f'{OUT}/fi-{n}.png').resize((96,96),Image.NEAREST);W.paste(o,(k%(len(I)//2+1)*120+12,k//(len(I)//2+1)*120+12),o)
    W.save(sys.argv[1])
print(len(I),'icons')
