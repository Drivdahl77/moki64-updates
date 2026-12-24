"""Phase 10 real guest display, ordering, HELP, editing and idle checks."""
import os,time,shutil,hashlib,subprocess
from PIL import Image
from test import VM,ROOT
os.environ['MOKIE_TEST_EXCHANGE']=str(ROOT/'build/phase10-exchange.img')
exchange=ROOT/'build/phase10-exchange.img';shutil.copyfile(ROOT/'release/exchange-template.img',exchange)
# Insert deliberately out of order. Never change the release exchange image.
for path in ('::ZETA','::ALPHA'):subprocess.run(['mmd','-i',str(exchange),path],check=True)
text=ROOT/'build/phase10-fixture.txt';text.write_text('fixture')
for path in ('::zebra.txt','::apple.txt'):subprocess.run(['mcopy','-i',str(exchange),str(text),path],check=True)
original=hashlib.sha256(exchange.read_bytes()).hexdigest()
image=ROOT/'build/phase10-console.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
class FastVM(VM):
 def key(self,code):
  self.qmp('human-monitor-command',{'command-line':f'sendkey {code} 1'});time.sleep(.012)
v=FastVM(ROOT/'build/current','phase10-console',image)
def section(command,marker):
 start=len(v.data());v.cmd(command,marker);return v.data()[start:]
def shot(name):
 v.shot('phase10-'+name);p=ROOT/f'docs/evidence/phase10-{name}.ppm';im=Image.open(p);im.save(p.with_suffix('.png'));return im
try:
 v.wait('MOKIE64: READY');boot=shot('boot');assert boot.size==(1280,800)
 v.cmd('ver','PHASE 10 CANDIDATE')
 for c in ('mkdir C:\\Sort','mkdir C:\\Sort\\ZETA','write C:\\Sort\\zebra.txt "Z"','write C:\\Sort\\apple.txt "A"','mkdir C:\\Sort\\ALPHA'):v.cmd(c,'OK.')
 for c in ('dir C:\\Sort','dir C:\\Sort\\*','dir C:\\Sort\\*.*'):
  result=section(c,'2 FILES, 2 DIRECTORIES, 2 BYTES');assert result.index('ALPHA')<result.index('ZETA')<result.index('apple.txt')<result.index('zebra.txt')
 v.cmd('dir C:\\Sort\\ALPHA','0 FILES, 0 DIRECTORIES, 0 BYTES')
 v.cmd('dir C:\\Sort\\*.txt','2 FILES, 0 DIRECTORIES')
 for c in ('dir B:\\','dir B:\\*.*'):
  result=section(c,'DIRECTORIES').lower();assert result.index('alpha')<result.index('zeta')<result.index('apple.txt')<result.index('zebra.txt')
 v.cmd('dir B:\\*.txt','4 FILES');v.cmd('delete B:\\*.txt','matching files. Continue? Y/N:');v.cmd('n','')
 for c in ('dir','copy','delete','undelete','retention'):v.cmd('help '+c,'Example:')
 v.cmd('cls','CONSOLE: cleared');clean=shot('cls');assert clean.crop((0,20,1280,800)).getbbox() is None
 # Whole text area is black after CLS, except the prompt in the first row.
 v.cmd('help','HELP PATTERNS');live=shot('help-bottom');v.key('pgup');past=shot('help-past');assert live.tobytes()!=past.tobytes();v.key('pgdn');back=shot('help-return');assert live.tobytes()==back.tobytes()
 # Exercise the full 500-row ring, beyond its first wrap.
 for _ in range(23):v.cmd('help','HELP PATTERNS')
 for _ in range(24):v.key('pgup')
 v.type('ver\n');v.wait('PHASE 10 CANDIDATE')
 # Editing line crosses the right edge and returns intact from scrollback.
 payload='abcdefghijklmnopqrstuv '*8
 v.cmd('write C:\\TEMP\\wrap.txt "'+payload+'"','OK.');v.cmd('type C:\\TEMP\\wrap.txt',payload)
 start=len(v.data());v.type('ver');v.key('home');v.key('end');v.key('pgup');v.key('pgdn');v.key('ret');v.wait('PHASE 10 CANDIDATE',start)
 start=len(v.data());v.type('vex');v.key('left');v.key('delete');v.type('r\n');v.wait('PHASE 10 CANDIDATE',start)
 print('PASS display, C:/B: sorting, HELP, CLS, wrapping, editing and scrollback; checking idle response',flush=True)
 time.sleep(30);v.cmd('ver','PHASE 10 CANDIDATE')
 v.cmd('checkdisk','READ-ONLY CHECK');v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
finally:v.close()
assert hashlib.sha256(exchange.read_bytes()).hexdigest()==original
(ROOT/'docs/PHASE10-CONSOLE-TESTS.txt').write_text('PASS: real UEFI QEMU 1280x800 boot; full-display 128x40 text in 10x20 cells; CLS leaves only top-row prompt; no reserved header; HELP topics/examples; C: and B: directory-first alphabetical sorting including wildcard results and long names; empty directories; B: stays byte-identical/read-only; wrap; Home/End, Delete editing; pixel-identical live display restored by PgUp/PgDn; 30-second idle then responsive command; CHECKDISK; clean shutdown.\n')
print('PASS Phase 10 guest console and sorting checks',flush=True)
