#!/usr/bin/env python3
"""Reproduce the default data image without touching personal data."""
from pathlib import Path
import hashlib,os,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
with tempfile.TemporaryDirectory(prefix='mokie-template-') as folder:
 tool=Path(folder)/'storage-tool';image=Path(folder)/'disk-template.img'
 subprocess.run(['g++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-Iinclude','tools/storage_tool.cpp','-o',str(tool)],check=True)
 subprocess.run([str(tool),'create',str(image)],check=True)
 digest=hashlib.file_digest(image.open('rb'),'sha256').hexdigest()
 existing=ROOT/'release/disk-template.img'
 if existing.exists():
  if hashlib.file_digest(existing.open('rb'),'sha256').hexdigest()!=digest:raise SystemExit('Existing template differs. Left unchanged.')
 else:
  import shutil
  shutil.copyfile(image,existing)
 (ROOT/'release/disk-template.sha256').write_text(digest+'  release/disk-template.img\n')
 print('Default image reproduced and verified. Personal data was not accessed.')
