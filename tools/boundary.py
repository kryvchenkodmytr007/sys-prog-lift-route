"""Exercise failure, hot recovery and UART queue limits on the nominal target."""
import socket, time, select, sys
from pathlib import Path
with socket.create_connection(('127.0.0.1',47220),timeout=30) as port, \
        Path(sys.argv[1]+'.raw').open('wb',buffering=0) as out, \
        Path(sys.argv[1]+'.commands').open('w',buffering=1) as commands:
    start=time.monotonic()
    def send(line):
        commands.write(f'{time.monotonic()-start:.3f} {line!r}\n')
        port.sendall((line+'\n').encode())
    def take(seconds):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            if select.select([port],[],[],max(0,end-time.monotonic()))[0]:
                chunk=port.recv(8192)
                if not chunk: raise EOFError
                out.write(chunk)
    send('LIVE')
    take(1.4)
    for state in ['FAIL','IMUFAIL','TIMEOUT']:
        send(state)
        take(1.2)
        send('STATUS')
        take(0.5)
        send('RECOVER')
        take(0.7)
        send('STATUS')
        take(0.6)
    send('S3')
    take(2.29)
    for _ in range(14):
        send('PING\nPING\nPING\nPING')
        take(.022)
    take(1.5)
    send('LOG')
    take(.5)
    send('STATS')
    take(1)
    for n in (4,12,24,36,48,60,96,192,512):
        send('S1')
        take(.3)
        send(('PING\n'*n).rstrip())
        take(1.3)
        send('\nSTATS')
        take(.6)
    send('LIVE')
    take(.5)
    send('LOG')
    take(1.2)
