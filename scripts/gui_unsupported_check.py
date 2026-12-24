import os,sys,time,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'scripts'))
from test import VM
from build import build
conf=root/'boot/limine.conf';old=conf.read_text()
try:
 conf.write_text(old.replace('1024x768','2560x1440'));stage=build(publish=False)
finally:conf.write_text(old)
v=VM(stage,'gui-unsupported-mode',root/'release/disk-template.img')
try:
 v.wait('DESKTOP: supported modes are');v.cmd('pwd','C:\\');v.cmd('desktop','DESKTOP: supported modes are');print('PASS unsupported GUI mode returns to usable console',flush=True)
finally:v.close()
(root/'docs/gui-unsupported-mode.json').write_text(json.dumps({'status':'PASS','resolution':'2560x1440','behavior':'diagnostic and usable console; DESKTOP safely refuses unsupported dimensions'},indent=2))
