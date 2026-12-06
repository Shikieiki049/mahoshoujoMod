"""Magic circles and spell particles for DredMod's own cast VFX (drawn by the DLL with draw_sprite_ext).

Every circle is two sprites that the DLL spins in opposite directions: an outer ring (with runes) and an
inner figure. They are white-cored, colour-edged RGBA images with soft (supersampled) edges and are drawn
additively, so they glow on the dark dungeon floor. Particles are small sprites spawned around the caster.
"""
import math
from PIL import Image

SS = 4  # supersampling factor


class Pen:
    """Coverage canvas (supersampled). Shapes add coverage 0..1 into one of two layers: 'core' (white-hot)
    and 'glow' (coloured halo). Rendering tints glow with the family colour and core with a pale version."""
    def __init__(self, size):
        self.n = size; self.N = size * SS
        self.core = [[0.0] * self.N for _ in range(self.N)]

    # -- primitives in sprite-pixel units (centre = size/2) --
    def _plot(self, X, Y, a):
        if 0 <= X < self.N and 0 <= Y < self.N:
            if a > self.core[Y][X]: self.core[Y][X] = a

    def circle(self, r, w=1.0, a=1.0):
        c = self.N / 2; R = r * SS; W = w * SS / 2
        for Y in range(self.N):
            for X in range(self.N):
                d = abs(math.hypot(X + 0.5 - c, Y + 0.5 - c) - R)
                if d <= W: self._plot(X, Y, a)

    def seg(self, x0, y0, x1, y1, w=1.0, a=1.0):
        c = self.n / 2
        ax, ay, bx, by = (x0 + c) * SS, (y0 + c) * SS, (x1 + c) * SS, (y1 + c) * SS
        W = w * SS / 2
        lo_x, hi_x = int(max(0, min(ax, bx) - W - 1)), int(min(self.N - 1, max(ax, bx) + W + 1))
        lo_y, hi_y = int(max(0, min(ay, by) - W - 1)), int(min(self.N - 1, max(ay, by) + W + 1))
        dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy or 1
        for Y in range(lo_y, hi_y + 1):
            for X in range(lo_x, hi_x + 1):
                px, py = X + 0.5, Y + 0.5
                t = max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
                if math.hypot(px - ax - t * dx, py - ay - t * dy) <= W: self._plot(X, Y, a)

    def poly(self, pts, w=1.0, a=1.0, closed=True):
        for i in range(len(pts) - (0 if closed else 1)):
            (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
            self.seg(x0, y0, x1, y1, w, a)

    def dot(self, x, y, r, a=1.0):
        c = self.n / 2; cx, cy, R = (x + c) * SS, (y + c) * SS, r * SS
        for Y in range(int(max(0, cy - R - 1)), int(min(self.N, cy + R + 2))):
            for X in range(int(max(0, cx - R - 1)), int(min(self.N, cx + R + 2))):
                if math.hypot(X + 0.5 - cx, Y + 0.5 - cy) <= R: self._plot(X, Y, a)

    def arc(self, r, a0, a1, w=1.0, a=1.0, steps=None):
        steps = steps or max(6, int(abs(a1 - a0) * r))
        pts = [(math.cos(a0 + (a1 - a0) * i / steps) * r, math.sin(a0 + (a1 - a0) * i / steps) * r) for i in range(steps + 1)]
        self.poly(pts, w, a, closed=False)

    def render(self, col, glow=2):
        """col = (r,g,b) family colour. Coverage -> core pixels (pale) + a soft halo `glow` px wide (colour)."""
        n = self.n
        cov = [[0.0] * n for _ in range(n)]
        for y in range(n):
            for x in range(n):
                s = 0.0
                for j in range(SS):
                    row = self.core[y * SS + j]
                    for i in range(SS): s += row[x * SS + i]
                cov[y][x] = s / (SS * SS)
        halo = [[0.0] * n for _ in range(n)]
        for y in range(n):
            for x in range(n):
                if cov[y][x] <= 0: continue
                for dy in range(-glow, glow + 1):
                    for dx in range(-glow, glow + 1):
                        yy, xx = y + dy, x + dx
                        if 0 <= yy < n and 0 <= xx < n:
                            f = cov[y][x] * max(0, 1 - math.hypot(dx, dy) / (glow + 0.8)) * 0.55
                            if f > halo[yy][xx]: halo[yy][xx] = f
        pale = tuple(int(c + (255 - c) * 0.65) for c in col)
        im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        for y in range(n):
            for x in range(n):
                c, h = cov[y][x], halo[y][x]
                a = max(c, h)
                if a <= 0.02: continue
                k = c / a if a else 0  # how much of the pixel is core
                rgb = tuple(int(pale[i] * k + col[i] * (1 - k)) for i in range(3))
                im.putpixel((x, y), rgb + (int(255 * min(1, a)),))
        return im


def runes(p, r, count, seed, size=1.6, w=0.8):
    """A ring of small angular glyphs at radius r (deterministic pseudo-random strokes)."""
    rnd = seed
    for i in range(count):
        ang = 2 * math.pi * i / count
        ux, uy = math.cos(ang), math.sin(ang)   # radial
        vx, vy = -uy, ux                         # tangential
        cx, cy = ux * r, uy * r
        pts = [(-1, -1), (1, -1), (1, 1), (-1, 1), (0, -1), (0, 1), (-1, 0), (1, 0)]
        for k in range(3):
            rnd = (rnd * 1103515245 + 12345) & 0x7fffffff; a = pts[rnd % 8]
            rnd = (rnd * 1103515245 + 12345) & 0x7fffffff; b = pts[rnd % 8]
            if a == b: continue
            p.seg(cx + (a[0] * vx + a[1] * ux) * size, cy + (a[0] * vy + a[1] * uy) * size,
                  cx + (b[0] * vx + b[1] * ux) * size, cy + (b[0] * vy + b[1] * uy) * size, w, 0.9)


def star_pts(n, r0, r1, rot=-math.pi / 2):
    return [((r1 if i % 2 == 0 else r0) * math.cos(rot + math.pi * i / n), (r1 if i % 2 == 0 else r0) * math.sin(rot + math.pi * i / n)) for i in range(2 * n)]


def reg(n, r, rot=-math.pi / 2):
    return [(r * math.cos(rot + 2 * math.pi * i / n), r * math.sin(rot + 2 * math.pi * i / n)) for i in range(n)]


S = 64           # circle sprite size
R = 30           # outer radius

# ---------------- colours (family) ----------------
C_MG = (120, 220, 255)      # soul-gem cyan
C_NANOHA = (255, 110, 190)  # Mid-Childa pink
C_MADOKA = (255, 150, 200)  # soft pink/gold
C_HOMURA = (170, 110, 255)  # violet
C_FATE = (255, 215, 80)     # gold lightning
C_WITCH = (200, 40, 80)     # blood crimson
C_HALF = (90, 200, 170)     # murky teal

# ---------------- outer rings ----------------
def ring_mg():
    p = Pen(S); p.circle(R, 1.2); p.circle(R - 5, 0.8); runes(p, R - 2.5, 16, 7, 1.2, 0.7)
    for x, y in reg(4, R, 0): p.dot(x, y, 1.6)
    return p.render(C_MG)

def ring_nanoha():   # Mid-Childa: double ring, runes, small circles on the ring
    p = Pen(S); p.circle(R, 1.4); p.circle(R - 6, 1.0); runes(p, R - 3, 20, 3, 1.3, 0.7)
    for x, y in reg(4, R - 3, -math.pi / 4): p.dot(x, y, 2.4, 0.9)
    return p.render(C_NANOHA)

def ring_madoka():   # petals around the ring
    p = Pen(S); p.circle(R - 4, 1.0); p.circle(R - 8, 0.6)
    for i in range(12):
        a = 2 * math.pi * i / 12
        pts = []
        for k in range(9):
            t = k / 8; ang = a + (t - 0.5) * 0.42 * math.sin(t * math.pi) * 2.2
            rr = R - 4 + 5 * math.sin(t * math.pi)
            pts.append((math.cos(a + (t - 0.5) * 0.5) * (R - 4) if k in (0, 8) else math.cos(ang) * rr,
                        math.sin(a + (t - 0.5) * 0.5) * (R - 4) if k in (0, 8) else math.sin(ang) * rr))
        p.poly(pts, 0.9, closed=False)
    runes(p, R - 6, 12, 11, 1.0, 0.6)
    return p.render(C_MADOKA)

def ring_homura():   # clock face: 60 ticks, 12 long, roman-ish bars
    p = Pen(S); p.circle(R, 1.3); p.circle(R - 7, 0.8)
    for i in range(60):
        a = 2 * math.pi * i / 60; L = 5 if i % 5 == 0 else 2
        p.seg(math.cos(a) * R, math.sin(a) * R, math.cos(a) * (R - L), math.sin(a) * (R - L), 1.0 if i % 5 == 0 else 0.6)
    for x, y in reg(12, R - 9.5): p.dot(x, y, 0.9)
    return p.render(C_HOMURA)

def ring_fate():     # ring with zigzag lightning between two circles
    p = Pen(S); p.circle(R, 1.2); p.circle(R - 7, 1.0)
    pts = []
    for i in range(48):
        a = 2 * math.pi * i / 48; rr = R - 1.8 if i % 2 == 0 else R - 5.2
        pts.append((math.cos(a) * rr, math.sin(a) * rr))
    p.poly(pts, 0.8)
    return p.render(C_FATE)

def ring_witch():    # thorny ring: spikes outward and inward, broken arcs
    p = Pen(S)
    for i in range(6):
        a0 = 2 * math.pi * i / 6 + 0.12; p.arc(R - 5, a0, a0 + 0.8, 1.2)
    for i in range(18):
        a = 2 * math.pi * i / 18 + (0.05 if i % 2 else -0.05); L = 7 if i % 3 == 0 else 4
        b = 0.09
        p.poly([(math.cos(a - b) * (R - 5), math.sin(a - b) * (R - 5)), (math.cos(a) * (R - 5 + L), math.sin(a) * (R - 5 + L)),
                (math.cos(a + b) * (R - 5), math.sin(a + b) * (R - 5))], 0.8, closed=False)
    p.circle(R - 10, 0.7)
    return p.render(C_WITCH, glow=3)

def ring_half(): # one half clean (teal), the other half thorny
    p = Pen(S); p.arc(R - 3, -math.pi / 2, math.pi / 2, 1.2); p.arc(R - 7, -math.pi / 2, math.pi / 2, 0.7)
    runes(p, R - 5, 16, 5, 1.0, 0.6)
    for i in range(8):
        a = math.pi / 2 + math.pi * (i + 0.5) / 8
        p.seg(math.cos(a) * (R - 3), math.sin(a) * (R - 3), math.cos(a) * (R + 1), math.sin(a) * (R + 1), 0.9)
    p.arc(R - 3, math.pi / 2, 3 * math.pi / 2, 0.8, 0.7)
    return p.render(C_HALF)

# ---------------- inner figures ----------------
def inner_mg():      # eight-point star (two squares) + soul-gem dot
    p = Pen(S); p.poly(reg(4, 20, 0)); p.poly(reg(4, 20, math.pi / 4)); p.circle(9, 0.8); p.dot(0, 0, 2.2)
    return p.render(C_MG)

def inner_nanoha():  # rotated square with circles at its corners (Mid-Childa)
    p = Pen(S); sq = reg(4, 21, -math.pi / 4); p.poly(sq, 1.2); p.poly(reg(4, 15, math.pi / 4), 0.8)
    for x, y in sq:
        for k in range(24):
            a0, a1 = 2 * math.pi * k / 24, 2 * math.pi * (k + 1) / 24
            p.seg(x + math.cos(a0) * 4, y + math.sin(a0) * 4, x + math.cos(a1) * 4, y + math.sin(a1) * 4, 0.9)
    p.circle(7, 0.8); p.dot(0, 0, 1.8)
    return p.render(C_NANOHA)

def inner_madoka():  # five-petal flower + bow arcs
    p = Pen(S)
    for i in range(5):
        a = -math.pi / 2 + 2 * math.pi * i / 5
        pts = [(math.cos(a + math.sin(t * math.pi) * 0.55 * (1 if s else -1)) * (20 * t), math.sin(a + math.sin(t * math.pi) * 0.55 * (1 if s else -1)) * (20 * t))
               for s in (1, 0) for t in ([k / 10 for k in range(11)] if s else [1 - k / 10 for k in range(11)])]
        p.poly(pts, 0.9)
    p.circle(5, 0.8); p.dot(0, 0, 1.6)
    return p.render(C_MADOKA)

def inner_homura():  # hourglass + two clock hands
    p = Pen(S)
    p.poly([(-11, -16), (11, -16), (1.2, 0), (11, 16), (-11, 16), (-1.2, 0)], 1.0)
    p.poly([(-7, -12), (7, -12), (0, -3)], 0.7); p.poly([(0, 5), (6, 12), (-6, 12)], 0.7)
    p.seg(-13, -16, 13, -16, 1.4); p.seg(-13, 16, 13, 16, 1.4)
    p.circle(22, 0.7)
    return p.render(C_HOMURA)

def inner_fate():    # triangle with a lightning bolt through it, small circles on corners
    p = Pen(S); tri = reg(3, 21); p.poly(tri, 1.2); p.poly(reg(3, 21, math.pi / 2), 0.7)
    for x, y in tri: p.dot(x, y, 2.0)
    p.poly([(-3, -13), (4, -2), (-2, 0), (5, 12)], 1.4, closed=False)
    return p.render(C_FATE)

def inner_witch():   # jagged star + slit eye
    p = Pen(S); p.poly(star_pts(7, 8, 21), 0.9)
    p.poly([(-8, 0), (0, -4), (8, 0), (0, 4)], 0.9); p.dot(0, 0, 1.8)
    return p.render(C_WITCH, glow=3)

def inner_half():    # cracked gem: hexagon with a crack
    p = Pen(S); p.poly(reg(6, 18, 0), 1.0); p.poly(reg(6, 11, math.pi / 6), 0.7)
    p.poly([(0, -18), (2, -8), (-2, -2), (3, 6), (0, 18)], 0.9, closed=False)
    return p.render(C_HALF)

def clock_hands():   # long + short hand, pivot at centre (separate sprite so it can spin fast)
    p = Pen(S); p.seg(0, 0, 0, -22, 1.4); p.seg(0, 0, 13, 0, 1.8); p.dot(0, 0, 2.2)
    return p.render(C_HOMURA)

C_SAYAKA = (90, 210, 255)   # ocean aqua

def ring_sayaka():   # five-line musical stave ring with bar lines and eighth-note dots
    p = Pen(S)
    for k in range(5):
        p.circle(R - k * 1.6, 0.55 if k in (1, 2, 3) else 0.95)
    for i in range(8):
        a = 2 * math.pi * i / 8
        p.seg(math.cos(a) * (R - 6.8), math.sin(a) * (R - 6.8), math.cos(a) * R, math.sin(a) * R, 0.85)
        na = a + math.pi / 8
        nr = R - 1.6 * ((i * 2) % 5)
        p.dot(math.cos(na) * nr, math.sin(na) * nr, 1.35)
    return p.render(C_SAYAKA)

def inner_sayaka():   # compass sword-star + wave arcs
    p = Pen(S)
    p.poly(star_pts(4, 5.5, 21.0, 0), 1.0)
    p.poly(star_pts(4, 4.0, 14.5, math.pi / 4), 0.75)
    p.circle(9.5, 0.85)
    for i in range(4):
        a = i * math.pi / 2 + 0.3
        p.arc(14.5, a, a + 0.95, 0.9)
    p.dot(0, 0, 2.0)
    return p.render(C_SAYAKA)

# ---------------- particles (16x16) ----------------
def pt_star():
    p = Pen(16); p.poly(star_pts(4, 1.6, 7.0), 0.8); p.dot(0, 0, 1.6)
    return p.render((255, 255, 255), glow=1)

def pt_petal():
    p = Pen(16)
    pts = [(math.cos(a) * 3.0 * math.sin(a / 2 + 0.3), math.sin(a) * 6) for a in [2 * math.pi * k / 20 for k in range(20)]]
    for r in (1.0, 0.6):
        p.poly([(x * r, y * r) for x, y in pts], 1.0)
    p.dot(0, 0, 1.0)
    return p.render(C_MADOKA, glow=1)

def pt_feather():
    p = Pen(16); p.seg(-5, 6, 5, -6, 0.8)
    for i in range(1, 9):
        t = i / 9; x, y = -5 + 10 * t, 6 - 12 * t; L = 3 * math.sin(t * math.pi)
        p.seg(x, y, x - L * 0.9, y - L * 0.4, 0.6); p.seg(x, y, x + L * 0.4, y + L * 0.9, 0.6)
    return p.render(C_HOMURA, glow=1)

def pt_bolt():
    p = Pen(16); p.poly([(-2, -7), (2, -2), (-1, -1), (3, 7)], 1.2, closed=False)
    return p.render(C_FATE, glow=1)

def pt_shard():
    p = Pen(16); p.poly([(0, -7), (2, 1), (0, 7), (-2, 1)], 0.9)
    return p.render(C_WITCH, glow=1)

CIRCLE_SPRITES = [
    ("mgfx_ring_mg", ring_mg), ("mgfx_inner_mg", inner_mg),
    ("mgfx_ring_nanoha", ring_nanoha), ("mgfx_inner_nanoha", inner_nanoha),
    ("mgfx_ring_madoka", ring_madoka), ("mgfx_inner_madoka", inner_madoka),
    ("mgfx_ring_homura", ring_homura), ("mgfx_inner_homura", inner_homura),
    ("mgfx_ring_fate", ring_fate), ("mgfx_inner_fate", inner_fate),
    ("mgfx_ring_witch", ring_witch), ("mgfx_inner_witch", inner_witch),
    ("mgfx_ring_half", ring_half), ("mgfx_inner_half", inner_half),
    ("mgfx_clock_hands", clock_hands),
]
PARTICLE_SPRITES = [
    ("mgfx_pt_star", pt_star), ("mgfx_pt_petal", pt_petal), ("mgfx_pt_feather", pt_feather),
    ("mgfx_pt_bolt", pt_bolt), ("mgfx_pt_shard", pt_shard),
]

if __name__ == "__main__":   # preview sheet on a dark floor tone, 2x
    items = CIRCLE_SPRITES + PARTICLE_SPRITES
    ims = [(n, f()) for n, f in items]
    W = 8 * (S * 2 + 8) + 8; H = 3 * (S * 2 + 8) + 8
    pv = Image.new("RGBA", (W, H), (28, 24, 30, 255)); x = y = 8
    for n, im in ims:
        big = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        if x + big.width > W: x = 8; y += S * 2 + 8
        pv.alpha_composite(big, (x, y)); x += S * 2 + 8
    import sys
    pv.save(sys.argv[1] if len(sys.argv) > 1 else "circles_preview.png")
