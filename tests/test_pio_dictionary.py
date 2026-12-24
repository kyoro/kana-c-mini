"""Partition lookup and checks of tools/pio_dictionary.py."""
import importlib.util, pathlib, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('pio_dictionary', root / 'tools/pio_dictionary.py')
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)

for example, offset in (('SpeakJapanese', 0x200000), ('KoyoriSerial', 0x200000),
                        ('SerialSpeaker', 0x200000), ('KoyoriNano', 0x200000), ('ESP32P4Nano', 0x400000)):
    csv = (root / 'examples' / example / 'partitions.csv').read_text()
    assert m.find_partition(csv) == (offset, 0x600000), example
    for size in ('44k-tiny', '44k', '135k', '228k'):
        assert m.plan(csv, size, root, root) == (offset, root / f'dictionaries/kana-{size}.krd')
    assert m.plan(csv, 'none', root, root) is None

implied = '# c\nnvs,data,nvs,,24K\napp0, app, ota_0, , 1M,\ndict, data, 0x40, , 2M, # c\n'
assert m.find_partition(implied) == (0x110000, 0x200000)
assert m.plan('nvs,data,nvs,0x9000,0x5000\n', '135k', root, root) is None

def refused(csv, choice, project=root):
    try: m.plan(csv, choice, root, project)
    except ValueError as e: return str(e)
    raise AssertionError(choice)
assert 'does not fit' in refused('dict,data,0x40,0x110000,1M\n', '135k')
assert 'no such' in refused(implied, '99k')
with tempfile.TemporaryDirectory() as d:
    own = pathlib.Path(d) / 'my.krd'; own.write_bytes(b'x')
    assert m.plan(implied, 'my.krd', root, pathlib.Path(d)) == (0x110000, own)
shared = [(root / 'examples' / e / 'Es8311.h').read_bytes() for e in ('ESP32P4Nano', 'SerialSpeaker')]
assert shared[0] == shared[1], 'the two copies of Es8311.h differ'
print('PlatformIO dictionary script: PASS')
