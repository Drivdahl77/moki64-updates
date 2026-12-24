#!/usr/bin/env python3
"""Make an empty FAT32 disk image for drive B: (0.29.2), without mkfs.fat.

The cluster size is picked so MOKI 64's FAT32 code takes the disk: between 65,525 and 262,142
clusters (a 4 GB disk gets 32 KB clusters). The file is sparse: it only takes the room its files
use on the computer. Usage: fat32_format.py IMAGE [SIZE_MB]
"""
from pathlib import Path
import struct,sys,os,time

def plan(size_bytes):
 sectors=size_bytes//512
 for spc in (1,2,4,8,16,32,64,128):
  reserved,fats=32,2
  fatsz=-(-(sectors-reserved)//((256*spc+fats)//2))
  clusters=(sectors-reserved-fats*fatsz)//spc
  if clusters>262142:continue
  if clusters<65525:raise ValueError(f'{size_bytes//(1024*1024)} MB is too small for FAT32 on MOKI 64.')
  return sectors,spc,reserved,fats,fatsz,clusters
 raise ValueError('Too big for MOKI 64 (16 GB at most).')

def make(path,size_mb=4096,label=b'MOKI64 B   '):
 path=Path(path)
 sectors,spc,reserved,fats,fatsz,clusters=plan(size_mb*1024*1024)
 boot=bytearray(512)
 boot[0:3]=b'\xebX\x90';boot[3:11]=b'MOKI64  '
 struct.pack_into('<HBHBHHBHHHII',boot,11,512,spc,reserved,fats,0,0,0xF8,0,63,255,0,sectors)
 struct.pack_into('<IHHIHH',boot,36,fatsz,0,0,2,1,6)
 boot[64]=0x80;boot[66]=0x29;struct.pack_into('<I',boot,67,int(time.time())&0xffffffff)
 boot[71:82]=label;boot[82:90]=b'FAT32   ';boot[510:512]=b'\x55\xaa'
 info=bytearray(512)
 struct.pack_into('<I',info,0,0x41615252);struct.pack_into('<III',info,484,0x61417272,clusters-1,3);struct.pack_into('<I',info,508,0xAA550000)
 fat0=struct.pack('<III',0x0FFFFFF8,0x0FFFFFFF,0x0FFFFFFF)          # cluster 2 is the root folder, one cluster long
 temp=path.with_name(path.name+'.formatting')
 with open(temp,'wb') as f:
  f.truncate(sectors*512)                                          # sparse: zeros cost nothing
  for at,data in ((0,boot),(1,info),(6,boot),(7,info)):f.seek(at*512);f.write(data)
  for n in range(fats):f.seek((reserved+n*fatsz)*512);f.write(fat0)
  f.flush();os.fsync(f.fileno())
 temp.replace(path)
 return clusters,spc

if __name__=='__main__':
 c,s=make(sys.argv[1],int(sys.argv[2]) if len(sys.argv)>2 else 4096)
 print(f'{sys.argv[1]}: {c} clusters of {s*512//1024} KB')
