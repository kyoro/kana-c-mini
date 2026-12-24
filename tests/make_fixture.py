from dict_builder import Entry, DictBlob, ConnMatrix, UnkDict, UnkEntry, CharProperty
import struct
from pathlib import Path
words = [
    ("今日","キョウ","キョー"), ("は","ハ","ワ"), ("良い","ヨイ","ヨイ"),
    ("天気","テンキ","テンキ"), ("です","デス","デス"),
    ("東京","トウキョウ","トーキョー"), ("へ","ヘ","エ"),
    ("出張","シュッチョウ","シュッチョー"), ("します","シマス","シマス"),
    ("漢字","カンジ","カンジ"), ("を","ヲ","オ"), ("読む","ヨム","ヨム"),
    ("日本語","ニホンゴ","ニホンゴ"), ("テスト","テスト","テスト"),
    ("山","ヤマ","ヤマ"), ("川","カワ","カワ"),
]
pos=("名詞","一般","*","*","*","*")
entries=[Entry(s,0,0,0,pos,0,s,r,p,"0/1","*") for s,r,p in words]
# default one-character unknown category; high cost so known words win
info=struct.pack("<I",1 | (1<<26))*65535
prop=CharProperty(["DEFAULT"],info)
unk=UnkDict([UnkEntry("DEFAULT",0,0,10000,"名詞,一般,*,*,*,*,*")])
blob=DictBlob.build(entries,ConnMatrix(1,1,b"\0\0"),prop,unk).to_bytes()
Path(__file__).with_name("fixture.bin").write_bytes(blob)

import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from pack_dict import pack
Path(__file__).with_name("fixture.krd").write_bytes(pack(blob))
