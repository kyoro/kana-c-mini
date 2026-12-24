"""Build and run the speech helper tests with sanitizers."""
import os, pathlib, subprocess, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
flags = ['-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
         f'-I{root}/include']
source = [root / 'src' / f for f in ('jdict.c', 'kana_c.c', 'kana_num.c', 'kana_speech.c')]
dictionary = root / 'dictionaries' / 'kana-135k.krd'
with tempfile.TemporaryDirectory() as d:
    def run(*a): subprocess.run([str(x) for x in a], check=True, cwd=d)
    cc, cxx = os.environ.get('CC', 'cc'), os.environ.get('CXX', 'c++')
    run(cc, '-std=c99', '-pedantic', *flags, *source, root / 'tests/speech.c', '-o', 'speech')
    run('./speech', dictionary, root / 'tests/corpus.txt')
    run(cc, '-std=c99', *flags, '-c', *source)
    run(cxx, '-std=c++17', *flags, f'-I{root}/tests/stubs', root / 'tests/koyori.cpp',
        *[s.stem + '.o' for s in source], '-o', 'koyori')
    run('./koyori', dictionary)
