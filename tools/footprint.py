"""Sum linked contributions within physical memory, omitting debug sections."""
import collections,re,sys
from pathlib import Path
for name in sys.argv[1:]:
    data=Path(name).read_text().split('Linker script and memory map')[-1]
    result=collections.Counter()
    for addr,size,obj in re.findall(r'0x([0-9a-f]{8,16})\s+0x([0-9a-f]+) (?:[^\n]*/)?([A-Za-z0-9_.-]+)\.o\b',data):
        a=int(addr,16)
        if 0x08000000<=a<0x08008000: region='flash'
        elif 0x20000000<=a<0x20003000: region='ram'
        else:continue
        if obj in ('tasks','list','port','queue','portasm'):kind='FreeRTOS'
        elif obj.startswith('qf_'): kind='QP'
        else:continue
        result[kind,region]+=int(size,16)
    print(Path(name).name,sorted(result.items()))
