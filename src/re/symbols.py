"""Build symbol tables for inner Dredgers.exe: gml scripts/events, builtins, strings."""
import struct, re, json, pefile
EXE = "work/cab/Dredgers.exe"
f = open(EXE, "rb").read()
pe = pefile.PE(EXE, fast_load=True)
BASE = pe.OPTIONAL_HEADER.ImageBase
def va2o(v): return pe.get_offset_from_rva(v - BASE)
def o2va(o): return pe.get_rva_from_offset(o) + BASE
def cstr(v):
    try: o = va2o(v)
    except Exception: return None
    if o is None: return None
    e = f.find(b"\0", o)
    if e - o > 200: return None
    s = f[o:e]
    try: return s.decode("utf8")
    except Exception: return None
syms = {}
# script/event table
p = 0xED84AC
while True:
    a, b = struct.unpack_from("<II", f, p)
    n = cstr(a) if a else None
    if not n or not n.startswith("gml_"): break
    syms[b] = n; p += 8
nscr = len(syms)
# builtins: push imm8; push func; push name; call X
call_target = None
o = 0xb5762d - 0xc + 0  # around instance_create
builtins = {}
for m in re.finditer(rb"\x6a(.)\x68(....)\x68(....)\xe8(....)", f[0x400:0xd98c00], re.S):
    func = struct.unpack("<I", m.group(2))[0]; nm = cstr(struct.unpack("<I", m.group(3))[0])
    if nm and re.fullmatch(r"[a-z_0-9A-Z]+", nm) and 0x401000 <= func < 0x1200000:
        builtins.setdefault(nm, func)
for nm, fn in builtins.items(): syms.setdefault(fn, "B_" + nm)
print("scripts/events", nscr, "builtins", len(builtins))
json.dump({hex(k): v for k, v in syms.items()}, open("research/syms.json", "w"), indent=0)
