"""Read the SD ring independently or model an interrupted data block write."""
import sys, zlib, gzip, struct
from pathlib import Path
data=bytearray(gzip.open(sys.argv[1]).read())
assert len(data)==8*1024*1024
legs=[]
for i in range(8):
    off=(64+i)*512
    entry=data[off:off+24]
    number,ref,ms,delta,h,code=struct.unpack('<IIIiiI',entry)
    if number==0:continue
    ok=code==zlib.crc32(entry[:20]) and number%8==i
    print(i,number,ref,ms,delta,h,code,'valid' if ok else 'REJECT')
    if ok:legs.append((number,off))
assert legs
print('last',max(legs)[0])
if len(sys.argv)>2:
    number,off=max(legs)
    # Lost power after the first 12 bytes of the newest record, before its CRC.
    data[off+12:off+512]=b'\xff'*500
    Path(sys.argv[2]).write_bytes(data)
