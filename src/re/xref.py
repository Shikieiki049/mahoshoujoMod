"""Find code that references a C string (exact) in the dumped image: prints VA of the string and every
instruction that uses it as an immediate, with the enclosing symbol (nearest preceding known function)."""
import sys, struct, bisect
sys.path.insert(0, "src/re")
from symbols_cache import *
s = sys.argv[1].encode() + b"\0"
hits = []
i = f.find(s)
while i >= 0:
    if i == 0 or f[i - 1] == 0: hits.append(i)
    i = f.find(s, i + 1)
def o2va(o):
    try: return pe.get_rva_from_offset(o) + BASE
    except Exception: return None
starts = sorted(syms.keys())
for o in hits:
    va = o2va(o) if "o2va" in globals() else None
    if va is None:
        continue
    print("string at %08x" % va)
    pat = struct.pack("<I", va)
    j = f.find(pat)
    while j >= 0:
        cva = o2va(j)
        k = bisect.bisect_right(starts, cva) - 1
        print("  ref %08x in %s" % (cva, syms[starts[k]] if k >= 0 else "?"))
        j = f.find(pat, j + 1)
