#!/usr/bin/env python3
"""Build the release fixture; only writes the named disposable/release image."""
from pathlib import Path
import subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
def make(path):
 path=Path(path);path.parent.mkdir(parents=True,exist_ok=True)
 with path.open('wb') as f:f.truncate(128*1024*1024)
 subprocess.run(['mkfs.fat','-F','32','-n','MOKIE-TEST',str(path)],check=True)
 for source,name in [('TEST.TXT','TEST.TXT'),('Long filename test.txt','Long filename test.txt')]:
  subprocess.run(['mcopy','-i',str(path),str(ROOT/'tests/fixtures'/source),'::'+name],check=True)
if __name__=='__main__':make(sys.argv[1] if len(sys.argv)>1 else ROOT/'release/exchange-template.img')
