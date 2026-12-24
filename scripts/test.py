#!/usr/bin/env python3
"""Repeatable QMP keyboard/UEFI/exception acceptance tests. No host disk attached."""
import json,os,select,subprocess,sys,time,re
from pathlib import Path
from build import build,ROOT
from vm import command
os.chdir(ROOT)
evidence=ROOT/'docs/evidence';evidence.mkdir(parents=True,exist_ok=True)
class VM:
 def __init__(self,stage,label,disk=None,fail_writes=False,rtc=None):
  self.label=label;self.log=evidence/f'{label}.serial.log';self.log.unlink(missing_ok=True)
  self.err=(evidence/f'{label}.qemu.log').open('w')
  exchange=os.environ.get('MOKIE_TEST_EXCHANGE')
  extra=['-drive',f'if=none,id=test-exchange,format=raw,snapshot=on,file={exchange}','-device','ide-hd,drive=test-exchange,bus=mokie-ide.0,unit=1'] if exchange and disk else []
  self.p=subprocess.Popen(command(stage/'joe64.iso',disk,fail_writes)+extra+(['-rtc',f'base={rtc},clock=vm'] if rtc else [])+['-display','none','-serial',f'file:{self.log}','-qmp','stdio'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=self.err,bufsize=0)
  self.read();self.qmp('qmp_capabilities')
 def read(self):
  line=bytearray();end=time.monotonic()+15
  while time.monotonic()<end:
   if not select.select([self.p.stdout],[],[],max(0,end-time.monotonic()))[0]:break
   byte=os.read(self.p.stdout.fileno(),1)
   if not byte:raise RuntimeError(f'{self.label}: QMP closed')
   line+=byte
   if byte==b'\n':return json.loads(line)
  raise RuntimeError('QMP timeout')
 def qmp(self,name,args=None):
  req={'execute':name}
  if args:req['arguments']=args
  self.p.stdin.write((json.dumps(req)+'\n').encode());self.p.stdin.flush()
  while True:
   a=self.read()
   if 'error' in a:raise RuntimeError(str(a))
   if 'return' in a:return a['return']
 def data(self):return self.log.read_text(errors='replace') if self.log.exists() else ''
 def wait(self,marker,start=0):
  end=time.monotonic()+45
  while time.monotonic()<end:
   data=self.data()
   if marker in data[start:]:return data
   if self.p.poll() is not None:raise RuntimeError(f'{self.label}: early exit')
   time.sleep(.05)
  raise RuntimeError(f'{self.label}: missing {marker!r}; see {self.log}')
 def key(self,code):
  self.qmp('human-monitor-command',{'command-line':f'sendkey {code} 10'})
  time.sleep(.04)
 def type(self,text):
  punctuation={' ':'spc','\n':'ret','\b':'backspace','-':'minus','=':'equal','/':'slash','.':'dot',',':'comma',';':'semicolon',"'":'apostrophe','[':'bracket_left',']':'bracket_right','\\':'backslash','`':'grave_accent'}
  shifted=dict(zip('!@#$%^&*()_+{}|:"<>?~',['1','2','3','4','5','6','7','8','9','0','minus','equal','bracket_left','bracket_right','backslash','semicolon','apostrophe','comma','dot','slash','grave_accent']))
  for c in text:
   code=punctuation.get(c,c.lower())
   if c.isupper():code='shift-'+code
   if c in shifted:code='shift-'+shifted[c]
   self.key(code)
 def cmd(self,text,expected):
  start=len(self.data());self.type(text+'\n');self.wait(expected,start);self.wait('> ',start)
 def shot(self,name):self.qmp('screendump',{'filename':str(evidence/f'{name}.ppm')})
 def close(self):
  if self.p.poll() is None:
   self.qmp('quit');self.p.wait(timeout=10)
   if self.p.returncode:raise RuntimeError(f'{self.label}: bad exit {self.p.returncode}')
  self.p.stdin.close();self.p.stdout.close();self.err.close()
def exercise(stage,label):
 v=VM(stage,label)
 try:
  v.wait('MOKIE64: READY');assert 'self-tests PASS' in v.data()
  v.shot('boot')
  v.cmd('help','B: FAT32 EXCHANGE, READ AND WRITE')
  v.cmd('vEr','MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV')
  v.cmd('mem','SELF-TESTS PASSED.')
  first=re.search(r'FREE: (\d+) PAGES',v.data()).group(1)
  v.cmd('nonsense','UNKNOWN COMMAND.')
  v.cmd('vex\br','MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV')
  v.cmd(' '*76+'x\bver','MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV')
  start=len(v.data())
  for code in ('shift_r-v','shift_r-e','shift_r-r','ret'):v.key(code)
  v.wait('MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV',start);v.wait('> ',start)
  for code in ('up','down','left','right','esc','tab'):v.key(code)
  v.cmd('ver','MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV')
  v.cmd('x'*1100,'COMMAND TOO LONG.');v.shot('overflow')
  v.cmd('!@#$%^&*()_+{}|:"<>?~','UNKNOWN COMMAND.')
  for _ in range(10):v.cmd('help','B: FAT32 EXCHANGE, READ AND WRITE')
  v.shot('scroll')
  v.cmd('cls','CONSOLE: cleared')
  v.cmd('  VeR  ','MOKIE64 - VERSION 0.8.2 - PHASE 8 DEV')
  v.cmd('mem','SELF-TESTS PASSED.')
  assert re.findall(r'FREE: (\d+) PAGES',v.data())[-1]==first
  assert 'PANIC' not in v.data()
  v.shot('shell')
 finally:v.close()
 print(f'PASS {label}: keyboard, commands, editing, overflow, Shift, scrolling, clear, memory counts, safe close',flush=True)
def fault(stage,label,marker):
 v=VM(stage,label)
 try:
  data=v.wait(marker);time.sleep(.3)
  assert v.data()==data and v.p.poll() is None
  if label!='missing-framebuffer':v.shot(label)
 finally:v.close()
 print(f'PASS {label}',flush=True)
if __name__=='__main__':
 try:
  command(ROOT/'release/joe64.iso')
  for name in ('validation','pages','storage','recovery','reliability','history'):
   executable=evidence/f'{name}-test'
   subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude',f'tests/{name}.cpp','-o',str(executable)],check=True)
   subprocess.run([str(executable)],check=True);executable.unlink();print(f'PASS host {name}',flush=True)
  exercise(build(),'normal');exercise(build(),'clean-rebuild')
  for mode,label,marker in [(1,'divide-error','vector=0x0000000000000000'),(2,'page-fault','vector=0x000000000000000E'),(3,'missing-framebuffer','PANIC E010_NO_FRAMEBUFFER')]:fault(build(mode,False),label,marker)
  subprocess.run([sys.executable,'scripts/fat32_acceptance.py'],check=True)
  subprocess.run([sys.executable,'scripts/phase6_acceptance.py'],check=True)
  subprocess.run([sys.executable,'scripts/phase7_acceptance.py'],check=True)
  subprocess.run([sys.executable,'tests/display.py'],check=True)
  subprocess.run([sys.executable,'scripts/correction_acceptance.py'],check=True)
  subprocess.run([sys.executable,'tests/data_safety.py'],check=True)
  subprocess.run([sys.executable,'scripts/launcher7_acceptance.py'],check=True)
  print('PASS Phase 7 host, boot/fault, shell, FAT32 and interchange suites')
 except (RuntimeError,subprocess.CalledProcessError,OSError,AssertionError) as e:
  print(f'FAIL {e}',file=sys.stderr);sys.exit(1)
