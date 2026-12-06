"""Girl race sprites (DredMod): the base girl plus the four magical-girl costumes, in the layout of human_spr.

human_spr has 21 frames, 16x16, origin (8, 15):
  0 front, 1 back, 2 attack (arm out to the right), 3 crouch
  4-7 the same four, wounded (blood)          8-10 skeleton (front, back, attack), 11 bone pile
  12-15 armour masks of 0-3 (the game paints worn armour through these colour keys)
  16 dressed front (the character-creation tile draws this frame), 17 its mask, 18-20 bow / dressed poses
Each girl is hand-placed pixels (front frame) with the other poses derived from it. The skeleton frames are the human ones.
The armour masks are empty: the chibi body would not fit the human armour, and the outfit is the point.
Style: like the game's own people, no black outline, darker shade on the edges, light from the top left.
"""
import os
from PIL import Image

W = H = 16
REF = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "research", "sprites", "ref")

SKIN = {"S": (244, 206, 172), "s": (206, 152, 122), "e": (44, 28, 44), "b": (240, 150, 152)}

GIRLS = {
    # plain girl: brown hair to the shoulders, school uniform (white blouse, red ribbon, navy pleated skirt)
    "girl_spr": dict(
        pal={"o": (58, 32, 20), "H": (132, 82, 46), "h": (94, 56, 32), "i": (184, 126, 72), "E": (112, 70, 44),
             "W": (240, 240, 246), "w": (184, 188, 206), "R": (212, 46, 58), "r": (150, 28, 44),
             "A": (60, 66, 112), "a": (36, 38, 70), "k": (46, 32, 30)},
        front=[
            "................",
            "......oooo......",
            "....ooHiiHoo....",
            "...oHHiiHHHHo...",
            "...oHHHHHHHHo...",
            "...hHHSHHSHHh...",
            "...hHSeSSeSHh...",
            "...hHbESSEbHh...",
            "...hH.sSSs.Hh...",
            "....hWWRRWWh....",
            "....SwWrrWwS....",
            "....saAAAAas....",
            "...aAAaAAaAAa...",
            ".....SS..SS.....",
            ".....WW..WW.....",
            ".....kk..kk.....",
        ]),
    # Madoka: short pink twin tails tied with big red ribbons, pink-and-white frilled dress, white socks, pink shoes
    "girl_madoka_spr": dict(
        pal={"o": (150, 54, 102), "H": (246, 150, 190), "h": (212, 102, 152), "i": (255, 212, 232), "E": (214, 66, 132),
             "W": (255, 244, 250), "w": (226, 186, 210), "R": (222, 42, 66), "r": (150, 24, 46),
             "A": (238, 122, 172), "a": (186, 72, 126)},
        front=[
            "................",
            "......oooo......",
            "....ooHiiHoo....",
            "..RoHHiiHHHHoR..",
            ".RRoHHHHHHHHoRR.",
            ".hHhHHSHHSHHhHh.",
            ".hHhHSeSSeSHhHh.",
            "..hhHbESSEbHhh..",
            "..h.H.sSSs.H.h..",
            ".....AWRRWA.....",
            "....SAWWWWAS....",
            "....SaAAAAaS....",
            "...aAWAWWAWAa...",
            "...wWWwWWwWWw...",
            ".....Ww..Ww.....",
            ".....aA..aA.....",
        ]),
    # Nanoha: auburn side tails with white ribbons, white barrier jacket with blue, red bow, gold jewel, long skirt
    "girl_nanoha_spr": dict(
        pal={"o": (96, 46, 22), "H": (186, 104, 54), "h": (138, 72, 36), "i": (226, 156, 94), "E": (66, 92, 190),
             "W": (248, 248, 254), "w": (190, 196, 218), "R": (226, 42, 54), "Y": (246, 204, 84),
             "B": (64, 96, 200), "b": (40, 56, 136)},
        front=[
            "................",
            "......oooo......",
            "....ooHiiHoo....",
            "..WoHHiiHHHHoW..",
            "..hoHHHHHHHHoh..",
            "..HhHHSHHSHHhH..",
            "..HhHSeSSeSHhH..",
            "..hhHbESSEbHhh..",
            "..h.hHsSSsHh.h..",
            "..h..WBRRBW..h..",
            "....SWWYYWWS....",
            "....SBWWWWBS....",
            "....WWwWWwWW....",
            "...WWwWWWWwWW...",
            "...BBBBBBBBBB...",
            ".....bb..bb.....",
        ]),
    # Homura (magical-girl outfit): long straight black hair to the waist with blunt bangs and a black hair band,
    # violet eyes, white-lavender jacket with a dark grey collar and a purple diamond at the throat,
    # grey pleated skirt, black tights, dark shoes
    "girl_homura_spr": dict(
        pal={"o": (10, 8, 14), "H": (36, 32, 46), "h": (20, 18, 28), "i": (92, 86, 118), "k": (88, 76, 116),
             "E": (150, 96, 214), "P": (168, 84, 226), "p": (110, 50, 160),
             "W": (236, 232, 244), "w": (186, 180, 204), "G": (72, 68, 88),
             "A": (156, 154, 170), "a": (110, 108, 126), "l": (28, 24, 34), "L": (52, 46, 62), "d": (16, 12, 20)},
        front=[
            "................",
            "......oooo......",
            "....ooHiiHoo....",
            "...okkkkkkkko...",
            "...oHHiHHiHHo...",
            "..ohHHHHHHHHho..",
            "..oHHSeSSeSHHo..",
            "..oHHbESSEbHHo..",
            "..oHh.sSSs.hHo..",
            "..oHhGWPPWGhHo..",
            "..oHSwWWWWwSHo..",
            "..ohSGwWWwGSho..",
            "..oh.aAAAAa.ho..",
            "...haAaAAaAah...",
            ".....lL..Ll.....",
            ".....dd..dd.....",
        ]),
    # Fate: very long blonde twin tails with black ribbons, black barrier jacket with red, white cape
    "girl_fate_spr": dict(
        pal={"o": (176, 126, 40), "H": (252, 222, 126), "h": (218, 176, 78), "i": (255, 246, 200), "E": (196, 40, 54),
             "W": (240, 240, 246), "w": (174, 174, 196), "R": (210, 42, 54), "r": (146, 26, 40),
             "A": (44, 40, 56), "a": (24, 20, 32), "k": (28, 24, 34)},
        front=[
            "................",
            "......oooo......",
            "....ooHiiHoo....",
            "..koHHiiHHHHok..",
            ".hkoHHHHHHHHokh.",
            ".HhhHHSHHSHHhhH.",
            ".HHhHSeSSeSHhHH.",
            ".HHhHbESSEbHhHH.",
            ".HhhH.sSSs.HhhH.",
            ".HH.wAArrAAw.HH.",
            ".hH.WSAAAASW.Hh.",
            ".HH.WRAAAARW.HH.",
            ".Hh.wAaAAaAw.hH.",
            ".hH..wSS.SSw.Hh.",
            ".H....kk.kk..H..",
            "......kk.kk.....",
        ]),
}

HAIR = set("Hhi")


def _grid(rows):
    assert len(rows) == H and all(len(r) == W for r in rows), [len(r) for r in rows]
    return [list(r) for r in rows]


def _back(g, name):
    """Seen from behind: the face is hair, the front details are cloth; Fate shows her cape, Homura her hair."""
    b = [r[:] for r in g]
    for y in range(4, 9):
        for x in range(W):
            if b[y][x] in "SseEbP": b[y][x] = "h" if b[y][x] == "s" else "H"
    for y in range(9, 12):
        for x in range(5, 11):
            if b[y][x] in "RrYPB":
                n = next((b[y][xx] for xx in (x - 1, x + 1, x - 2, x + 2) if 0 <= xx < W and b[y][xx] not in "RrYPB.S"), "W")
                b[y][x] = n
    if name == "girl_fate_spr":   # the white cape covers the back down to the knees
        for y in range(9, 14):
            for x in range(4, 12):
                if b[y][x] != ".": b[y][x] = "w" if x in (4, 11) else "W"
    if name == "girl_sayaka_spr":   # Sayaka's iconic white waist-cape covers her back
        for y in range(9, 14):
            for x in range(4, 12):
                if b[y][x] != ".": b[y][x] = "w" if x in (4, 11) else "W"
    if name == "girl_homura_spr":   # long hair down the back, from the band to the skirt
        for y in range(4, 12):
            for x in range(4, 12):
                b[y][x] = "h" if x in (4, 11) else "H"
    return b


def _attack(g):
    """Right arm held out (casting / striking), as in human frame 2."""
    a = [r[:] for r in g]
    for y in range(9, 13):
        for x in range(10, W):
            if a[y][x] in "Ss":
                a[y][x] = "." if x + 1 >= W or a[y][x + 1] in ".Hhiko" else a[y][x - 1]
    cloth = next((a[10][x] for x in (10, 9) if a[10][x] not in ".Ss"), "W")
    a[10][11] = cloth; a[10][12] = cloth; a[10][13] = "S"; a[10][14] = "S"; a[11][14] = "s"
    return a


def _crouch(g):
    """Kneeling, as in human frame 3: the upper body four pixels lower over a spread skirt."""
    c = [["."] * W for _ in range(H)]
    for y in range(1, 12):
        if y + 4 < H: c[y + 4] = g[y][:]
    skirt = next((g[12][x] for x in (7, 8, 6, 9) if g[12][x] not in ".Ss"), "A")
    dark = {"A": "a", "W": "w", "B": "b"}.get(skirt, skirt)
    for y, (x0, x1) in ((13, (4, 12)), (14, (3, 13)), (15, (3, 13))):
        for x in range(x0, x1):
            if c[y][x] in ".SsWwlLk" or y >= 14: c[y][x] = dark if x in (x0, x1 - 1) or y == 15 else skirt
    return c


def _img(g, pal):
    full = dict(SKIN); full.update(pal)
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); px = im.load()
    for y in range(H):
        for x in range(W):
            k = g[y][x]
            if k == ".": continue
            col = full.get(k)
            assert col is not None, "no colour for %r" % k
            px[x, y] = col + (255,)
    return im


def _ref(i):
    return Image.open(os.path.join(REF, "human_spr_%d.png" % i)).convert("RGBA")


def _wounded(base, i):
    """Blood where the wounded human frame (4+i) has it and the plain one (i) has not."""
    hp, hw = _ref(i).load(), _ref(4 + i).load()
    out = base.copy(); px = out.load()
    for y in range(H):
        for x in range(W):
            r, g, b, a = hw[x, y]
            if a and r > 140 and g < 90 and hp[x, y][:3] != (r, g, b) and px[x, y][3] and (x * 3 + y) % 4 < 2:
                px[x, y] = (r, g, b, 255)
    return out


def _empty():
    return Image.new("RGBA", (W, H), (0, 0, 0, 0))


def frames(name):
    d = GIRLS[name]; g = _grid(d["front"]); pal = d["pal"]
    poses = [_img(p, pal) for p in (g, _back(g, name), _attack(g), _crouch(g))]
    out = list(poses)                                   # 0-3
    out += [_wounded(poses[i], i) for i in range(4)]    # 4-7
    out += [_ref(i) for i in range(8, 12)]              # 8-10 skeleton, 11 bones
    out += [_empty() for i in range(12, 16)]            # 12-15 armour masks: none, the outfit is what you see
    out += [poses[0], _empty(), poses[0], poses[2], poses[2]]   # 16 dressed front (menu tile), 17 its mask, 18-20
    assert len(out) == 21
    return out


GIRL_NAMES = list(GIRLS)
_cache = {}


def _frame(name, k):
    if name not in _cache: _cache[name] = frames(name)
    return _cache[name][k]


GIRL_SPRITES = [(n, [(lambda n=n, k=k: _frame(n, k)) for k in range(21)]) for n in GIRL_NAMES]

# Sayaka Miki: short sky-blue bob with gold hairclip, white collar & cape, royal-blue corset, asymmetrical skirt, navy boots
GIRLS["girl_sayaka_spr"] = dict(
    pal={"o": (30, 62, 116), "H": (88, 168, 236), "h": (54, 118, 190), "i": (166, 222, 255), "E": (42, 112, 206),
         "Y": (248, 208, 92), "W": (246, 248, 254), "w": (184, 196, 220),
         "A": (48, 98, 196), "a": (28, 60, 134), "k": (26, 40, 84)},
    front=[
        "................",
        "......oooo......",
        "....ooHiiHoo....",
        "...oHHiiHYHHo...",
        "...oHHHHHHHHo...",
        "...hHHSHHSHHh...",
        "...hHSeSSeSHh...",
        "...hhbESSEbhh...",
        "....h.sSSs.h....",
        "....wWWAAWWw....",
        "...WWSAAAASWW...",
        "...WWsAYYAsWW...",
        "...w.WWAAWW.w...",
        "....wW.SS.Ww....",
        ".....aa..aa.....",
        ".....kk..kk.....",
    ],
)
SAYAKA_GIRL_SPRITES = [("girl_sayaka_spr", [(lambda k=k: _frame("girl_sayaka_spr", k)) for k in range(21)])]

if __name__ == "__main__":
    import sys
    Z = 8; show = [0, 1, 2, 3, 4, 16]
    sheet = Image.new("RGBA", (len(show) * (W + 2) * Z + 8, len(GIRL_NAMES) * (H + 2) * Z + 8), (58, 54, 64, 255))
    for r, n in enumerate(GIRL_NAMES):
        fs = frames(n)
        for c, k in enumerate(show):
            sheet.alpha_composite(fs[k].resize((W * Z, H * Z), Image.NEAREST), (4 + c * (W + 2) * Z, 4 + r * (H + 2) * Z))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else "girls_preview.png")
