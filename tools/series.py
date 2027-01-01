"""Collect Wokwi measurements. All intervals and actions follow received MCU timestamps."""
import hashlib, json, re, socket, sys, time
from pathlib import Path
from datetime import datetime, timezone

def now():
    return datetime.now(timezone.utc).isoformat()

def series(port, mode, target, dest):
    name = f'S{mode}'
    dest.mkdir(parents=True, exist_ok=True)
    log = (dest/(name+'.raw')).open('wb',buffering=0)
    requests = (dest/(name+'.commands')).open('w',buffering=1)
    info = dict(start=now(), target=target, sha256=hashlib.sha256(
        Path('firmware/build/firmware.elf').read_bytes()).hexdigest())
    times, events, legs, issues, stats = [], [], [], [], []
    def put(command):
        requests.write(f'{times[-1] if times else -1} {command!r}\n')
        port.sendall(command.encode()+b'\n')
    put(name)
    stream = port.makefile('rb',buffering=0)
    state='init'
    next_query=60000
    for raw in stream:
        log.write(raw)
        line=raw.decode('ascii','replace').strip()
        if line.startswith('BEGIN '+name+' '):
            assert state=='init'
            info['banner']=line
            state='run'
            continue
        if state=='init':continue
        if 'BOOT ' in line or 'BEGIN ' in line:raise ValueError('restart')
        if line.startswith('SD id='):
            legs.append(line)
            if not line.endswith('rc=0'): issues.append(line)
        if line.startswith('REF ') and 'delay_us=' in line:events.append(int(line.split('delay_us=')[1]))
        if line.startswith('T '+name+' ') and state=='run':
            t=int(line.split('t=')[1].split()[0])
            if times and not 0 < t-times[-1] < 1750: issues.append(line)
            times.append(t)
            if ' E=0 ' not in line: issues.append(line)
            if t>=target+1000:
                state='report'
                put('STATS')
            elif mode==3:
                put('PING\n'*8+'STATUS')
            elif mode==2 and t>=next_query:
                next_query+=60000
                put('STATUS' if next_query%180000 else 'STACK')
                if 180000<=t<240000:
                    (dest/(name+'.first.json')).write_text(json.dumps(dict(**info,t=t,seen=now(),heartbeats=len(times),issues=issues)))
        if state=='report':
            stats.append(line)
            if line.startswith('END '):
                put('LOG')
                state='log'
        elif state=='log' and line=='LOG END':
            break
    log.close()
    requests.close()
    stream.close()
    good=(state=='log' and line=='LOG END' and len(times)>1 and times[-1]-times[0]>=target and
          not issues and any(x.startswith('TOTAL ') for x in stats) and
          all(any(x.startswith(k+' n=') for x in stats) for k in ('INPUT','IMU','AIR','FSM','SD','RX','LED','REF','CMD')) and
          (mode==1 or len(legs)==len(events)>=target//(30000 if mode==2 else 4300)-1))
    if not times:raise RuntimeError('no MCU heartbeat')
    info.update(end=now(),first=times[0],last=times[-1],elapsed=times[-1]-times[0],
        max_gap=max(b-a for a,b in zip(times,times[1:])),heartbeats=len(times),
        events=events,writes=len(legs),issues=issues,stats=stats,validated=good)
    (dest/(name+'.result.json')).write_text(json.dumps(info,indent=2)+'\n')
    print(now(),name,info['elapsed'],len(legs),good,flush=True)
    if not good:raise RuntimeError('invalid measurement')
if __name__=='__main__':
    with socket.create_connection(('127.0.0.1',47220),timeout=90) as port:
        for arg in sys.argv[2:]:
            mode,target=map(int,arg.split(':'))
            series(port,mode,target,Path(sys.argv[1]))
