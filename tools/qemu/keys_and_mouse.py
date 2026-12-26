import socket,sys,time,os
S='/tmp/%s.sock'
K={' ':'spc','\n':'ret','.':'dot',',':'comma','-':'minus','=':'equal','/':'slash','\\':'backslash',';':'semicolon',':':'shift-semicolon','*':'shift-8','_':'shift-minus','+':'shift-equal'}
class M:
    def __init__(s,n):
        s.s=socket.socket(socket.AF_UNIX);s.s.connect(S%n);s.s.settimeout(5);s.rd()
    def rd(s):
        b=b''
        while not b.endswith(b'(qemu) '):b+=s.s.recv(65536)
        return b.decode(errors='replace')
    def c(s,x):s.s.sendall((x+'\n').encode());return s.rd()
    def key(s,k):s.c('sendkey '+k+' 40');time.sleep(.09)
    def type(s,t):
        for ch in t:
            k=K.get(ch) or ('shift-'+ch.lower() if ch.isupper() else ch);s.key(k)
    def line(s,t,w=1):s.type(t);s.key('ret');time.sleep(w)
    def shot(s,f):
        s.c('screendump /tmp/x.ppm');time.sleep(.3)
        from PIL import Image;Image.open('/tmp/x.ppm').save(f)
P=[160,160]
def go(m,x,y,b=1):
    while P[0]!=x or P[1]!=y:
        dx=max(-30,min(30,x-P[0]));dy=max(-30,min(30,y-P[1]));m.c('mouse_move %d %d'%(dx,dy));P[0]+=dx;P[1]+=dy;time.sleep(.03)
    time.sleep(.2)
    if b:m.c('mouse_button %d'%b);time.sleep(.1);m.c('mouse_button 0');time.sleep(.5)
