"""Bench-test identical TX/RX firmware over two USB serial connections."""
import argparse
import statistics
import time
import serial

ap=argparse.ArgumentParser()
ap.add_argument('ports',nargs=2)
ap.add_argument('--soak',type=float,default=60)
ap.add_argument('--cycles',type=int,default=5,help='reset trials per role assignment')
args=ap.parse_args()
ports=[]
for name in args.ports:
    p=serial.Serial(port=None,baudrate=115200,timeout=0)
    p.port=name
    p.dtr=False
    p.rts=False
    p.open()
    ports.append(p)
buf=[bytearray(),bytearray()]
events=[]
origin=time.monotonic()

def poll(seconds,predicate=None):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        for i,p in enumerate(ports):
            buf[i].extend(p.read(p.in_waiting or 1))
            while b'\n' in buf[i]:
                raw,_,rest=buf[i].partition(b'\n')
                buf[i]=bytearray(rest)
                line=raw.decode('utf8','replace').strip()
                if not line.startswith(('CircuitTracer','MODE ','LINKED','NOT LINKED','TX failed','RX startup','OLED','SX1262')):
                    continue
                t=time.monotonic()
                events.append((t,i,line))
                print(f'{t-origin:7.3f} {p.port} {line}',flush=True)
        if predicate and predicate(): return True
        time.sleep(.003)
    return False

def first(i,prefix,since):
    return next((t for t,n,s in events if t>=since and n==i and s.startswith(prefix)),None)

def configure(tx,rx):
    since=time.monotonic()
    ports[tx].write(b'T')
    ports[rx].write(b'R')
    if not poll(4,lambda:first(rx,'MODE RX',since) is not None and first(rx,'LINKED',since) is not None):
        raise RuntimeError('Could not verify RX mode and initial link')
    poll(.35)

def stats(label,values):
    print(f'{label}: n={len(values)} min/median/max {min(values):.3f}/{statistics.median(values):.3f}/{max(values):.3f} s',flush=True)

def trial(tx,rx):
    p=ports[tx]
    p.rts=True
    off=time.monotonic()
    poll(1.15)
    lost=first(rx,'NOT LINKED',off)
    p.rts=False
    on=time.monotonic()
    if not poll(5,lambda:first(rx,'LINKED',on) is not None):
        raise RuntimeError('No relink within five seconds')
    link=first(rx,'LINKED',on)
    boot=first(tx,'CircuitTracer',on)
    if lost is None or boot is None:
        raise RuntimeError('No verified loss or sender reboot')
    print(f'TRIAL TX={p.port}: hold-to-loss {lost-off:.3f}s, release-to-link {link-on:.3f}s',flush=True)
    poll(.25)
    return lost-off,link-on

def soak(rx):
    since=time.monotonic()
    poll(args.soak)
    n=sum(t>=since and i==rx and s.startswith('NOT LINKED') for t,i,s in events)
    print(f'SOAK RX={ports[rx].port}: {args.soak:g}s, {n} false drops',flush=True)
    return n

loss=[]; link=[]; drops=0
try:
    for p in ports: p.rts=True
    time.sleep(.35)
    start=time.monotonic()
    for p in ports: p.rts=False
    if not poll(6,lambda:all(first(i,'MODE TX',start) and first(i,'CircuitTracer',start) for i in (0,1))):
        raise RuntimeError('Did not verify both boards booting in TX mode')
    for tx,rx in ((0,1),(1,0)):
        configure(tx,rx)
        for k in range(args.cycles):
            off,on=trial(tx,rx)
            loss.append(off); link.append(on)
        drops+=soak(rx)
    stats('RESET HOLD TO SIGNAL LOSS',loss)
    stats('RESET RELEASE TO SIGNAL RECOVERY',link)
    print(f'FALSE DROPS TOTAL: {drops} across {2*args.soak:g} seconds',flush=True)
finally:
    for p in ports: p.rts=False; p.close()
