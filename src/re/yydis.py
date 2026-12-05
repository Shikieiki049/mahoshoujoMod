import sys, json, struct, capstone
sys.path.insert(0, "src/re")
from symbols_cache import *
VN = {}
try:
    for l in open("research/varnames.txt", encoding="utf8"):
        a, b = l.split(" ", 1); VN[int(a)] = b.strip()
except Exception: pass
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
def dis(name, maxn=4000, quiet=False):
    a = byname.get(name) or byname.get("gml_Script_" + name) or int(name, 16)
    o = va2o(a)
    out = []
    for i, ins in enumerate(md.disasm(f[o:o+int(__import__("os").environ.get("YYW","0x20000"),0)], a)):
        if i > maxn: break
        line = "%08x %-6s %s" % (ins.address, ins.mnemonic, ins.op_str)
        ann = []
        for tok in ins.op_str.replace("[", " ").replace("]", " ").replace(",", " ").split():
            if tok.startswith("0x"):
                v = int(tok, 16)
                if v in syms: ann.append(syms[v])
                elif v > 0x400000:
                    s = cstr(v)
                    if s: ann.append(repr(s))
        import re as _re
        m = _re.match(r"mov\s+dword ptr \[esp\], (0x[0-9a-f]+|\d+)$", ins.mnemonic + " " + ins.op_str)
        if m and int(m.group(1), 0) in VN and int(m.group(1), 0) > 8: ann.append("var:" + VN[int(m.group(1), 0)])
        m = _re.match(r"add (e[a-d]x|e[sd]i|ebp), (0x[0-9a-f]+)$", ins.mnemonic + " " + ins.op_str)
        if m and int(m.group(2), 16) % 16 == 0 and int(m.group(2), 16) // 16 in VN: ann.append("var:" + VN[int(m.group(2), 16) // 16])
        if ann: line += "   ; " + " ".join(ann)
        out.append(line)
        if ins.mnemonic == "ret" and i > 3 and not quiet:
            pass
        if ins.mnemonic == "int3": break
    return out
if __name__ == "__main__":
    for l in dis(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 4000): print(l)
