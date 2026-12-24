#!/usr/bin/env python3
"""Non-destructive host observations while the normal safe launcher runs."""
import datetime,os,platform,subprocess,sys,threading,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
folder=ROOT/'diagnostics'/datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
folder.mkdir(parents=True,exist_ok=True)
def capture(args):
 try:
  p=subprocess.run(args,capture_output=True,text=True,timeout=5)
  return p.stdout+p.stderr
 except (OSError,subprocess.TimeoutExpired) as e:return str(e)
if '--kvm' in sys.argv:os.environ['MOKIE64_ACCEL']='kvm'
meta={'platform':platform.platform(),'session':os.environ.get('XDG_SESSION_TYPE','unknown'),'desktop':os.environ.get('XDG_CURRENT_DESKTOP','unknown'),'accel':os.environ.get('MOKIE64_ACCEL','tcg')}
for name,args in {'os':['cat','/etc/os-release'],'cpu':['lscpu'],'memory':['free','-h'],'graphics':['lspci','-nnk'],'qemu':['qemu-system-x86_64','--version'],'kernel_log':['dmesg','--level=err,warn'],'display':['xrandr','--current']}.items():meta[name]=capture(args)
from vm import command
try:meta['base_vm_arguments']=command(ROOT/'build/current/joe64.iso')
except RuntimeError as e:meta['launch_error']=str(e)
(folder/'host.json').write_text(json.dumps(meta,indent=2))
stop=threading.Event()
def sample():
 with (folder/'samples.txt').open('w') as f:
  while not stop.is_set():
   f.write('\n'+datetime.datetime.now().isoformat()+'\n')
   for args in (['cat','/proc/loadavg','/proc/pressure/cpu','/proc/pressure/memory','/proc/pressure/io'],['ps','-C','qemu-system-x86_64','-o','pid,pcpu,pmem,rss,stat,etimes,args'],['free','-m']):f.write(capture(args))
   f.flush();stop.wait(1)
t=threading.Thread(target=sample,daemon=True);t.start()
print('Diagnostics: '+str(folder),flush=True)
try:code=subprocess.call([sys.executable,str(ROOT/'scripts/run.py')])
finally:stop.set();t.join(timeout=6)
print('Saved host observations in '+str(folder),flush=True)
sys.exit(code)
