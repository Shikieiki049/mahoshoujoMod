"""Find functions that reference given C strings (push/mov imm32 of the string's VA)."""
import sys, struct, bisect, collections
sys.path.insert(0, "src/re")
from symbols_cache import *
def o2va(o):
    try: return pe.get_rva_from_offset(o) + BASE
    except Exception: return None
starts = sorted(syms.keys())
for s in sys.argv[1:]:
    pat = s.encode() + b"\0"
    j = f.find(b"\0" + pat)
    while j >= 0:
        va = o2va(j + 1)
        if va:
            imm = struct.pack("<I", va); cnt = collections.Counter(); k2 = f.find(imm)
            while k2 >= 0:
                v2 = o2va(k2)
                if v2:
                    k = bisect.bisect_right(starts, v2) - 1
                    cnt[(syms[starts[k]] if k >= 0 else "?")] += 1
                    print(s, hex(va), "ref at", hex(v2), syms[starts[k]] if k >= 0 else "?")
                k2 = f.find(imm, k2 + 1)
        j = f.find(b"\0" + pat, j + 1)
