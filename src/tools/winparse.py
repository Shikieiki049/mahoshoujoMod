"""Minimal GMS1.4 (bytecode 16) data.win reader: lists chunks and named resources."""
import struct, sys, json
class Win:
    def __init__(s, path):
        s.d = open(path, "rb").read()
        assert s.d[:4] == b"FORM"
        s.ch = {}
        p = 8
        while p < len(s.d):
            n = s.d[p:p+4].decode(); ln = s.u32(p+4); s.ch[n] = (p+8, ln); p += 8+ln
    def u32(s, p): return struct.unpack_from("<I", s.d, p)[0]
    def i32(s, p): return struct.unpack_from("<i", s.d, p)[0]
    def str(s, p): return s.d[p:p+s.u32(p-4)].decode("utf8", "replace") if p else None
    def plist(s, p):
        n = s.u32(p); return [s.u32(p+4+4*i) for i in range(n)]
    def chunk_list(s, name): return s.plist(s.ch[name][0])
    def names(s, name): return [s.str(s.u32(e)) for e in s.chunk_list(name)]
    def sprites(s):
        out = []
        for e in s.chunk_list("SPRT"):
            nm = s.str(s.u32(e)); w, h = s.u32(e+4), s.u32(e+8)
            # skip: l r b t transparent smooth preload bboxmode sepmasks originx originy
            q = e+4*14
            if s.i32(q) == -1:  # GMS2-style special; not expected
                q += 4
            nframes = s.u32(q)
            frames = [s.u32(q+4+4*i) for i in range(nframes)]
            out.append(dict(name=nm, w=w, h=h, ox=s.i32(e+4*12), oy=s.i32(e+4*13), frames=frames))
        return out
    def tpag(s, p):
        x,y,w,h,tx,ty,tw,th,bw,bh,tex = struct.unpack_from("<HHHHHHHHHHH", s.d, p)
        return dict(x=x,y=y,w=w,h=h,tx=tx,ty=ty,tw=tw,th=th,bw=bw,bh=bh,tex=tex)
    def textures(s):
        out = []
        for e in s.chunk_list("TXTR"):
            off = s.u32(e+4)
            png = s.d[off:]
            # PNG ends with IEND chunk
            end = png.find(b"IEND") + 8
            out.append(png[:end])
        return out
    def shaders(s):
        out = []
        for e in s.chunk_list("SHDR"):
            nm = s.str(s.u32(e)); typ = s.u32(e+4)
            out.append(dict(name=nm, type=typ, glsles_vs=s.str(s.u32(e+8)), glsles_fs=s.str(s.u32(e+12)),
                            glsl_vs=s.str(s.u32(e+16)), glsl_fs=s.str(s.u32(e+20)),
                            hlsl9_vs=s.str(s.u32(e+24)), hlsl9_fs=s.str(s.u32(e+28))))
        return out
if __name__ == "__main__":
    w = Win(sys.argv[1]); out = sys.argv[2]
    import os; os.makedirs(out, exist_ok=True)
    res = {}
    for c in ["SOND","SPRT","BGND","SCPT","SHDR","FONT","OBJT","ROOM","AGRP","EXTN"]:
        try: res[c] = w.names(c)
        except Exception as ex: res[c] = "ERR %s" % ex
    for c, l in res.items():
        open(os.path.join(out, c + ".txt"), "w", encoding="utf8").write("\n".join(map(str, l)) if isinstance(l, list) else l)
        print(c, len(l) if isinstance(l, list) else l)
    sp = w.sprites()
    from collections import Counter
    print("sprite sizes", Counter((x["w"], x["h"]) for x in sp).most_common(8))
    open(os.path.join(out, "SPRT_detail.json"), "w").write(json.dumps(sp))
    tx = w.textures(); print("textures", len(tx), [len(t) for t in tx])
    for i, t in enumerate(tx): open(os.path.join(out, "tex%d.png" % i), "wb").write(t)
    sh = w.shaders()
    for x in sh:
        for k in ("glsles_vs","glsles_fs","hlsl9_vs","hlsl9_fs"):
            open(os.path.join(out, "shader_%s_%s.txt" % (x["name"], k)), "w", encoding="utf8").write(x[k] or "")
    print("shaders", [x["name"] for x in sh])
