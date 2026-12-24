#!/usr/bin/env python3
"""Flash the benchmark with one dictionary, capture the serial report and
compare every output with the host build. Run inside an ESP-IDF shell after
`idf.py build`. This overwrites the partition table, app and dict partition."""
import argparse, json, os, pathlib, subprocess, sys, time
import serial

here = pathlib.Path(__file__).resolve().parent
root = here.parent.parent
p = argparse.ArgumentParser()
p.add_argument('--port', required=True)
p.add_argument('--dict', default='kana-135k.krd')
p.add_argument('--build', type=pathlib.Path, default=here / 'build')
p.add_argument('--tag', default='run')
p.add_argument('--skip-dict', action='store_true', help='dictionary is already in flash')
a = p.parse_args()
dictionary = root / 'dictionaries' / a.dict
build = a.build

flash = json.loads((build / 'flasher_args.json').read_text())
files = [x for offset, name in flash['flash_files'].items() for x in (offset, build / name)]
if not a.skip_dict:
    files += ['0x200000', dictionary]
subprocess.run([sys.executable, '-m', 'esptool', '--chip', flash['extra_esptool_args']['chip'], '-p', a.port, '-b', '921600',
                'write_flash', *flash['write_flash_args'], *map(str, files)], check=True,
               stdout=subprocess.DEVNULL)
lines, started = [], False
deadline = time.time() + 180
port = None
while time.time() < deadline:
    try:
        if port is None:
            port = serial.Serial(a.port, 115200, timeout=1)
        line = port.readline().decode('utf-8', 'replace').rstrip('\r\n')
    except (serial.SerialException, OSError):
        port = None
        time.sleep(.1)
        continue
    if line == 'BEGIN':
        started, lines = True, []
    elif started:
        lines.append(line)
    if line == 'DONE' and started:
        break
else:
    sys.exit('timeout; last lines: ' + repr(lines[-5:]))

corpus = (root / 'tests/corpus.txt').read_text().splitlines()
probe = build / 'host_probe'
subprocess.run(['cc', '-O2', '-std=c99', f'-I{root}/include',
                *map(str, sorted((root / 'src').glob('*.c'))), str(here / 'host_probe.c'),
                '-o', str(probe)], check=True)
mode, results = None, {}
for line in lines:
    f = line.split('\t')
    if f[0] == 'M':
        mode = int(f[1]); results[mode] = []
    elif f[0] == 'R':
        results[mode].append(f)
    elif f[0] in 'IKSE':
        print('  '.join(f[1:]))
print(f'{a.tag}: {a.dict}')
bad = 0
for mode, rows in results.items():
    host = subprocess.check_output([str(probe), str(dictionary), str(mode)],
                                   input=('\n'.join(corpus) + '\n').encode()).decode().splitlines()
    got = [f'{r[2]}\t{r[6]}' for r in rows]
    same = sum(x == y for x, y in zip(host, got))
    bad += len(host) != len(got) or same != len(host)
    warm = sorted(int(r[5]) for r in rows); first = sorted(int(r[4]) for r in rows)
    short = sorted(int(r[5]) for r in rows[:39])
    q = lambda v, f: v[min(len(v) - 1, int(len(v) * f))] / 1000
    print(f'mode {mode}: host-identical {same}/{len(host)}  median-of-3 ms p50 {q(warm,.5):.2f} '
          f'p95 {q(warm,.95):.2f} max {warm[-1]/1000:.2f}  first-run p50 {q(first,.5):.2f} '
          f'max {first[-1]/1000:.2f}  natural-39 p50 {q(short,.5):.2f} max {short[-1]/1000:.2f}  '
          f'total {sum(warm)/1000:.1f}')
(build / f'{a.tag}.log').write_text('\n'.join(lines) + '\n')
sys.exit(bool(bad) or not results)
