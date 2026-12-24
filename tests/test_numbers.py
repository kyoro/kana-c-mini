"""Number, date and counter readings (KANA_NUMBERS) with every dictionary, and
proof that text without digits is not affected by the flag."""
import os, subprocess, sys, tempfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
rows = [l.split('\t') for l in (root / 'tests/numbers.tsv').read_text(encoding='utf-8').splitlines()
        if l and l[0] != '#']
corpus = (root / 'tests/corpus.txt').read_text(encoding='utf-8').splitlines()
failed = 0
with tempfile.TemporaryDirectory() as tmp:
    exe = str(Path(tmp) / 'probe')
    subprocess.run([os.environ.get('CC', 'cc'), '-O2', '-std=c99', f'-I{root / "include"}', *map(str, sorted((root / 'src').glob('*.c'))),
                    str(root / 'benchmarks/esp32/host_probe.c'), '-o', exe], check=True)

    def convert(dictionary, flags, lines):
        out = subprocess.check_output([exe, str(root / 'dictionaries' / dictionary), str(flags)],
                                      input=('\n'.join(lines) + '\n').encode()).decode().splitlines()
        return [x.split('\t', 1) for x in out]

    for name in ('kana-44k-tiny.krd', 'kana-44k.krd', 'kana-135k.krd', 'kana-228k.krd'):
        for flags, column in ((16, 1), (1 | 8 | 16, 2)):
            cases = [r for r in rows if len(r) > column and r[column] != '-']
            for case, (status, got) in zip(cases, convert(name, flags, [c[0] for c in cases])):
                if (status, got) != ('0', case[column]):
                    failed += 1
                    print(f'{name} {flags}: {case[0]} -> ({status}) {got}, expected {case[column]}')
        for flags in (0, 5, 9):
            if convert(name, flags, corpus) != convert(name, flags | 16, corpus):
                failed += 1
                print(f'{name}: KANA_NUMBERS changed text without digits')
print(f'{len(rows)} number expressions x 4 dictionaries, {failed} failures')
sys.exit(bool(failed))
