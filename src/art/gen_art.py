"""Procedural pixel art for the Nanoha class (DredMod). Re-runnable, no external assets.

Outputs (in build/art/):
  frames/<sprite>_<n>.png   individual frames
  atlas.png + atlas.json    packed texture page + manifest consumed by utmt/add_sprites.csx
  preview.png               4x nearest-neighbour preview next to original reference sprites
Style rules: hard pixels only, 1px dark outline (7Soul style), light from top-left,
palette restricted to PAL below (pinks derived from the game's own pink/magenta ramp, gold/red
from its item ramps, outline from its most common dark tone (20,14,18)).
"""
import json, math, os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from circles import CIRCLE_SPRITES, PARTICLE_SPRITES, ring_sayaka, inner_sayaka
from familiars import FAMILIAR_SPRITES, SAYAKA_FAMILIAR_SPRITES
from fx2 import FX2_SPRITES, SAYAKA_FX_SPRITES
from girls import GIRL_SPRITES, SAYAKA_GIRL_SPRITES
from weapons import WEAPON_SPRITES, SAYAKA_WEAPON_SPRITES

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "build", "art")

# ---------------- palette ----------------
PAL = {
    ".": None,
    "o": (20, 14, 18),        # outline (most common dark tone in the game's textures)
    # Nanoha magic pink ramp (muted to sit in the dark dungeon palette)
    "p": (92, 30, 70), "q": (158, 56, 116), "r": (222, 96, 166), "s": (247, 162, 206), "t": (255, 228, 242),
    # gold (Raising Heart frame) - from game's item gold ramp
    "g": (130, 76, 36), "h": (174, 108, 55), "i": (255, 182, 72), "j": (255, 226, 150),
    # red jewel
    "x": (100, 20, 34), "y": (190, 36, 52), "z": (255, 104, 104),
    # silver / white staff + class-icon white
    "k": (89, 86, 82), "l": (192, 192, 192), "m": (240, 240, 240), "w": (255, 255, 255),
}

def canvas(w, h): return [["."] * w for _ in range(h)]
def put(c, x, y, k):
    if 0 <= y < len(c) and 0 <= x < len(c[0]): c[y][x] = k
def disc(c, cx, cy, r, k):
    for y in range(len(c)):
        for x in range(len(c[0])):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + 0.3: c[y][x] = k
def ring(c, cx, cy, r0, r1, k):
    for y in range(len(c)):
        for x in range(len(c[0])):
            d = (x - cx) ** 2 + (y - cy) ** 2
            if r0 * r0 - 0.3 <= d <= r1 * r1 + 0.3: c[y][x] = k
def line(c, x0, y0, x1, y1, k):
    n = max(abs(x1 - x0), abs(y1 - y0)) or 1
    for i in range(n + 1):
        put(c, round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), k)
def outline(c, k="o"):
    h, w = len(c), len(c[0]); add = []
    for y in range(h):
        for x in range(w):
            if c[y][x] != ".": continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and c[yy][xx] not in (".", k):
                    add.append((x, y)); break
    for x, y in add: c[y][x] = k
def orb(c, cx, cy, r):
    """Shaded magic orb, light from top-left."""
    disc(c, cx, cy, r, "q")
    if r >= 2: disc(c, cx - 0.5, cy - 0.5, r - 1, "r")
    if r >= 2: disc(c, cx - 1, cy - 1, max(0.6, r - 2.2), "s")
    put(c, int(cx - (r > 2)), int(cy - (r > 2)), "t")
def to_img(c, palette=PAL):
    h, w = len(c), len(c[0]); im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            col = palette[c[y][x]]
            if col: im.putpixel((x, y), col + (255,))
    return im

# ---------------- 16x16 ability icons ----------------
# Originals (caster/light ability sheets) are glowing FX icons: no black outline, white-hot core,
# colour ramp falling off outward, shapes fill the 16x16 cell. Same treatment here in pink.
RAMP = ["t", "s", "r", "q", "p"]
def glow_field(w, h, fn):
    """fn(x,y)->intensity 0..1+; quantised onto the pink ramp."""
    c = canvas(w, h)
    for y in range(h):
        for x in range(w):
            v = fn(x + 0.5, y + 0.5)
            if v > 0.86: c[y][x] = "t"
            elif v > 0.66: c[y][x] = "s"
            elif v > 0.45: c[y][x] = "r"
            elif v > 0.27: c[y][x] = "q"
            elif v > 0.13: c[y][x] = "p"
    return c
def blob(px, py, cx, cy, r):
    d = math.hypot(px - cx, py - cy) / r
    return max(0.0, 1.0 - d)

def icon_divine_shooter():
    orbs = [(11.5, 4.0, 4.2), (4.5, 8.0, 3.8), (11.0, 12.0, 3.4)]
    def f(x, y):
        v = 0
        for (cx, cy, r) in orbs:
            v = max(v, blob(x, y, cx, cy, r) * 1.25)
            # comet trail toward bottom-left
            tx, ty = x - cx, y - cy
            along = (-tx + ty) / 1.414
            perp = abs(tx + ty) / 1.414
            if 0 < along < 6 and perp < 1.6: v = max(v, (1 - along / 6) * (1 - perp / 1.6) * 0.62)
        return v
    return glow_field(16, 16, f)

def icon_divine_buster():
    # diagonal beam from a magic circle at the bottom-left, like the original diagonal light strokes
    def f(x, y):
        u = (x - y) / 1.414            # across the beam
        t = (x + y) / 1.414            # along the beam (bottom-left -> top-right is along -y,+x)
        along = (x - 1.5) + (14.5 - y)
        v = 0
        if along > 4: v = max(v, (1 - abs((x + y) - 16) / 6.4) * 1.3)
        cx, cy = 3.2, 12.8
        d = math.hypot(x - cx, y - cy)
        if 2.6 < d < 3.8: v = max(v, 0.62)
        if d <= 2.6: v = max(v, 1.0)
        return v
    return glow_field(16, 16, f)

def icon_protection():
    def f(x, y):
        d = math.hypot(x - 8, y - 8)
        v = 0
        if 5.6 < d < 7.6: v = 0.75 - abs(d - 6.6) * 0.35
        if d <= 5.6: v = 0.2
        # rotated square + inner circle of the Mid-Childan sigil
        if abs(abs(x - 8) + abs(y - 8) - 5.3) < 0.75: v = max(v, 0.78)
        if abs(d - 2.6) < 0.6: v = max(v, 0.55)
        if d < 1.3: v = 1.0
        if (x - 5) ** 2 + (y - 4) ** 2 < 1.2: v = max(v, 0.95)
        return v
    return glow_field(16, 16, f)

def raising_heart(c, ox, oy, mono=False):
    """Staff: gold crescent head with red jewel, silver shaft to bottom-left."""
    G, H, I, J = ("w", "w", "w", "w") if mono else ("g", "h", "i", "j")
    hx, hy = ox + 10.0, oy + 5.0
    ring(c, hx, hy, 3.0, 4.6, H)
    for (x, y) in ((hx - 3, hy - 3), (hx - 4, hy - 2), (hx - 2, hy - 4)): put(c, int(x), int(y), J)
    for (x, y) in ((hx + 3, hy + 3), (hx + 4, hy + 2)): put(c, int(x), int(y), G)
    for (x, y) in ((hx + 3, hy - 4), (hx + 4, hy - 3), (hx + 2, hy - 5), (hx + 4, hy - 4)): put(c, int(x), int(y), ".")
    disc(c, hx, hy, 2.2, "y"); put(c, int(hx - 1), int(hy - 1), "z"); put(c, int(hx), int(hy - 1), "z"); put(c, int(hx + 1), int(hy + 1), "x")
    put(c, int(hx - 4), int(hy + 3), I); put(c, int(hx - 3), int(hy + 4), I); put(c, int(hx - 4), int(hy + 4), J)
    line(c, int(hx - 5), int(hy + 4), ox + 1, oy + 14, "l")
    line(c, int(hx - 4), int(hy + 5), ox + 2, oy + 15, "k")
    line(c, int(hx - 5), int(hy + 5), ox + 1, oy + 15, "m")

def icon_raising_heart():
    c = canvas(16, 16); raising_heart(c, 0, 0)
    # soft pink aura behind (like original passive icons' glow)
    return c
def icon_protection_aura():
    return glow_field(16, 16, lambda x, y: 0.42 - math.hypot(x - 10, y - 5) * 0.045)

# ---------------- class icon 13x16 (white silhouette like the originals) ----------------
def class_icon():
    rows = [
        "......wwww...",
        "....wwwwwww.w",
        "...www...www.",
        "...ww.www.ww.",
        "...ww.www.ww.",
        "...www...www.",
        "....wwwwwww..",
        "...wwwwwww...",
        "..wwww.......",
        "..www........",
        ".www.........",
        ".www.........",
        "www..........",
        "www..........",
        "ww...........",
        "w............",
    ]
    return [list(r) for r in rows]

# ---------------- 8x8 incantation icons ----------------
def inc_shooter():
    return glow_field(8, 8, lambda x, y: max(blob(x, y, 5.2, 2.8, 2.6), blob(x, y, 2.6, 5.4, 2.4)) * 1.3)
def inc_buster():
    return glow_field(8, 8, lambda x, y: (1 - abs(y - 4) / 3.2) * 1.2 if x > 1 else (0.6 if abs(y - 4) < 3 else 0))
def inc_protection():
    return glow_field(8, 8, lambda x, y: max(0.8 - abs(math.hypot(x - 4, y - 4) - 2.8) * 0.6, 1.0 if math.hypot(x - 4, y - 4) < 1 else 0))

# ---------------- projectile: Divine Shooter sphere (same layout as energy_missile_spr: 16x16,
# origin 8,8, pointing right, rotated by the game via image_angle) ----------------
def proj_shooter():
    def f(x, y):
        v = blob(x, y, 9.5, 8.0, 5.2) * 1.4             # sphere
        # three streaming streaks behind the sphere (like the original's flame tongues)
        for sy, ln in ((5.0, 6.5), (8.0, 9.0), (11.0, 6.5)):
            tx = 7.0 - x
            if 0 <= tx < ln and abs(y - sy) < 1.1:
                v = max(v, (1 - tx / ln) * 0.85 + 0.05)
        return v
    c = glow_field(16, 16, f)
    for (x, y) in ((9, 6), (10, 6), (9, 7)): put(c, x, y, "t")
    return c

# ---------------- projectile: Divine Buster beam (same layout as energy_beam_spr: 16x9, 3 frames:
# muzzle / repeating body / tip, origin 0,4) ----------------
def _beam_v(y):
    d = abs(y - 4.5)
    return 1.05 - d / 3.6
def beam_muzzle():
    def f(x, y):
        d = abs(y - 4.5)
        v = _beam_v(y) if x >= 4 else 0
        e = math.hypot((x - 4.0) * 1.0, d * 0.85)       # rounded muzzle like the original
        if x < 4: v = max(v, 1.05 - e / 3.6)
        if 1.5 <= x < 2.5 and d < 4.4: v = max(v, 0.5)   # thin magic-circle rim
        return v
    return glow_field(16, 9, f)
def beam_body():
    return glow_field(16, 9, lambda x, y: _beam_v(y))
def beam_tip():
    def f(x, y):
        v = _beam_v(y) * (1 - max(0, x - 4) / 13.0)
        if x > 10 and abs(y - 4.5) < 1.0: v = max(v, 0.6)
        return v
    return glow_field(16, 9, f)


# =====================================================================================
# Magical Girl tree (v2): per-character glow ramps, class silhouettes, ability sheet.
# Ability sheet frame n == ability id 303 + n (see src/dll/features.cpp).
# =====================================================================================
RAMPS = {
    # name: 5 colours dark -> hot, same structure as the pink ramp
    "pink":   [(92, 30, 70), (158, 56, 116), (222, 96, 166), (247, 162, 206), (255, 228, 242)],
    "gem":    [(24, 70, 78), (40, 122, 128), (84, 190, 180), (170, 236, 220), (240, 255, 250)],   # soul gem teal
    "violet": [(52, 30, 84), (92, 52, 140), (146, 96, 206), (198, 160, 240), (244, 230, 255)],   # Homura
    "volt":   [(96, 70, 20), (170, 130, 30), (236, 200, 60), (255, 236, 130), (255, 252, 226)],  # Fate
    "grief":  [(30, 12, 34), (62, 20, 64), (110, 34, 104), (170, 70, 150), (226, 150, 210)],     # Witch
    "murk":   [(20, 40, 44), (36, 70, 72), (70, 110, 100), (130, 160, 140), (210, 226, 210)],    # Half-witch
}
def ramp_img(c, ramp):
    keys = {"p": 0, "q": 1, "r": 2, "s": 3, "t": 4}
    h, w = len(c), len(c[0]); im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            k = c[y][x]
            if k in keys: im.putpixel((x, y), RAMPS[ramp][keys[k]] + (255,))
            elif PAL.get(k): im.putpixel((x, y), PAL[k] + (255,))
    return im
class Ramped:
    """frame function wrapper carrying its colour ramp (build() renders via ramp_img)."""
    def __init__(self, fn, ramp): self.fn, self.ramp, self.__name__ = fn, ramp, fn.__name__
    def __call__(self): return self.fn()

def seg_dist(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay; wx, wy = px - ax, py - ay
    t = max(0.0, min(1.0, (wx * vx + wy * vy) / (vx * vx + vy * vy + 1e-9)))
    return math.hypot(px - (ax + t * vx), py - (ay + t * vy))
def stroke(x, y, ax, ay, bx, by, w=1.2, k=1.0):
    return max(0.0, 1.0 - seg_dist(x, y, ax, ay, bx, by) / w) * k
def gem(x, y, cx, cy, rx, ry):
    d = math.hypot((x - cx) / rx, (y - cy) / ry)
    return max(0.0, 1.15 - d) * 1.2

# ---- ability icons (16x16) ----
def a_mg_bullet():  # soul-gem bolt flying up-right
    return glow_field(16, 16, lambda x, y: max(gem(x, y, 10.5, 5.5, 3.4, 3.4), stroke(x, y, 2, 14, 9, 7, 1.6, 0.7)))
def a_mg_shield():  # hexagonal shield
    def f(x, y):
        d = max(abs(x - 8) * 0.866 + abs(y - 8) * 0.5, abs(y - 8))
        v = 0.9 - abs(d - 5.8) * 0.6 if abs(d - 5.8) < 1.2 else (0.22 if d < 5.8 else 0)
        return max(v, gem(x, y, 8, 8, 1.8, 2.4))
    return glow_field(16, 16, f)
def a_mg_burst():  # radial burst around a gem
    def f(x, y):
        a = math.atan2(y - 8, x - 8); r = math.hypot(x - 8, y - 8)
        spikes = (0.5 + 0.5 * math.cos(a * 8)) * max(0, 1 - r / 8.0) * 1.1
        return max(spikes, gem(x, y, 8, 8, 2.4, 3.0))
    return glow_field(16, 16, f)
def a_mdk_arrow():  # arrow of light with feathered trail, diagonal
    def f(x, y):
        v = stroke(x, y, 2, 14, 13, 3, 1.0, 1.1)
        v = max(v, stroke(x, y, 13, 3, 9, 3.5, 1.0, 1.0), stroke(x, y, 13, 3, 12.5, 7, 1.0, 1.0))
        for i in range(3): v = max(v, stroke(x, y, 3 + i * 2, 13 - i * 2, 1 + i * 2, 11 - i * 2, 0.9, 0.55))
        return v
    return glow_field(16, 16, f)
def a_mdk_hope():  # rising light / heart-ish petals
    def f(x, y):
        h = math.hypot(x - 5.8, y - 6.2) < 3.2 or math.hypot(x - 10.2, y - 6.2) < 3.2 or (y > 6 and abs(x - 8) < (13.5 - y) * 0.95)
        v = 0.5 if h else 0
        return max(v, gem(x, y, 8, 7.5, 2.2, 2.2), stroke(x, y, 8, 15, 8, 12, 0.8, 0.4))
    return glow_field(16, 16, f)
def a_mdk_law():  # concentric circle of the Law of Cycles
    def f(x, y):
        r = math.hypot(x - 8, y - 8)
        v = max(0.85 - abs(r - 6.5) * 0.9, 0.6 - abs(r - 3.6) * 0.9, 0)
        return max(v, 1.0 if r < 1.4 else 0)
    return glow_field(16, 16, f)
def a_hmr_stop():  # hourglass
    def f(x, y):
        w = abs(y - 8) * 0.62 + 0.6
        v = 0.75 if abs(x - 8) < w and 2.5 < y < 13.5 else 0
        v = max(v, stroke(x, y, 3, 2.5, 13, 2.5, 1.0, 1.0), stroke(x, y, 3, 13.5, 13, 13.5, 1.0, 1.0))
        if 9 < y < 13 and abs(x - 8) < w - 0.6: v = 1.0
        return v
    return glow_field(16, 16, f)
def a_hmr_bomb():  # round bomb with lit fuse
    def f(x, y):
        v = gem(x, y, 7, 9.5, 4.6, 4.6) * 0.8
        v = max(v, stroke(x, y, 10, 5.5, 13, 2.5, 0.8, 0.7), gem(x, y, 13.3, 2.3, 1.4, 1.4))
        return v
    return glow_field(16, 16, f)
def a_hmr_rewind():  # counter-clockwise arc arrow
    def f(x, y):
        r = math.hypot(x - 8, y - 8); a = math.atan2(y - 8, x - 8)
        v = 0.9 - abs(r - 5.2) * 0.9 if a > -2.4 else 0
        v = max(v, stroke(x, y, 3.2, 4.2, 2.2, 8.2, 1.0, 1.0), stroke(x, y, 3.2, 4.2, 7.0, 4.0, 1.0, 1.0))
        return max(v, 1.0 if r < 1.2 else 0)
    return glow_field(16, 16, f)
def a_fate_lancer():  # lightning spear
    def f(x, y):
        pts = [(2, 14), (6, 9), (5, 8), (10, 4), (9, 3.5), (14, 1.5)]
        v = 0
        for (ax, ay), (bx, by) in zip(pts, pts[1:]): v = max(v, stroke(x, y, ax, ay, bx, by, 1.4, 1.1))
        return v
    return glow_field(16, 16, f)
def a_fate_sonic():  # speed lines
    def f(x, y):
        v = 0
        for i, (yy, ln) in enumerate(((4, 10), (8, 13), (12, 8))):
            if 14 - ln < x < 15 and abs(y - yy) < 1.0: v = max(v, (x - (14 - ln)) / ln * 1.1)
        return v
    return glow_field(16, 16, f)
def a_fate_saber():  # scythe blade arc
    def f(x, y):
        r = math.hypot(x - 4, y - 12); a = math.atan2(y - 12, x - 4)
        v = (0.95 - abs(r - 9) * 0.55) if -1.6 < a < -0.1 else 0
        return max(v, stroke(x, y, 1, 15, 6, 7, 0.9, 0.55))
    return glow_field(16, 16, f)
def a_witch_despair():  # dark dome with thorns
    def f(x, y):
        r = math.hypot(x - 8, (y - 12) * 1.15)
        v = (0.8 - abs(r - 6.5) * 0.7) if y < 13 else 0
        for tx in (3, 8, 13): v = max(v, stroke(x, y, tx, 14, tx + (0.8 if tx < 8 else -0.8), 9.5, 0.9, 0.7))
        return v
    return glow_field(16, 16, f)
def a_witch_curse():  # orb with eye slit
    def f(x, y):
        v = gem(x, y, 8, 8, 5.4, 5.4) * 0.75
        if abs(y - 8) < 1.1 and abs(x - 8) < 3.6: v = 1.0
        return v
    return glow_field(16, 16, f)
def a_witch_frenzy():  # jagged shards outward
    def f(x, y):
        a = math.atan2(y - 8, x - 8); r = math.hypot(x - 8, y - 8)
        v = max(0, (0.5 + 0.5 * math.cos(a * 5 + 0.6)) ** 3 * (1 - abs(r - 5) / 4))
        return max(v * 1.2, gem(x, y, 8, 8, 1.8, 1.8))
    return glow_field(16, 16, f)
def a_hw_drain():  # wisp pulled into gem
    def f(x, y):
        v = gem(x, y, 4.5, 11.5, 2.6, 2.6)
        for i in range(4):
            t = i / 3.0; v = max(v, gem(x, y, 4.5 + 8 * (1 - t), 11.5 - 8 * (1 - t) + math.sin(t * 6) * 1.2, 1.3, 1.3) * (0.4 + 0.2 * i))
        return v
    return glow_field(16, 16, f)
def a_hw_taint():  # half-dark gem (left lit, right murky)
    def f(x, y):
        g = gem(x, y, 8, 8, 4.0, 5.6)
        return g if x < 8 else g * 0.45
    return glow_field(16, 16, f)
def a_hw_fangs():  # two fangs
    def f(x, y):
        v = 0
        for cx in (5.0, 11.0):
            if 2 < y < 13 and abs(x - cx) < (13 - y) * 0.28: v = max(v, 0.6 + (13 - y) * 0.03)
        return v
    return glow_field(16, 16, f)

MG_ABILITIES_V2 = [  # (frame fn, ramp) in ability-id order 303..320
    (a_mg_bullet, "gem"), (a_mg_shield, "gem"), (a_mg_burst, "gem"),
    (a_mdk_arrow, "pink"), (a_mdk_hope, "pink"), (a_mdk_law, "pink"),
    (a_hmr_stop, "violet"), (a_hmr_bomb, "violet"), (a_hmr_rewind, "violet"),
    (a_fate_lancer, "volt"), (a_fate_sonic, "volt"), (a_fate_saber, "volt"),
    (a_witch_despair, "grief"), (a_witch_curse, "grief"), (a_witch_frenzy, "grief"),
    (a_hw_drain, "murk"), (a_hw_taint, "murk"), (a_hw_fangs, "murk"),
]

# ---- v3 ability icons ----
def _star(x, y, cx, cy, r, k=1.0):   # 4-point sparkle
    dx, dy = abs(x - cx), abs(y - cy)
    return max(0.0, 1.0 - (dx * dy * 1.6 + 0.35 * (dx + dy)) / r) * k
def a_mg_transform():   # soul gem with sparkles
    return glow_field(16, 16, lambda x, y: max(gem(x, y, 8, 9, 3.2, 4.2), _star(x, y, 3.5, 3.5, 2.6, 0.9),
                                               _star(x, y, 13, 5, 2.0, 0.8), _star(x, y, 12.5, 13.5, 1.6, 0.7)))
def a_mg_ribbon():      # one ribbon band curling across, brighter at the front
    def f(x, y):
        yy = 8 + math.sin((x - 1) * 0.5) * 4.6
        d = abs(y - yy) / (1.0 + 0.5 * abs(math.cos((x - 1) * 0.5)))
        v = max(0.0, 1.05 - d * 0.55) if d < 1.6 else 0
        return v * (0.55 + 0.45 * x / 16)
    return glow_field(16, 16, f)
def a_mg_griefseed():   # grief seed: dark orb on a spike with a cap
    def f(x, y):
        v = gem(x, y, 8, 7.5, 3.4, 3.4) * 0.8
        if 10 < y < 15.5 and abs(x - 8) < (15.5 - y) * 0.35: v = max(v, 0.75)
        if 2 < y < 4.3 and abs(x - 8) < 3.2: v = max(v, 0.95)
        if abs(y - 7.5) < 0.8 and abs(x - 8) < 2.0: v = 1.0
        return v
    return glow_field(16, 16, f)
def a_mdk_rain():       # arrows falling from the top
    def f(x, y):
        v = 0
        for ax, ay in ((3, 2), (8, 5), (13, 1), (5.5, 9), (11, 8)):
            v = max(v, stroke(x, y, ax - 1.2, ay, ax + 1.2, ay + 5, 0.8, 0.9), _star(x, y, ax + 1.3, ay + 5.4, 1.2, 1.0))
        return v
    return glow_field(16, 16, f)
def a_hmr_arsenal():    # pistol silhouette + muzzle flash
    def f(x, y):
        v = 0.8 if (4 < x < 13 and 5 < y < 8.5) or (4.5 < x < 7.8 and 8 < y < 14 - (x - 4.5) * 0.3) else 0
        return max(v, _star(x, y, 14, 6.5, 2.4, 1.1), 1.0 if (9 < x < 10.5 and 8.5 < y < 10.5) else 0)
    return glow_field(16, 16, f)
def a_fate_thunder():   # cloud with two bolts
    def f(x, y):
        v = max(gem(x, y, 5.5, 4, 3.4, 2.2), gem(x, y, 10.5, 3.6, 3.8, 2.4)) * 0.55
        for pts in (((5, 6), (3.5, 10), (6, 10), (4, 15)), ((11, 6), (9.5, 9.5), (12, 9.5), (10.5, 14))):
            for (ax, ay), (bx, by) in zip(pts, pts[1:]): v = max(v, stroke(x, y, ax, ay, bx, by, 1.0, 1.1))
        return v
    return glow_field(16, 16, f)
def a_witch_form():     # witch hat with a glowing band
    def f(x, y):
        brim = abs(y - 13) < 1.2 and abs(x - 8) < 7
        cone = 1 < y < 13 and abs(x - 7 - (13 - y) * 0.35) < (y - 1) * 0.36 + 0.3
        v = 0.55 if brim or cone else 0
        if cone and abs(y - 10.5) < 0.9: v = 1.0
        return v
    return glow_field(16, 16, f)
def a_familiar():       # small round familiar with ears and eyes
    def f(x, y):
        body = gem(x, y, 8, 10, 4.6, 4.0) * 0.7
        ears = max(stroke(x, y, 5, 7, 3.5, 2.5, 1.1, 0.8), stroke(x, y, 11, 7, 12.5, 2.5, 1.1, 0.8))
        eyes = 1.0 if (abs(y - 9.5) < 0.9 and (abs(x - 6.4) < 0.9 or abs(x - 9.6) < 0.9)) else 0
        return max(body, ears, eyes)
    return glow_field(16, 16, f)
def a_um_law():         # radiant concentric circle with wing-like rays
    def f(x, y):
        r = math.hypot(x - 8, y - 8); a = math.atan2(y - 8, x - 8)
        v = max(0.9 - abs(r - 6.4) * 1.0, 0.7 - abs(r - 3.8) * 1.0, 0)
        v = max(v, (0.5 + 0.5 * math.cos(a * 12)) ** 4 * max(0, 1 - abs(r - 5) / 3) * 0.6)
        return max(v, 1.0 if r < 1.6 else 0)
    return glow_field(16, 16, f)
def a_um_arrow():       # huge arrow with a bow arc
    def f(x, y):
        r = math.hypot(x - 1, y - 15); a = math.atan2(y - 15, x - 1)
        bow = (0.9 - abs(r - 11) * 0.8) if -1.45 < a < -0.12 else 0
        shaft = stroke(x, y, 1.5, 14.5, 14, 2, 1.4, 1.1)
        head = 1.0 if (abs((x - 13.5) + (y - 2.5)) < 3.6 and math.hypot(x - 13.5, y - 2.5) < 3.6 and x + (-y) > 8) else 0
        return max(bow * 0.7, shaft, head)
    return glow_field(16, 16, f)
def _wings(x, y, k_in=1.0):
    v = 0
    for side in (-1, 1):
        for i in range(4):
            ax = 8 + side * 1.2; ay = 7 + i * 1.2
            bx = 8 + side * (6.8 - i * 0.9); by = 2.5 + i * 3.0
            v = max(v, stroke(x, y, ax, ay, bx, by, 1.0, 0.95 - i * 0.12))
    return v
def a_um_wings():
    return glow_field(16, 16, lambda x, y: max(_wings(x, y), gem(x, y, 8, 8.5, 1.6, 2.2)))
def a_dh_wings():      # black wings with a dark gem (abyss ramp)
    def f(x, y):
        v = _wings(x, y)
        for side in (-1, 1):   # jagged lower edge
            v = max(v, stroke(x, y, 8 + side * 1.5, 13, 8 + side * 6.5, 12, 0.9, 0.6))
        return max(v, gem(x, y, 8, 8.5, 1.4, 2.0))
    return glow_field(16, 16, f)
def a_doll():           # doll: round head, dress, button eyes
    def f(x, y):
        head = gem(x, y, 8, 5, 3.0, 3.0) * 0.7
        dress = 0.6 if (8 < y < 15 and abs(x - 8) < (y - 7) * 0.65) else 0
        eyes = 1.0 if abs(y - 5) < 0.8 and (abs(x - 6.8) < 0.7 or abs(x - 9.2) < 0.7) else 0
        bow = 0.95 if abs(y - 1.6) < 1.0 and 4 < x < 12 and abs(x - 8) > 0.6 else 0
        return max(head, dress, eyes, bow)
    return glow_field(16, 16, f)
def a_dh_order():       # heart pierced by a thorn line
    def f(x, y):
        h = math.hypot(x - 5.6, y - 6) < 3.1 or math.hypot(x - 10.4, y - 6) < 3.1 or (y > 6 and abs(x - 8) < (14 - y) * 1.0)
        v = 0.55 if h else 0
        return max(v, stroke(x, y, 1.5, 14, 14.5, 1.5, 0.9, 1.05))
    return glow_field(16, 16, f)
def a_kg_salvation():   # spiral vortex
    def f(x, y):
        r = math.hypot(x - 8, y - 8); a = math.atan2(y - 8, x - 8)
        d = abs(((a / (2 * math.pi)) * 3.0 - r / 2.4) % 1.0 - 0.5)
        return max(0.0, (1.0 - d * 3.2)) * max(0.0, 1.0 - r / 8.2) * 1.3
    return glow_field(16, 16, f)
def a_kg_chorus():      # three small figures
    def f(x, y):
        v = 0
        for cx, cy, s in ((3.5, 9, 0.8), (8, 7, 1.0), (12.5, 9, 0.8)):
            v = max(v, gem(x, y, cx, cy - 3 * s, 1.6 * s, 1.6 * s) * 0.9)
            if cy - 1 < y < cy + 6 * s and abs(x - cx) < (y - cy + 1) * 0.45: v = max(v, 0.55 * s + 0.2)
        return v
    return glow_field(16, 16, f)
def a_kg_tower():       # black pillar of light
    def f(x, y):
        w = 2.2 + (15 - y) * 0.05
        v = (1.0 - abs(x - 8) / w) * 1.1 if abs(x - 8) < w else 0
        base = gem(x, y, 8, 14.5, 6.5, 1.6) * 0.7
        return max(v, base)
    return glow_field(16, 16, f)
def a_hl_legion():      # three dolls in a row (small)
    def f(x, y):
        v = 0
        for cx in (3.2, 8, 12.8):
            v = max(v, gem(x, y, cx, 6, 1.9, 1.9) * 0.85)
            if 7.5 < y < 14 and abs(x - cx) < (y - 6.5) * 0.36: v = max(v, 0.6)
        return v
    return glow_field(16, 16, f)
def a_hl_rail():        # diagonal rail track with sleepers
    def f(x, y):
        v = max(stroke(x, y, 1, 11, 11, 1, 0.8, 1.0), stroke(x, y, 5, 15, 15, 5, 0.8, 1.0))
        for i in range(5):
            t = 1.5 + i * 2.6; v = max(v, stroke(x, y, t - 1.5, 12.5 - t + 1.5, t + 2.5, 16.5 - t - 2.5 + 0.0, 0.7, 0.55))
        return v
    return glow_field(16, 16, f)
def a_hl_cage():        # bird cage
    def f(x, y):
        v = 0
        if 4 < y < 14:
            for bx in (3, 5.5, 8, 10.5, 13):
                v = max(v, 0.75 if abs(x - bx) < 0.6 else 0)
        r = math.hypot((x - 8) / 5.5, (y - 5) / 3.5)
        if y < 5.2: v = max(v, 0.9 - abs(r - 1.0) * 3)
        v = max(v, stroke(x, y, 2.5, 14, 13.5, 14, 0.9, 1.0), gem(x, y, 8, 1.5, 1.0, 1.0))
        return v
    return glow_field(16, 16, f)
def a_starlight():      # star with converging streaks
    def f(x, y):
        v = _star(x, y, 8, 8, 4.6, 1.15)
        a = math.atan2(y - 8, x - 8); r = math.hypot(x - 8, y - 8)
        v = max(v, (0.5 + 0.5 * math.cos(a * 6)) ** 6 * max(0, 1 - abs(r - 6) / 2.5) * 0.7)
        return v
    return glow_field(16, 16, f)

def a_witch_labyrinth():   # labyrinth: nested square spiral
    def f(x, y):
        dx, dy = abs(x - 8), abs(y - 8); d = max(dx, dy)
        v = 0.85 if abs(d - 6.5) < 0.7 or abs(d - 4) < 0.7 or abs(d - 1.5) < 0.7 else 0
        if (x > 8 and abs(y - 8) < 1.0 and 2 < d < 6) or (x < 8 and abs(y - 8) < 1.0 and 4.6 < d < 7.5): v = 0
        return v
    return glow_field(16, 16, f)
def a_witch_body():        # cracked soul gem shell
    def f(x, y):
        g = gem(x, y, 8, 8.5, 4.6, 6.0)
        crack = abs(x - 8 - math.sin(y * 1.3) * 1.4) < 0.5
        return 0 if crack else min(g, 0.8) + (0.3 if abs(y - 5) < 0.8 and abs(x - 8) < 2 else 0)
    return glow_field(16, 16, f)
def a_witch_lord():        # crown over small familiar eyes
    def f(x, y):
        crown = 0.9 if (4 < y < 8 and 3 < x < 13 and (y > 6 or abs((x - 3) % 3.3 - 1.65) < (y - 4) * 0.6)) else 0
        eyes = 1.0 if abs(y - 11.5) < 1.0 and (abs(x - 5.5) < 1.0 or abs(x - 10.5) < 1.0) else 0
        return max(crown, eyes, gem(x, y, 8, 11.5, 6, 3.2) * 0.35)
    return glow_field(16, 16, f)

RAMPS.update({
    "dawn":  [(110, 70, 40), (190, 130, 90), (250, 196, 170), (255, 232, 210), (255, 252, 240)],   # Ultimate Madoka
    "abyss": [(16, 8, 20), (44, 14, 40), (96, 22, 60), (160, 40, 80), (226, 120, 150)],           # Devil Homura
    "salv":  [(20, 16, 24), (50, 44, 60), (96, 90, 120), (160, 156, 190), (232, 230, 250)],      # Kriemhild
    "lily":  [(36, 14, 14), (80, 30, 26), (140, 60, 44), (204, 120, 80), (250, 210, 170)],        # Homulilly
    "star":  [(60, 40, 120), (120, 70, 190), (200, 120, 230), (250, 190, 240), (255, 250, 255)],  # Starlight Breaker
})
MG_ABILITIES = [  # (frame fn, ramp): frame n == ability id 303 + n; frame 30 = Starlight Breaker (id 196)
    (a_mg_transform, "gem"), (a_mg_ribbon, "gem"), (a_mg_griefseed, "gem"),
    (a_mdk_arrow, "pink"), (a_mdk_hope, "pink"), (a_mdk_rain, "pink"),
    (a_hmr_stop, "violet"), (a_hmr_arsenal, "violet"), (a_hmr_rewind, "violet"),
    (a_fate_lancer, "volt"), (a_fate_sonic, "volt"), (a_fate_thunder, "volt"),
    (a_witch_form, "grief"), (a_familiar, "grief"), (a_witch_curse, "grief"),
    (a_hw_taint, "murk"), (a_familiar, "murk"), (a_hw_fangs, "murk"),
    (a_um_law, "dawn"), (a_um_arrow, "dawn"), (a_um_wings, "dawn"),
    (a_dh_wings, "abyss"), (a_doll, "abyss"), (a_dh_order, "abyss"),
    (a_kg_salvation, "salv"), (a_kg_chorus, "salv"), (a_kg_tower, "salv"),
    (a_hl_legion, "lily"), (a_hl_rail, "lily"), (a_hl_cage, "lily"),
    (a_witch_labyrinth, "grief"), (a_witch_body, "grief"), (a_witch_lord, "grief"),   # 333-335: witch race passives
    (a_starlight, "star"),
] + [(a_starlight, "star")] * 62   # v4+: frames 34..95 = abilities 336..397 (only the count is used: art from icons_v4)
import icons_v4 as _v4
_V4_16 = _v4.icon_frames(16); _V4_8 = _v4.icon_frames(8)
assert len(_V4_16) == len(MG_ABILITIES)
def small(fn):
    """8x8 incantation icon from the 16x16 frame: 2x2 max-pool of intensities."""
    order = {".": 0, "p": 1, "q": 2, "r": 3, "s": 4, "t": 5}
    inv = {v: k for k, v in order.items()}
    def g():
        big = fn(); c = canvas(8, 8)
        for y in range(8):
            for x in range(8):
                c[y][x] = inv[max(order.get(big[2 * y + j][2 * x + i], 0) for i in (0, 1) for j in (0, 1))]
        return c
    g.__name__ = "inc_" + fn.__name__
    return g

# ---- class icons 13x16 white silhouettes ----
def _sil(fn):
    c = canvas(13, 16)
    for y in range(16):
        for x in range(13):
            if fn(x + 0.5, y + 0.5): c[y][x] = "w"
    return c
def ci_magicalgirl():   # soul gem: egg + cross-guard ring + small crown
    return _sil(lambda x, y: (math.hypot((x - 6.5) / 4.2, (y - 9.5) / 5.6) < 1.0 and not math.hypot(x - 5.0, y - 7.5) < 1.3)
                or (2.6 < y < 4.4 and abs(x - 6.5) < 3.6) or (0.5 < y < 3 and abs(x - 6.5) < 1.3))
def ci_madoka():        # bow with string + arrow
    def f(x, y):
        r = math.hypot(x - 1.5, y - 8); a = abs(y - 8)
        bow = abs(r - 9.5) < 1.2 and x > 3
        string = abs(x - 3.2) < 0.7 and a < 7.6
        arrow = abs(y - 8) < 0.7 and 3 < x < 12.5 or (abs(y - 8) < 2.2 - (12.5 - x) * 0.9 and x > 10)
        return bow or string or arrow
    return _sil(f)
def ci_homura():        # round buckler shield with hourglass gap
    def f(x, y):
        r = math.hypot(x - 6.5, y - 8)
        gl = abs(x - 6.5) < abs(y - 8) * 0.5 + 0.6 and abs(y - 8) < 4
        return (r < 6.2 and not (r < 4.6 and not gl)) or (r < 2.0 and False)
    return _sil(f)
def ci_fate():          # scythe: shaft + curved blade
    def f(x, y):
        shaft = seg_dist(x, y, 2, 15.5, 9.5, 1.5) < 0.9
        r = math.hypot(x - 9.5, y - 6.5); a = math.atan2(y - 6.5, x - 9.5)
        blade = 3.6 < r < 6.4 - max(0, -1.6 - a) * 1.2 and -3.14 < a < -1.0
        return shaft or blade
    return _sil(f)
def ci_witch():         # pointed witch hat
    def f(x, y):
        brim = abs(y - 13) < 1.1 and abs(x - 6.5) < 6.2
        cone = 1 < y < 13 and abs(x - 5.5 - (13 - y) * 0.25) < (y - 1) * 0.36 + 0.4
        return brim or cone
    return _sil(f)
def ci_halfwitch():     # soul gem cracked down the middle (right half missing chunks)
    def f(x, y):
        egg = math.hypot((x - 6.5) / 4.0, (y - 9.0) / 5.4) < 1.0
        crack = abs(x - 6.5 - math.sin(y * 1.7) * 0.9) < 0.6
        return (egg and not crack) or (2.5 < y < 4.2 and abs(x - 6.5) < 3.5)
    return _sil(f)

def ci_ultmadoka():     # wings spread around a small circle
    def f(x, y):
        r = math.hypot(x - 6.5, y - 6)
        ring_ = abs(r - 2.2) < 0.8
        w = False
        for side in (-1, 1):
            for i in range(3):
                if seg_dist(x, y, 6.5 + side * 2.5, 7 + i, 6.5 + side * (6.2 - i), 2 + i * 3.5) < 0.75: w = True
        robe = 9 < y < 15.5 and abs(x - 6.5) < (y - 8) * 0.55
        return ring_ or w or robe
    return _sil(f)
def ci_devilhomura():   # bat-like wings with a diamond core
    def f(x, y):
        core = abs(x - 6.5) / 1.6 + abs(y - 8) / 2.6 < 1
        w = False
        for side in (-1, 1):
            if seg_dist(x, y, 6.5 + side * 1.5, 7, 6.5 + side * 6, 2) < 0.8: w = True
            for i, ty in enumerate((7.5, 10, 12.5)):
                if seg_dist(x, y, 6.5 + side * 6, 2, 6.5 + side * (5.5 - i * 1.5), ty) < 0.7: w = True
        return core or w
    return _sil(f)
def ci_kriemhild():     # tall dark figure with a halo-tree crown
    def f(x, y):
        body = 5 < y < 16 and abs(x - 6.5) < 1.4 + (y - 5) * 0.28
        crown = False
        for i in range(5):
            a = math.pi * (0.15 + i * 0.175)
            if seg_dist(x, y, 6.5, 5, 6.5 - math.cos(a) * 5.5, 5 - math.sin(a) * 4.5) < 0.6: crown = True
        return body or crown
    return _sil(f)
def ci_homulilly():     # doll head with a big bow and a skirt
    def f(x, y):
        head = math.hypot(x - 6.5, y - 6) < 3.2 and not (abs(y - 6.3) < 0.7 and (abs(x - 5.2) < 0.6 or abs(x - 7.8) < 0.6))
        bow = (abs(y - 2) < 1.3 and abs(x - 6.5) < 5.5 and abs(x - 6.5) > 0.7 and abs(y - 2) < 1.4 - abs(abs(x - 6.5) - 3) * 0.2)
        skirt = 9 < y < 16 and abs(x - 6.5) < (y - 8.5) * 0.75
        return head or bow or skirt
    return _sil(f)
def ri_witch():         # race icon: witch with hat and cape
    def f(x, y):
        hat = (1 < y < 5.8 and abs(x - 6 - (5.8 - y) * 0.4) < (y - 1) * 0.45) or (abs(y - 5.8) < 0.7 and abs(x - 6.5) < 4.6)
        head = math.hypot(x - 6.5, y - 7.8) < 1.8
        cape = 9 < y < 16 and abs(x - 6.5) < 1.2 + (y - 9) * 0.6 and not (y > 14 and abs(x - 6.5) < 0.8)
        return hat or head or cape
    return _sil(f)

from class_icons_v4 import (ci_magicalgirl, ci_madoka, ci_homura, ci_fate, ci_witch, ci_halfwitch,
    ci_ultmadoka, ci_devilhomura, ci_kriemhild, ci_homulilly, ri_witch, ri_girl,
    ci_sayaka, ci_envoysayaka, ci_oktavia)   # v4+ overrides
SPRITES = [
    # name, origin, frames, template (copy flags from)
    ("Incantation_EnergyMissile_0", (8, 8), [proj_shooter], "energy_missile_spr"),
    ("Incantation_EnergyBeam_0", (0, 4), [beam_muzzle, beam_body, beam_tip], "energy_beam_spr"),
    ("nanoha_icon_spr", (0, 0), [class_icon], "caster_icon_spr"),
    ("nanoha_abilities_spr", (0, 0), [icon_divine_shooter, icon_divine_buster, icon_protection, icon_raising_heart], "caster_abilities_spr"),
    ("nanoha_incantation_spr", (5, 5), [inc_shooter, inc_buster, inc_protection], "incantation_icons_spr"),
    # ---- v2 (append only: earlier sprite indices must not move) ----
    ("mg_icon_magicalgirl", (0, 0), [ci_magicalgirl], "caster_icon_spr"),
    ("mg_icon_madoka", (0, 0), [ci_madoka], "caster_icon_spr"),
    ("mg_icon_homura", (0, 0), [ci_homura], "caster_icon_spr"),
    ("mg_icon_fate", (0, 0), [ci_fate], "caster_icon_spr"),
    ("mg_icon_witch", (0, 0), [ci_witch], "caster_icon_spr"),
    ("mg_icon_halfwitch", (0, 0), [ci_halfwitch], "caster_icon_spr"),
    ("mg_abilities_spr", (0, 0), [(lambda k=k: _V4_16[k]) for k in range(len(MG_ABILITIES))], "caster_abilities_spr"),
    ("mg_incantation_spr", (5, 5), [(lambda k=k: _V4_8[k]) for k in range(len(MG_ABILITIES))], "incantation_icons_spr"),
    # ---- v3: magic circles + particles for the DLL-drawn cast VFX (src/art/circles.py) ----
] + [(n, (32, 32), [f], "energy_missile_spr") for n, f in CIRCLE_SPRITES]   + [(n, (8, 8), [f], "energy_missile_spr") for n, f in PARTICLE_SPRITES] + [
    # ---- v3b: advanced classes, witch race ----
    ("mg_icon_ultmadoka", (0, 0), [ci_ultmadoka], "caster_icon_spr"),
    ("mg_icon_devilhomura", (0, 0), [ci_devilhomura], "caster_icon_spr"),
    ("mg_icon_kriemhild", (0, 0), [ci_kriemhild], "caster_icon_spr"),
    ("mg_icon_homulilly", (0, 0), [ci_homulilly], "caster_icon_spr"),
    ("mg_race_witch", (0, 0), [ri_witch], "caster_icon_spr"),
] + [(n, (9, 17), fns, "human_spr") for n, fns in FAMILIAR_SPRITES]
SPRITES += [(n, o, [f], "energy_missile_spr") for n, o, f in FX2_SPRITES]   # v4: spell FX (src/art/fx2.py)
SPRITES += [(n, (8, 15), fns, "human_spr") for n, fns in GIRL_SPRITES]   # v5: girl race (src/art/girls.py)
SPRITES += [("mg_race_girl", (0, 0), [ri_girl], "caster_icon_spr")]
SPRITES += WEAPON_SPRITES   # v6: exclusive weapons (src/art/weapons.py)
# ---- v7: Sayaka Miki, Oktavia & Envoy (append only: keep all earlier sprite indices unchanged) ----
SPRITES += [
    ("mg_icon_sayaka", (0, 0), [ci_sayaka], "caster_icon_spr"),
    ("mg_icon_envoysayaka", (0, 0), [ci_envoysayaka], "caster_icon_spr"),
    ("mg_icon_oktavia", (0, 0), [ci_oktavia], "caster_icon_spr"),
    ("mgfx_ring_sayaka", (32, 32), [ring_sayaka], "energy_missile_spr"),
    ("mgfx_inner_sayaka", (32, 32), [inner_sayaka], "energy_missile_spr"),
]
SPRITES += [(n, o, [f], "energy_missile_spr") for n, o, f in SAYAKA_FX_SPRITES]
SPRITES += [(n, (9, 17), fns, "human_spr") for n, fns in SAYAKA_FAMILIAR_SPRITES]
SPRITES += [(n, (8, 15), fns, "human_spr") for n, fns in SAYAKA_GIRL_SPRITES]
SPRITES += SAYAKA_WEAPON_SPRITES
# ---- v8: Endless Spire mode (append only: keep all earlier sprite indices 950..1035 unchanged!) ----
from spire_art import SPIRE_SPRITES
SPRITES += SPIRE_SPRITES

def build():
    os.makedirs(os.path.join(OUT, "frames"), exist_ok=True)
    frames = []
    for name, origin, fns, tmpl in SPRITES:
        for i, fn in enumerate(fns):
            r = fn(); im = ramp_img(r, fn.ramp) if isinstance(fn, Ramped) else (r if isinstance(r, Image.Image) else to_img(r)); im.save(os.path.join(OUT, "frames", f"{name}_{i}.png"))
            frames.append((name, i, im))
    # shelf pack into 1024x1024 page with 1px padding
    PAGE = 1024; page = Image.new("RGBA", (PAGE, PAGE), (0, 0, 0, 0)); x = y = 1; rowh = 0; rects = {}
    for name, i, im in frames:
        if x + im.width + 1 > PAGE: x = 1; y += rowh + 1; rowh = 0
        assert y + im.height < PAGE, 'atlas page full'
        page.paste(im, (x, y)); rects[(name, i)] = (x, y, im.width, im.height)
        x += im.width + 1; rowh = max(rowh, im.height)
    page.save(os.path.join(OUT, "atlas.png"))
    man = {"page": os.path.join(OUT, "atlas.png"), "sprites": []}
    for name, origin, fns, tmpl in SPRITES:
        w, h = frames[[f[0] for f in frames].index(name)][2].size
        man["sprites"].append({"name": name, "w": w, "h": h, "ox": origin[0], "oy": origin[1], "template": tmpl,
                               "frames": [list(rects[(name, i)]) for i in range(len(fns))]})
    json.dump(man, open(os.path.join(OUT, "atlas.json"), "w"), indent=1)
    preview(frames)
    print("art ok:", len(frames), "frames")

def preview(frames):
    """4x preview: new frames on top row, original references (if dumped) below, on dark dungeon tone."""
    ref_dir = os.path.join(ROOT, "research", "sprites")
    refs = [os.path.join(ref_dir, n + ".png") for n in ("caster_icon_spr", "caster_abilities_spr", "light_abilities_spr", "incantation_icons_spr")]
    S = 4
    new_w = sum(im.width * S + 8 for _, _, im in frames) + 8
    ref_imgs = [Image.open(p) for p in refs if os.path.exists(p)]  # these are already 3x
    ref_imgs = [r.resize((r.width * S // 3, r.height * S // 3), Image.NEAREST) for r in ref_imgs]
    W = max(new_w, max([r.width for r in ref_imgs] + [0]) + 16)
    H = 16 * S + 24 + sum(r.height + 8 for r in ref_imgs) + 8
    pv = Image.new("RGBA", (W, H), (21, 21, 21, 255)); x = 8
    for _, _, im in frames:
        pv.paste(im.resize((im.width * S, im.height * S), Image.NEAREST), (x, 8), im.resize((im.width * S, im.height * S), Image.NEAREST)); x += im.width * S + 8
    y = 16 * S + 24
    for r in ref_imgs: pv.paste(r, (8, y)); y += r.height + 8
    pv.save(os.path.join(OUT, "preview.png"))

if __name__ == "__main__":
    build()
