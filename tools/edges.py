"""Check the actual sample cadence over the same S3 time range for all tags."""
import sys,re
from pathlib import Path
def collect(vcd):
    rises={k:[] for k in '!"#$%&'}
    stops=[]
    for l in Path(vcd).open():
        if l.startswith('#'):t=int(l[1:])
        if l.startswith('1') and l[1] in rises:rises[l[1]].append(t)
        if l.startswith('0!') and rises['!']:stops.append(t)
    return rises,stops
def check(log,vcd,compare):
    rows=Path(compare).read_text().splitlines()[2:]
    starts=[int(x.split()[0]) for x in rows]
    assert len(starts)==49
    rises,ends=collect(vcd)
    pairs=dict(zip(rises['!'],ends))
    print('first ADC, IMU ms',*(rises[x][0]/1e6 for x in '%$'))
    print('minimum SD spacing ms',min(b-a for a,b in zip(starts,starts[1:]))/1e6)
    print('smallest gap between release of SPI and next write ms',min(b-pairs[a] for a,b in zip(starts,starts[1:]))/1e6)
    # First minute measured from the first STORE rising edge, common to all traces.
    t0=starts[0]
    print('60s beginning at first STORE, ns',t0)
    for k,label,period in [('$','IMU',20000000),('%','ADC',10000000)]:
        t=[x for x in rises[k] if t0<=x<t0+60000000000]
        print(label,len(t),'expected',60000000000//period,'deficit',60000000000//period-len(t))
    assert len(re.findall(r'^SD id=.*rc=0',Path(log).read_text(),re.M))==len(rows)
if __name__=='__main__':check(*sys.argv[1:])
