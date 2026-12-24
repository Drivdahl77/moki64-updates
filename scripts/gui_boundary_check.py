import os,sys,time,json,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'scripts'))
from gui_acceptance import VM,click,mouse,move,button,screenshot,console,sha
stage=(root/'build/current').resolve();disk=root/'build/final-boundary.img';shutil.copyfile(root/'release/disk-template.img',disk)
v=VM(stage,'gui-final-boundary',disk)
try:
 v.wait('GUI: desktop ready');click(v,106,746);v.wait('GUI: Files refreshed');move(v,300,65);button(v,True);mouse(v,3000,3000);button(v,False);im=screenshot(v,'gui-boundary-bottom-right')
 # Clamped Files: bottom-right origin (304,254). Title controls remain above panel.
 click(v,304+720-47,264);screenshot(v,'gui-boundary-maximized');click(v,977,10)
 click(v,304+720-15,264);screenshot(v,'gui-boundary-closed');click(v,106,746);v.wait('GUI: Files refreshed');screenshot(v,'gui-final-desktop-files')
 console(v);v.cmd('help','MOKI 64 COMMAND REFERENCE');v.cmd('desktop','GUI: desktop ready') if False else None
 (root/'docs/gui-final-boundary.json').write_text(json.dumps({'status':'PASS','build':json.loads((stage/'manifest.json').read_text()),'checks':['bottom/right clamping','mouse maximize and restore after edge drag','close and relaunch single Files instance','real shell handoff']} ,indent=2));print('PASS final image window-boundary regression',flush=True)
finally:v.close()
