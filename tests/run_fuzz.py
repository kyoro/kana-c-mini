"""Build tests/fuzz.c with sanitizers and run several seeds in parallel.
Usage: run_fuzz.py [ROUNDS_PER_SEED] [FIRST_SEED]"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parent.parent
rounds = sys.argv[1] if len(sys.argv) > 1 else '2000'
first = int(sys.argv[2]) if len(sys.argv) > 2 else 1
seeds = (root / 'tests/corpus.txt').read_bytes() + '''\
3本の傘と12月24日午後7:30、1,234円。
テストー、ABC漢字😀𠮷é。
'''.encode()
dictionaries = [root / 'dictionaries/kana-44k.krd', root / 'dictionaries/kana-44k-tiny.krd',
                root / 'tests/fixture.krd', root / 'dictionaries/kana-44k.krd']

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'fuzz'
    subprocess.run([os.environ.get('CC', 'cc'), '-O1', '-g', '-std=c99', '-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all', f'-I{root / "include"}',
                    *map(str, sorted((root / 'src').glob('*.c'))), str(root / 'tests/fuzz.c'),
                    '-o', str(exe)], check=True)

    def run(i):
        d = dictionaries[i % len(dictionaries)]
        p = subprocess.run([str(exe), str(d), rounds, str(first + i)], input=seeds,
                           capture_output=True, timeout=600)
        return first + i, d.name, p

    failed = 0
    with ThreadPoolExecutor(4) as pool:
        for seed, name, p in pool.map(run, range(4)):
            print(f'seed {seed} {name}:', p.stdout.decode().strip() or 'no output')
            if p.returncode:
                failed += 1
                print(p.stderr.decode()[:3000])
sys.exit(bool(failed))
