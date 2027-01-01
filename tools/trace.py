"""Compare command-independent GPIO edges to time stamps in the firmware."""
import sys,re,statistics,json
from pathlib import Path
def analyze(vcd):
    opened=None
    request=None
    pairs=[]
    for line in Path(vcd).open():
        if line.startswith('#'):
            t=int(line[1:])
        if line=='1!\n':
            opened=t
        if line=='0!\n':
            opened=None
        if line=='1"\n':
            request=(opened,t)
        if line=='1#\n' and request is not None:
            pairs.append((*request,t))
            request=None
    return pairs
if __name__=='__main__':
    pairs=analyze(sys.argv[1])
    raw=Path(sys.argv[2]).read_text()
    elapsed=[int(x) for x in re.findall('delay_us=(\\d+)',raw) if int(x)>0]
    for i in range(len(pairs)-len(elapsed)+1):
        sample=pairs[i:i+len(elapsed)]
        measured=[(b-a)/1000 for _,a,b in sample]
        errors=[abs(u-v) for u,v in zip(measured,elapsed)]
        if errors and max(errors)<20:break
    else:raise ValueError('no matching block of GPIO events')
    print('events, during SD, min/avg/max us, max deviation us',len(sample),sum(s is not None for s,_,_ in sample),min(measured),statistics.mean(measured),max(measured),max(errors))
    print('start_ns request_ns accept_ns vcd_us uart_us')
    for pair,v,u in zip(sample,measured,elapsed):print(*pair,v,u)
