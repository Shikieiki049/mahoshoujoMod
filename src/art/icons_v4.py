"""DredMod v4 ability icons: 16x16 (and 8x8 incantation versions), drawn as layered pixel art.

Each icon is a list of layers, bottom to top. A layer is (intensity function, ramp): the function returns
0 outside the shape and 0.1..1 inside (the value picks the ramp shade: dark rim -> white-hot core). Every
pixel is supersampled 4x4 so curved shapes get soft, shaded edges. On top of the layers a 1px outline in
the icon's darkest tone separates the symbol from the HUD, like the game's own icons, and an optional
"plate" (a dark disc/diamond with a coloured rim) fills the frame behind the symbol.
"""
import math
from PIL import Image

RAMPS = {   # 5 colours, dark -> bright
    "teal":   [(14, 58, 66), (30, 112, 120), (64, 182, 176), (150, 236, 218), (238, 255, 250)],
    "gold":   [(92, 48, 14), (168, 98, 22), (230, 164, 40), (255, 220, 96), (255, 250, 214)],
    "pink":   [(96, 22, 64), (170, 50, 112), (230, 96, 164), (252, 166, 210), (255, 236, 246)],
    "violet": [(42, 20, 72), (86, 46, 140), (142, 92, 206), (200, 160, 244), (246, 232, 255)],
    "volt":   [(90, 64, 10), (176, 132, 22), (244, 206, 52), (255, 242, 140), (255, 255, 236)],
    "sky":    [(18, 40, 96), (40, 84, 170), (80, 146, 230), (156, 206, 255), (236, 248, 255)],
    "grief":  [(26, 8, 32), (62, 18, 66), (114, 34, 110), (176, 72, 158), (236, 164, 222)],
    "murk":   [(16, 38, 36), (32, 74, 66), (70, 120, 96), (136, 176, 132), (220, 238, 210)],
    "dawn":   [(120, 70, 50), (200, 132, 96), (250, 196, 170), (255, 230, 210), (255, 252, 244)],
    "abyss":  [(14, 6, 18), (44, 12, 36), (98, 18, 52), (170, 36, 70), (240, 120, 140)],
    "salv":   [(18, 14, 24), (48, 42, 62), (96, 88, 124), (162, 156, 196), (236, 234, 252)],
    "lily":   [(40, 14, 12), (88, 30, 24), (150, 60, 40), (212, 122, 78), (252, 214, 172)],
    "star":   [(54, 32, 120), (118, 64, 196), (204, 118, 236), (252, 190, 244), (255, 252, 255)],
    "steel":  [(30, 32, 44), (64, 68, 86), (112, 118, 140), (170, 176, 196), (236, 240, 250)],
    "fire":   [(110, 26, 8), (196, 64, 14), (250, 132, 30), (255, 200, 80), (255, 248, 210)],
    "blood":  [(60, 6, 12), (120, 14, 26), (196, 30, 44), (244, 84, 92), (255, 190, 190)],
    "bone":   [(96, 88, 92), (150, 142, 146), (204, 198, 200), (236, 232, 232), (255, 255, 255)],
    "night":  [(10, 8, 16), (20, 16, 30), (30, 24, 44), (44, 36, 62), (60, 50, 84)],
    "aqua":   [(14, 48, 86), (26, 98, 166), (56, 172, 232), (146, 228, 255), (240, 252, 255)],
    "mermaid":[(24, 14, 38), (52, 26, 78), (112, 34, 96), (206, 76, 108), (255, 196, 140)],
}


# ---------------------------------------------------------------- shape primitives (intensity 0..1)
def _seg(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy + 1e-9)))
    return math.hypot(px - ax - t * vx, py - ay - t * vy)


def disc(cx, cy, r, core=0.35, lx=-0.35, ly=-0.35):
    """filled ball, lit from the top-left: bright near (cx+lx*r, cy+ly*r)."""
    def f(x, y):
        d = math.hypot(x - cx, y - cy)
        if d > r: return 0
        h = math.hypot(x - (cx + lx * r), y - (cy + ly * r)) / (r * 1.6)
        return max(0.15, min(1.0, 1.05 - h * (1 - core) * 1.4))
    return f


def ellipse(cx, cy, rx, ry, lit=True):
    def f(x, y):
        d = math.hypot((x - cx) / rx, (y - cy) / ry)
        if d > 1: return 0
        if not lit: return 0.6
        h = math.hypot((x - cx + rx * 0.35) / rx, (y - cy + ry * 0.35) / ry)
        return max(0.2, min(1.0, 1.0 - h * 0.55))
    return f


def ring(cx, cy, r, w, v=0.8, ry=None):
    ry = ry or r
    def f(x, y):
        d = math.hypot(x - cx, (y - cy) * r / ry)
        e = abs(d - r)
        return v * (1 - e / w) + 0.15 if e < w else 0
    return f


def line(ax, ay, bx, by, w=1.0, v=1.0, taper=False):
    def f(x, y):
        d = _seg(x, y, ax, ay, bx, by)
        ww = w
        if taper:
            t = max(0, min(1, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2 + 1e-9)))
            ww = w * (1 - t * 0.7)
        return v * (1 - d / ww * 0.6) if d < ww else 0
    return f


def poly(pts, v=0.75, grad=None):
    """filled polygon; grad=(dx,dy) brightens towards that direction"""
    def f(x, y):
        inside = False
        n = len(pts)
        for i in range(n):
            (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % n]
            if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1 + 1e-12) + x1:
                inside = not inside
        if not inside: return 0
        if grad:
            gx, gy = grad
            return max(0.2, min(1.0, v + (x - 8) * gx + (y - 8) * gy))
        return v
    return f


def star(cx, cy, r, v=1.0, thin=0.22):
    """4-point sparkle"""
    def f(x, y):
        dx, dy = abs(x - cx), abs(y - cy)
        if dx > r or dy > r: return 0
        a = dx * dy
        k = 1 - (dx + dy) / r if a < thin * r else 0
        k = max(k, 1 - math.hypot(dx, dy) / (r * 0.38))
        return v * k if k > 0.05 else 0
    return f


def star5(cx, cy, r, v=0.9, rot=-math.pi / 2):
    pts = []
    for i in range(10):
        a = rot + i * math.pi / 5
        rr = r if i % 2 == 0 else r * 0.45
        pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
    p = poly(pts, v)
    def f(x, y):
        k = p(x, y)
        return min(1.0, k + max(0, 0.4 - math.hypot(x - cx, y - cy) / r * 0.6)) if k else 0
    return f


def heart(cx, cy, s, v=0.8):
    def f(x, y):
        u, w = (x - cx) / s, (y - cy) / s
        inside = (u * u + (w - abs(u) ** 0.66 * 0.9) ** 2) < 1.0
        if not inside: return 0
        return max(0.25, min(1, v + 0.35 - math.hypot(u + 0.35, w + 0.35) * 0.45))
    return f


def bolt(pts, w=1.1, v=1.0):
    fs = [line(a[0], a[1], b[0], b[1], w, v) for a, b in zip(pts, pts[1:])]
    return lambda x, y: max(f(x, y) for f in fs)


def union(*fs):
    return lambda x, y: max(f(x, y) for f in fs)


def minus(f, g):
    return lambda x, y: 0 if g(x, y) > 0 else f(x, y)


def scale(f, k):
    return lambda x, y: min(1.0, f(x, y) * k)


def const(f, v):
    return lambda x, y: v if f(x, y) > 0 else 0


# plates behind the symbol (dark body, coloured rim)
def plate_disc(r=7.4):
    return [(lambda x, y: 0.55 if math.hypot(x - 8, y - 8) < r else 0, "night"), (ring(8, 8, r - 0.4, 0.85, 0.55), None)]


def plate_diamond(r=8.2):
    def body(x, y): return 0.55 if abs(x - 8) + abs(y - 8) < r else 0
    def rim(x, y):
        d = abs(x - 8) + abs(y - 8)
        return 0.6 if r - 1.3 < d < r else 0
    return [(body, "night"), (rim, None)]


# ---------------------------------------------------------------- renderer
def _shade(ramp, v):
    R = RAMPS[ramp]
    if v > 0.86: return R[4]
    if v > 0.68: return R[3]
    if v > 0.48: return R[2]
    if v > 0.28: return R[1]
    return R[0]


def render(layers, accent, size=16, outline=True, sub=4):
    """layers: [(fn, ramp or None)] in 16x16 coordinates; ramp None = accent ramp"""
    k = 16.0 / size
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    cover = [[False] * size for _ in range(size)]
    for y in range(size):
        for x in range(size):
            col = None
            for fn, ramp in layers:
                acc, n = 0.0, 0
                for j in range(sub):
                    for i in range(sub):
                        v = fn((x + (i + 0.5) / sub) * k, (y + (j + 0.5) / sub) * k)
                        if v > 0: acc += v; n += 1
                if n * 2 >= sub * sub:            # at least half the pixel covered
                    col = _shade(ramp or accent, acc / n)
            if col:
                im.putpixel((x, y), col + (255,)); cover[y][x] = True
    if outline:
        dark = tuple(max(0, c // 2) for c in RAMPS[accent][0])
        src = [row[:] for row in cover]
        for y in range(size):
            for x in range(size):
                if src[y][x]: continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < size and 0 <= yy < size and src[yy][xx]:
                        im.putpixel((x, y), dark + (255,)); break
    return im


# ---------------------------------------------------------------- the icons (frame n == ability 303 + n; 33 Starlight)
def i_transform():
    return [*plate_disc(), (union(line(8, 2, 8, 4.5, 1.6, 0.8), line(5, 3.6, 11, 3.6, 0.9, 0.8)), "gold"),
            (ellipse(8, 9.3, 3.6, 4.6), "teal"), (ring(8, 9.3, 4.2, 0.7, 0.75, ry=5.2), "gold"),
            (star(3.2, 4, 3, 1.0), "pink"), (star(13, 12.5, 2.4, 1.0), "pink"), (star(12.8, 3.4, 1.6, 1.0), "bone")]


def i_ribbon():
    band = lambda x, y: (0.95 - abs(y - (8 + math.sin((x - 1) * 0.55) * 4.4)) * 0.35) if abs(y - (8 + math.sin((x - 1) * 0.55) * 4.4)) < 1.5 else 0
    band2 = lambda x, y: (0.6 - abs(y - (8 - math.sin((x - 1) * 0.55) * 3.6)) * 0.3) if abs(y - (8 - math.sin((x - 1) * 0.55) * 3.6)) < 1.0 else 0
    return [*plate_diamond(), (band2, "gold"), (band, "gold"),
            (union(poly([(8, 8), (4.5, 5.5), (4.5, 10.5)], 0.8, (0.05, -0.05)), poly([(8, 8), (11.5, 5.5), (11.5, 10.5)], 0.8, (-0.05, -0.05))), "pink"),
            (disc(8, 8, 1.4), "pink")]


def i_resonance():
    """Soul Gem Resonance (passive): a soul gem with resonance rings and sparks."""
    return [*plate_disc(), (ring(8, 8.6, 6.6, 0.55, 0.55), "sky"), (ring(8, 8.6, 4.9, 0.6, 0.75), "teal"),
            (poly([(6.4, 4.0), (9.6, 4.0), (10.6, 5.6), (5.4, 5.6)], 0.85, (0, -0.05)), "gold"),
            (ellipse(8, 9.2, 2.7, 3.5), "teal"), (disc(7.1, 8.0, 0.9), "bone"),
            (star(2.6, 3.0, 2.2, 1.0), "sky"), (star(13.4, 13.2, 2.0, 1.0), "sky"), (star(13.2, 2.8, 1.5, 1.0), "bone")]


def i_griefseed():
    return [*plate_disc(), (poly([(6.6, 10.5), (9.4, 10.5), (8, 15.3)], 0.6), "gold"),
            (disc(8, 7.8, 3.9), "grief"), (line(4.6, 7.8, 11.4, 7.8, 0.7, 0.9), "gold"),
            (poly([(5, 4.3), (11, 4.3), (10, 2.2), (6, 2.2)], 0.85, (0, -0.05)), "gold"),
            (disc(8, 1.6, 0.9), "gold"), (star(3, 12, 1.8, 0.9), "teal"), (star(13, 12.5, 1.6, 0.9), "teal")]


def i_soulbody():
    """Soul Gem Body (passive, defence): a shield with the soul gem set in it."""
    return [*plate_disc(), (poly([(2.8, 3.0), (13.2, 3.0), (13.2, 8.6), (8, 14.6), (2.8, 8.6)], 0.9, (0, -0.04)), "sky"),
            (poly([(4.3, 4.3), (11.7, 4.3), (11.7, 8.2), (8, 12.6), (4.3, 8.2)], 0.9, (0, -0.04)), "teal"),
            (poly([(6.9, 5.2), (9.1, 5.2), (9.8, 6.2), (6.2, 6.2)], 0.85), "gold"),
            (ellipse(8, 8.4, 1.9, 2.5), "pink"), (disc(7.4, 7.6, 0.6), "bone"),
            (star(13.4, 13.0, 1.8, 1.0), "bone")]


def i_mdk_arrow():
    return [*plate_disc(), (line(2.5, 13.5, 12, 4, 1.1, 0.75), "pink"),
            (union(line(2.5, 13.5, 1.2, 10.2, 0.9, 0.7), line(2.5, 13.5, 5.8, 14.8, 0.9, 0.7),
                   line(4.2, 11.8, 2.9, 8.5, 0.8, 0.6), line(4.2, 11.8, 7.5, 13.1, 0.8, 0.6)), "pink"),
            (poly([(14.6, 1.4), (9.2, 3.6), (12.4, 6.8)], 0.95), "pink"), (line(4, 12, 12, 4, 0.5, 1.0), "bone"),
            (star(13.8, 2.2, 2.4, 1.0), "bone")]


def i_mdk_hope():
    rays = lambda x, y: ((0.5 + 0.5 * math.cos(math.atan2(y - 8, x - 8) * 8)) ** 3 * max(0, 1 - math.hypot(x - 8, y - 8) / 8.2) * 1.4) if math.hypot(x - 8, y - 8) > 3 else 0
    return [*plate_disc(), (rays, "gold"), (heart(8, 8.2, 4.8), "pink"), (star(8, 7.2, 2.6, 1.0), "bone")]


def i_mdk_rain():
    ls = []
    for ax, ay in ((3.5, 1.5), (8, 3.5), (12.5, 1)):
        ls.append((line(ax - 1.5, ay, ax + 1.5, ay + 7, 0.7, 0.75), "pink"))
        ls.append((poly([(ax + 1.9, ay + 9.4), (ax + 0.2, ay + 6.6), (ax + 3.0, ay + 6.0)], 0.95), "pink"))
    return [*plate_diamond(), *ls, (star(5, 13.2, 2.0, 1.0), "gold"), (star(11.5, 13.8, 2.0, 1.0), "gold"),
            (ellipse(8.5, 13.8, 1.4, 0.9), "bone")]


def i_hmr_stop():
    sand = lambda x, y: 0.7 if (abs(x - 8) < abs(y - 8) * 0.62 + 0.4 and (9.8 < y < 13 or 3 < y < 5)) else 0
    glass = lambda x, y: 0.35 if (abs(x - 8) < abs(y - 8) * 0.62 + 0.7 and 2.5 < y < 13.5) else 0
    return [*plate_disc(), (ring(8, 8, 6.6, 0.8, 0.6), "violet"),
            (glass, "violet"), (sand, "violet"),
            (union(line(3.5, 2.5, 12.5, 2.5, 0.9, 0.85), line(3.5, 13.5, 12.5, 13.5, 0.9, 0.85)), "gold"),
            (line(8, 6, 8, 11, 0.45, 1.0), "bone")]


def i_hmr_arsenal():
    gun = poly([(3, 5), (13, 5), (13, 8), (8, 8), (7, 12.8), (4, 12.8), (5, 8), (3, 8)], 0.6, (0.03, -0.06))
    return [*plate_diamond(), (union(ring(8, 9, 6.5, 0.7, 0.5)), "violet"), (gun, "steel"),
            (line(3.5, 5.7, 12.5, 5.7, 0.45, 1.0), "bone"), (star(14.4, 6.4, 3.0, 1.0), "fire"),
            (disc(9.2, 9.8, 1.0), "fire")]


def i_hmr_rewind():
    face = lambda x, y: 0.5 if math.hypot(x - 8, y - 8) < 5.6 else 0
    arc = lambda x, y: (0.9 - abs(math.hypot(x - 8, y - 8) - 6.6) * 0.8) if (abs(math.hypot(x - 8, y - 8) - 6.6) < 1.0 and math.atan2(y - 8, x - 8) > -2.3) else 0
    ticks = lambda x, y: 0.9 if any(math.hypot(x - 8 - math.cos(a) * 4.5, y - 8 - math.sin(a) * 4.5) < 0.6 for a in (0, math.pi / 2, math.pi, -math.pi / 2)) else 0
    return [(face, "violet"), (ticks, "bone"), (arc, "gold"),
            (poly([(1.0, 3.2), (6.0, 2.6), (3.4, 7.2)], 0.95), "gold"),
            (union(line(8, 8, 8, 4.4, 0.6, 1.0), line(8, 8, 5.6, 9.6, 0.6, 1.0)), "bone"), (disc(8, 8, 0.9), "violet")]


def i_fate_lancer():
    return [*plate_disc(), (bolt([(1.5, 14.5), (6, 9.5), (4.8, 8.4), (10.2, 4.2), (9.0, 3.4), (14.5, 1.5)], 1.6, 0.7), "volt"),
            (bolt([(1.5, 14.5), (6, 9.5), (4.8, 8.4), (10.2, 4.2), (9.0, 3.4), (14.5, 1.5)], 0.55, 1.0), "bone"),
            (star(14, 2, 2.8, 1.0), "bone"), (star(3, 3.5, 1.6, 0.9), "sky")]


def i_fate_sonic():
    ls = []
    for yy, ln, w in ((4, 9, 0.9), (8, 13, 1.2), (12, 8, 0.9)):
        ls.append((lambda x, y, yy=yy, ln=ln, w=w: (0.3 + (x - (14 - ln)) / ln * 0.75) if (14 - ln < x < 14.5 and abs(y - yy) < w) else 0, "volt"))
    return [*plate_diamond(), *ls, (star(13.8, 8, 3.2, 1.0), "bone"), (poly([(2, 6), (5, 8), (2, 10)], 0.6), "sky")]


def i_fate_thunder():
    cloud = union(disc(5, 4.5, 3.3), disc(9.5, 3.8, 3.8), disc(12.5, 5.2, 2.6))
    return [(cloud, "steel"), (bolt([(5.5, 6.5), (3.8, 10.2), (6.2, 10.2), (4.2, 15)], 1.0, 1.0), "volt"),
            (bolt([(10.5, 6.5), (9, 9.6), (11.6, 9.6), (10, 14)], 1.0, 1.0), "volt"),
            (star(4.4, 14.8, 1.6, 1.0), "bone"), (star(10.2, 13.8, 1.6, 1.0), "bone")]


def i_witch_form():
    cone = poly([(4, 12.2), (12.6, 12.2), (9.5, 5), (13.5, 1)], 0.55, (0.02, -0.04))
    brim = ellipse(8, 12.6, 7.4, 1.8)
    return [(brim, "grief"), (cone, "grief"), (poly([(5.2, 10), (11.6, 10), (11.1, 11.6), (5.0, 11.6)], 0.85), "pink"),
            (poly([(7.4, 9.7), (9.2, 9.7), (9.2, 11.9), (7.4, 11.9)], 0.95), "gold"), (star(3, 4, 2.2, 1.0), "pink"),
            (star(14, 9, 1.4, 1.0), "bone")]


def i_familiar(ramp, eyes):
    def f():
        body = ellipse(8, 10, 5.2, 4.6)
        ears = union(poly([(4, 8), (2.5, 1.8), (7, 6.5)], 0.6), poly([(12, 8), (13.5, 1.8), (9, 6.5)], 0.6))
        return [*plate_disc(), (ears, ramp), (body, ramp), (union(disc(6.2, 9.6, 1.25, 0.9), disc(9.8, 9.6, 1.25, 0.9)), eyes),
                (union(disc(6.0, 9.3, 0.45), disc(9.6, 9.3, 0.45)), "bone"), (line(6.8, 12.4, 9.2, 12.4, 0.5, 0.9), eyes)]
    return f


def i_witch_curse():
    tend = lambda x, y: max((0.75 - abs(math.hypot(x - 8, y - 8) - 6.0) * 0.9) * (0.5 + 0.5 * math.cos(math.atan2(y - 8, x - 8) * 5 + math.hypot(x - 8, y - 8))), 0)
    eye = lambda x, y: 0.95 if (abs(y - 8) < 1.6 - abs(x - 8) * 0.35 and abs(x - 8) < 4) else 0
    return [(tend, "grief"), (disc(8, 8, 4.8), "grief"), (eye, "blood"), (lambda x, y: 1.0 if abs(x - 8) < 0.5 and abs(y - 8) < 1.3 else 0, "abyss")]


def i_hw_form():
    gem = ellipse(8, 8.4, 4.4, 6.2)
    left = lambda x, y: gem(x, y) if x < 8 + math.sin(y * 1.6) * 0.8 else 0
    right = lambda x, y: gem(x, y) * 0.8 if x >= 8 + math.sin(y * 1.6) * 0.8 else 0
    crack = lambda x, y: 0.95 if gem(x, y) and abs(x - 8 - math.sin(y * 1.6) * 0.8) < 0.45 else 0
    return [*plate_diamond(), (left, "teal"), (right, "murk"), (crack, "bone"), (star(13, 3, 2.0, 1.0), "teal")]


def i_hw_fangs():
    fang = lambda cx: poly([(cx - 2.2, 2.5), (cx + 2.2, 2.5), (cx + 0.3, 12.5)], 0.75, (-0.06, -0.04))
    return [*plate_disc(), (lambda x, y: 0.5 if 1.6 < y < 3.6 and 1.5 < x < 14.5 else 0, "blood"),
            (union(fang(5), fang(11)), "bone"), (union(ellipse(5.3, 13.8, 0.9, 1.4), ellipse(11.3, 14.2, 0.9, 1.4)), "murk")]


def i_um_law():
    rays = lambda x, y: ((0.5 + 0.5 * math.cos(math.atan2(y - 8, x - 8) * 12)) ** 4 * 1.2) if 5 < math.hypot(x - 8, y - 8) < 8 else 0
    return [(rays, "gold"), (ring(8, 8, 6.0, 0.9, 0.8), "gold"), (ring(8, 8, 3.8, 0.7, 0.7), "pink"),
            (disc(8, 8, 2.1), "dawn"), (star(8, 8, 3.2, 1.0), "bone")]


def i_um_arrow():
    bow = lambda x, y: (0.85 - abs(math.hypot(x - 1, y - 15) - 11.5) * 0.7) if (abs(math.hypot(x - 1, y - 15) - 11.5) < 1.1 and -1.45 < math.atan2(y - 15, x - 1) < -0.12) else 0
    return [*plate_disc(), (bow, "pink"), (line(1.5, 14.5, 12.4, 3.6, 1.3, 0.8), "dawn"),
            (poly([(15, 1), (9.5, 2.6), (13.4, 6.5)], 1.0), "gold"), (line(2, 14, 12, 4, 0.5, 1.0), "bone"),
            (star(3.4, 3.4, 2.4, 1.0), "gold")]


def _wings(ramp, gem_ramp, jag=False):
    ls = []
    for side in (-1, 1):
        for i in range(4):
            ls.append(line(8 + side * 1.4, 6.8 + i * 1.2, 8 + side * (7.2 - i * 1.0), 2.0 + i * 3.1, 1.2 - i * 0.12, 0.95 - i * 0.13))
        if jag:
            for i in range(3):
                ls.append(line(8 + side * (6.8 - i * 1.6), 2.6 + i * 3.4, 8 + side * (7.6 - i * 1.6), 5 + i * 3.4, 0.6, 0.6))
    return [*plate_diamond(), (union(*ls), ramp), (ellipse(8, 8.6, 1.7, 2.6), gem_ramp), (star(8, 8, 1.6, 1.0), "bone")]


def i_doll():
    hair = ellipse(8, 7.3, 6.2, 6.0, lit=False)
    face = ellipse(8, 8.4, 4.6, 4.6)
    bow = union(poly([(8, 2.6), (2.6, 0.6), (3.2, 4.6)], 0.8), poly([(8, 2.6), (13.4, 0.6), (12.8, 4.6)], 0.8))
    eyes = union(disc(6.2, 8.4, 0.9, 0.9), disc(9.8, 8.4, 0.9, 0.9))
    return [(hair, "abyss"), (face, "bone"), (bow, "blood"), (disc(8, 2.6, 1.0), "gold"), (eyes, "abyss"),
            (line(7, 11, 9, 11, 0.45, 0.7), "blood"), (ellipse(5, 10.4, 0.9, 0.6), "pink"), (ellipse(11, 10.4, 0.9, 0.6), "pink")]


def i_dh_order():
    chain = lambda x, y: 0.85 if any(abs(math.hypot(x - cx, (y - cy) * 1.5) - 1.3) < 0.5 for cx, cy in ((2, 13.8), (4.6, 11.4), (11.4, 4.6), (14, 2.2))) else 0
    return [*plate_disc(), (heart(8, 8.4, 4.8), "blood"), (chain, "steel"), (line(1, 15, 15, 1, 0.7, 1.0), "abyss"),
            (star(6.4, 6.4, 1.8, 1.0), "bone")]


def i_kg_salvation():
    spiral = lambda x, y: (max(0, 1 - abs(((math.atan2(y - 8, x - 8) / (2 * math.pi)) * 3 - math.hypot(x - 8, y - 8) / 2.4) % 1.0 - 0.5) * 3.4) * min(1, 1.25 - math.hypot(x - 8, y - 8) / 8.4)) if math.hypot(x - 8, y - 8) < 7.6 else 0
    return [(lambda x, y: 0.5 if math.hypot(x - 8, y - 8) < 7.6 else 0, "night"), (spiral, "salv"),
            (ring(8, 8, 7.0, 0.8, 0.7), "salv"), (disc(8, 8, 1.8), "bone")]


def i_kg_chorus():
    ls = []
    for cx, cy, s in ((3.6, 9.5, 0.8), (8, 7.5, 1.0), (12.4, 9.5, 0.8)):
        ls += [(poly([(cx, cy - 1), (cx - 2.4 * s, cy + 6.5 * s), (cx + 2.4 * s, cy + 6.5 * s)], 0.45), "salv"),
               (disc(cx, cy - 2.4 * s, 1.6 * s), "salv"), (ring(cx, cy - 5.0 * s, 1.5 * s, 0.5, 0.9, ry=0.6 * s), "pink")]
    return [*plate_diamond(), *ls, (star(14, 2.4, 1.6, 1.0), "pink")]


def i_kg_tower():
    pillar = lambda x, y: (1.0 - abs(x - 8) / 2.6) * 1.1 if abs(x - 8) < 2.6 and y < 14 else 0
    glow = lambda x, y: (0.6 - abs(x - 8) / 9) if abs(x - 8) < 4.8 and y < 14 else 0
    return [(ellipse(8, 13.6, 7.2, 2.0), "salv"), (glow, "salv"), (pillar, "night"), (line(8, 1, 8, 13, 0.6, 0.9), "salv"),
            (star(8, 13.4, 2.4, 1.0), "bone")]


def i_hl_legion():
    ls = []
    for cx in (3.4, 8, 12.6):
        ls += [(poly([(cx, 7.5), (cx - 2.4, 14.5), (cx + 2.4, 14.5)], 0.6), "lily"), (disc(cx, 6, 2.2), "bone"),
               (union(poly([(cx, 3.6), (cx - 2.2, 2.4), (cx - 1.8, 4.6)], 0.9), poly([(cx, 3.6), (cx + 2.2, 2.4), (cx + 1.8, 4.6)], 0.9)), "blood")]
    return [*ls]


def i_hl_rail():
    rails = union(line(1, 12, 12, 1, 0.7, 0.8), line(4, 15, 15, 4, 0.7, 0.8))
    sleep = union(*[line(2 + i * 2.6, 13 - i * 2.6 + 0.0, 5 + i * 2.6, 16 - i * 2.6, 0.6, 0.55) for i in range(5)])
    blade = poly([(9, 1), (15, 1), (15, 4.5)], 0.9, (0.05, -0.05))
    return [*plate_diamond(), (sleep, "lily"), (rails, "steel"), (blade, "steel"), (line(9.5, 1.4, 14.6, 4.2, 0.4, 1.0), "blood")]


def i_hl_cage():
    bars = lambda x, y: 0.75 if (4.5 < y < 13.6 and any(abs(x - bx) < 0.55 for bx in (3, 5.5, 8, 10.5, 13))) else 0
    dome = lambda x, y: (0.9 - abs(math.hypot((x - 8) / 5.5, (y - 5) / 3.6) - 1.0) * 3) if y < 5.3 else 0
    return [(ellipse(8, 9, 4.6, 4.0, lit=False), "grief"), (disc(8, 9, 2.0), "violet"), (dome, "gold"), (bars, "gold"),
            (line(2.2, 14, 13.8, 14, 0.9, 0.9), "gold"), (disc(8, 1.4, 1.0), "gold")]


def i_witch_labyrinth():
    maze = lambda x, y: 0.75 if (any(abs(max(abs(x - 8), abs(y - 8)) - r) < 0.65 for r in (6.6, 4.2, 1.8))
                               and not ((x > 8 and abs(y - 8) < 1.0 and 2.4 < max(abs(x - 8), abs(y - 8)) < 5.4) or
                                        (x < 8 and abs(y - 8) < 1.0 and 5 < max(abs(x - 8), abs(y - 8)) < 7.6))) else 0
    return [(lambda x, y: 0.5 if max(abs(x - 8), abs(y - 8)) < 7.4 else 0, "night"), (maze, "grief"), (disc(8, 8, 1.2), "gold")]


def i_witch_body():
    g = ellipse(8, 8.6, 4.8, 6.2)
    crack = lambda x, y: 1.0 if g(x, y) and abs(x - 8 - math.sin(y * 1.3) * 1.4) < 0.45 else 0
    return [*plate_disc(), (g, "abyss"), (crack, "grief"), (star(10, 5, 1.8, 1.0), "grief")]


def i_witch_lord():
    crown = poly([(2.5, 9), (2.5, 3.5), (5, 6), (8, 2), (11, 6), (13.5, 3.5), (13.5, 9)], 0.7, (0, -0.05))
    return [*plate_diamond(), (crown, "gold"), (union(disc(8, 6.6, 0.9), disc(4.2, 7.4, 0.7), disc(11.8, 7.4, 0.7)), "blood"),
            (union(disc(5.6, 12, 1.2, 0.9), disc(10.4, 12, 1.2, 0.9)), "blood")]


def i_starlight():
    streaks = lambda x, y: ((0.5 + 0.5 * math.cos(math.atan2(y - 8, x - 8) * 6)) ** 6 * max(0, 1 - abs(math.hypot(x - 8, y - 8) - 6) / 2.4) * 0.9)
    return [(ring(8, 8, 6.4, 0.9, 0.65), "sky"), (streaks, "pink"), (star5(8, 8.4, 6.0), "star"), (star(8, 8, 3.2, 1.0), "bone")]


def i_hl_film():   # film of memories: a strip of film curling across, a doll's face on the frame
    strip = lambda x, y: 0.55 if abs((y - 8) - 0.35 * (x - 8)) < 4.2 else 0
    holes = lambda x, y: 0.95 if abs(abs((y - 8) - 0.35 * (x - 8)) - 3.1) < 0.6 and int(x) % 3 == 0 else 0
    frame = lambda x, y: 0.85 if abs((y - 8) - 0.35 * (x - 8)) < 2.0 and abs(x - 8) < 3.2 else 0
    return [(strip, "night"), (holes, "bone"), (frame, "lily"), (disc(8, 7.8, 1.2), "bone"), (star(13.4, 2.8, 1.8, 1.0), "blood")]


def i_kg_towers():   # two black towers, a weeping red figure between
    tower = lambda cx: (lambda x, y: 0.5 if abs(x - cx) < 1.0 + 0.12 * y and 2 < y < 15 else 0)
    return [(ellipse(8, 14.2, 7.4, 1.6), "abyss"), (union(tower(3.2), tower(12.8)), "night"),
            (union(disc(3.2, 2.2, 0.9), disc(12.8, 2.2, 0.9)), "blood"),
            (union(disc(8, 7.2, 1.5), poly([(6.2, 8.2), (9.8, 8.2), (11, 14), (5, 14)], 0.75)), "blood"),
            (line(4, 4, 12, 4, 0.4, 0.9), "blood")]


def i_ex_excellion():   # a beam into a target pinned by four spheres
    return [*plate_disc(), (line(1.5, 14.5, 9.5, 6.5, 2.2, 0.6), "pink"), (line(1.5, 14.5, 9.5, 6.5, 0.8, 1.0), "bone"),
            (union(disc(10, 6, 2.2), disc(10, 6, 1.0)), "star"),
            (union(disc(6.4, 2.6, 1.2), disc(13.6, 2.6, 1.2), disc(13.6, 9.6, 1.2), disc(6.4, 9.6, 1.2)), "pink")]


def i_ex_jacket():   # the long-skirted barrier jacket
    dress = poly([(8, 2.5), (10.6, 6), (13.6, 14.6), (2.4, 14.6), (5.4, 6)], 0.7, (0, -0.03))
    return [(dress, "sky"), (poly([(5.6, 6.4), (10.4, 6.4), (11, 8), (5, 8)], 0.95), "bone"),
            (disc(8, 7.2, 1.0), "pink"), (line(8, 8.4, 8, 14.2, 0.5, 0.95), "bone"), (star(13.4, 3, 2.0, 1.0), "pink")]


def i_ex_blaster():   # a burst with cracks: limit break
    return [*plate_diamond(), (star5(8, 8.4, 6.2), "pink"), (star(8, 8, 3.0, 1.0), "bone"),
            (union(line(3, 3, 6, 6, 0.5, 0.95), line(13, 13, 10.4, 10, 0.5, 0.95), line(13.4, 3.4, 11, 5.6, 0.5, 0.95)), "blood")]


def i_so_riot():   # twin lightning blades crossed
    return [*plate_disc(), (union(line(3, 13, 13, 3, 1.3, 0.75), line(3, 3, 13, 13, 1.3, 0.75)), "volt"),
            (union(line(3, 13, 13, 3, 0.45, 1.0), line(3, 3, 13, 13, 0.45, 1.0)), "bone"),
            (union(disc(3, 13, 1.3), disc(3, 3, 1.3)), "steel"), (star(8, 8, 2.2, 1.0), "bone")]


def i_so_jacket():   # slim armour + speed streaks
    ls = [(lambda x, y, yy=yy: 0.7 if (1 < x < 6.5 and abs(y - yy) < 0.5) else 0, "volt") for yy in (5, 8, 11)]
    body = poly([(9.5, 2.4), (12.6, 5), (12, 14.4), (8, 14.4), (7.4, 5)], 0.6, (0.05, 0))
    return [*ls, (body, "steel"), (line(10, 5.2, 10, 14, 0.5, 0.9), "volt"), (disc(10, 3.4, 1.0), "volt")]


def i_so_drive():   # a lightning bolt in a racing ring
    return [(ring(8, 8, 6.4, 1.0, 0.7), "volt"), (bolt([(9.5, 1.8), (5.6, 8.4), (8.4, 8.4), (6.4, 14.2)], 1.3, 1.0), "volt"),
            (bolt([(9.5, 1.8), (5.6, 8.4), (8.4, 8.4), (6.4, 14.2)], 0.45, 1.0), "bone")]


def i_dress():   # a hand mirror with a ribbon and a sparkle: change your look
    return [(disc(7, 6.4, 4.4), "sky"), (ring(7, 6.4, 4.6, 1.0, 0.8), "gold"), (line(9.6, 10, 13.4, 14.2, 1.0, 0.8), "gold"),
            (union(line(5.4, 4.2, 6.6, 3.2, 0.45, 1.0), disc(5.2, 5.0, 0.6)), "bone"),
            (union(poly([(1.4, 11), (4.4, 12.6), (1.4, 14.4)], 0.85), poly([(7.4, 11), (4.4, 12.6), (7.4, 14.4)], 0.85)), "pink"),
            (disc(4.4, 12.6, 0.9), "pink"), (star(13, 3, 2.0, 1.0), "bone")]


def i_gear():   # a breastplate with an eye: show / hide worn armour
    plate = poly([(3, 3), (13, 3), (12.4, 9.6), (8, 14), (3.6, 9.6)], 0.7, (0.03, 0))
    return [(plate, "steel"), (line(8, 3.6, 8, 13, 0.5, 0.95), "bone"),
            (ellipse(8, 8.2, 3.2, 1.7), "sky"), (disc(8, 8.2, 0.9), "bone")]


ICONS = [  # (layers fn, accent ramp)
    (i_transform, "teal"), (i_resonance, "teal"), (i_soulbody, "teal"),
    (i_mdk_arrow, "pink"), (i_mdk_hope, "pink"), (i_mdk_rain, "pink"),
    (i_hmr_stop, "violet"), (i_hmr_arsenal, "violet"), (i_hmr_rewind, "violet"),
    (i_fate_lancer, "volt"), (i_fate_sonic, "volt"), (i_fate_thunder, "volt"),
    (i_witch_form, "grief"), (i_familiar("grief", "blood"), "grief"), (i_witch_curse, "grief"),
    (i_hw_form, "murk"), (i_familiar("murk", "volt"), "murk"), (i_hw_fangs, "murk"),
    (i_um_law, "gold"), (i_um_arrow, "pink"), (lambda: _wings("dawn", "pink"), "dawn"),
    (lambda: _wings("abyss", "grief", True), "abyss"), (i_doll, "abyss"), (i_dh_order, "blood"),
    (i_kg_salvation, "salv"), (i_kg_chorus, "salv"), (i_kg_towers, "abyss"),
    (i_hl_legion, "lily"), (i_hl_rail, "lily"), (i_hl_film, "lily"),
    (i_witch_labyrinth, "grief"), (i_witch_body, "abyss"), (i_witch_lord, "gold"),
    (i_starlight, "star"),
    (i_ex_excellion, "pink"), (i_ex_jacket, "sky"), (i_ex_blaster, "pink"),   # 34..39 = abilities 336..341
    (i_so_riot, "volt"), (i_so_jacket, "volt"), (i_so_drive, "volt"),
    (i_dress, "pink"),   # 40 = ability 342 (girl race: Dress Up)
    (i_gear, "steel"),   # 41 = ability 343 (girl race: Show Equipment)
]


# ---------------------------------------------------------------- second row (design v2): abilities 344..379 = frames 42..77
def _ang(x, y, cx=8, cy=8): return math.atan2(y - cy, x - cx)
def _r(x, y, cx=8, cy=8): return math.hypot(x - cx, y - cy)
def feather(ax, ay, bx, by, w=1.6, v=0.8):   # a feather: a tapered vane along a quill
    def f(x, y):
        d, t = _seg(x, y, ax, ay, bx, by) if False else (None, None)
        L = math.hypot(bx - ax, by - ay); ux, uy = (bx - ax) / L, (by - ay) / L
        t = ((x - ax) * ux + (y - ay) * uy) / L
        if t < 0 or t > 1: return 0
        dist = abs((x - ax) * -uy + (y - ay) * ux)
        wid = w * math.sin(math.pi * min(1, t * 1.1)) ** 0.7
        return v * (1 - dist / (wid + 1e-6) * 0.4) if dist < wid else 0
    return f
def sector(cx, cy, r0, r1, a0, a1, v=0.8):
    def f(x, y):
        r = _r(x, y, cx, cy); a = _ang(x, y, cx, cy)
        while a < a0: a += 2 * math.pi
        return v if r0 <= r <= r1 and a <= a1 else 0
    return f

def i_n_axel():   # Axel Fin: pink-white wings at an ankle (a boot)
    boot = poly([(6, 7), (9, 7), (9.4, 12.6), (12.8, 13.2), (12.8, 14.8), (5.6, 14.8)], 0.7, (0.03, -0.04))
    return [(boot, "sky"), (union(feather(7, 9, 1.4, 4.6, 1.5), feather(7, 10.4, 1.0, 8.6, 1.3)), "pink"),
            (union(feather(9, 9, 14.6, 4.6, 1.5), feather(9, 10.4, 15.0, 8.6, 1.3)), "bone"), (star(8, 3.2, 2.2, 1.0), "pink")]
def i_n_gather():   # Magic Gathering: stars spiralling into a pink core
    spiral = lambda x, y: (0.9 - abs(((_ang(x, y) + _r(x, y) * 0.55) % (math.pi * 2 / 3)) - 1.0) * 0.6) if 2.2 < _r(x, y) < 7.6 and abs(((_ang(x, y) + _r(x, y) * 0.55) % (math.pi * 2 / 3)) - 1.0) < 0.5 else 0
    return [*plate_disc(), (spiral, "star"), (disc(8, 8, 2.4), "pink"), (star(8, 8, 1.6, 1.0), "bone"), (star(13.2, 2.8, 1.8, 1.0), "bone")]
def i_n_bind():   # Restrict Lock: three pink rings closing around a figure
    fig = union(disc(8, 4.2, 1.6), poly([(6.4, 6), (9.6, 6), (10.4, 14.4), (5.6, 14.4)], 0.6))
    return [(fig, "steel"), (ring(8, 6.6, 4.6, 0.75, 0.9, ry=1.4), "pink"), (ring(8, 9.6, 4.6, 0.75, 0.9, ry=1.4), "pink"),
            (ring(8, 12.6, 4.6, 0.75, 0.9, ry=1.4), "pink"), (star(13.6, 2.6, 1.8, 1.0), "bone")]
def i_m_pierce():   # Rose Bow: Pierce: an arrow through a rose
    rose = union(disc(6, 10, 3.0), disc(7.4, 8.8, 2.0))
    petals = lambda x, y: 0.95 if _r(x, y, 6.2, 9.8) < 2.8 and math.sin(_ang(x, y, 6.2, 9.8) * 3 + _r(x, y, 6.2, 9.8) * 2) > 0.3 else 0
    return [*plate_disc(), (rose, "blood"), (petals, "pink"), (line(1.5, 14.5, 13.5, 2.5, 0.6, 1.0), "bone"),
            (poly([(15, 1), (10.6, 2.6), (13.4, 5.4)], 0.95), "gold")]
def i_m_prayer():   # Gentle Prayer: hands joined, a pink flower above
    hands = poly([(8, 5.6), (11.4, 10.6), (10.6, 14.8), (5.4, 14.8), (4.6, 10.6)], 0.6, (0, -0.04))
    flower = lambda x, y: 0.95 if _r(x, y, 8, 4) < 2.8 and math.cos(_ang(x, y, 8, 4) * 5) > -0.3 else 0
    return [(hands, "dawn"), (line(8, 6.6, 8, 14.4, 0.4, 0.4), "dawn"), (flower, "pink"), (disc(8, 4, 0.9), "gold")]
def i_m_barrier():   # Guardian Barrier: a hexagon dome
    hexa = lambda x, y: 0.5 if max(abs(x - 8) * 0.866 + abs(y - 9) * 0.5, abs(y - 9)) < 6.4 else 0
    grid = lambda x, y: 0.95 if hexa(x, y) and (abs(((x - 8) * 0.866 + (y - 9) * 0.5) % 3.2) < 0.45 or abs((y - 9) % 3.2) < 0.45) else 0
    return [(hexa, "pink"), (grid, "bone"), (ellipse(8, 14.6, 6.4, 1.0), "pink"), (heart(8, 9.2, 2.2), "blood")]
def i_h_slow():   # Slow Flow: a clock face with a turning hand and a slowing trail
    face = lambda x, y: 0.5 if _r(x, y) < 6.2 else 0
    trail = sector(8, 8, 0.8, 5.6, -math.pi / 2, 0.6, 0.75)
    return [(face, "violet"), (trail, "violet"), (ring(8, 8, 6.4, 0.8, 0.85), "gold"),
            (union(line(8, 8, 8, 2.6, 0.55, 1.0), line(8, 8, 11.4, 9.6, 0.55, 1.0)), "bone"), (disc(8, 8, 0.9), "gold")]
def i_h_loops():   # Countless Loops: a Möbius-like double loop around a gem
    loop = lambda x, y: (0.9 - abs(_r(x, y, 5.2, 8) - 3.6) * 0.6) if abs(_r(x, y, 5.2, 8) - 3.6) < 0.8 else 0
    loop2 = lambda x, y: (0.9 - abs(_r(x, y, 10.8, 8) - 3.6) * 0.6) if abs(_r(x, y, 10.8, 8) - 3.6) < 0.8 else 0
    return [*plate_diamond(), (loop, "violet"), (loop2, "violet"), (poly([(8, 5.4), (9.6, 8), (8, 10.6), (6.4, 8)], 0.85), "violet"),
            (disc(7.6, 7.4, 0.5), "bone")]
def i_h_bomb():   # Shield Bomb: a pipe bomb with a lit fuse in front of a round shield
    shield = lambda x, y: 0.5 if _r(x, y, 6, 8) < 5.4 else 0
    pipe = poly([(6.8, 11.6), (12.2, 6.2), (14.0, 8.0), (8.6, 13.4)], 0.65, (0.05, -0.05))
    return [(shield, "violet"), (ring(6, 8, 5.6, 0.7, 0.8), "gold"), (pipe, "steel"), (line(13.1, 7.1, 14.2, 3.4, 0.4, 0.8), "bone"),
            (star(14.4, 2.6, 2.2, 1.0), "fire")]
def i_f_haken():   # Haken Form: a golden scythe blade
    blade = lambda x, y: 0.85 if abs(_r(x, y, 5, 13) - 8.2) < 1.8 - max(0, (_ang(x, y, 5, 13) + 1.0)) * 1.2 and -1.9 < _ang(x, y, 5, 13) < -0.2 else 0
    return [*plate_disc(), (line(2.5, 14.5, 9, 4, 0.9, 0.6), "steel"), (blade, "volt"), (disc(9, 4.2, 1.3), "gold"),
            (bolt([(11, 9), (13, 11), (12, 11.6), (14.4, 14.4)], 0.5, 1.0), "bone")]
def i_f_electric():   # Electric Affinity: a lightning core in a sparking ring
    return [*plate_diamond(), (ring(8, 8, 5.4, 0.8, 0.7), "volt"), (bolt([(9.4, 2.6), (6, 8.2), (9, 8.2), (6.6, 13.4)], 1.3, 1.0), "volt"),
            (union(star(3, 3, 1.6, 1.0), star(13, 13, 1.6, 1.0), star(13, 3, 1.4, 1.0), star(3, 13, 1.4, 1.0)), "bone")]
def i_f_phalanx():   # Phalanx Shift: a fan of lances raining down
    ls = []
    for k in range(5):
        ax = 2 + k * 3.0
        ls.append((line(ax, 1.5, ax + 1.2, 11.5, 0.6, 0.85), "volt"))
        ls.append((poly([(ax + 1.5, 14.4), (ax + 0.3, 11.2), (ax + 2.3, 11.0)], 1.0), "bone"))
    return ls
def i_w_kiss():   # Witch's Kiss: dark lips with thorns
    lips = lambda x, y: 0.8 if (abs(y - 8.4 - 0.35 * math.cos((x - 8) * 0.9)) < 2.4 - abs(x - 8) * 0.3) else 0
    return [*plate_disc(), (lips, "blood"), (line(3.6, 8.4, 12.4, 8.4, 0.35, 0.3), "abyss"),
            (union(line(2, 3, 5, 5, 0.4, 0.9), line(14, 3, 11, 5, 0.4, 0.9), line(2, 13, 5, 11.6, 0.4, 0.9), line(14, 13, 11, 11.6, 0.4, 0.9)), "grief")]
def i_w_feast():   # Feeding on Despair: a dark maw swallowing a soul gem
    maw = lambda x, y: 0.55 if _r(x, y) < 6.6 and not (abs(y - 8) < (6 - abs(x - 8)) * 0.35 and x > 8) else 0
    teeth = lambda x, y: 0.95 if 8 < x < 14 and abs(abs(y - 8) - (6 - abs(x - 8)) * 0.35) < 0.5 and int(x * 1.5) % 2 == 0 else 0
    return [(maw, "abyss"), (teeth, "bone"), (ellipse(12.4, 8, 1.4, 1.8), "grief"), (disc(4.4, 5.4, 1.0), "blood")]
def i_w_nest():   # Nest of Familiars: three small eyes in a woven nest
    nest = lambda x, y: 0.6 if abs(y - 11) < 3.2 - abs(x - 8) * 0.2 and abs(x - 8) < 7 else 0
    weave = lambda x, y: 0.9 if nest(x, y) and abs(((x + y * 1.6) % 3) - 1.5) < 0.35 else 0
    return [(nest, "lily"), (weave, "bone"), (union(disc(5, 6.2, 1.8), disc(8, 4.4, 1.8), disc(11, 6.2, 1.8)), "grief"),
            (union(disc(5, 6.2, 0.6), disc(8, 4.4, 0.6), disc(11, 6.2, 0.6)), "blood")]
def i_hw_suppress():   # Suppressed Despair: a soul gem wrapped in silver chains
    chain = lambda x, y: 0.95 if abs((y - 8) - (x - 8) * 0.7) < 0.7 and int(x) % 2 == 0 else 0
    chain2 = lambda x, y: 0.95 if abs((y - 8) + (x - 8) * 0.7) < 0.7 and int(x) % 2 == 1 else 0
    return [*plate_disc(), (ellipse(8, 8.6, 3.4, 4.4), "murk"), (chain, "bone"), (chain2, "bone"), (disc(7, 7, 0.7), "bone")]
def i_hw_edge():   # Brink of Despair: a half-light half-dark blade
    left = poly([(8, 1.2), (10, 10), (8, 12.8)], 0.9)
    right = poly([(8, 1.2), (6, 10), (8, 12.8)], 0.7)
    return [*plate_diamond(), (right, "abyss"), (left, "murk"), (line(4.4, 12.6, 11.6, 12.6, 0.8, 0.85), "gold"), (line(8, 12.8, 8, 15, 0.6, 0.7), "steel")]
def i_hw_reason():   # Lingering Reason: a candle flame in the dark
    flame = lambda x, y: (1.0 - _r(x, y, 8, 6.4) / 3.4) * 1.2 if (abs(x - 8) < 2.4 - (6.4 - y) * 0.4 if y < 6.4 else _r(x, y, 8, 6.4) < 2.4) and y > 1.2 else 0
    return [*plate_disc(), (poly([(6.6, 9), (9.4, 9), (9.4, 14.4), (6.6, 14.4)], 0.8), "bone"), (flame, "gold"), (disc(8, 7.2, 0.8), "bone")]
def i_um_advent():   # Advent: a halo over wide wings
    return [(union(feather(8, 9, 1.0, 4.0, 1.6), feather(8, 10.5, 1.4, 12.0, 1.4)), "dawn"),
            (union(feather(8, 9, 15.0, 4.0, 1.6), feather(8, 10.5, 14.6, 12.0, 1.4)), "dawn"),
            (ring(8, 3.4, 3.0, 0.7, 1.0, ry=1.0), "gold"), (ellipse(8, 10, 1.6, 2.6), "pink")]
def i_um_concept():   # Concept: a circle of law, rays
    rays = lambda x, y: ((0.5 + 0.5 * math.cos(_ang(x, y) * 12)) ** 4 * max(0, 1 - _r(x, y) / 8) * 1.3) if _r(x, y) > 4.4 else 0
    return [(rays, "gold"), (ring(8, 8, 4.0, 0.7, 0.85), "pink"), (star5(8, 8, 3.2), "dawn"), (disc(8, 8, 0.9), "bone")]
def i_um_space():   # Arrow Through Space: an arrow tearing a starry rift
    rift = lambda x, y: 0.5 if abs((y - 8) + (x - 8)) < 2.6 else 0
    return [*plate_disc(), (rift, "abyss"), (union(star(4, 9, 1.2, 1.0), star(9, 4, 1.0, 1.0), star(11, 6.6, 0.9, 1.0)), "bone"),
            (line(1.5, 14.5, 13, 3, 0.7, 1.0), "pink"), (poly([(15, 1), (10.4, 2.4), (13.6, 5.6)], 1.0), "gold")]
def i_dh_domain():   # Domain: ink spreading with a rose at its heart
    ink = lambda x, y: 0.5 if _r(x, y) < 5.4 + math.sin(_ang(x, y) * 7) * 1.4 else 0
    rose = lambda x, y: 0.9 if _r(x, y) < 2.6 and math.sin(_ang(x, y) * 3 + _r(x, y) * 2.4) > 0.1 else 0
    return [(ink, "abyss"), (disc(8, 8, 2.8), "blood"), (rose, "abyss"), (star(13.6, 2.8, 1.6, 1.0), "grief")]
def i_dh_love():   # Love Beyond Despair: a black heart with a gold crack of light
    crack = lambda x, y: 1.0 if heart(8, 8.4, 5.6)(x, y) and abs(x - 8 - math.sin(y * 1.6) * 1.0) < 0.45 else 0
    return [*plate_diamond(), (heart(8, 8.4, 5.6), "abyss"), (crack, "gold"), (star(12.6, 4, 1.6, 1.0), "bone")]
def i_dh_feathers():   # Black Feathers: a fan of feathers flying
    return [*plate_disc(), (union(feather(2, 13, 13.6, 3.6, 1.3), feather(2, 13, 14.2, 8.6, 1.3), feather(2, 13, 9.4, 1.8, 1.3)), "abyss"),
            (union(line(2, 13, 13.6, 3.6, 0.3, 0.9), line(2, 13, 14.2, 8.6, 0.3, 0.9), line(2, 13, 9.4, 1.8, 0.3, 0.9)), "grief")]
def i_kg_heaven():   # Heaven of Salvation: pillars of light down from a cloud
    cloud = union(disc(4.6, 3.2, 2.6), disc(8.4, 2.6, 3.0), disc(12, 3.4, 2.4))
    return [(union(line(4, 5, 4, 15, 1.4, 0.75), line(8, 5, 8, 15, 1.6, 0.85), line(12, 5, 12, 15, 1.4, 0.75)), "dawn"),
            (cloud, "salv"), (ellipse(8, 14.6, 7, 1.0), "pink")]
def i_kg_devour():   # Grief That Devours: a black sphere swallowing small lights
    return [(disc(8, 8.6, 5.6), "night"), (ring(8, 8.6, 5.8, 0.7, 0.6), "salv"),
            (union(disc(2.6, 3.0, 1.0), disc(13.6, 4.4, 0.9), disc(4.0, 14.0, 0.8)), "dawn"),
            (union(line(3.2, 3.6, 5.6, 5.8, 0.3, 0.6), line(13, 5, 11, 6.4, 0.3, 0.6)), "salv")]
def i_kg_ascend():   # Ascension: figures rising in a beam
    beam = lambda x, y: 0.6 + 0.3 * (1 - y / 16) if abs(x - 8) < 3.6 else 0
    figs = union(disc(8, 4.4, 1.1), poly([(7, 5.6), (9, 5.6), (9.4, 9.4), (6.6, 9.4)], 0.8))
    return [(beam, "dawn"), (figs, "night"), (union(feather(8, 7, 3.0, 4.6, 0.9), feather(8, 7, 13.0, 4.6, 0.9)), "bone"),
            (ellipse(8, 14.6, 6, 1.0), "salv")]
def i_hl_march():   # March: a music note and a drum
    note = union(disc(5.4, 12.2, 1.9), line(7.1, 12.2, 7.1, 2.4, 0.5, 0.9), line(7.1, 2.4, 11.4, 4.0, 0.9, 0.9))
    drum = union(ellipse(11.4, 10.6, 3.4, 1.2), poly([(8, 10.6), (14.8, 10.6), (14.8, 14.6), (8, 14.6)], 0.6))
    return [(drum, "blood"), (line(8, 12.6, 14.8, 12.6, 0.3, 1.0), "bone"), (note, "lily")]
def i_hl_prison():   # Prison of Time: a cage with a stopped clock
    bars = lambda x, y: 0.85 if 2.4 < y < 14.4 and abs(((x - 2.4) % 2.8) - 1.4) > 1.0 and 2 < x < 14 else 0
    return [(disc(8, 8.6, 3.6), "violet"), (union(line(8, 8.6, 8, 6, 0.4, 1.0), line(8, 8.6, 10, 9.6, 0.4, 1.0)), "bone"),
            (bars, "lily"), (union(line(2, 2.4, 14, 2.4, 0.8, 0.9), line(2, 14.4, 14, 14.4, 0.8, 0.9)), "lily")]
def i_hl_guillotine():   # Guillotine of Despair: a slanted blade between two posts
    blade = poly([(4.2, 3.6), (11.8, 3.6), (11.8, 6.2), (4.2, 8.8)], 0.85, (0, -0.05))
    return [(union(line(3, 1.5, 3, 15, 1.0, 0.6), line(13, 1.5, 13, 15, 1.0, 0.6)), "lily"), (blade, "steel"),
            (line(4.2, 8.8, 11.8, 6.2, 0.4, 1.0), "bone"), (ellipse(8, 13.4, 3, 1.4), "blood")]
def i_ex_field():   # Accel Field: spheres orbiting
    return [(ring(8, 8, 5.2, 0.4, 0.5), "pink"),
            *[(disc(8 + math.cos(k * math.pi / 3) * 5.2, 8 + math.sin(k * math.pi / 3) * 5.2, 1.5), "star") for k in range(6)],
            (star(8, 8, 2.2, 1.0), "bone")]
def i_ex_bits():   # Blaster Bits: two small cannons firing
    return [*plate_diamond(), (union(poly([(2.6, 4), (6.6, 4), (6.6, 6.6), (2.6, 6.6)], 0.7), poly([(2.6, 9.4), (6.6, 9.4), (6.6, 12), (2.6, 12)], 0.7)), "steel"),
            (union(line(6.6, 5.3, 14.4, 5.3, 1.1, 0.8), line(6.6, 10.7, 14.4, 10.7, 1.1, 0.8)), "pink"),
            (union(line(6.6, 5.3, 14.4, 5.3, 0.35, 1.0), line(6.6, 10.7, 14.4, 10.7, 0.35, 1.0)), "bone")]
def i_ex_guard():   # Wide Area Protection: a huge round shield with a star
    return [(disc(8, 8, 6.8, 0.25), "pink"), (ring(8, 8, 6.8, 0.9, 0.9), "bone"), (ring(8, 8, 4.6, 0.5, 0.7), "pink"),
            (star5(8, 8.2, 3.2), "star")]
def i_so_flash():   # Flash Strike: a blur dash ending in a spark
    ls = [(lambda x, y, yy=yy: (0.25 + x / 16 * 0.7) if (1 < x < 11 and abs(y - yy) < 0.6) else 0, "volt") for yy in (5.6, 8, 10.4)]
    return [*ls, (star(12.4, 8, 3.6, 1.0), "bone"), (bolt([(12.6, 3), (11, 7), (13.6, 8.6), (11.6, 13.4)], 0.7, 1.0), "volt")]
def i_so_after():   # Afterimage: three fading silhouettes
    fig = lambda cx, v: union(disc(cx, 4.4, 1.6, v), poly([(cx - 1.8, 6.2), (cx + 1.8, 6.2), (cx + 2.4, 14.4), (cx - 2.4, 14.4)], v))
    return [(fig(4, 0.3), "volt"), (fig(8, 0.55), "volt"), (fig(12, 0.9), "steel"), (line(12, 7, 12, 14, 0.4, 0.9), "volt")]
def i_so_breaker():   # Zamber Breaker: a giant lightning greatsword
    blade = poly([(3, 13), (12.2, 2.2), (14, 4), (4.8, 14.6)], 0.8, (0.04, -0.04))
    return [*plate_disc(), (blade, "volt"), (line(3.6, 13.8, 13, 3.1, 0.4, 1.0), "bone"),
            (line(1.6, 11.6, 5.8, 15.6, 0.9, 0.7), "steel"), (bolt([(9, 9), (11.6, 11), (10.4, 11.6), (13.6, 14.6)], 0.5, 1.0), "bone")]


# ---- Sayaka (380..382), Oktavia (383..385), Envoy Sayaka (386..388) + Row-2 Kits (389..397) ----
def i_syk_presto():   # Presto Slash: three rapid diagonal aqua sword arcs
    return [*plate_disc(),
            (line(2.2, 11.4, 10.6, 2.4, 1.0, 0.7), "aqua"),
            (line(3.8, 13.6, 13.4, 3.6, 1.3, 0.9), "aqua"),
            (line(6.4, 14.2, 14.2, 6.4, 1.0, 0.75), "sky"),
            (line(4.4, 13.0, 13.2, 4.0, 0.45, 1.0), "bone"),
            (star(13.0, 3.6, 2.8, 1.0), "bone")]

def i_syk_rondo():    # Sword Rondo: ring of 6 orbiting cutlasses around a glowing core
    blades = []
    for k in range(6):
        a = k * math.pi / 3
        x0, y0 = 8 + math.cos(a) * 3.0, 8 + math.sin(a) * 3.0
        x1, y1 = 8 + math.cos(a + 0.35) * 6.8, 8 + math.sin(a + 0.35) * 6.8
        blades.append((line(x0, y0, x1, y1, 0.85, 0.9, taper=True), "aqua" if k % 2 == 0 else "sky"))
    return [(ring(8, 8, 4.8, 0.6, 0.6), "sky"), *blades, (disc(8, 8, 2.0), "gold"), (star(8, 8, 2.4, 1.0), "bone")]

def i_syk_pain():     # Pain Suppression: blue soul gem with bright healing cross and burst sparks
    return [*plate_disc(),
            (ellipse(8, 8.6, 4.2, 5.2), "aqua"),
            (poly([(5.6, 3.2), (10.4, 3.2), (9.6, 4.8), (6.4, 4.8)], 0.9), "gold"),
            (union(line(8, 5.6, 8, 11.6, 1.0, 1.0), line(5.2, 8.6, 10.8, 8.6, 1.0, 1.0)), "bone"),
            (star(3.0, 4.0, 2.4, 1.0), "aqua"), (star(13.2, 12.6, 2.2, 1.0), "bone")]

def i_okt_wheel():    # Wheel of Fate: dark-gold 8-spoked wheel with crimson hub
    spokes = [line(8, 8, 8 + math.cos(k * math.pi / 4) * 6.2, 8 + math.sin(k * math.pi / 4) * 6.2, 0.65, 0.85) for k in range(8)]
    return [(ring(8, 8, 6.2, 1.25, 0.95), "gold"), (ring(8, 8, 5.6, 0.55, 0.8), "blood"),
            (union(*spokes), "gold"), (disc(8, 8, 2.4), "blood"), (disc(8, 8, 1.1), "bone")]

def i_okt_orch():     # Orchestra: golden baton and floating musical notes on dark stage
    n1 = union(ellipse(5.0, 11.6, 1.8, 1.3), line(6.4, 11.4, 6.4, 4.6, 0.8, 0.9))
    n2 = union(ellipse(10.8, 10.2, 1.8, 1.3), line(12.2, 10.0, 12.2, 3.4, 0.8, 0.9))
    beam = line(6.4, 4.6, 12.2, 3.4, 1.0, 0.95)
    return [*plate_disc(), (union(n1, n2, beam), "gold"),
            (line(2.2, 13.6, 13.8, 7.0, 0.65, 0.95), "mermaid"), (star(13.4, 7.0, 2.2, 1.0), "bone")]

def i_okt_cleave():   # Lovestruck Cleave: heavy knight greatsword with crimson crescent arc
    blade = poly([(2.8, 13.2), (11.6, 2.2), (14.2, 4.2), (5.2, 14.6)], 0.85, (0.04, -0.04))
    return [*plate_disc(), (ring(8, 8, 6.4, 1.1, 0.85), "blood"), (blade, "mermaid"),
            (line(3.8, 13.4, 12.8, 3.2, 0.45, 1.0), "gold"), (line(1.8, 11.4, 5.8, 15.0, 1.0, 0.9), "gold")]

def i_env_cross():    # Tidal Cross: twin luminous X-crossed sacred blades
    return [*plate_disc(),
            (line(2.2, 2.4, 13.8, 13.6, 1.3, 0.9), "aqua"),
            (line(13.8, 2.4, 2.2, 13.6, 1.3, 0.9), "gold"),
            (line(2.6, 2.8, 13.4, 13.2, 0.45, 1.0), "bone"),
            (line(13.4, 2.8, 2.6, 13.2, 0.45, 1.0), "bone"),
            (star(8, 8, 3.4, 1.0), "bone")]

def i_env_res():      # Mermaid Concerto: crowned knight silhouette with golden harmonic rings
    return [(ring(8, 8, 6.8, 0.75, 0.75), "aqua"), (ring(8, 8, 4.8, 0.6, 0.85), "gold"),
            (disc(8, 5.2, 2.1), "aqua"), (poly([(4.4, 14.2), (6.0, 7.4), (10.0, 7.4), (11.6, 14.2)], 0.85), "sky"),
            (star5(8, 3.2, 2.0), "gold"), (star(8, 9.6, 2.2, 1.0), "bone")]

def i_env_tide():     # Oceanic Redemption: swirling sacred ocean vortex around a pure gem
    return [(ring(8, 8, 6.6, 1.0, 0.8), "aqua"), (ring(8, 8, 4.5, 0.85, 0.9), "sky"),
            (ellipse(8, 8, 2.5, 3.4), "gold"), (disc(7.4, 7.2, 1.0), "bone"),
            (star(3.2, 3.2, 2.4, 1.0), "bone"), (star(12.8, 12.8, 2.4, 1.0), "aqua")]

def i_syk_tempo():    # Aqua Tempo (toggle): cutlass blade wrapped in water spiral + upward stat chevrons
    return [*plate_diamond(),
            (line(3.2, 13.4, 12.8, 3.0, 1.25, 0.9), "aqua"),
            (line(3.8, 13.0, 12.6, 3.4, 0.4, 1.0), "bone"),
            (line(2.2, 10.6, 5.6, 13.8, 0.9, 0.85), "gold"),
            (union(line(10.0, 11.4, 12.0, 9.2, 0.8, 0.95), line(12.0, 9.2, 14.0, 11.4, 0.8, 0.95)), "gold"),
            (union(line(10.0, 14.0, 12.0, 11.8, 0.8, 0.95), line(12.0, 11.8, 14.0, 14.0, 0.8, 0.95)), "aqua")]

def i_syk_shell():    # Hollow Shell (passive): cracked silver breastplate glowing with aqua fire
    return [*plate_disc(),
            (poly([(3.4, 3.2), (12.6, 3.2), (12.0, 10.0), (8, 14.2), (4.0, 10.0)], 0.85, (0, -0.04)), "steel"),
            (bolt([(8.0, 3.6), (6.6, 7.2), (9.4, 9.4), (7.6, 13.4)], 0.85, 1.0), "aqua"),
            (disc(8, 7.8, 1.8), "aqua"), (star(8, 7.8, 2.2, 1.0), "bone")]

def i_syk_tempest():  # Cutlass Tempest: five cutlasses raining down diagonally
    sw = [line(1.6 + k * 2.8, 2.0 + (k % 2) * 1.4, 4.4 + k * 2.8, 11.4 + (k % 2) * 1.4, 0.75, 0.9, taper=True) for k in range(4)]
    return [*plate_disc(), *[(s, "aqua" if i % 2 == 0 else "sky") for i, s in enumerate(sw)],
            (ellipse(8, 13.6, 5.8, 1.3), "sky"), (line(3.2, 13.6, 12.8, 13.6, 0.45, 1.0), "bone")]

def i_okt_hall():     # Concert Hall (toggle): crimson stage curtains and golden stave lines
    staves = [line(2.0, 4.8 + k * 1.8, 14.0, 4.8 + k * 1.8, 0.45, 0.75) for k in range(4)]
    return [*plate_disc(), (union(*staves), "gold"),
            (poly([(1.4, 1.6), (5.2, 1.6), (3.8, 14.4), (1.4, 14.4)], 0.55), "blood"),
            (poly([(14.6, 1.6), (10.8, 1.6), (12.2, 14.4), (14.6, 14.4)], 0.55), "blood"),
            (ellipse(8.0, 9.2, 1.9, 1.4), "gold"), (line(9.5, 9.0, 9.5, 3.6, 0.75, 1.0), "bone")]

def i_okt_armor():    # Rusted Knight Armor (passive): visored knight shield with gear teeth
    return [*plate_disc(),
            (poly([(3.0, 2.6), (13.0, 2.6), (12.8, 9.0), (8, 14.6), (3.2, 9.0)], 0.85, (0, -0.04)), "mermaid"),
            (line(4.4, 6.2, 11.6, 6.2, 0.75, 0.95), "gold"),
            (line(4.8, 8.6, 11.2, 8.6, 0.75, 0.95), "gold"),
            (line(8.0, 3.4, 8.0, 12.8, 0.7, 0.9), "steel"),
            (star(8, 6.2, 2.0, 1.0), "blood")]

def i_okt_finale():   # Finale: Rhapsody Maelstrom (ultimate): swirling vortex + wheel + sword
    return [(ring(8, 8, 6.8, 1.15, 0.85), "mermaid"), (ring(8, 8, 4.4, 0.9, 0.95), "blood"),
            (line(2.4, 13.6, 13.6, 2.4, 1.2, 1.0), "gold"),
            (line(2.4, 2.4, 13.6, 13.6, 0.9, 0.9), "aqua"),
            (disc(8, 8, 2.4), "blood"), (star(8, 8, 3.4, 1.0), "bone")]

def i_env_aria():     # Cycle Aria (toggle): golden melody ring with aqua wave crescent
    return [(ring(8, 8, 6.4, 0.8, 0.9), "gold"), (ring(8, 8, 4.2, 0.65, 0.85), "aqua"),
            (ellipse(7.2, 10.6, 2.0, 1.4), "aqua"), (line(8.8, 10.4, 8.8, 3.4, 0.85, 0.95), "gold"),
            (line(8.8, 3.4, 12.2, 5.2, 0.85, 0.95), "gold"), (star(4.4, 4.8, 2.0, 1.0), "bone")]

def i_env_clear():    # Clear Heartbeat (passive): luminous teardrop soul gem with pulse line
    return [*plate_disc(),
            (ellipse(8, 8.6, 4.0, 5.0), "aqua"),
            (disc(7.0, 7.2, 1.2), "bone"),
            (bolt([(2.0, 8.6), (5.2, 8.6), (6.8, 5.6), (9.2, 11.4), (10.8, 8.6), (14.0, 8.6)], 0.65, 1.0), "gold")]

def i_env_symph():    # Sword Saint Symphony (ultimate): radiant fan of sacred swords around Law star
    rays = [line(8, 12.5, 8 + math.cos(-math.pi * (0.15 + k * 0.14)) * 9.5, 12.5 + math.sin(-math.pi * (0.15 + k * 0.14)) * 10.5, 0.75, 0.95, taper=True) for k in range(6)]
    return [(ring(8, 8, 6.8, 0.65, 0.75), "gold"),
            *[(r, "aqua" if k % 2 == 0 else "gold") for k, r in enumerate(rays)],
            (star5(8, 9.6, 3.4), "dawn"), (star(8, 9.6, 2.8, 1.0), "bone")]

ICONS += [
    (i_n_axel, "pink"), (i_n_gather, "star"), (i_n_bind, "pink"),          # 42..44 = 344..346 Nanoha
    (i_m_pierce, "pink"), (i_m_prayer, "pink"), (i_m_barrier, "pink"),     # 345.. Madoka 347..349
    (i_h_slow, "violet"), (i_h_loops, "violet"), (i_h_bomb, "violet"),     # Homura 350..352
    (i_f_haken, "volt"), (i_f_electric, "volt"), (i_f_phalanx, "volt"),    # Fate 353..355
    (i_w_kiss, "grief"), (i_w_feast, "grief"), (i_w_nest, "grief"),        # Witch 356..358
    (i_hw_suppress, "murk"), (i_hw_edge, "murk"), (i_hw_reason, "murk"),   # Half-witch 359..361
    (i_um_advent, "dawn"), (i_um_concept, "gold"), (i_um_space, "pink"),   # Ultimate Madoka 362..364
    (i_dh_domain, "abyss"), (i_dh_love, "abyss"), (i_dh_feathers, "abyss"),   # Devil Homura 365..367
    (i_kg_heaven, "salv"), (i_kg_devour, "salv"), (i_kg_ascend, "salv"),   # Kriemhild 368..370
    (i_hl_march, "lily"), (i_hl_prison, "lily"), (i_hl_guillotine, "lily"),   # Homulilly 371..373
    (i_ex_field, "pink"), (i_ex_bits, "pink"), (i_ex_guard, "pink"),       # Exceed 374..376
    (i_so_flash, "volt"), (i_so_after, "volt"), (i_so_breaker, "volt"),    # Sonic 377..379
    (i_syk_presto, "aqua"), (i_syk_rondo, "aqua"), (i_syk_pain, "aqua"),   # Sayaka 380..382
    (i_okt_wheel, "mermaid"), (i_okt_orch, "mermaid"), (i_okt_cleave, "mermaid"),   # Oktavia 383..385
    (i_env_cross, "aqua"), (i_env_res, "aqua"), (i_env_tide, "aqua"),      # Envoy Sayaka 386..388
    (i_syk_tempo, "aqua"), (i_syk_shell, "aqua"), (i_syk_tempest, "aqua"), # Sayaka kit 389..391
    (i_okt_hall, "mermaid"), (i_okt_armor, "mermaid"), (i_okt_finale, "mermaid"),   # Oktavia kit 392..394
    (i_env_aria, "aqua"), (i_env_clear, "aqua"), (i_env_symph, "aqua"),    # Envoy kit 395..397
]


def icon_frames(size=16):
    """PIL images in sheet order"""
    return [render(fn(), accent, size, outline=(size >= 16)) for fn, accent in ICONS]


if __name__ == "__main__":
    import sys
    fr = icon_frames(16); sm = icon_frames(8)
    S = 6; cols = 12
    rows = (len(fr) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * 18 * S, rows * 30 * S), (34, 30, 36, 255))
    for k, im in enumerate(fr):
        x, y = (k % cols) * 18 * S, (k // cols) * 30 * S
        sheet.alpha_composite(im.resize((16 * S, 16 * S), Image.NEAREST), (x, y))
        sheet.alpha_composite(sm[k].resize((8 * S, 8 * S), Image.NEAREST), (x, y + 17 * S))
    out = sys.argv[1] if len(sys.argv) > 1 else "icons_v4.png"
    sheet.save(out); print(out)
