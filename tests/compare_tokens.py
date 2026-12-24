"""Reproducible baseline token-path comparison. Pass original K1D1 and KRD1,
and optionally another UTF-8 corpus with one sentence per line."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory() as tmp:
 a=Path(tmp)/'old';b=Path(tmp)/'new'
 flags=['gcc','-Os','-std=c99','-fno-strict-aliasing']
 subprocess.run(flags+['-I'+str(root/'tests/reference'),str(root/'tests/reference/jdict.c'),str(root/'tests/reference/kana_c.c'),str(root/'tests/token_dump.c'),'-o',str(a)],check=True)
 subprocess.run(flags+['-DKANA_ARENA_BYTES=524272','-DKANA_KEY_BYTES=4096','-I'+str(root/'include'),str(root/'src/jdict.c'),str(root/'src/kana_c.c'),str(root/'src/kana_num.c'),str(root/'tests/token_dump.c'),'-o',str(b)],check=True)
 corpus=(Path(sys.argv[3]) if len(sys.argv)>3 else root/'tests/corpus.txt').read_bytes()
 old=subprocess.check_output([str(a),sys.argv[1]],input=corpus)
 new=subprocess.check_output([str(b),sys.argv[2]],input=corpus)
 a,b=old.splitlines(),new.splitlines()
 assert len(a)==len(b)==len(corpus.splitlines())
 # Upstream fails on some lines: arena full (-2), or no path at all because of
 # a character outside its category table (-1). Those are not comparable.
 full=sum(x.startswith(b'-') for x in a)
 bad=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y and not x.startswith(b'-')]
 assert not bad,(len(bad),bad[0],corpus.splitlines()[bad[0]].decode(),a[bad[0]],b[bad[0]])
 assert len(sys.argv)>3 or not full
 if full:print(full,'lines fail in the reference and were not compared')
 print(len(a)-full,'exact token paths (entry IDs, begin/end positions)')
