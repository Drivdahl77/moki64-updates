#!/usr/bin/env python3
"""Find the Realtek RTL8821C Bluetooth firmware on this computer's Linux and turn it into build/bt/bt_fw_data.inc.
Never fails the build: if there is no firmware, MOKI 64 is built without it (BT then says so)."""
import shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
out=ROOT/'build'/'bt';out.mkdir(parents=True,exist_ok=True)
target=out/'bt_fw_data.inc'
def find(base):
    for name in (base,base+'.zst',base+'.xz'):
        for d in ('/lib/firmware/rtl_bt','/usr/lib/firmware/rtl_bt',str(ROOT/'firmware')):
            p=Path(d)/name
            if p.is_file():return p
    return None
def load(p):
    if p.suffix=='.zst':
        for tool in (['zstd','-d','-c'],['unzstd','-c']):
            if shutil.which(tool[0]):
                return subprocess.check_output(tool+[str(p)])
        try:
            import zstandard
            return zstandard.ZstdDecompressor().stream_reader(p.open('rb')).read()
        except Exception:
            raise RuntimeError('no zstd tool found (try: sudo apt install zstd)')
    if p.suffix=='.xz':
        import lzma;return lzma.open(p).read()
    return p.read_bytes()
def table(name,data):
    rows=[','.join(str(b) for b in data[i:i+24]) for i in range(0,len(data),24)]
    return 'static const unsigned char %s_data[]={\n%s};\nstatic const unsigned %s_len=%d;\n'%(name,',\n'.join(rows) if rows else '0',name,len(data))
try:
    pf=find('rtl8821c_fw.bin')
    if not pf:raise RuntimeError('rtl8821c_fw.bin(.zst) not found in /lib/firmware/rtl_bt')
    fw=load(pf)
    if len(fw)<64 or len(fw)>1<<20:raise RuntimeError('firmware file looks wrong (%d bytes)'%len(fw))
    pc=find('rtl8821c_config.bin');cfg=load(pc) if pc else b''
    if len(cfg)>256:raise RuntimeError('config file looks wrong')
    target.write_text('// generated from %s\n%s%s'%(pf,table('bt_fw',fw),table('bt_cfg',cfg)))
    print('BLUETOOTH FIRMWARE: found %s (%d bytes) and %d bytes of settings, included in this build'%(pf,len(fw),len(cfg)))
except Exception as e:
    target.write_text((ROOT/'include'/'bt_fw_data.inc').read_text())
    print('BLUETOOTH FIRMWARE: not included (%s). The rest of MOKI 64 builds normally.'%e)
