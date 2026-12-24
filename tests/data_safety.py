"""Check preservation, verified backups, reset/restore and session exclusion."""
from pathlib import Path
import os,sys,tempfile,subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
import datadisk as d
with tempfile.TemporaryDirectory() as tmp:
 os.environ['MOKIE64_DATA_DIR']=tmp
 with d.locked() as folder:
  disk=d.ensure(folder);template=d.digest(disk)
  with disk.open('r+b') as f:f.seek(400000);f.write(b'Joe data')
  saved=d.digest(disk);assert saved!=template
  assert d.ensure(folder)==disk and d.digest(disk)==saved
  backup=d.backup(folder)
  assert d.digest(backup)==saved
  result=subprocess.run([sys.executable,'-c','import datadisk;\nwith datadisk.locked(): pass'],env={**os.environ,'PYTHONPATH':str(d.ROOT/'scripts')},capture_output=True)
  assert result.returncode and b'already using' in result.stderr
  d.replace_from(folder,d.ROOT/'release/disk-template.img','before-reset');assert d.digest(disk)==template
  d.replace_from(folder,backup,'before-restore');assert d.digest(disk)==saved
  with backup.open('r+b') as f:f.seek(500000);f.write(b'corrupt')
  try:d.replace_from(folder,backup,'before-restore')
  except RuntimeError:pass
  else:raise AssertionError('corrupt backup accepted')
  assert d.digest(disk)==saved
  for _ in range(6):d.backup(folder)
  assert len(list((folder/'backups').glob('*-launch.img')))==5
  assert list((folder/'backups').glob('*-before-reset.img'))
  assert list((folder/'backups').glob('*-before-restore.img'))
 print('PASS launcher never replaces existing disk; backups, reset, restore, checksums, rotation and session lock')
