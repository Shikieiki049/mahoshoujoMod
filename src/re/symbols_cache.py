import json, struct, pefile
EXE = "work/cab/Dredgers.exe"
f = open(EXE, "rb").read()
pe = pefile.PE(EXE, fast_load=True)
BASE = pe.OPTIONAL_HEADER.ImageBase
def va2o(v):
    try: return pe.get_offset_from_rva(v - BASE)
    except Exception: return None
syms = {int(k, 16): v for k, v in json.load(open("research/syms.json")).items()}
byname = {v: k for k, v in syms.items()}
def cstr(v):
    o = va2o(v)
    if o is None or o >= len(f): return None
    e = f.find(b"\0", o)
    if e - o > 120 or e == o: return None
    try:
        s = f[o:e].decode("utf8")
        return s if s.isprintable() else None
    except Exception: return None
