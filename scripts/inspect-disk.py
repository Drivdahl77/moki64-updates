#!/usr/bin/env python3
"""Back up an existing JoeFS image, then inspect raw metadata without mounting/writing."""
import hashlib,json,shutil,struct,sys
from pathlib import Path
from datetime import datetime,timezone
from datadisk import locked
ROOT=Path(__file__).resolve().parents[1]
def inspect(path):
 if not path.is_file():raise RuntimeError('Existing data image not found; nothing created or changed.')
 destination=ROOT/'build'/('inspection-'+datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S'))
 destination.mkdir(parents=True,exist_ok=False)
 backup=destination/'data-original.img';shutil.copyfile(path,backup)
 original=hashlib.file_digest(path.open('rb'),'sha256').hexdigest()
 if hashlib.file_digest(backup.open('rb'),'sha256').hexdigest()!=original:raise RuntimeError('Backup verification failed; inspection stopped.')
 data=backup.read_bytes();report={'source':str(path),'sha256':original,'backup':str(backup),'banks':[],'note':'Raw inspection only; no mount, cleanup, repair or writes to source. Names include full raw hex.'}
 if len(data)!=128*1024*1024:raise RuntimeError('Unexpected disk size; backup retained, source untouched.')
 for bank in range(2):
  base=(2+16*bank)*4096
  info={'bank':bank,'generation':struct.unpack_from('<Q',data,base+8)[0],'entries':[]}
  for i in range(256):
   off=base+4096+i*192;kind,parent,size,start,blocks=struct.unpack_from('<IIQQQ',data,off)
   if not kind:continue
   name=data[off+32:off+160]
   e={'id':i,'kind':kind,'parent':parent,'size':size,'start':start,'blocks':blocks,'raw_entry_hex':data[off:off+192].hex(),'name':name.split(b'\0')[0].decode('utf-8','backslashreplace')}
   if kind==1 and size==7 and 34<=start<32768 and blocks and start+blocks<=32768:e['contents_hex']=data[start*4096:start*4096+7].hex()
   info['entries'].append(e)
  report['banks'].append(info)
 if hashlib.file_digest(path.open('rb'),'sha256').hexdigest()!=original:raise RuntimeError('Source changed externally during inspection; backup retained.')
 out=destination/'disk-inspection.json';out.write_text(json.dumps(report,indent=2)+'\n')
 print('Original preserved. Verified backup and read-only report:',destination)
if __name__=='__main__':
 try:
  with locked() as folder:inspect(Path(sys.argv[1]).expanduser() if len(sys.argv)>1 else folder/'disk.img')
 except (RuntimeError,OSError) as e:raise SystemExit(str(e))
