# Procedural 7Soul-style dark-dungeon pixel art for Endless Spire mode:
# - spire_nodes_spr (10 frames, 16x16, origin 8,8): Map node icons
# - spire_relics_spr (42 frames, 16x16, origin 8,8): 42 distinct stackable relic icons
# - spire_portal_spr (4 frames, 24x24, origin 12,12): Open Rift Portal (0..1) + Locked Seal (2..3)
# - spire_warn_spr (4 frames, 16x16, origin 8,8): Enemy spawn telegraph rune

import math
from PIL import Image

OUTLINE = (20, 14, 18, 255)

RAMPS = {
    "steel":   [(44, 48, 60), (88, 96, 114), (150, 162, 184), (210, 222, 240), (250, 252, 255)],
    "gold":    [(72, 46, 16), (140, 96, 26), (210, 158, 42), (248, 212, 92), (255, 248, 200)],
    "aqua":    [(18, 52, 76), (34, 108, 152), (64, 176, 224), (138, 226, 252), (235, 252, 255)],
    "crimson": [(68, 16, 24), (138, 26, 40), (206, 46, 62), (246, 106, 114), (255, 212, 216)],
    "purple":  [(48, 20, 68), (98, 42, 138), (158, 76, 212), (212, 146, 248), (246, 226, 255)],
    "emerald": [(20, 58, 36), (38, 118, 68), (68, 186, 104), (138, 236, 162), (228, 255, 234)],
    "fire":    [(78, 24, 14), (158, 52, 20), (228, 108, 28), (252, 182, 68), (255, 244, 192)],
    "ice":     [(28, 54, 86), (62, 116, 168), (116, 184, 232), (186, 228, 252), (242, 252, 255)],
    "pink":    [(76, 24, 58), (152, 52, 116), (222, 96, 176), (250, 166, 222), (255, 234, 248)],
    "dark":    [(30, 18, 36), (62, 36, 76), (104, 62, 128), (160, 104, 188), (220, 180, 238)],
    "bronze":  [(58, 36, 22), (112, 70, 40), (172, 114, 66), (222, 166, 114), (250, 222, 188)],
}

def _shade(ramp_name, v):
    r = RAMPS[ramp_name]
    v = max(0.0, min(0.999, v))
    idx = int(v * len(r))
    c = r[idx]
    return (c[0], c[1], c[2], 255)

def _outline(im):
    w, h = im.size
    px = im.load()
    out = im.copy()
    opx = out.load()
    for y in range(h):
        for x in range(w):
            if px[x, y][3] == 0:
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h and px[nx, ny][3] > 0:
                        opx[x, y] = OUTLINE
                        break
    return out

def _render(w, h, fn, add_outline=True):
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = im.load()
    for y in range(h):
        for x in range(w):
            res = fn(x + 0.5, y + 0.5)
            if res is not None:
                ramp, val = res
                # subtle top-left directional highlight
                lit = val + ((w * 0.5 - x) + (h * 0.5 - y)) * 0.012
                px[x, y] = _shade(ramp, lit)
    return _outline(im) if add_outline else im

def _dist_seg(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy + 1e-6
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / l2))
    return math.hypot(x - (ax + t * dx), y - (ay + t * dy))

# ---- 10 Map Node Icons (16x16) ----
def _node_combat():  # crossed steel swords
    def f(x, y):
        d1 = _dist_seg(x, y, 3, 3, 12.5, 12.5)
        d2 = _dist_seg(x, y, 13, 3, 3.5, 12.5)
        g1 = _dist_seg(x, y, 8.5, 11.5, 11.5, 8.5)
        g2 = _dist_seg(x, y, 4.5, 8.5, 7.5, 11.5)
        if g1 < 0.95 or g2 < 0.95: return ("gold", 0.72)
        if d1 < 1.05 or d2 < 1.05: return ("steel", 0.85 if min(d1, d2) < 0.55 else 0.55)
        return None
    return _render(16, 16, f)

def _node_big_combat():  # crossed aqua-gold twin broadswords + center star
    def f(x, y):
        d1 = _dist_seg(x, y, 2.5, 2.5, 13.5, 13.5)
        d2 = _dist_seg(x, y, 13.5, 2.5, 2.5, 13.5)
        if math.hypot(x - 8, y - 8) < 2.2: return ("gold", 0.95)
        if d1 < 1.25 or d2 < 1.25: return ("aqua", 0.85 if min(d1, d2) < 0.65 else 0.55)
        return None
    return _render(16, 16, f)

def _node_elite():  # horned crimson skull
    def f(x, y):
        # horns
        if (x < 5.5 and y < 6 and _dist_seg(x, y, 2, 2, 5.5, 5.5) < 1.1) or (x > 10.5 and y < 6 and _dist_seg(x, y, 14, 2, 10.5, 5.5) < 1.1):
            return ("gold", 0.7)
        if math.hypot((x - 8) * 0.95, y - 7.5) < 4.3 or (abs(x - 8) < 2.8 and 10 <= y <= 13.5):
            if (abs(x - 6.2) < 1.1 or abs(x - 9.8) < 1.1) and abs(y - 7.5) < 1.1:
                return ("crimson", 0.95)
            return ("crimson", 0.58)
        return None
    return _render(16, 16, f)

def _node_big_elite():  # crowned blazing crimson skull
    def f(x, y):
        if y < 4.8 and abs(x - 8) < 4.5 and (abs(x - 8) < 1.1 or abs(x - 4.5) < 1.1 or abs(x - 11.5) < 1.1 or y > 3.2):
            return ("gold", 0.9)
        if math.hypot((x - 8) * 0.92, y - 8.5) < 4.4 or (abs(x - 8) < 3.0 and 11 <= y <= 14):
            if (abs(x - 6.2) < 1.1 or abs(x - 9.8) < 1.1) and abs(y - 8.5) < 1.1:
                return ("gold", 0.98)
            return ("crimson", 0.72)
        return None
    return _render(16, 16, f)

def _node_boss():  # imperial crown with crimson jewel
    def f(x, y):
        if 4.5 <= y <= 12.5 and abs(x - 8) < 5.8:
            if y < 8.5:
                peak = abs(x - 8) < 1.4 or abs(x - 3.3) < 1.3 or abs(x - 12.7) < 1.3
                if not peak and y < 7.2: return None
            if math.hypot(x - 8, y - 10.2) < 1.6: return ("crimson", 0.95)
            return ("gold", 0.85 if y < 9 else 0.65)
        return None
    return _render(16, 16, f)

def _node_shop():  # golden coin pouch
    def f(x, y):
        if math.hypot((x - 8) * 0.85, (y - 9.5) * 0.95) < 4.5:
            if abs(x - 8) < 1.0 and 7.2 < y < 12.2: return ("gold", 0.95)
            return ("bronze", 0.62)
        if 2.8 < y < 5.6 and abs(x - 8) < 2.6: return ("gold", 0.8)
        return None
    return _render(16, 16, f)

def _node_forge():  # anvil + bright enchanting spark
    def f(x, y):
        # spark above anvil
        if abs(x - 8) + abs(y - 3.5) < 2.3: return ("aqua", 0.95)
        if 6.5 <= y <= 9.2 and 2.5 <= x <= 13.5: return ("steel", 0.75)
        if 9.2 < y <= 12.0 and 5.2 <= x <= 10.8: return ("steel", 0.5)
        if 12.0 < y <= 13.8 and 3.5 <= x <= 12.5: return ("steel", 0.6)
        return None
    return _render(16, 16, f)

def _node_campfire():  # crackling fire + crossed logs
    def f(x, y):
        if 10.5 <= y <= 13.5 and (_dist_seg(x, y, 3, 13, 13, 11) < 1.2 or _dist_seg(x, y, 3, 11, 13, 13) < 1.2):
            return ("bronze", 0.45)
        r = math.hypot((x - 8) * 1.15, (y - 7.5) * 0.85)
        if r < 4.0 and y < 11.5:
            return ("fire", 0.96 if r < 1.8 else 0.68)
        return None
    return _render(16, 16, f)

def _node_event():  # glowing purple arcane question mark
    def f(x, y):
        r = math.hypot(x - 8, y - 5.2)
        if abs(r - 2.6) < 1.15 and not (x < 6.5 and y > 6.0): return ("purple", 0.88)
        if abs(x - 8.2) < 1.1 and 7.2 <= y <= 10.0: return ("purple", 0.85)
        if math.hypot(x - 8.2, y - 12.6) < 1.3: return ("gold", 0.95)
        return None
    return _render(16, 16, f)

def _node_treasure():  # emerald-gold treasure chest
    def f(x, y):
        if 4.0 <= y <= 12.5 and 2.5 <= x <= 13.5:
            if abs(y - 7.5) < 0.8 or abs(x - 8) < 1.1: return ("gold", 0.85)
            if math.hypot(x - 8, y - 7.5) < 1.4: return ("emerald", 0.95)
            return ("emerald", 0.58 if y < 7.5 else 0.45)
        return None
    return _render(16, 16, f)

NODE_FRAMES = [
    _node_combat, _node_big_combat, _node_elite, _node_big_elite, _node_boss,
    _node_shop, _node_forge, _node_campfire, _node_event, _node_treasure,
]

# ---- 42 Distinct Relic Icons (16x16) ----
def _make_relic_icon(idx):
    # Each of the 42 relics gets a distinct iconic silhouette + thematic color ramp
    # Shape archetypes + accents parameterized cleanly so all 42 look unmistakably unique
    specs = [
        # Common 0..15
        ("stone", "steel", "gold"),     # 0 Whetstone
        ("lens", "aqua", "gold"),       # 1 Arcane Lens
        ("boot", "emerald", "gold"),    # 2 Swift Boots
        ("ring", "bronze", "crimson"),  # 3 Thorn Ring
        ("fang", "crimson", "steel"),   # 4 Vamp Fang
        ("flask", "aqua", "steel"),     # 5 Spare Flask
        ("shield", "steel", "bronze"),  # 6 Iron Charm
        ("gem", "crimson", "fire"),     # 7 Life Ruby
        ("drop", "aqua", "emerald"),    # 8 Spring Dew
        ("pouch", "gold", "bronze"),    # 9 Double Pouch
        ("glass", "gold", "aqua"),      # 10 Quick Glass
        ("flame", "fire", "gold"),      # 11 Spark Ember
        ("shard", "ice", "aqua"),       # 12 Frost Shard
        ("lens", "gold", "steel"),      # 13 Crit Monocle
        ("cloak", "steel", "aqua"),     # 14 Light Cloak
        ("star", "pink", "aqua"),       # 15 Soul Dust
        # Rare 16..27
        ("bolt", "aqua", "gold"),       # 16 Chain Core
        ("prism", "pink", "aqua"),      # 17 Split Prism
        ("drop", "crimson", "fire"),    # 18 Berserk Blood
        ("crown", "gold", "emerald"),   # 19 Greed Crown
        ("coil", "fire", "aqua"),       # 20 Overload Coil
        ("ring", "ice", "aqua"),        # 21 Frost Nova
        ("shield", "aqua", "gold"),     # 22 Shield Gen
        ("chalice", "crimson", "gold"), # 23 Blood Chalice
        ("seed", "dark", "purple"),     # 24 Grief Vessel
        ("gem", "pink", "gold"),        # 25 Pure Soulgem
        ("sword", "gold", "aqua"),      # 26 Combo Badge
        ("wand", "purple", "gold"),     # 27 Familiar Baton
        # Epic 28..33
        ("glass", "purple", "gold"),    # 28 Twin Glass
        ("feather", "fire", "gold"),    # 29 Phoenix Feather
        ("clock", "purple", "aqua"),    # 30 Time Splinter
        ("star", "pink", "gold"),       # 31 Cycle Shard
        ("orb", "aqua", "purple"),      # 32 Arcane Engine
        ("scythe", "dark", "crimson"),  # 33 Shadow Scythe
        # Boss 34..38
        ("cannon", "aqua", "gold"),     # 34 Glass Cannon
        ("crown", "gold", "crimson"),   # 35 Eternal Crown
        ("heart", "crimson", "dark"),   # 36 Walpurgis Heart
        ("sword", "aqua", "gold"),      # 37 Sword Core
        ("box", "gold", "purple"),      # 38 Greed Box
        # Curse 39..41
        ("scroll", "crimson", "dark"),  # 39 Blood Pact
        ("clock", "dark", "bronze"),    # 40 Broken Watch
        ("seed", "crimson", "dark"),    # 41 Grief Curse
    ]
    shape, c1, c2 = specs[idx]
    def f(x, y):
        dx, dy = x - 8, y - 8
        r = math.hypot(dx, dy)
        if shape == "stone":
            if abs(dx * 0.7 + dy * 0.7) < 2.6 and abs(dx * 0.7 - dy * 0.7) < 5.0:
                return (c2, 0.9) if abs(dx - dy) < 0.7 else (c1, 0.65)
        elif shape == "lens":
            if abs(r - 4.2) < 1.1: return (c2, 0.8)
            if r < 3.4: return (c1, 0.9 if dx < 0 and dy < 0 else 0.62)
        elif shape == "boot":
            if (4.5 <= x <= 9.0 and 3.5 <= y <= 11.5) or (4.5 <= x <= 13.0 and 9.5 <= y <= 13.0):
                return (c2, 0.85) if y < 5.2 else (c1, 0.68)
        elif shape == "ring":
            if abs(r - 4.3) < 1.3:
                if dy < -3.0 and abs(dx) < 1.8: return (c2, 0.95)
                return (c1, 0.72)
        elif shape == "fang":
            if 3.0 <= y <= 13.5 and abs(x - (7.5 + (y - 8) * 0.18)) < (14.2 - y) * 0.34:
                return (c1, 0.88 if y > 9 else 0.62)
        elif shape == "flask":
            if (abs(dx) < 1.6 and 2.5 <= y <= 5.5): return (c2, 0.8)
            if math.hypot(dx, (y - 9.8) * 1.1) < 4.2: return (c1, 0.88 if y > 8.5 else 0.55)
        elif shape == "shield":
            if abs(dx) < 4.6 - max(0.0, (y - 8.5) * 0.7) and 3.0 <= y <= 13.5:
                return (c2, 0.88) if abs(dx) < 1.0 or abs(y - 7.5) < 1.0 else (c1, 0.68)
        elif shape == "gem":
            if abs(dx) * 1.25 + abs(dy) * 0.9 < 5.2:
                return (c2, 0.96) if r < 1.8 else (c1, 0.75)
        elif shape == "drop":
            if 3.0 <= y <= 13.5 and math.hypot(dx, (y - 9.5)) < min(4.3, (y - 2.0) * 0.62):
                return (c2, 0.95) if dx < -0.5 and dy > 0 else (c1, 0.7)
        elif shape == "pouch":
            if math.hypot(dx * 0.9, y - 9.5) < 4.3: return (c1, 0.75)
            if 3.0 <= y <= 5.5 and abs(dx) < 2.5: return (c2, 0.72)
        elif shape == "glass":
            if abs(dy) > 4.2 and abs(dx) < 4.2 and abs(dy) < 5.6: return (c1, 0.8)
            if abs(dy) <= 4.2 and abs(dx) < abs(dy) * 0.85 + 0.9: return (c2, 0.85 if dy > 0 else 0.58)
        elif shape == "flame":
            if math.hypot(dx * 1.2, (y - 8.5) * 0.85) < 4.2 and y < 13:
                return (c2, 0.96) if r < 1.8 else (c1, 0.72)
        elif shape == "shard":
            if abs(dx * 1.4) + abs(dy * 0.8) < 5.0: return (c2, 0.92 if dx < 0 else 0.65)
        elif shape == "cloak":
            if 3.0 <= y <= 13.5 and abs(dx) < 2.2 + (y - 3.0) * 0.35:
                return (c2, 0.85) if y < 5.0 else (c1, 0.62)
        elif shape == "star":
            if (abs(dx) < 1.3 and abs(dy) < 5.4) or (abs(dy) < 1.3 and abs(dx) < 5.4) or r < 2.5:
                return (c2, 0.95) if r < 2.0 else (c1, 0.76)
        elif shape == "bolt":
            if _dist_seg(x, y, 10, 2.5, 5.5, 8.2) < 1.3 or _dist_seg(x, y, 5.5, 8.2, 10.5, 8.2) < 1.1 or _dist_seg(x, y, 10.5, 8.2, 6, 13.5) < 1.3:
                return (c2, 0.92) if abs(dy) < 1.5 else (c1, 0.8)
        elif shape == "prism":
            if y >= 3.2 and y <= 13.0 and abs(dx) < (y - 2.5) * 0.52:
                return (c2, 0.92) if dx > 0 else (c1, 0.72)
        elif shape == "crown":
            if 4.5 <= y <= 12.2 and abs(dx) < 5.5 and (y > 7.5 or abs(dx) < 1.2 or abs(abs(dx) - 4.2) < 1.2):
                return (c2, 0.95) if math.hypot(dx, y - 10) < 1.4 else (c1, 0.8)
        elif shape == "coil":
            if abs(dx) < 3.8 and 3.0 <= y <= 13.0 and (int(y) % 2 == 0 or abs(dx) < 1.5):
                return (c2, 0.9) if abs(dx) < 1.5 else (c1, 0.68)
        elif shape == "chalice":
            if (3.0 <= y <= 8.2 and abs(dx) < 4.2 - (y - 3.0) * 0.3) or (8.2 < y <= 12.0 and abs(dx) < 1.3) or (11.8 <= y <= 13.5 and abs(dx) < 3.4):
                return (c1, 0.92) if y < 5.5 and abs(dx) < 3.0 else (c2, 0.78)
        elif shape == "seed":
            if math.hypot(dx, dy + 0.5) < 3.4 or (abs(dx) < (14 - y) * 0.4 and 9 < y < 14.5):
                return (c2, 0.9) if abs(dy + 0.5) < 0.8 and abs(dx) < 1.8 else (c1, 0.62)
        elif shape == "sword":
            if _dist_seg(x, y, 3, 13, 13, 3) < 1.35: return (c1, 0.86)
            if _dist_seg(x, y, 4.5, 8.5, 7.5, 11.5) < 1.1: return (c2, 0.88)
        elif shape == "wand":
            if _dist_seg(x, y, 3.5, 13, 11, 5.5) < 1.1: return (c2, 0.72)
            if math.hypot(x - 11.5, y - 4.8) < 2.5: return (c1, 0.94)
        elif shape == "feather":
            if _dist_seg(x, y, 3.5, 13, 12.5, 3) < 2.2 - abs(dx + dy) * 0.08:
                return (c2, 0.92) if _dist_seg(x, y, 3.5, 13, 12.5, 3) < 0.7 else (c1, 0.72)
        elif shape == "clock":
            if r < 5.2:
                if abs(r - 4.6) < 0.9: return (c2, 0.82)
                if _dist_seg(x, y, 8, 8, 8, 4.8) < 0.75 or _dist_seg(x, y, 8, 8, 10.8, 8.5) < 0.75: return (c2, 0.96)
                return (c1, 0.58)
        elif shape == "orb":
            if r < 4.8: return (c2, 0.95) if r < 2.0 else (c1, 0.72)
        elif shape == "scythe":
            if _dist_seg(x, y, 4, 13.5, 10.5, 3.5) < 1.0: return (c1, 0.6)
            if math.hypot(x - 8, y - 6) < 5.2 and math.hypot(x - 7, y - 7.5) > 3.6 and y < 8.5: return (c2, 0.88)
        elif shape == "cannon":
            if _dist_seg(x, y, 3.5, 11.5, 12.5, 4.5) < 2.3: return (c1, 0.82)
            if math.hypot(x - 12.8, y - 4.2) < 1.8: return (c2, 0.96)
        elif shape == "heart":
            if (math.hypot(dx + 2.0, dy + 1.5) < 2.8 or math.hypot(dx - 2.0, dy + 1.5) < 2.8 or (dy >= -1.0 and abs(dx) < (6.0 - dy) * 0.75)):
                return (c2, 0.55) if abs(dx) < 0.8 and dy > -1 else (c1, 0.84)
        elif shape == "box":
            if abs(dx) < 4.8 and abs(dy) < 4.4:
                if abs(dx) < 1.1 or abs(dy) < 1.1: return (c2, 0.92)
                return (c1, 0.72)
        elif shape == "scroll":
            if abs(dx) < 4.2 and abs(dy) < 4.8:
                if abs(dy) > 3.6: return (c2, 0.75)
                return (c1, 0.82 if int(y) % 2 == 0 else 0.62)
        return None
    return lambda: _render(16, 16, f)

RELIC_FRAMES = [_make_relic_icon(i) for i in range(42)]

# ---- Portal Sprite (24x24, 4 frames: 0..1 open aqua-purple vortex, 2..3 locked crimson seal) ----
def _portal_frame(k):
    def f(x, y):
        dx, dy = x - 12, y - 12
        r = math.hypot(dx, dy)
        a = math.atan2(dy, dx)
        if k < 2:
            # Open swirling rift portal
            if r > 10.5: return None
            sw = math.sin(a * 3.0 + r * 0.65 + k * 1.57)
            if r > 8.2: return ("gold", 0.75 + 0.2 * sw)
            if r < 3.0: return ("aqua", 0.95)
            return ("purple" if sw > 0 else "aqua", 0.55 + 0.35 * abs(sw))
        else:
            # Locked crimson barrier gate
            if r > 10.2: return None
            if abs(r - 8.8) < 1.4: return ("crimson", 0.82 if k == 2 else 0.65)
            if abs(dx - dy) < 1.4 or abs(dx + dy) < 1.4: return ("fire", 0.92 if k == 2 else 0.72)
            return None
    return lambda: _render(24, 24, f, add_outline=False)

PORTAL_FRAMES = [_portal_frame(k) for k in range(4)]

# ---- Spawn Telegraph Rune (16x16, 4 frames) ----
def _warn_frame(k):
    def f(x, y):
        dx, dy = x - 8, y - 8
        r = math.hypot(dx, dy)
        rad = 5.5 + (k % 2) * 0.8
        if abs(r - rad) < 1.1: return ("gold", 0.92)
        if abs(dx) < 1.0 and -3.0 < dy < 1.5: return ("crimson", 0.96)
        if abs(dx) < 1.0 and 2.5 < dy < 4.2: return ("crimson", 0.96)
        return None
    return lambda: _render(16, 16, f, add_outline=False)

WARN_FRAMES = [_warn_frame(k) for k in range(4)]

SPIRE_SPRITES = [
    ("spire_nodes_spr",  (8, 8),   NODE_FRAMES,   "caster_abilities_spr"),
    ("spire_relics_spr", (8, 8),   RELIC_FRAMES,  "caster_abilities_spr"),
    ("spire_portal_spr", (12, 12), PORTAL_FRAMES, "energy_missile_spr"),
    ("spire_warn_spr",   (8, 8),   WARN_FRAMES,   "energy_missile_spr"),
]
