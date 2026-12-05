"""Functions that call the given VA directly (E8 rel32), grouped by enclosing symbol. Usage: callers.py 0xVA [...]"""
import sys, struct, bisect, collections
sys.path.insert(0, "src/re")
from symbols_cache import *
starts = sorted(syms.keys())
sec = [s for s in pe.sections if s.Name.startswith(b".text")][0]
base = sec.VirtualAddress + BASE; data = sec.get_data()
for a in sys.argv[1:]:
    t = int(a, 0); cnt = collections.Counter()
    for i in range(len(data) - 5):
        if data[i] == 0xE8 and (base + i + 5 + struct.unpack_from("<i", data, i + 1)[0]) & 0xFFFFFFFF == t:
            k = bisect.bisect_right(starts, base + i) - 1; cnt[syms[starts[k]] if k >= 0 else "?"] += 1
    print(hex(t), dict(cnt))
