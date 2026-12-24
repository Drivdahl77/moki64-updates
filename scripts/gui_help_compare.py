import os,sys,time,json,subprocess
from pathlib import Path
from PIL import Image,ImageChops
candidate=Path(__file__).resolve().parents[1]
if len(sys.argv)!=2:raise SystemExit('Usage: gui_help_compare.py BASELINE_FOLDER')
base=Path(sys.argv[1]).expanduser().resolve()
sys.path.insert(0,str(base/'scripts'))
from build import build
from test import VM
conf=base/'boot/limine.conf';old=conf.read_text()
try:
 conf.write_text(old.replace('1280x800','1024x768'));stage=build(publish=False)
finally:conf.write_text(old)
# Original and candidate run at identical geometry. Candidate uses recovery menu entry.
vms=[];reports=[];out=candidate/'docs/gui-help';out.mkdir(exist_ok=True)
try:
 for root,st,label in [(base,stage,'original'),(candidate,candidate/'build/current','candidate')]:
  v=VM(st,'gui-help-'+label,base/'release/disk-template.img');vms.append(v);v.wait('MOKIE64: READY')
  if label=='candidate':v.wait('GUI: desktop ready');v.key('ctrl-alt-t');v.wait('GUI: console restored')
  reports.append({})
  topics=['','TYPE','COPY','MOVE','REN','DELETE','UNDELETE','TOUCH','WRITE','APPEND','TRUNCATE','DIR','CD','PWD','MKDIR','RMDIR','HELP','VER','ABOUT','CLS','MEM','DRIVE','SHUTDOWN','FREE','CHECKDISK','RETENTION','FORMAT','PERF','PATTERNS','HISTORY']
  for topic in topics:
   v.cmd('cls','CONSOLE: cleared');start=len(v.data());v.type('help'+(' '+topic if topic else '')+'\n');v.wait('> ',start)
   data=v.data()[start:];reports[-1][topic]=data
   v.shot('gui-help-'+label+'-'+(topic or 'overview'))
   src=base/'docs/evidence'/('gui-help-'+label+'-'+(topic or 'overview')+'.ppm');Image.open(src).save(out/(label+'-'+(topic or 'overview')+'.png'));src.unlink()
  v.close();vms.remove(v)
 for topic in reports[0]:
  assert reports[0][topic]==reports[1][topic],topic+' text differs'
  a=Image.open(out/('original-'+(topic or 'overview')+'.png'));b=Image.open(out/('candidate-'+(topic or 'overview')+'.png'));assert ImageChops.difference(a,b).getbbox() is None,topic+' pixels differ'
 print('PASS: 30 HELP topics match text and pixels at 1024x768',flush=True)
 (out/'result.json').write_text(json.dumps({'status':'PASS','topics':list(reports[0]),'geometry':'1024x768, 10x20 font','pixel_comparison':'identical'},indent=2))
finally:
 for v in vms:v.close()
