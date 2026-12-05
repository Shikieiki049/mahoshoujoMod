"""Extract the embedded FORM (data.win) from the inner Dredgers.exe."""
import struct, sys
f = open(sys.argv[1], "rb").read()
i = f.find(b"FORM")
while i != -1 and f[i+8:i+12] != b"GEN8": i = f.find(b"FORM", i + 1)
if i < 0: sys.exit("FORM not found")
n = struct.unpack_from("<I", f, i + 4)[0] + 8
open(sys.argv[2], "wb").write(f[i:i+n])
print("data.win: offset", i, "size", n)
