"""Boot supported narrower framebuffer modes using unpublished build artifacts."""
import shutil
from PIL import Image
from build import ROOT,build
from test import VM
config=ROOT/'boot/limine.conf';original=config.read_text()
try:
 for mode in ('1024x768x32','640x480x32'):
  config.write_text(original.replace('1280x800x32',mode));stage=build(publish=False)
  image=ROOT/'build'/f'phase10-{mode}.img';shutil.copyfile(ROOT/'release/disk-template.img',image)
  v=VM(stage,'phase10-'+mode,image)
  try:
   v.wait('MOKIE64: READY');v.cmd('cls','CONSOLE: cleared');v.cmd('help','HELP PATTERNS');v.shot('phase10-help-'+mode)
   path=ROOT/f'docs/evidence/phase10-help-{mode}.ppm';im=Image.open(path);assert im.size==tuple(map(int,mode.split('x')[:2]));im.save(path.with_suffix('.png'))
   v.cmd('help undelete','Example:');v.cmd('cls','CONSOLE: cleared');v.cmd('ver','PHASE 10 CANDIDATE')
   v.type('shutdown\n');v.wait('DISK FLUSHED. POWERING OFF.');v.p.wait(timeout=15)
  finally:v.close()
  print('PASS narrower mode',mode,flush=True)
finally:config.write_text(original)
(ROOT/'docs/PHASE10-MODES.txt').write_text('PASS real guest boot/HELP/CLS/prompt/shutdown: 1024x768 (64x24, single-column HELP) and 640x480 (80x30, unscaled bitmap fallback). Default remains 1280x800 (80x25, double-pixel text).\n')
