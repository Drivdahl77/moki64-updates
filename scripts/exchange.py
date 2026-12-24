#!/usr/bin/env python3
"""Create an exchange disk only when absent. Never reformat existing data."""
from pathlib import Path
import subprocess,shutil,os
from datadisk import home
path=home()/'exchange.img'
def ensure_exchange():
 path.parent.mkdir(parents=True,exist_ok=True)
 if path.is_symlink():raise RuntimeError('Exchange image must not be a link.')
 if path.exists():
  if not path.is_file():raise RuntimeError('Exchange image must be a regular file.')
  return path
 template=Path(__file__).resolve().parents[1]/'release/exchange-template.img'
 if not template.is_file():raise RuntimeError('Missing packaged FAT32 test image. Extract the complete ZIP.')
 temp=path.with_suffix('.new');created=False
 try:
  with temp.open('xb') as f:
   created=True
   with template.open('rb') as src:shutil.copyfileobj(src,f)
  # Exclusive publication prevents an accidental overwrite from concurrent runs.
  os.link(temp,path)
 finally:
  if created:temp.unlink(missing_ok=True)
 return path
if __name__=='__main__':print(ensure_exchange())
