"""Build and run the host test of examples/UsbSpeaker with sanitizers."""
import os, pathlib, subprocess, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
main = root / 'examples/UsbSpeaker/main'
flags = ['-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
         f'-I{root}/include']
source = [root / 'src' / f for f in ('jdict.c', 'kana_c.c', 'kana_num.c')]
with tempfile.TemporaryDirectory() as d:
    def run(*a): subprocess.run([str(x) for x in a], check=True, cwd=d)
    run(os.environ.get('CC', 'cc'), '-std=c99', *flags, '-c', *source)
    run(os.environ.get('CXX', 'c++'), '-std=c++17', *flags, root / 'tests/usb_speaker.cpp', main / 'text_prep.cpp',
        main / 'loudness.cpp', *[s.stem + '.o' for s in source], '-lm', '-o', 'usb_speaker')
    run('./usb_speaker', root / 'dictionaries/kana-228k.krd')
