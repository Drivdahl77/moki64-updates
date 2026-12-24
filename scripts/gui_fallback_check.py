import os,sys,time,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'scripts'))
from test import VM
from build import build
from PIL import Image
conf=root/'boot/limine.conf';old=conf.read_text()
try:
 conf.write_text(old.replace('1024x768','640x480'));stage=build(publish=False)
finally:conf.write_text(old)
v=VM(stage,'gui-fallback',root/'release/disk-template.img')
try:
 v.wait('GUI: desktop ready');v.key('ctrl-esc');v.key('ret');v.wait('GUI: Files refreshed');v.shot('gui-fallback')
 p=root/'docs/evidence/gui-fallback.ppm';im=Image.open(p);assert im.size==(640,480);im.save(p.with_suffix('.png'));p.unlink()
 v.key('ctrl-alt-t');v.wait('GUI: console restored');v.cmd('pwd','C:\\');print('PASS 640x480 fallback, Files and keyboard recovery',flush=True)
finally:v.close()
