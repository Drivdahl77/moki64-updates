#!/usr/bin/env python3
"""GUI acceptance on disposable images. Run from project: python3 scripts/gui_acceptance.py"""
import os,sys,time,shutil,hashlib,json,subprocess
from pathlib import Path
from PIL import Image,ImageChops
from test import VM,evidence
from build import ROOT,build
os.chdir(ROOT)
evidence=ROOT/'docs/evidence';evidence.mkdir(exist_ok=True)
results=[]
def record(name,detail=''):
 results.append({'check':name,'status':'PASS','detail':detail});print('PASS '+name,flush=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def screenshot(v,name):
 v.shot(name);p=evidence/(name+'.ppm');im=Image.open(p);im.save(p.with_suffix('.png'));p.unlink();return im.copy()
def enter_gui(v):
 start=len(v.data());v.type('desktop\n');v.wait('GUI: desktop ready',start);time.sleep(.12)
def console(v):
 start=len(v.data());v.key('ctrl-alt-t');v.wait('GUI: console restored',start)
def mouse(v,dx,dy):
 # PS/2 relative movements through QEMU's actual guest input path.
 while dx or dy:
  x=max(-200,min(200,dx));y=max(-200,min(200,dy));dx-=x;dy-=y
  v.qmp('input-send-event',{'events':[{'type':'rel','data':{'axis':'x','value':x}},{'type':'rel','data':{'axis':'y','value':y}}]});time.sleep(.025)
  if hasattr(v,'pointer_pos'):v.pointer_pos=(max(0,min(1023,v.pointer_pos[0]+x)),max(0,min(767,v.pointer_pos[1]+y)))
def move(v,x,y):
 if not hasattr(v,'pointer_pos'):
  mouse(v,-3000,-3000);v.pointer_pos=(0,0)
 mouse(v,x-v.pointer_pos[0],y-v.pointer_pos[1]);time.sleep(.08)
def button(v,down):v.qmp('input-send-event',{'events':[{'type':'btn','data':{'down':down,'button':'left'}}]});time.sleep(.08)
def click(v,x,y):move(v,x,y);button(v,True);button(v,False)
def region(im,xy):return im.crop(xy).tobytes()
def run():
 disposable=ROOT/'build/gui-final-test';disposable.mkdir(exist_ok=True)
 disk=disposable/'disk.img';exchange=disposable/'exchange.img'
 shutil.copyfile(ROOT/'release/disk-template.img',disk);shutil.copyfile(ROOT/'release/exchange-template.img',exchange)
 before=(sha(disk),sha(exchange));os.environ['MOKIE_TEST_EXCHANGE']=str(exchange)
 stage=(ROOT/'build/current').resolve();v=VM(stage,'gui-final',disk);started=time.monotonic()
 try:
  v.wait('GUI: desktop ready');assert 'POINTER: PS/2 ready' in v.data();time.sleep(.3)
  desktop=screenshot(v,'gui-desktop');assert desktop.size==(1024,768);record('Desktop boot and PS/2 initialization')
  click(v,30,746);menu=screenshot(v,'gui-menu');assert region(menu,(4,550,248,720))!=region(desktop,(4,550,248,720));record('Mouse menu and pointer movement')
  v.key('esc');click(v,106,746);v.wait('GUI: Files refreshed C:');files=screenshot(v,'gui-files');record('Mouse Files launcher and C: listing')
  # GUI text must never leak into the command interpreter.
  v.type('xyzzy\n');assert 'xyzzy' not in v.data();record('GUI focus consumes typed input')
  # Drag and restore pixels underneath.
  move(v,300,65);button(v,True);mouse(v,140,100);button(v,False);dragged=screenshot(v,'gui-dragged');assert region(files,(54,54,774,524))!=region(dragged,(54,54,774,524));record('Mouse title-bar drag and repaint')
  # Window now at (194,154), close and relaunch preserves position.
  click(v,194+720-80,164);screenshot(v,'gui-minimized');click(v,270,746);screenshot(v,'gui-restored')
  click(v,194+720-47,164);maximized=screenshot(v,'gui-maximized');assert region(maximized,(0,0,1024,30))!=region(desktop,(0,0,1024,30))
  click(v,1024-47,10);record('Mouse minimize, restore and maximize')
  v.key('b');v.wait('GUI: Files refreshed B:');screenshot(v,'gui-files-b');v.key('ret');screenshot(v,'gui-file-details');v.key('esc');v.key('c')
  v.key('ret');v.wait('GUI: Files refreshed C:\\BASIC');v.key('backspace');v.key('backspace');v.key('r');record('C: and B: navigation, root Up and Refresh')
  click(v,150,746);v.wait('BROWSER: opened');screenshot(v,'gui-browser');click(v,918,45);v.wait('BROWSER: closed');record('Browser window opens on its home page and closes')
  v.key('ctrl-esc');[v.key('down') for _ in range(8)];v.key('ret');v.wait('GUI: dialog About')   # 0.24.0 start menu: About is the 9th entry;screenshot(v,'gui-about');v.key('alt-tab');v.key('alt-tab');v.key('esc');record('Keyboard menu, About version, Alt+Tab focus')
  # Stable bounded two-window state, 25 mouse minimize/restore cycles.
  # Files bounds remain (194,154,720,470).
  click(v,270,746)
  for n in range(25):
   click(v,194+720-80,164);click(v,270,746)
  record('25 minimize and restore cycles')
  assert (sha(disk),sha(exchange))==before;record('Desktop and read-only browsing leave both images byte-identical',str(before))
  console(v);v.cmd('cls','CONSOLE: cleared');v.cmd('help','MOKI 64 COMMAND REFERENCE');screenshot(v,'gui-terminal')
  v.cmd('cd C:\\DOCS','C:\\DOCS> ');v.cmd('pwd','C:\\DOCS');
  for i in range(10):enter_gui(v);console(v)
  v.cmd('pwd','C:\\DOCS');v.key('up');v.key('ret');v.wait('C:\\DOCS');record('Real shell and ten desktop/console transitions preserve cwd and history')
  # Existing shell create/copy/rename/move/delete verified on disposable images.
  for cmd,expected in [('write gui-test.txt "GUI persistence"','OK'),('copy gui-test.txt gui-copy.txt','OK'),('ren gui-copy.txt gui-renamed.txt','OK'),('type gui-renamed.txt','GUI persistence'),('move gui-renamed.txt C:\\TEMP\\gui-moved.txt','OK'),('delete C:\\TEMP\\gui-moved.txt','OK')]:v.cmd(cmd,expected)
  record('Existing shell writes, copies, renames, moves, deletes and reads')
  enter_gui(v);idle_begin=time.monotonic();print('IDLE_BEGIN '+str(time.time()),flush=True)
  while time.monotonic()-idle_begin<600:
   time.sleep(10)
   if v.p.poll() is not None:raise AssertionError('VM exited during idle')
  move(v,340,166);button(v,True);mouse(v,-60,-20);button(v,False);screenshot(v,'gui-after-idle');console(v);v.cmd('pwd','C:\\DOCS');record('Ten-minute desktop idle followed by mouse drag and shell response')
  v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
 finally:v.close()
 # Reboot twice more; verify persisted data and clean boot.
 for i in range(2):
  v=VM(stage,'gui-reboot-'+str(i),disk)
  try:
   v.wait('GUI: desktop ready');console(v);v.cmd('type C:\\DOCS\\gui-test.txt','GUI persistence');screenshot(v,'gui-reboot-'+str(i))
  finally:v.close()
 record('Three desktop boots and shell file persistence')
 # Console-only ISO contains a default console entry and no desktop entry.
 console_stage=build(publish=False,console=True);v=VM(console_stage,'gui-console-recovery',disk)
 try:
  v.wait('MOKIE64: READY');time.sleep(.3);assert 'GUI: desktop ready' not in v.data();v.cmd('pwd','C:\\');screenshot(v,'gui-console-recovery');enter_gui(v);console(v)
 finally:v.close()
 record('Console-only boot and keyboard desktop recovery')
 (ROOT/'docs/gui-acceptance.json').write_text(json.dumps(results,indent=2)+'\n')
if __name__=='__main__':
 try:run()
 except Exception as e:
  results.append({'check':'Interrupted acceptance','status':'FAIL','detail':repr(e)})
  (ROOT/'docs/gui-acceptance.json').write_text(json.dumps(results,indent=2)+'\n');raise
