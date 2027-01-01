"""Summarise the same serial protocol on all three architecture tags."""
import re,json,sys
from pathlib import Path
def values(path):
    data=json.loads(path.read_text())
    assert data['validated']
    rows={}
    for line in data['stats']:
        if line.startswith('TOTAL '):
            total={key:int(value) for key,value in re.findall(r'(\w+)=(\d+)',line)}
        elif ' n=' in line and ' us=' in line:
            name=line.split()[0]
            row=[int(i) for i in re.findall(r'\d+',line)]
            if name=='JITTER':rows[last]['jitter']=row
            else:
                last=name
                rows[name]={'time':row}
        elif line.startswith('MISS='):
            rows[last]['miss']=int(line.split()[0].split('=')[1])
    total['load']=round(total['busy_us']/total['t']/10,3)
    return dict(total=total,rows=rows,elapsed=data['elapsed'],gap=data['max_gap'],writes=data['writes'])
if __name__=='__main__':
    for path in sys.argv[1:]:print(json.dumps(values(Path(path)),indent=2))
