"""Functions containing an `add <reg>, imm32` / any 4-byte immediate equal to the given value (e.g. 2D array
field offsets: field*32000). Grouped by enclosing symbol."""
import sys, struct, bisect, collections
sys.path.insert(0, "src/re")
from symbols_cache import *
def o2va(o):
    try: return pe.get_rva_from_offset(o) + BASE
    except Exception: return None
starts = sorted(syms.keys())
for a in sys.argv[1:]:
    v = int(a, 0); pat = struct.pack("<I", v); cnt = collections.Counter()
    j = f.find(pat)
    while j >= 0:
        op = f[j - 1]; op2 = f[j - 2]
        if op == 0x05 or (op2 == 0x81 and op & 0xF8 == 0xC0):   # add eax, imm / add r32, imm
            va = o2va(j)
            if va:
                k = bisect.bisect_right(starts, va) - 1
                cnt[syms[starts[k]] if k >= 0 else "?"] += 1
        j = f.find(pat, j + 1)
    print(hex(v), dict(cnt.most_common(30)))
