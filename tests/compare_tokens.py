"""Reproducible baseline token-path comparison. Pass original K1D1 and KRD1."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory() as tmp:
 a=Path(tmp)/'old';b=Path(tmp)/'new'
 flags=['gcc','-Os','-std=c99','-fno-strict-aliasing']
 subprocess.run(flags+['-I'+str(root/'tests/reference'),str(root/'tests/reference/jdict.c'),str(root/'tests/reference/kana_c.c'),str(root/'tests/token_dump.c'),'-o',str(a)],check=True)
 subprocess.run(flags+['-DKANA_ARENA_BYTES=32768','-I'+str(root/'include'),str(root/'src/jdict.c'),str(root/'src/kana_c.c'),str(root/'tests/token_dump.c'),'-o',str(b)],check=True)
 corpus=(root/'tests/corpus.txt').read_bytes()
 old=subprocess.check_output([str(a),sys.argv[1]],input=corpus)
 new=subprocess.check_output([str(b),sys.argv[2]],input=corpus)
 assert old==new
 assert all(not x.startswith(b'-') for x in new.splitlines())
 print(len(old.splitlines()),'exact token paths (entry IDs, begin/end positions)')
