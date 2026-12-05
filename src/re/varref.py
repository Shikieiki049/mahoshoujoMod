"""List functions that touch a YYC instance variable slot: finds `mov dword ptr [esp], <slot>` (c7 04 24 imm32)
and `add reg, slot*16` patterns in the dumped image, grouped by enclosing symbol."""
import sys, struct, bisect, collections
sys.path.insert(0, "src/re")
from symbols_cache import *
def o2va(o):
    try: return pe.get_rva_from_offset(o) + BASE
    except Exception: return None
slot = int(sys.argv[1], 0)
starts = sorted(syms.keys())
cnt = collections.Counter()
for pat in (b"\xc7\x04\x24" + struct.pack("<I", slot),):
    j = f.find(pat)
    while j >= 0:
        va = o2va(j)
        if va:
            k = bisect.bisect_right(starts, va) - 1
            cnt[syms[starts[k]] if k >= 0 else "?"] += 1
        j = f.find(pat, j + 1)
for n, c in cnt.most_common(): print(c, n)
