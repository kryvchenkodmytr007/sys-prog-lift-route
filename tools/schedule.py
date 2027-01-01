"""Decode a priority trace of the same lab compiled with priorities.py."""
from pathlib import Path
import sys
source=Path(sys.argv[1])
rising=None
p=0
last=-1
points={}
writes=[]
for row in source.open():
    if row.startswith('#'):now=int(row[1:])
    if row[0] not in '01':continue
    ch=row[1]
    if ch=='!':
        if row[0]=='1':rising=now
        elif rising is not None:writes.append((rising,now));rising=None
    if ch in "&'(":
        bit=1<<"&'(".index(ch)
        if row[0]=='1':p|=bit
        else:p&=~bit
        points[now]=p
active=[]
for at,value in points.items():
    if value!=last:active.append((at,value));last=value
print('priority codes',sorted(set(points.values())))
assert set(range(5))==set(points.values())
for a,b in writes:
    segment=[(t,v)for t,v in active if a<t<b]
    print('STORE',a,b,'switches',len(segment),'scheduled',sorted({v for t,v in segment}))
    assert 4 in {v for t,v in segment}
    print('first 12 (offset_us,priority)',[(round((t-a)/1000,2),v) for t,v in segment[:12]])
assert writes
