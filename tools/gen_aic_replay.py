import pickle,struct,sys
recs=pickle.load(open('/tmp/claude-0/s/cap/recs.pkl','rb'))
dev=9
ev=[]
for r in recs:
    if r['dev']!=dev or r['x']!=3 or r['dlen']==0: continue
    d=r['data']
    if r['t']=='S' and r['ep']==2 and d[2]==0x11: ev.append(('O',d,r['ts']))
    elif r['t']=='C' and r['ep']==130 and d[2]==0x11: ev.append(('I',d,r['ts']))
msgs=[];
for k,(t,d,ts) in enumerate(ev):
    if t!='O':continue
    i=struct.unpack('<H',d[8:10])[0]
    exp=0
    if k+1<len(ev) and ev[k+1][0]=='I': exp=struct.unpack('<H',ev[k+1][1][4:6])[0]
    msgs.append((i,d,exp))
# startup = up to and including id 0x6 ; scan = first 0x1000
end=[n for n,m in enumerate(msgs) if m[0]==0x6][0]
scan=[n for n,m in enumerate(msgs) if m[0]==0x1000][0]
def first(i,after=0):
    return [n for n,m in enumerate(msgs) if m[0]==i and n>after][0]
c1=first(0x1800); c2=first(0x1800,c1)
extra=[msgs[first(0x1007)],msgs[first(0x1000,scan)],msgs[c2],msgs[first(0x56,c2)],msgs[first(0x75,c2)],msgs[first(0x1404,c2)],msgs[first(0x24,c2)],msgs[first(0x24,first(0x24,c2))]]
sel=msgs[:end+1]+[msgs[scan]]+extra
blob=b''.join(m[1] for m in sel)
out=['// Made from Joe\'s recording of Linux waking the AIC8800DC. Do not edit by hand (tools/gen_aic_replay.py).',
'constexpr unsigned aic_count=%d;'%len(sel),
'constexpr unsigned aic_startup_n=%d,aic_scan_idx=%d,aic_vendor_idx=%d,aic_scan2_idx=%d,aic_connect_idx=%d,aic_p56_idx=%d,aic_p75_idx=%d,aic_p1404_idx=%d,aic_key_ptk_idx=%d,aic_key_gtk_idx=%d;'%((end+1,end+1)+tuple(end+2+i for i in range(8))),
'const uint16_t aic_len[]={%s};'%','.join(str(len(m[1])) for m in sel),
'const uint16_t aic_id[]={%s};'%','.join(str(m[0]) for m in sel),
'const uint16_t aic_expect[]={%s};'%','.join(str(m[2]) for m in sel),
'const uint8_t aic_blob[]={']
for i in range(0,len(blob),32): out.append(','.join(str(b) for b in blob[i:i+32])+',')
out.append('};')
open('kernel/aic_replay.inc','w').write('\n'.join(out)+'\n')
print(len(sel),len(blob),max(len(m[1]) for m in sel))
