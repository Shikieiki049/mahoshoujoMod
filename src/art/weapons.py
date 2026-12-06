"""Exclusive weapons (DredMod): item icons / held sprites, same size, origin and diagonal pose as the
templates (staff 16x16 origin 4,12; bow / shield 16x16 origin 8,8; axe 24x24 origin 0,24, 2 frames,
frame 1 = swing glow). Hand-pixelled grids, 1px dark outline added automatically."""
from PIL import Image

PAL = {
    ".": None, "o": (20, 14, 18),
    "p": (92, 30, 70), "q": (158, 56, 116), "r": (222, 96, 166), "s": (247, 162, 206), "t": (255, 228, 242),
    "g": (130, 76, 36), "h": (174, 108, 55), "i": (255, 182, 72), "j": (255, 226, 150),
    "x": (100, 20, 34), "y": (190, 36, 52), "z": (255, 104, 104),
    "k": (89, 86, 82), "l": (192, 192, 192), "m": (240, 240, 240), "w": (255, 255, 255),
    "a": (40, 34, 44), "b": (66, 58, 74),                        # black / dark grey (Bardiche, Homura)
    "u": (62, 34, 96), "v": (112, 64, 168), "V": (170, 120, 226),  # purple (Homura)
    "e": (60, 120, 200), "c": (150, 220, 255),                     # blue / cyan
    "Y": (255, 246, 120), "L": (255, 255, 210),                    # lightning yellow
    "n": (54, 96, 44), "N": (96, 150, 70),                         # leaf green
}

def _img(rows):
    h, w = len(rows), len(rows[0]); c = [list(r.ljust(w, ".")) for r in rows]
    add = []
    for y in range(h):
        for x in range(w):
            if c[y][x] != ".": continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and c[yy][xx] not in (".", "o", "~"):
                    add.append((x, y)); break
    for x, y in add: c[y][x] = "o"
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            k = c[y][x]
            if k == "~": continue
            col = PAL[k]
            if col: im.putpixel((x, y), col + (255,))
    return im

def F(rows):
    f = lambda: _img(rows); return f

# ---------------- Raising Heart (staff, origin 4,12) ----------------
RH_DEVICE = [
    "................",
    "..........iii...",
    ".........ij.ji..",
    "........ij.yy.i.",
    "........i.yzy.i.",
    "........ii.yy.i.",
    ".........iiiii..",
    "........mjii....",
    ".......mlm......",
    "......mlm.......",
    ".....rlm........",
    "....mlr.........",
    "...mlm..........",
    "..mlm...........",
    "..lm............",
    "................",
]
RH_SHOOTING = [
    "...........s....",
    "..........iiis..",
    ".........ij.jis.",
    "........ij.yy.i.",
    "......s.i.yzy.i.",
    ".....s..ii.yy.i.",
    ".........iiiii..",
    "........mjii.s..",
    ".......mlm....s.",
    "......mlm.......",
    ".....rlm........",
    "....mlr.........",
    "...mlm..........",
    "..mlm...........",
    "..lm............",
    "................",
]
RH_EXCELION = [
    "...............t",
    ".............tsr",
    "...........jisr.",
    "..........ijyi..",
    ".........iyzyi..",
    ".......siiyyi...",
    "......s.iiii....",
    "........jii.....",
    ".......mlmr.....",
    "......mlm.......",
    ".....rlm........",
    "....mlr.........",
    "...mlm..........",
    "..mlm...........",
    "..lm............",
    "................",
]

# ---------------- Rose bow (bow, origin 8,8) ----------------
BOW_ROSE = [
    "................",
    "....rrrrq.......",
    "..rrssrrq.......",
    ".rr..ryq........",
    "..w..qyyn.......",
    "...w..qnq.......",
    "....w...qq...q..",
    ".....w...r..rrr.",
    "......w...r..rr.",
    ".......w...r..r.",
    "........w..r..r.",
    ".........w.r..r.",
    "..........wr.r..",
    "...........rr...",
    "............r...",
    "................",
]
BOW_GODDESS = [
    "..w.............",
    "..wwmmmmj.......",
    ".wmmttmmj.......",
    ".mm..mij........",
    "..t..jiij.......",
    "...t..jij.......",
    "....t...jj...j..",
    ".....t...m..mmm.",
    "......t...m..mm.",
    ".......t...m..m.",
    "........t..m..m.",
    ".........t.m..m.",
    "..........tm.m..",
    "...........mm..w",
    "............m.ww",
    "................",
]
BOW_DARK = [
    "................",
    "....aaaab.......",
    "..aabbaab.......",
    ".aa..byv........",
    "..V..vyyv.......",
    "...V..vuv.......",
    "....V...bb...b..",
    ".....V...a..aaa.",
    "......V...a..aa.",
    ".......V...a..a.",
    "........V..a..a.",
    ".........V.a..a.",
    "..........Va.a..",
    "...........aa...",
    "............a...",
    "................",
]

# ---------------- Homura shield (origin 8,8) ----------------
SH_BASE = [
    "................",
    ".....llllll.....",
    "...llmmmmmmll...",
    "..lmmvvvvvvmkl..",
    "..lmvjjjjjjvkl..",
    ".lmv.jVVVVj.vkl.",
    ".lmv..jVVj..vkl.",
    ".lmv...jj...vkl.",
    ".lmv...jj...vkl.",
    ".lmv..jVVj..vkl.",
    ".lmv.jVVVVj.vkl.",
    "..lkvjjjjjjvkl..",
    "..lkkvvvvvvkkl..",
    "...llkkkkkkll...",
    ".....llllll.....",
    "................",
]
SH_DARK = [
    "................",
    ".....bbbbbb.....",
    "...bbaaaaaabb...",
    "..baauuuuuuaab..",
    "..bauVVVVVVuab..",
    ".bau.VvvvvV.uab.",
    ".bau..VyyV..uab.",
    ".bau...yy...uab.",
    ".bau...yy...uab.",
    ".bau..VyyV..uab.",
    ".bau.VvvvvV.uab.",
    "..bauVVVVVVuab..",
    "..baauuuuuuaab..",
    "...bbaaaaaabb...",
    ".....bbbbbb.....",
    "................",
]
SH_REEL = [
    "................",
    ".....kkkkkk.....",
    "...kkllllllkk...",
    "..klla.ll.allk..",
    "..kl.a.ll.a.lk..",
    ".kll.......llk..",
    ".klaaa.vv.aaalk.",
    ".kl...vVVv...lk.",
    ".kl...vVVv...lk.",
    ".klaaa.vv.aaalk.",
    ".kll.......llk..",
    "..kl.a.ll.a.lk..",
    "..klla.ll.allk..",
    "...kkllllllkk...",
    ".....kkkkkk.....",
    "................",
]

# ---------------- Bardiche (axe, 24x24, origin 0,24; frame 1 = swing glow) ----------------
def _canvas(): return [["."] * 24 for _ in range(24)]
def _put(c, x, y, ch, over=True):
    if 0 <= x < 24 and 0 <= y < 24 and (over or c[y][x] == "."): c[y][x] = ch
def _diag(c, x0, y0, n, ch, w=1, over=True):   # a stroke up-right from (x0, y0), n steps, w pixels wide (to the right)
    for k in range(n):
        for j in range(w): _put(c, x0 + k + j, y0 - k, ch, over); _put(c, x0 + k + j, y0 - k - 1, ch, over) if j == w - 1 and False else None
def _rows(c): return ["".join(r) for r in c]

# Haken (scythe): black shaft with gold bands, a gold mechanical head with the yellow core, and a long crescent
# blade of yellow energy sweeping forward and down from the head (bright edge, deeper gold inside)
def _haken():
    import math
    c = _canvas()
    _diag(c, 2, 21, 12, "a", 2)                        # shaft
    for k in (3, 7): _put(c, 2 + k, 21 - k, "i"); _put(c, 3 + k, 21 - k, "i")   # gold bands
    _put(c, 2, 21, "i"); _put(c, 2, 22, "i"); _put(c, 3, 22, "i")              # butt spike
    for (x, y) in [(12, 10), (13, 9), (14, 8), (13, 10), (14, 9), (15, 8), (12, 9), (15, 9), (14, 10), (13, 11)]: _put(c, x, y, "i")   # head
    for (x, y) in [(13, 9), (14, 9)]: _put(c, x, y, "Y")      # core
    _put(c, 14, 7, "j"); _put(c, 15, 7, "i")                  # head top
    # crescent: inside the outer circle, outside the inner one, right of the head
    ox, oy, R = 12.0, 15.5, 11.5
    ix, iy, r = 9.5, 19.0, 10.6
    for y in range(0, 24):
        for x in range(14, 24):
            do = math.hypot(x - ox, y - oy); di = math.hypot(x - ix, y - iy)
            if do <= R and di > r and y <= 22:
                ch = "L" if do > R - 1.3 else ("i" if di < r + 0.9 else "Y")
                _put(c, x, y, ch)
    return _rows(c)
# Riot Zamber: one slim golden blade (the other hand holds its twin)
def _riot_one():
    c = _canvas()
    _diag(c, 3, 21, 4, "a", 1)                          # grip
    _put(c, 3, 21, "i")
    for d in (-1, 0, 1): _put(c, 6 + d, 17 + d, "i")   # guard
    _put(c, 6, 17, "Y")
    _diag(c, 7, 16, 13, "Y", 2)                         # blade
    _diag(c, 7, 15, 13, "L", 1, over=False)             # bright edge
    _put(c, 20, 3, "L"); _put(c, 21, 3, "L"); _put(c, 21, 2, "L")   # tip
    return _rows(c)
# Riot Zamber icon: the two blades crossed
def _riot():
    c = _canvas()
    for ox in (0, 5):
        _diag(c, 2 + ox, 21, 4, "a", 1)                # grip
        for d in (-1, 0, 1): _put(c, 5 + ox + d, 17 + d, "i")   # guard
        _diag(c, 6 + ox, 17, 11, "Y", 2)               # blade
        _diag(c, 6 + ox, 16, 11, "L", 1, over=False)   # bright edge
        _put(c, 17 + ox, 5, "L"); _put(c, 18 + ox, 5, "L")   # tip
    return _rows(c)
# Zamber: a huge yellow blade on a black hilt with a gold guard
def _zamber():
    c = _canvas()
    _diag(c, 2, 21, 5, "a", 2)                         # hilt
    _put(c, 2, 21, "i"); _put(c, 3, 21, "i")
    for (x, y) in [(5, 14), (6, 15), (7, 16), (8, 17), (9, 18), (6, 16), (7, 17), (8, 16)]: _put(c, x, y, "i")   # guard
    _put(c, 7, 16, "Y")
    _diag(c, 7, 15, 15, "Y", 4)                         # blade
    _diag(c, 7, 14, 15, "L", 1, over=False)
    _diag(c, 7, 15, 15, "L", 1)                          # bright back edge
    for (x, y) in [(22, 0), (23, 0), (23, 1)]: _put(c, x, y, "L")
    return _rows(c)
BD_AXE = _haken()     # (kept the old names: form 0 Haken, 1 Riot Zamber, 2 Zamber)
BD_SCYTHE = _riot_one()
BD_RIOT_ICON = _riot()
BD_ZAMBER = _zamber()
SWING_AXE = [
    "........................",
    "........................",
    "........................",
    "........................",
    "............LYYYYYYY....",
    "...........LYYYYYYYY....",
    "..........LYYYYYYYYY....",
    ".........LYYYYYYYYYY....",
    ".........LYYYYYYYYYY....",
    "........LYYYYYYYYYYY....",
    "........LYYYYYYYYYY.....",
    "........LYYYYYYYYYY.....",
    "........LYYYYYYYYY......",
    ".........LYYYYYYY.......",
    "..........LYYYYY........",
    "...........LYYY.........",
    "............LY..........",
    ".............L..........",
    "........................",
    "........................",
    "........................",
    "........................",
    "........................",
    "........................",
]

def _glow(rows):   # the swing frame: soft yellow, no outline, half transparent
    def f():
        h, w = len(rows), len(rows[0]); im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        for y in range(h):
            for x in range(w):
                k = rows[y][x]
                if k != ".": im.putpixel((x, y), PAL[k] + (200 if k == "Y" else 255,))
        return im
    return f

WEAPON_SPRITES = [
    # name, origin, frames, template
    ("wpn_rh_device", (4, 12), [F(RH_DEVICE)], "staff_arcane_spr"),
    ("wpn_rh_shooting", (4, 12), [F(RH_SHOOTING)], "staff_arcane_spr"),
    ("wpn_rh_excelion", (4, 12), [F(RH_EXCELION)], "staff_arcane_spr"),
    ("wpn_bow_rose", (8, 8), [F(BOW_ROSE)], "bow_spr"),
    ("wpn_bow_goddess", (8, 8), [F(BOW_GODDESS)], "bow_spr"),
    ("wpn_bow_dark", (8, 8), [F(BOW_DARK)], "bow_spr"),
    ("wpn_sh_base", (8, 8), [F(SH_BASE)], "shield_spr"),
    ("wpn_sh_dark", (8, 8), [F(SH_DARK)], "shield_spr"),
    ("wpn_sh_reel", (8, 8), [F(SH_REEL)], "shield_spr"),
    ("wpn_bd_axe", (0, 24), [F(BD_AXE), _glow(SWING_AXE)], "scythe_spr"),
    ("wpn_bd_scythe", (0, 24), [F(BD_SCYTHE), _glow(SWING_AXE)], "axe_spr"),
    ("wpn_bd_zamber", (0, 24), [F(BD_ZAMBER), _glow(SWING_AXE)], "axe_spr"),
    ("wpn_bd_riot_icon", (0, 24), [F(BD_RIOT_ICON)], "axe_spr"),
]

# ---------------- Sayaka's Cutlass (24x24, origin 0,24; 3 forms) ----------------
def _cutlass_base():
    c = _canvas()
    _diag(c, 2, 21, 4, "e", 1)                          # blue grip
    _put(c, 2, 22, "i")                                 # gold pommel
    for (x, y) in [(5, 18), (6, 17), (7, 16), (6, 19), (5, 20), (4, 21), (7, 18), (8, 17)]: _put(c, x, y, "i")   # swept basket guard
    _diag(c, 7, 16, 13, "l", 2)                         # silver curved blade
    _diag(c, 7, 15, 13, "w", 1, over=False)             # keen white edge
    _diag(c, 8, 16, 11, "c", 1)                         # aqua fuller glint
    for (x, y) in [(20, 3), (21, 2), (21, 3)]: _put(c, x, y, "w")
    return _rows(c)

def _cutlass_envoy():
    c = _canvas()
    _diag(c, 2, 21, 4, "e", 1)
    _put(c, 2, 22, "Y")
    for (x, y) in [(4, 16), (5, 17), (6, 17), (7, 16), (8, 17), (9, 18), (6, 18), (7, 19)]: _put(c, x, y, "i")   # winged gold guard
    _put(c, 6, 17, "c")                                 # aqua soul gem
    _diag(c, 7, 16, 14, "c", 2)                         # luminous aqua blade
    _diag(c, 7, 15, 14, "w", 1, over=False)
    _diag(c, 9, 15, 11, "Y", 1)                         # golden harmonic core
    for (x, y) in [(21, 2), (22, 1), (22, 2)]: _put(c, x, y, "w")
    return _rows(c)

def _cutlass_wheel():
    c = _canvas()
    _diag(c, 2, 21, 4, "a", 2)                          # dark knight hilt
    for (x, y) in [(5, 16), (6, 15), (7, 15), (8, 16), (8, 17), (7, 18), (6, 18), (5, 17), (4, 15), (9, 18)]: _put(c, x, y, "i")   # spoked wheel guard
    _put(c, 6, 16, "y"); _put(c, 7, 17, "y")            # crimson hub
    _diag(c, 8, 15, 14, "e", 3)                         # heavy deep-sea knight blade
    _diag(c, 8, 14, 14, "c", 1, over=False)
    _diag(c, 9, 15, 12, "y", 1)                         # crimson vein
    for (x, y) in [(22, 1), (23, 0), (23, 1), (22, 2)]: _put(c, x, y, "c")
    return _rows(c)

SWING_CUTLASS = [row.replace("Y", "c").replace("L", "w") for row in SWING_AXE]

SAYAKA_WEAPON_SPRITES = [
    ("wpn_cutlass_base", (0, 24), [F(_cutlass_base()), _glow(SWING_CUTLASS)], "axe_spr"),
    ("wpn_cutlass_envoy", (0, 24), [F(_cutlass_envoy()), _glow(SWING_CUTLASS)], "axe_spr"),
    ("wpn_cutlass_wheel", (0, 24), [F(_cutlass_wheel()), _glow(SWING_CUTLASS)], "axe_spr"),
]

if __name__ == "__main__":
    S = 6; ims = [fn() for _, _, fns, _ in WEAPON_SPRITES for fn in fns]
    W = sum(i.width * S + 8 for i in ims) + 8
    pv = Image.new("RGBA", (W, 24 * S + 16), (40, 36, 44, 255)); x = 8
    for im in ims:
        big = im.resize((im.width * S, im.height * S), Image.NEAREST); pv.paste(big, (x, 8), big); x += im.width * S + 8
    pv.save("research/sprites/weapons_preview.png"); print("ok", len(ims))
