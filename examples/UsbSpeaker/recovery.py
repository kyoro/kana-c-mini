"""Resets and reconnects the board many times and checks that the speaker returns.
  python test/recovery.py PORT [ROUNDS]
"""
import sys, time, random, serial
s = serial.Serial(); s.port = sys.argv[1]; s.baudrate = 115200; s.dtr = False; s.rts = False; s.timeout = .02; s.open()
rounds = int(sys.argv[2]) if len(sys.argv) > 2 else 20
log = ''
def wait(word, limit):
    global log
    t = time.time(); log = ''
    while time.time() - t < limit:
        log += s.read(4096).decode('utf8', 'replace')
        if word in log: return time.time() - t
    return None
def send(x): s.write(x.encode() + b'\n')
def reset(): s.rts = True; time.sleep(.1); s.rts = False
def summary(name, times):
    ok = [t for t in times if t is not None]
    print(f'{name}: {len(ok)}/{len(times)} recovered' + (f', slowest {max(ok):.2f} s' if ok else ''), flush=True)
    return len(ok) == len(times)
good = True
r = []
for i in range(rounds):
    reset(); r.append(wait('USB speaker ready', 10))
    if i % 4 == 0: send('あいうえお'); time.sleep(.3)          # the next reset cuts the sound off
    time.sleep(random.random() * .5)
good &= summary('reset pin', r)
r = []
for i in range(rounds // 2): send('/restart'); r.append(wait('USB speaker ready', 10))
good &= summary('software restart', r)
r = []
for i in range(rounds // 2): send('/replug'); r.append(wait('USB speaker ready', 10)); time.sleep(random.random() * .3)
good &= summary('reconnect, silent', r)
r = []
for i in range(3):
    send('いろはにほへと'); time.sleep(.5 + .2 * i); send('/replug'); t = wait('DONE', 10)
    r.append(t if t and 'INTERRUPTED' in log and log.count('SPEAK') == 2 else None)
good &= summary('reconnect while speaking, line read again', r)
send('/status'); wait('min=', 2); print(log.strip())
print('PASS' if good else 'FAIL'); sys.exit(not good)
