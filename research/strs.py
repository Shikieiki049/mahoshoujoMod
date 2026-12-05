import re,sys
f=open("work/cab/Dredgers.exe","rb").read()
d=open("work/data.win","rb").read()
for src,nm in [(f,"exe"),(d,"win")]:
    for ext in [b"png",b"ini",b"sav",b"dat",b"txt"]:
        pat=rb"[A-Za-z0-9_@/. ]+[.]"+ext+rb"\b"
        print(nm,ext, sorted(set(m.group() for m in re.finditer(pat,src)))[:30])
