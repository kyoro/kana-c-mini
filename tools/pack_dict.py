#!/usr/bin/env python3
"""Convert upstream K1D1 v2 (records or rec5) to KRD1 v1, preserving the
exact order, costs, context IDs, unknown-word categories, and read/pron moras.
Only the reading-specific dictionary needs to be redistributed."""
import argparse, hashlib, struct
from pathlib import Path

def sections(blob):
    magic,ver,n=struct.unpack_from('<4sHH',blob)
    if magic!=b'K1D1' or ver!=2: raise ValueError("expected K1D1 v2")
    out={}
    for i in range(n):
        name,off,ln=struct.unpack_from('<8sII',blob,8+16*i)
        if off<8+16*n or off+ln>len(blob): raise ValueError("bad section")
        name=name.rstrip(b'\0').decode('ascii')
        if name in out: raise ValueError("duplicate section")
        out[name]=blob[off:off+ln]
    return out

def fmt_blob(parts):
    n=len(parts); pos=(8+16*n+15)&~15
    head=bytearray(struct.pack('<4sHH',b'KRD1',1,n)); body=bytearray()
    for name,data in parts.items():
        pad=(-pos)%16; body.extend(b'\0'*pad); pos+=pad
        head.extend(struct.pack('<8sII',name.encode(),pos,len(data)))
        body.extend(data);pos+=len(data)
    head.extend(b'\0'*((-len(head))%16))
    return bytes(head+body)

def pack(raw, index=True):
    src=sections(raw)
    oldclasses=src['classes']; nc=struct.unpack_from('<I',oldclasses)[0]
    rec5='rec5' in src
    stride=10 if rec5 else 8
    clsmap=[]; pairs={}; newclasses=bytearray()
    for i in range(nc):
        lc,rc=struct.unpack_from('<HH',oldclasses,4+i*stride)
        pair=(lc,rc)
        if pair not in pairs:
            pairs[pair]=len(pairs);newclasses+=struct.pack('<HH',*pair)
        clsmap.append(pairs[pair])
    records=src['rec5' if rec5 else 'records']
    rsize=5 if rec5 else 9
    if len(records)%rsize: raise ValueError("bad records length")
    count=len(records)//rsize
    pool=src['pool'];pos=0; reads={}; newpool=bytearray(); packed=[]
    for i in range(count):
        r=records[i*rsize:(i+1)*rsize]
        if rec5:
            cost,word=struct.unpack_from('<hH',r)
            cid=word&4095;pl=((word>>12)&15)|((r[4]&1)<<4);el=(r[4]>>1)&63
            flags=oldclasses[4+cid*stride+9]
        else:
            cid,cost=struct.unpack_from('<Hh',r);flags,pl,el=r[6:9]
        if cid>=nc or pos+pl+el>len(pool):raise ValueError("bad record")
        pron=pool[pos:pos+pl];ex=pool[pos+pl:pos+pl+el];pos+=pl+el
        j=0
        if not flags&1:
            if len(ex)<2:raise ValueError("bad orig")
            j=4 if ex[0]==1 else 2+ex[1]
        if j>len(ex):raise ValueError("bad extra")
        if flags&2:
            read=pron
        else:
            if j>=len(ex):raise ValueError("bad read")
            ln=ex[j];read=ex[j+1:j+1+ln]
            if len(read)!=ln:raise ValueError("bad read length")
        # Per-record pronunciation and reading remain byte-identical; dedup
        # the pair, not the entry (Viterbi tie order is unchanged).
        pair=(pron,read)
        off=reads.get(pair)
        if off is None:
            off=len(newpool);reads[pair]=off
            newpool+=bytes((len(pron),255 if pron==read else len(read)))+pron
            if pron!=read:
                if len(read)==255:raise ValueError("reserved length")
                newpool+=read
        packed.append((cost,clsmap[cid],off))
    if pos!=len(pool) or sum(src['counts'])!=count:raise ValueError("record/pool mismatch")
    # Dynamic class bits + pool offset: 3..5 bytes total after the cost;
    # typically four bytes for 44k/135k and larger official dictionaries.
    bits=max(1,(len(pairs)-1).bit_length())
    width=max(1,(bits+max(1,(len(newpool)-1).bit_length())+7)//8)
    if width>5:raise ValueError("compact record overflow")
    rec=bytearray()
    for cost,cls,off in packed:
        rec+=struct.pack('<h',cost)+((off<<bits)|cls).to_bytes(width,'little')
    out={k:src[k] for k in ('keytab','keyesc','moratab','louds','counts','surfck','termck') if k in src}
    out['rmeta']=struct.pack('<IBBH',count,bits,width,0)
    out['rrec']=rec;out['rclass']=newclasses;out['rpool']=newpool
    for k in ('matrix','matrixa','matrixc'):
        if k in src:out[k]=src[k]
    if 'charr' in src:out['charr']=src['charr']
    elif 'char' in src:
        # Exact range encoding of BMP table as upstream charr.
        raw=src['char']; ncat=struct.unpack_from('<I',raw)[0]; start=4+32*ncat
        vals={};runs=[];prev=None
        for cp,(v,) in enumerate(struct.iter_unpack('<I',raw[start:])):
            if v!=prev:
                if v not in vals:vals[v]=len(vals)
                runs.append((cp<<12)|vals[v]);prev=v
        out['charr']=struct.pack('<II',ncat,len(runs))+raw[4:start]+b''.join(struct.pack('<I',v) for v in vals)+b''.join(struct.pack('<I',v) for v in runs)
    # Retain unknown-entry IDs, costs and category names, remove unused feature text.
    if 'unk' in src:
        old=src['unk'];un=struct.unpack_from('<I',old)[0];p=4
        new=bytearray(struct.pack('<I',un))
        for _ in range(un):
            new+=old[p:p+6];p+=6
            end=old.index(0,p);new+=old[p:end+1]+b'\0';p=old.index(0,end+1)+1
        if p!=len(old):raise ValueError("bad unk")
        out['unk']=new
    # Mora offsets are tiny and used for every output character: always kept.
    if not index:
        b=out['moratab'];offsets=[0]+[i+1 for i,c in enumerate(b[:-1]) if c==0]
        out['moff']=b''.join(struct.pack('<H',i) for i in offsets)
    if index:
        # Flash-only O(log n) forward UTF-8 lookup and O(1) reverse lookup.
        allkeys=[]; tables=[]
        for k in ('keytab','keyesc','moratab'):
            b=out[k];p=0;offsets=[]
            while p<len(b):
                offsets.append(p);end=b.index(0,p)
                if k!='moratab':
                    off=len(offsets)-1
                    c=b[p:end].decode('utf-8')
                    if len(c)!=1:raise ValueError("key not one codepoint")
                    allkeys.append((ord(c),off|(0x8000 if k=='keyesc' else 0)))
                p=end+1
            if len(b)>65535 or len(offsets)>=32768:raise ValueError("index overflow")
            out[{'keytab':'koff','keyesc':'eoff','moratab':'moff'}[k]]=b''.join(struct.pack('<H',i) for i in offsets)
        out['kindex']=b''.join(struct.pack('<IH',cp,tag) for cp,tag in sorted(allkeys))
    result=fmt_blob(out)
    print(f"{count:,} entries, {len(pairs):,} context pairs, {len(reads):,} unique reading pairs, {2+width} B/record")
    print(f"{len(src['pool']):,} -> {len(newpool):,} pool bytes; {len(result):,} bytes total")
    return result

def main():
    p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('output',type=Path)
    p.add_argument('--no-index',action='store_true',help='smallest Flash footprint, no character index')
    a=p.parse_args()
    if a.output.exists():p.error('output already exists')
    blob=pack(a.input.read_bytes(),not a.no_index)
    a.output.write_bytes(blob);print('SHA256',hashlib.sha256(blob).hexdigest())
if __name__=='__main__':main()
