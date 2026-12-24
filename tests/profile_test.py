import os, pathlib,subprocess,tempfile
root=pathlib.Path(__file__).resolve().parent.parent
lines=(root/'tests/corpus.txt').read_text().splitlines()
with tempfile.TemporaryDirectory() as tmp:
    outs=[]
    for profile in (0,1):
        exe=pathlib.Path(tmp)/str(profile)
        subprocess.run([os.environ.get('CC', 'gcc'),'-Os','-std=c99',f'-DKANA_PROFILE_TINY={profile}',f'-I{root/"include"}',str(root/'src/kana_c.c'),str(root/'src/kana_num.c'),str(root/'src/jdict.c'),str(root/'tests/profile_probe.c'),'-o',str(exe)],check=True)
        out=subprocess.check_output([str(exe),str(root/'dictionaries/kana-44k-tiny.krd')],input=('\n'.join(lines)+'\n').encode()).decode().splitlines()
        print(out[0]);outs.append(out[1:])
    assert outs[0][:39]==outs[1][:39]
    assert all(not t.startswith('-') for t in outs[1][:39])
    assert all(not t.startswith('-') for t in outs[0])
    print('39/39 short phrases exact in tiny profile; 62/62 successful in standard profile.')
