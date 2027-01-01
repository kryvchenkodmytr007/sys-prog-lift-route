"""Measure time until the logger services the scheduled REF trigger."""
from pathlib import Path
from trace import analyze
import sys,statistics
rows=analyze(sys.argv[1])
assert len(rows)==49
begins=[];expect=[];seed=27
for base,request,end in rows:
    seed=(1664525*seed+1013904223)&0xffffffff
    expect.append((2+(seed>>16)%20)*1000)
    begins.append(base)
edges=[]
for l in Path(sys.argv[1]).open():
    if l.startswith('#'):t=int(l[1:])
    if l=='1!\n':edges.append(t)
assert len(edges)==len(rows)
delay=[(r[1]-s)/1000 for r,s in zip(rows,edges)]
over=[x-y for x,y in zip(delay,expect)]
print('count',len(rows),'request during write',sum(b is not None for b in begins))
print('STORE to REQUEST us',min(delay),statistics.mean(delay),max(delay))
print('excess over programmed ticks us',min(over),statistics.mean(over),max(over))
