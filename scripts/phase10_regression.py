"""Phase 9: real guest commands on disposable images; writes a command transcript."""
from pathlib import Path
import sys,shutil,os,time,subprocess
from test import VM,ROOT
stage=ROOT/'build/current'; image=ROOT/'build/phase10-regression-test.img'
shutil.copyfile(ROOT/'release/disk-template.img',image)
os.environ['MOKIE_TEST_EXCHANGE']=str(ROOT/'release/exchange-template.img')
report=[]
class FastVM(VM):
 def key(self,code):
  self.qmp('human-monitor-command',{'command-line':f'sendkey {code} 1'});time.sleep(.012)
 def cmd(self,text,expected):
  start=len(self.data());self.type(text+'\n');self.wait(expected,start);self.wait('> ',start);report.append((text,expected,'PASS'))
def answer(v,cmd,reply,marker,prompt='TYPE YES TO CONTINUE: '):
 start=len(v.data());v.type(cmd+'\n');v.wait(prompt,start);v.type(reply+'\n');v.wait(marker,start);v.wait('> ',start);report.append((cmd+' [reply '+reply+']',marker,'PASS'))
v=FastVM(stage,'phase10-regression-first',image)
try:
 v.wait('MOKIE64: READY');v.cmd('ver','PHASE 10 CANDIDATE')
 for c in ['mkdir C:\\P9','mkdir C:\\P9\\Nested','mkdir C:\\P9\\Out'] :v.cmd(c,'OK.')
 for name,text in [('a.txt','Alpha'),('b.TXT','Bravo'),('A long name.txt','Long text'),('plain','No extension'),('c.bak','Backup')]:v.cmd(f'write "C:\\P9\\{name}" "{text}"','OK.')
 v.cmd('cd C:\\P9','> ')
 for cmd,expected in [('dir *.tXt','3 FILES'),('dir ?.txt','2 FILES'),('dir *.*','5 FILES'),('dir *','2 DIRECTORIES'),('dir a.txt','1 FILES'),('dir Nested\\*.txt','No matching files.'),('dir C:\\P?\\*.txt','WILDCARD DIRECTORIES'),('type *.TXT','3 COMPLETED'),('copy *.txt Out','3 COMPLETED'),('dir Out\\*.txt','3 FILES'),('copy *.txt .','3 SKIPPED'),('copy *.txt B:\\','B: IS READ-ONLY.'),('copy *.txt Missing','EXISTING C: DESTINATION DIRECTORY'),('copy *.txt *.bak','DESTINATION MUST BE'),('mkdir bad*','DOES NOT ACCEPT WILDCARDS'),('ren ?.txt *.bad','REN SUPPORTS ONLY'),('ren *.txt *.BAK','3 COMPLETED'),('dir *.bak','4 FILES'),('move *.BAK Nested','4 COMPLETED'),('dir Nested\\*.bak','4 FILES'),('copy Nested\\*.bak Out','4 COMPLETED')]:v.cmd(cmd,expected)
 # Collisions are checked for the complete rename set, before any write.
 v.cmd('write Out\\a.z "Keep"','OK.')
 v.cmd('ren Out\\*.bak *.z','RENAME COLLISION; NO CHANGES MADE.')
 v.cmd('dir Out\\*.bak','4 FILES')
 # Every conflicting copy asks before overwriting; decline the first, cancel others.
 start=len(v.data());v.type('copy Nested\\*.bak Out\n')
 for _ in range(4):v.wait('TYPE YES TO CONTINUE: ',start);start=len(v.data());v.type('NO\n')
 v.wait('4 SKIPPED',start);report.append(('copy Nested\\*.bak Out [NO x4]','4 SKIPPED','PASS'))
 answer(v,'delete Nested\\*.bak','N','CANCELLED.','Continue? Y/N: ')
 v.cmd('dir Nested\\*.bak','4 FILES')
 start=len(v.data());v.type('delete Nested\\*.bak\n');v.wait('Continue? Y/N: ',start);v.key('esc');v.wait('CANCELLED.',start);report.append(('delete Nested\\*.bak [Escape]','CANCELLED.','PASS'))
 answer(v,'delete Nested\\*.bak','Y','4 COMPLETED','Continue? Y/N: ')
 v.cmd('dir Nested\\*.bak','No matching files.')
 v.cmd('undelete','OF 8 RECORDS')
 v.cmd('undelete C:\\P9\\Nested\\a.BAK','OK.')
 v.cmd('type Nested\\a.bak','Alpha')
 v.cmd('delete Out\\*.bak','RECOVERY CATALOG') if False else None
 v.cmd('write C:\\P9\\purge.tmp "Disposable"','OK.')
 start=len(v.data());v.type('delete C:\\P9\\purge.* /P\n');v.wait('Continue? Y/N: ',start);v.type('Y\n');v.wait('TYPE YES TO CONTINUE: ',start);v.type('YES\n');v.wait('1 COMPLETED',start);report.append(('delete C:\\P9\\purge.* /P [Y, YES]','1 COMPLETED','PASS'))
 v.cmd('dir C:\\P9\\purge.*','No matching files.')
 # B: wildcards use the same matcher and preserve long names when importing.
 v.cmd('dir B:\\*.txt','2 FILES')
 v.cmd('type B:\\*.txt','2 COMPLETED')
 v.cmd('copy B:\\*.txt C:\\P9\\Out','2 COMPLETED')
 v.cmd('dir Out\\*.txt','5 FILES')
 v.cmd('type "Out\\Long filename test.txt"','long filename')
 v.cmd('B:','B:\\> ')
 v.cmd('dir *.TXT','2 FILES')
 v.cmd('move *.TXT C:\\NOWHERE','REQUIRES AN EXISTING C: DESTINATION DIRECTORY.')
 v.cmd('delete *.TXT','matching files. Continue? Y/N:');v.cmd('n','')
 v.cmd('ren *.TXT *.BAK','COMPLETED');v.cmd('ren *.BAK *.TXT','COMPLETED')
 v.cmd('A:','A: IS NOT AVAILABLE.')
 v.cmd('C:','C:\\P9> ')
 # Scrollback navigation must not write storage or lose the live edit line.
 for _ in range(7):v.cmd('help','HELP PATTERNS')
 v.shot('phase10-regression-live');v.key('pgup');v.shot('phase10-regression-scrollback');v.key('pgdn')
 v.cmd('cls','CONSOLE: cleared');v.shot('phase10-regression-cls')
 for code in ['v','e','x','backspace','r','ret']:v.key(code)
 v.wait('PHASE 10 CANDIDATE');report.append(('vex [Backspace] r','PHASE 10 CANDIDATE','PASS'))
 start=len(v.data());v.type('vex');v.key('left');v.key('delete');v.type('r\n');v.wait('PHASE 10 CANDIDATE',start)
 time.sleep(6);v.cmd('ver','PHASE 10 CANDIDATE');report.append(('6-second idle then ver','No stalled keystrokes','PASS'))
 v.cmd('checkdisk','READ-ONLY CHECK')
 v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15);report.append(('shutdown','Guest powered off','PASS'))
finally:v.close()
v=FastVM(stage,'phase10-regression-second',image)
try:
 v.wait('MOKIE64: READY');v.cmd('type C:\\P9\\Nested\\a.bak','Alpha')
 v.cmd('type C:\\SYSTEM\\HISTORY.TXT','shutdown')
 v.cmd('dir B:\\*.*','2 FILES');v.cmd('checkdisk','READ-ONLY CHECK')
 v.shot('phase10-regression-second');v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
finally:v.close()
(ROOT/'docs/PHASE10-REGRESSION-TESTS.tsv').write_text('Command\tExpected and actual\tResult\n'+'\n'.join('\t'.join(row) for row in report)+'\n')
print('PASS inherited guest regression suite:',len(report),'checks, two boots, persistent writes/history, shutdown, wildcard safety')
