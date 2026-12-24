"""Write a synthetic stress corpus: dictionary words of a KRD1 file, joined
with particles, digits, Latin and rare characters. Deterministic for a seed.
Usage: make_corpus.py DICT.krd OUTPUT [LINES] [SEED]"""
import random, struct, sys
from pathlib import Path

def surfaces(blob):
    n = struct.unpack_from('<H', blob, 6)[0]
    s = {}
    for i in range(n):
        name, off, ln = struct.unpack_from('<8sII', blob, 8 + 16 * i)
        s[name.rstrip(b'\0').decode()] = blob[off:off + ln]
    direct = [x.decode() for x in s['keytab'].split(b'\0')[:-1]]
    escaped = [x.decode() for x in s['keyesc'].split(b'\0')[:-1]]
    bits, nodes = struct.unpack_from('<II', s['louds'])
    raw = s['louds'][20:]; nb = (bits + 7) // 8
    labels, term = raw[nb:nb + nodes], raw[nb + nodes:]
    keys = [b''] * nodes; child = 1; node = -1
    for p in range(bits):                    # breadth-first LOUDS order
        if raw[p >> 3] >> (p & 7) & 1:
            if node >= 0 and child < nodes:
                keys[child] = keys[node] + labels[child:child + 1]; child += 1
        else:
            node += 1
    def text(k):
        out = ''; i = 0
        while i < len(k):
            if k[i] == 255: out += escaped[k[i + 1] << 8 | k[i + 2]]; i += 3
            elif k[i] == 254: out += chr(int.from_bytes(k[i + 1:i + 4], 'big')); i += 4
            else: out += direct[k[i]]; i += 1
        return out
    return [text(keys[i]) for i in range(1, nodes) if term[i >> 3] >> (i & 7) & 1]

def main(dictionary, output, lines=20000, seed=1):
    r = random.Random(int(seed)); words = surfaces(Path(dictionary).read_bytes())
    glue = 'はがをにでともへのやか' + 'のの'
    tails = ['です', 'ます', 'した', 'する', 'ない', 'だった', 'でしょう', 'ください', '']
    odd = ['3', '１２', 'ABC', 'ー', 'ッ', '龘', 'é', 'Ж', '😀', 'ヴァ', 'ゝ', '々', '㈱', '~', 'ﾃｽﾄ', '한']
    with open(output, 'w', encoding='utf-8') as f:
        for _ in range(int(lines)):
            s = ''
            for _ in range(r.randint(1, 7)):
                w = r.choice(words) if r.random() < .9 else r.choice(odd)
                s += w + (r.choice(glue) if r.random() < .7 else '')
            s += r.choice(tails)
            while len(s.encode()) > 380: s = s[:-1]
            f.write(s.replace('\n', '') + '\n')
if __name__ == '__main__': main(*sys.argv[1:])
