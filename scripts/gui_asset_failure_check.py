from pathlib import Path
import os,sys,json,subprocess,hashlib
r=Path(__file__).resolve().parents[1];p=r/'assets/branding/MOKI64-official-logo.png';held=p.with_suffix('.test-offline');current=(r/'build/current').resolve()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(current/'joe64.iso');p.rename(held)
try:
 a=subprocess.run(['bash','build.sh'],cwd=r,text=True,capture_output=True)
 assert a.returncode!=0;assert (r/'build/current').resolve()==current;assert sha(current/'joe64.iso')==before
finally:held.rename(p)
(r/'docs/gui-asset-failure.json').write_text(json.dumps({'status':'PASS','fault':'approved logo temporarily unavailable at build time','behavior':'build refused; current ISO hash and selection unchanged; approved asset restored'},indent=2));print('PASS missing asset preserves current build')
