"""Persistent data belongs outside release folders; never overwrite it on launch."""
from pathlib import Path
from contextlib import contextmanager
import fcntl,hashlib,os,shutil,stat,time
ROOT=Path(__file__).resolve().parents[1]
SIZE=128*1024*1024

def home():
 return Path(os.environ.get('MOKIE64_DATA_DIR',str(Path.home()/'MOKIE64-data'))).expanduser().resolve()

def digest(path):
 h=hashlib.sha256()
 with Path(path).open('rb') as f:
  for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
 return h.hexdigest()

def regular(path):
 if path.is_symlink() or not stat.S_ISREG(path.stat().st_mode):raise RuntimeError('Data disk must be a regular image file, not a device or link.')
 if path.stat().st_size!=SIZE:raise RuntimeError('Existing data image has an unexpected size. It has been left unchanged.')

@contextmanager
def locked():
 folder=home();folder.mkdir(parents=True,exist_ok=True)
 with (folder/'session.lock').open('a') as lock:
  try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
  except BlockingIOError:raise RuntimeError('MOKIE 64 is already using this data folder. Close its window first.') from None
  yield folder

def copy_verified(source,target):
 regular(source)
 # Exclusive creation: a leftover or existing file is never silently replaced.
 with source.open('rb') as src,target.open('xb') as dst:
  shutil.copyfileobj(src,dst,1024*1024);dst.flush();os.fsync(dst.fileno())
 if digest(source)!=digest(target):raise RuntimeError('Backup verification failed. Existing disk left unchanged.')

def sync_dir(folder):
 fd=os.open(folder,os.O_RDONLY)
 try:os.fsync(fd)
 finally:os.close(fd)

def ensure(folder):
 disk=folder/'disk.img'
 if disk.exists() or disk.is_symlink():regular(disk);return disk
 template=ROOT/'release/disk-template.img'
 expected=(ROOT/'release/disk-template.sha256').read_text().split()[0]
 if digest(template)!=expected:raise RuntimeError('New-disk template checksum mismatch. No disk created.')
 temporary=folder/f'new-{time.time_ns()}.tmp'
 copy_verified(template,temporary);temporary.replace(disk);sync_dir(folder)
 print('Created your new 128 MiB data disk with the default folders.',flush=True)
 return disk

def backup(folder,reason='launch'):
 disk=folder/'disk.img';regular(disk);dest=folder/'backups';dest.mkdir(exist_ok=True)
 target=dest/f'{time.time_ns()}-{reason}.img';copy_verified(disk,target)
 checksum=digest(target)
 with target.with_suffix('.sha256').open('x') as f:f.write(checksum+'\n');f.flush();os.fsync(f.fileno())
 sync_dir(dest)
 # Only routine launch snapshots rotate; reset/restore safety copies are retained.
 routine=sorted(dest.glob('*-launch.img'))
 for old in routine[:-5]:old.unlink();old.with_suffix('.sha256').unlink(missing_ok=True)
 return target

def replace_from(folder,source,reason):
 regular(source)
 if source.parent==folder/'backups':
  checksum=source.with_suffix('.sha256')
  if not checksum.is_file() or digest(source)!=checksum.read_text().strip():raise RuntimeError('Backup checksum failed. Current disk left unchanged.')
 else:
  expected=(ROOT/'release/disk-template.sha256').read_text().split()[0]
  if digest(source)!=expected:raise RuntimeError('Template checksum failed. Current disk left unchanged.')
 if (folder/'disk.img').exists():backup(folder,reason)
 temporary=folder/f'restore-{time.time_ns()}.tmp'
 copy_verified(source,temporary);temporary.replace(folder/'disk.img');sync_dir(folder)

if __name__=='__main__':
 import sys
 try:
  with locked() as folder:
   if len(sys.argv)!=2 or sys.argv[1] not in ('reset','restore'):raise RuntimeError('Use ./reset-disk.sh or ./restore-disk.sh.')
   if sys.argv[1]=='reset':
    print('This creates a fresh data disk. Your current disk will be backed up first.')
    if input('Type YES to reset: ').strip()!='YES':print('Cancelled.');sys.exit(0)
    replace_from(folder,ROOT/'release/disk-template.img','before-reset');print('New disk ready. Your previous disk is in the backups folder.')
   else:
    choices=sorted((folder/'backups').glob('*.img'),reverse=True)
    if not choices:raise RuntimeError('No backups are available yet.')
    for i,p in enumerate(choices):print(f'{i+1}: {p.name}')
    response=input('Backup number to restore (Enter cancels): ').strip()
    if not response:print('Cancelled.');sys.exit(0)
    if not response.isdigit() or not 1<=int(response)<=len(choices):raise RuntimeError('Invalid backup number. Current disk left unchanged.')
    source=choices[int(response)-1]
    if input('Type YES to restore (current disk is backed up first): ').strip()!='YES':print('Cancelled.');sys.exit(0)
    replace_from(folder,source,'before-restore');print('Backup restored. Start with ./run.sh')
 except (RuntimeError,OSError,EOFError) as e:print(f'MOKIE 64: {e}',file=sys.stderr);sys.exit(1)
