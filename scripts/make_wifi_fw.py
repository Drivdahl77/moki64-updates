#!/usr/bin/env python3
"""Find the Realtek RTL8821CE firmware on this computer's Linux and turn it into build/wifi/wifi_fw_data.inc.
Never fails the build: if there is no firmware, MOKI 64 is built without it (WIFI FW then says so)."""
import os,shutil,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
out=ROOT/'build'/'wifi';out.mkdir(parents=True,exist_ok=True)
target=out/'wifi_fw_data.inc'
def find():
    for name in ('rtw8821c_fw.bin','rtw8821c_fw.bin.zst','rtw8821c_fw.bin.xz'):
        for d in ('/lib/firmware/rtw88','/usr/lib/firmware/rtw88',str(ROOT/'firmware')):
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
try:
    p=find()
    if not p:raise RuntimeError('rtw8821c_fw.bin(.zst) not found in /lib/firmware/rtw88')
    data=load(p)
    if len(data)<64 or len(data)>1<<20:raise RuntimeError('firmware file looks wrong (%d bytes)'%len(data))
    rows=[]
    for i in range(0,len(data),24):rows.append(','.join(str(b) for b in data[i:i+24]))
    target.write_text('// generated from %s\nstatic const unsigned char wifi_fw_data[]={\n%s};\nstatic const unsigned wifi_fw_len=%d;\n'%(p,',\n'.join(rows),len(data)))
    print('WIFI FIRMWARE: found %s, %d bytes, included in this build'%(p,len(data)))
except Exception as e:
    target.write_text((ROOT/'include'/'wifi_fw_data.inc').read_text())
    print('WIFI FIRMWARE: not included (%s). The rest of MOKI 64 builds normally.'%e)
