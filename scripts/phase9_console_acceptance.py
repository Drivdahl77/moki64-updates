"""Pixel, scrollback, rapid input, idle re-entry, and TYPE cancellation checks."""
import time,shutil,os
from PIL import Image
from test import VM,ROOT
image=ROOT/'build/phase9-console.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
class RapidVM(VM):
 def key(self,code):
  self.qmp('human-monitor-command',{'command-line':f'sendkey {code} 1'});time.sleep(.006)
v=RapidVM(ROOT/'build/current','phase9-console',image)
try:
 v.wait('MOKIE64: READY')
 payload='Rapid typing 12345 abcdefghijklmnopqrstuvwxyz '*8
 v.cmd('write C:\\TEMP\\rapid.txt "'+payload+'"','OK.')
 v.cmd('type C:\\TEMP\\rapid.txt',payload)
 # Esc is checked at each read block in a long wildcard TYPE.
 v.cmd('truncate C:\\TEMP\\rapid.txt 1000000','OK.')
 start=len(v.data());v.type('type C:\\TEMP\\rapid.*\n');v.key('esc');v.wait('TYPE CANCELLED.',start);v.wait('> ',start)
 v.cmd('cls','CONSOLE: cleared');v.shot('phase9-console-before')
 print('PASS rapid typing and TYPE Escape; starting 120-second idle/re-entry check',flush=True)
 time.sleep(120)
 v.cmd('ver','PHASE 9 CANDIDATE');v.shot('phase9-console-after')
 v.cmd('help','HELP PATTERNS');v.cmd('help','HELP PATTERNS');v.shot('phase9-console-live')
 v.key('pgup');v.shot('phase9-console-past');v.key('pgdn');v.shot('phase9-console-return')
 def im(n):return Image.open(ROOT/f'docs/evidence/phase9-console-{n}.ppm')
 assert im('live').crop((0,0,1024,72)).tobytes()==im('past').crop((0,0,1024,72)).tobytes()
 assert im('live').tobytes()==im('return').tobytes()
 assert im('before').crop((0,88,1024,768)).getbbox() is None
 for name in ['live','past','before','after']:im(name).save(ROOT/f'docs/evidence/phase9-console-{name}.png')
 v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
 (ROOT/'docs/PHASE9-CONSOLE-TESTS.txt').write_text('PASS: rapid QMP typing (6 ms between keys), complete saved text; Escape cancels million-byte TYPE; 120-second idle and immediate next-command response; pixel-identical fixed header; PgUp/PgDn returns to identical live pixels; CLS leaves only prompt row; normal shutdown.\nNo keyboard stalls reproduced in these runs. Real Lenovo timing remains unmeasured.\n')
 print('PASS console pixel, rapid input, TYPE Escape and 120-second idle/re-entry checks',flush=True)
finally:v.close()
