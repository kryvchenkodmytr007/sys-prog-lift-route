"""Select a PulseView window around the longest confirmed S3 request."""
from pathlib import Path
import sys
src,comparison,dest=map(Path,sys.argv[1:])
rows=[s.split() for s in comparison.read_text().splitlines()[2:]]
start,request,accept,*_=map(int,max(rows,key=lambda r:float(r[3]))[:3])
base=start-10000000
end=max(accept+10000000,start+180000000)
levels={}
out=[]
active=False
for line in src.open():
    if line.startswith('$var'):
        name=line.split()[3]
        levels[name]='0'
    if line.startswith('$'):out.append(line.strip().replace('1ns ','100ns '))
    if line.startswith('#'):
        t=int(line[1:])
        if t>end:break
    if line[0] not in '01':continue
    if t<base:levels[line[1]]=line[0];continue
    if not active:
        out+=['#0',*(v+k for k,v in levels.items())]
        active=True
    out.extend(['#'+str((t-base)//100),line.strip()])
out.append('#'+str((end-base)//100))
dest.write_text('\n'.join(out)+'\n')
print('origin ns',base,'request ms',(request-base)/1e6,'accept ms',(accept-base)/1e6)
