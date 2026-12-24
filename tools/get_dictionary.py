#!/usr/bin/env python3
"""Download only the selected upstream dictionary (not TTS model weights)."""
import argparse
import hashlib
import pathlib
import tempfile
import urllib.request

ASSETS = {
"1mb": ("k1-dict-44000-2mb.bin", 977456, "cd1ed65241600b29ced9fde627b1543d93f5f5c0cd5297a4dba42d3f01d8806a"),
"3mb": ("k1-dict-135000-4mb.bin", 3006656, "5010ed9fd100914333cb1f3b973f0fb2a5c746f5c14841f42beb08f3fb0dbc2c"),
"6.8mb": ("k1-dict-213000-8mb-m5.bin", 6797056, "284eb31a4699598ffe885d1623a7215199ff610163c34ded959b0baa6cc7c925"),
"7.1mb": ("k1-dict-228000-8mb.bin", 7123088, "5776982417fb8435cd9509ba2ffa6fe62d62a0e47e1aaa3eb838ced6ed1fe399"),
"13.7mb": ("k1-dict-438750.bin", 13702320, "f162c922074d76817298b34d8a8fd35f7d195f38540303485a76c956b5d84877"),
}
BASE="https://github.com/ayutaz/sanoTTS-jp/releases/download/v1.2.0/"
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("size",choices=ASSETS,default="1mb",nargs="?")
    ap.add_argument("--output",type=pathlib.Path,default=pathlib.Path("dict.bin"))
    a=ap.parse_args()
    file,size,sha=ASSETS[a.size]
    a.output.parent.mkdir(parents=True,exist_ok=True)
    notice=a.output.parent / "NOTICE-dictionary.txt"
    if a.output.exists() or notice.exists():
        ap.error("output or NOTICE-dictionary.txt already exists; choose an empty directory")
    with tempfile.TemporaryDirectory(dir=a.output.parent) as tmp:
        p=pathlib.Path(tmp)/file
        urllib.request.urlretrieve(BASE+file,p)
        b=p.read_bytes()
        if len(b)!=size or hashlib.sha256(b).hexdigest()!=sha or b[:4]!=b"K1D1":
            raise RuntimeError("dictionary verification failed")
        pn=pathlib.Path(tmp)/notice.name
        urllib.request.urlretrieve(BASE+notice.name,pn)
        pn.rename(notice)
        p.rename(a.output)
    print(f"{a.output}: {size} bytes, verified SHA256 {sha}")
    print(f"Dictionary license notice: {notice}")
if __name__=="__main__":main()
