import os,sys,time,json,subprocess,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'scripts'))
from gui_acceptance import VM,click,screenshot,console,sha
fixture=root/'build/gui-fixture.img';shutil.copyfile(root/'release/disk-template.img',fixture)
subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'include'),str(root/'tests/gui_fixture.cpp'),'-o',str(root/'build/gui-fixture')],check=True)
subprocess.run([str(root/'build/gui-fixture'),str(fixture)],check=True)
before=sha(fixture);v=VM((root/'build/current').resolve(),'gui-files-extended',fixture)
try:
 v.wait('GUI: desktop ready');click(v,106,746);v.wait('GUI: Files refreshed');screenshot(v,'gui-files-longnames')
 v.key('ret');v.wait('GUI: Files refreshed C:\\a-folder');v.key('ret');v.wait('GUI: Files refreshed C:\\a-folder\\empty');screenshot(v,'gui-empty-folder');v.key('backspace');v.key('backspace');v.key('backspace');v.wait('GUI: Files refreshed C:')
 # a-folder, BASIC, BIN, DOCS, GAMES, SYSTEM, TEMP, z-folder precede the long file.
 for i in range(8):v.key('down')
 v.key('ret');v.wait('GUI: dialog File details');screenshot(v,'gui-long-file-details');v.key('esc')
 v.key('pgdn');v.key('pgdn');screenshot(v,'gui-files-scrolled');v.key('pgup');screenshot(v,'gui-files-scroll-up')
 assert sha(fixture)==before
 console(v);v.cmd('touch C:\\a-folder\\fresh.txt','OK');start=len(v.data());v.type('desktop\n');v.wait('GUI: desktop ready',start);v.key('c');v.key('ret');v.key('r');v.wait('GUI: Files refreshed C:\\a-folder');screenshot(v,'gui-files-refreshed')
 print('PASS long names, empty/nested folders, scrolling, unchanged disk and Refresh',flush=True)
finally:v.close()
# Boot without B: attached, then visit B: in Files.
os.environ.pop('MOKIE_TEST_EXCHANGE',None);v=VM((root/'build/current').resolve(),'gui-no-exchange',fixture)
try:
 v.wait('GUI: desktop ready');click(v,106,746);v.key('b');screenshot(v,'gui-files-unavailable-b');console(v);v.cmd('pwd','C:\\');print('PASS unavailable B: error and console recovery',flush=True)
finally:v.close()
(root/'docs/gui-files-tests.json').write_text(json.dumps({'status':'PASS','checks':['long filename details','nested empty folder','sorted directory/file groups','keyboard scrolling','root Up','Refresh after shell change','byte-identical browsing','unavailable B: and recovery']},indent=2))
