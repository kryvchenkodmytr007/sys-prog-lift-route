"""Interactive Wokwi serial terminal or timed run: monitor.py 12 1:B 3:M 5:C 7:A."""
import socket,sys,time,select
with socket.create_connection(("127.0.0.1",47220),timeout=5) as port:
    start=time.monotonic()
    timed=len(sys.argv)>1
    stop=float(sys.argv[1]) if timed else float("inf")
    events=[s.split(":",1) for s in sys.argv[2:]]
    while (elapsed:=time.monotonic()-start)<stop:
        if events and elapsed>=float(events[0][0]):
            command=events.pop(0)[1].replace("|","\n")
            port.sendall(command.encode())
        ready=select.select([port] if timed else [port,sys.stdin],[],[],0.03)[0]
        if port in ready:
            data=port.recv(8192)
            if not data: break
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
        if sys.stdin in ready:
            line=sys.stdin.readline()
            if not line: break
            port.sendall(line.encode())
