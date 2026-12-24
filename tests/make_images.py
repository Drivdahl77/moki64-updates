import subprocess,math
from PIL import Image
def pat(w,h):
    im=Image.new('RGBA',(w,h));px=im.load()
    for y in range(h):
        for x in range(w):
            px[x,y]=((x*255//max(1,w-1)),(y*255//max(1,h-1)),((x*y)%256),255 if (x//5+y//5)%3 else 90)
    return im
def smooth(w,h):
    im=Image.new('RGB',(w,h));px=im.load()
    for y in range(h):
        for x in range(w):
            px[x,y]=(int(127+120*math.sin(x/9.0)),int(127+120*math.cos(y/7.0)),(x*3+y*2)%256)
    return im
def ref(name,im):
    im=im.convert('RGBA');open(name+'.rgba','wb').write(im.size[0].to_bytes(4,'little')+im.size[1].to_bytes(4,'little')+im.tobytes())
for (w,h) in [(1,1),(7,5),(37,23),(64,64),(100,3),(3,100),(130,97)]:
    base=pat(w,h)
    for nm,im in (('rgba',base),('rgb',base.convert('RGB')),('la',base.convert('LA')),('l',base.convert('L')),('p',base.convert('RGB').convert('P',palette=Image.ADAPTIVE,colors=40)),('bw',base.convert('L').convert('1'))):
        n=f'png_{nm}_{w}x{h}';im.save(n+'.png');ref(n,Image.open(n+'.png'))
    base.convert('RGB').save('t.png')
    for opt,tag in (('-interlace PNG','i'),('-depth 16','d16'),('-depth 16 -interlace PNG','d16i'),('-colors 4 -depth 2','c2'),('-colors 12 -depth 4 -interlace PNG','c4i'),('-colors 2 -depth 1','c1')):
        n=f'png_{tag}_{w}x{h}'
        subprocess.run(f'convert t.png {opt} PNG:{n}.png',shell=True,check=True);ref(n,Image.open(n+'.png'))
    base.save('t.png')
    subprocess.run(f'convert t.png -interlace PNG png32:png_rgbai_{w}x{h}.png',shell=True,check=True);ref(f'png_rgbai_{w}x{h}',Image.open(f'png_rgbai_{w}x{h}.png'))
for (w,h) in [(1,1),(8,8),(17,13),(64,48),(130,97),(200,150)]:
    im=smooth(w,h);im.save('t2.png')
    for sub in (0,1,2):
        for prog in (False,True):
            for rst in (0,3):
                n=f'jpg_{w}x{h}_s{sub}_{"p" if prog else "b"}_r{rst}'
                if rst:
                    subprocess.run(f'convert t2.png -quality 85 -sampling-factor {["1x1","2x1","2x2"][sub]} -define jpeg:restart-interval={rst} {"-interlace JPEG" if prog else ""} {n}.jpg',shell=True,check=True)
                else:
                    im.save(n+'.jpg',quality=85,subsampling=sub,progressive=prog,optimize=prog)
                ref(n,Image.open(n+'.jpg'))
    im.convert('L').save(f'jpg_{w}x{h}_gray.jpg',quality=90);ref(f'jpg_{w}x{h}_gray',Image.open(f'jpg_{w}x{h}_gray.jpg'))
