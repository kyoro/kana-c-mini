"""Exhaustively compare actual C entry decoder with upstream Python MoraCodec.
Arguments: K1D1 input, KRD1 output, shared C library.
All word costs/context IDs and both reading modes are checked, even entries
never encountered in the text corpus. No reference model or corpus needed."""
import ctypes as C,struct,sys
from pathlib import Path
from dict_builder import MoraCodec
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from pack_dict import sections

def main(old,new,libpath):
    s=sections(Path(old).read_bytes())
    table=s['moratab'].rstrip(b'\0').split(b'\0')
    codec=MoraCodec([x.decode() for x in table])
    lib=C.CDLL(str(Path(libpath).resolve()))
    lib.jdict_open.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t]
    lib.jdict_entry_conn.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint16),C.POINTER(C.c_uint16),C.POINTER(C.c_int16)]
    lib.jdict_entry_read.argtypes=[C.c_void_p,C.c_uint32,C.c_int,C.c_void_p,C.c_size_t]
    blob=Path(new).read_bytes(); buf=C.create_string_buffer(blob); d=(C.c_uint64*128)()
    assert lib.jdict_open(d,buf,len(blob))==0
    out=C.create_string_buffer(4096); lc=C.c_uint16();rc=C.c_uint16();wc=C.c_int16()
    oldclasses=s['classes'];p=0;max_len=0
    is5='rec5'in s;stride=10 if is5 else 8
    rec=s['rec5' if is5 else 'records'];rs=5 if is5 else 9
    for i in range(len(rec)//rs):
        if is5:
            cost,word,b=struct.unpack_from('<hHB',rec,rs*i);cid=word&4095
            pl=(word>>12)|((b&1)<<4);el=(b>>1)&63;fl=oldclasses[4+cid*stride+9]
        else:
            cid,cost,_,fl,pl,el=struct.unpack_from('<HhHBBB',rec,rs*i)
        l,r=struct.unpack_from('<HH',oldclasses,4+cid*stride)
        lib.jdict_entry_conn(d,i,C.byref(lc),C.byref(rc),C.byref(wc))
        assert (l,r,cost)==(lc.value,rc.value,wc.value),(i,'cost/contexts')
        pron=codec.decode(s['pool'][p:p+pl]);ex=s['pool'][p+pl:p+pl+el]
        j=0 if fl&1 else (4 if ex[0]==1 else 2+ex[1])
        read=pron if fl&2 else codec.decode(ex[j+1:j+1+ex[j]])
        for mode,value in enumerate((read,pron)):
            expected=value.replace(':','').encode()
            n=lib.jdict_entry_read(d,i,mode,out,len(out))
            assert n==len(expected) and out.raw[:n]==expected,(i,mode,n,out.value,expected)
            max_len=max(max_len,n)
        p+=pl+el
    assert p==len(s['pool'])
    print(Path(new).name, len(rec)//rs,'entries: exact costs, contexts, read and pron; max bytes',max_len)
if __name__=='__main__':main(*sys.argv[1:])
