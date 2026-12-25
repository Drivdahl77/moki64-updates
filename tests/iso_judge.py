#!/usr/bin/env python3
"""An outside judge for the discs MOKI writes: libarchive reads them.  iso_judge.py DISC.iso FOLDER"""
import ctypes as C,ctypes.util,os,sys
L=C.CDLL('libarchive.so.13');V=C.c_void_p
for n,r,a in[('archive_read_new',V,[]),('archive_read_support_format_iso9660',C.c_int,[V]),('archive_read_support_filter_all',C.c_int,[V]),('archive_read_set_options',C.c_int,[V,C.c_char_p]),('archive_read_open_filename',C.c_int,[V,C.c_char_p,C.c_size_t]),('archive_read_next_header',C.c_int,[V,C.POINTER(V)]),('archive_entry_pathname',C.c_char_p,[V]),('archive_entry_size',C.c_int64,[V]),('archive_entry_filetype',C.c_uint,[V]),('archive_read_data',C.c_ssize_t,[V,V,C.c_size_t]),('archive_error_string',C.c_char_p,[V])]:
 f=getattr(L,n);f.restype=r;f.argtypes=a
def read(iso,opt):
 a=L.archive_read_new();L.archive_read_support_format_iso9660(a);L.archive_read_support_filter_all(a);L.archive_read_set_options(a,opt)
 if L.archive_read_open_filename(a,iso.encode(),10240):sys.exit(L.archive_error_string(a))
 out={};e=V();dirs=0
 while True:
  r=L.archive_read_next_header(a,C.byref(e))
  if r==1:break
  if r<0:sys.exit('judge: %s'%L.archive_error_string(a))
  if L.archive_entry_filetype(e)==0o040000:dirs+=1;continue
  n=L.archive_entry_size(e);b=C.create_string_buffer(n+1);got=0
  while got<n:
   k=L.archive_read_data(a,C.byref(b,got),n-got)
   if k<=0:sys.exit('judge: short file')
   got+=k
  out[L.archive_entry_pathname(e).decode()]=b.raw[:n]
 return out,dirs
want={}
for d,_,fs in os.walk(sys.argv[2]):
 for f in fs:p=os.path.join(d,f);want[os.path.relpath(p,sys.argv[2])]=open(p,'rb').read()
long,dl=read(sys.argv[1],b'joliet');short,ds=read(sys.argv[1],b'!joliet')
cut=lambda p:'/'.join(x if len(x)<=64 else None or x[:64-len(os.path.splitext(x)[1])]+os.path.splitext(x)[1] for x in p.split('/'))
want={cut(k):v for k,v in want.items()}
assert long==want,('long names differ',sorted(set(long)^set(want))[:5])
assert sorted(short.values())==sorted(want.values()) and dl==ds,'short names differ'
assert all(len(x.split('.')[0])<=8 for p in short for x in p.split('/')),'short names too long'
print('PASS judge: %d files, %d folders, long and short names'%(len(long),dl))
