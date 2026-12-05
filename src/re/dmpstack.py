"""Scan the thread stacks in a minidump (written by crash.cpp) for return addresses: exe code as static VAs
(0x400000-based, for yydis) and the DredMod DLL as dll+RVA. Usage: dmpstack.py file.dmp"""
import sys, struct
d = open(sys.argv[1], 'rb').read()
sig, ver, nstreams, dirrva = struct.unpack_from('<4sIII', d, 0)
streams = {}
for i in range(nstreams):
    t, size, rva = struct.unpack_from('<III', d, dirrva + i * 12); streams[t] = (size, rva)
mods = []
size, rva = streams[4]; n = struct.unpack_from('<I', d, rva)[0]
for i in range(n):
    o = rva + 4 + i * 108
    base, sz = struct.unpack_from('<QI', d, o); namerva = struct.unpack_from('<I', d, o + 20)[0]
    ln = struct.unpack_from('<I', d, namerva)[0]; name = d[namerva + 4:namerva + 4 + ln].decode('utf-16le')
    mods.append((base, sz, name.split(chr(92))[-1]))
def where(v):
    for b, s, nm in mods:
        if b <= v < b + s:
            if nm.lower().endswith('.exe'): return 'exe %x' % (v - b + 0x400000)
            if 'd3dx9' in nm.lower(): return 'dll+%x' % (v - b)
            return None
    return None
size, rva = streams[5]; nm = struct.unpack_from('<I', d, rva)[0]
ranges = [struct.unpack_from('<QII', d, rva + 4 + i * 16) for i in range(nm)]
size, rva = streams[3]; n = struct.unpack_from('<I', d, rva)[0]
for i in range(int(sys.argv[2]) if len(sys.argv) > 2 else n):
    o = rva + 4 + i * 48
    tid = struct.unpack_from('<I', d, o)[0]; sp = struct.unpack_from('<Q', d, o + 24)[0]
    rg = [r for r in ranges if r[0] <= sp < r[0] + r[1] + 0x200]
    if not rg: continue
    s0, sz, mr = rg[0]; out = []
    for k in range(max(0, sp - s0 - 0x100) & ~3, sz - 3, 4):
        v = struct.unpack_from('<I', d, mr + k)[0]; w = where(v)
        if w: out.append(w)
    print('thread %d sp %x: %d refs' % (tid, sp, len(out)))
    print('   ' + ' '.join(out[:100]))
