# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Capture numeric ScanBench output. Usage: python tests/scan_collect.py COM12"""
import math, re, serial, statistics, sys, time
from pathlib import Path
p=serial.Serial(None,115200,timeout=1)
p.port=sys.argv[1]
p.dtr=p.rts=False
rows=[]
with p:
    p.dtr=False
    p.rts=True
    time.sleep(.15)
    p.reset_input_buffer()
    p.rts=False
    start=time.monotonic()
    while time.monotonic()-start<100:
        line=p.readline().decode('ascii','ignore').strip()
        if line.startswith(('FAIL','DONE','CAM','Brownout','Guru')):
            print(line,flush=True)
        if line.startswith(('FAIL','DONE')):
            break
        if re.fullmatch(r'\d+(,\d+){18}',line):
            r=list(map(int,line.split(',')))
            if r[0]!=len(rows): raise RuntimeError('Dropped frame')
            rows.append(r)
            if len(rows)%64==0: print(len(rows),flush=True)
if len(rows)!=272 or line!='DONE': raise RuntimeError(len(rows))
out=Path('build')/('scan-'+time.strftime('%Y%m%d-%H%M%S')+'.csv')
out.write_text('frame,ms,changed,'+','.join(f'v{i}_us' for i in range(16))+'\n'+''.join(','.join(map(str,r))+'\n' for r in rows))
print(out)
rows=rows[32:]
print('active',sum(r[2]>=4 for r in rows),'start ms',rows[0][1])
for n in range(16):
    v=sorted(r[n+3] for r in rows)
    first=[r[n+3] for r in rows if r[0]%16==n]
    print(n,statistics.median(v),v[math.ceil(.95*len(v))-1],statistics.median(first))
