"""DredMod v4 class / race icons: 13x16 white silhouettes like the vanilla caster_icon_spr (the game tints them),
but with finer shapes and carved negative-space detail. Shapes are sampled 4x4 per pixel; a pixel is solid when
>= half of its samples are inside (solid minus cut)."""
import math

W, H, SS = 13, 16, 4


def seg(x, y, x0, y0, x1, y1):
    dx, dy = x1 - x0, y1 - y0
    t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy or 1)))
    return math.hypot(x - x0 - t * dx, y - y0 - t * dy)


def ell(x, y, cx, cy, rx, ry):
    return math.hypot((x - cx) / rx, (y - cy) / ry)


def diamond(x, y, cx, cy, rx, ry):
    return abs(x - cx) / rx + abs(y - cy) / ry


def star4(x, y, cx, cy, r, w=0.28):
    dx, dy = abs(x - cx), abs(y - cy)
    return (dx * w + dy) < r * w * 1.0 + 0.0 and dx < r or (dy * w + dx) < r * w and dy < r


def sil(solid, cut=lambda x, y: False):
    c = [["." for _ in range(W)] for _ in range(H)]
    for py in range(H):
        for px in range(W):
            n = 0
            for j in range(SS):
                for i in range(SS):
                    x, y = px + (i + 0.5) / SS, py + (j + 0.5) / SS
                    if solid(x, y) and not cut(x, y):
                        n += 1
            if n * 2 >= SS * SS:
                c[py][px] = "w"
    return c


# ---------------------------------------------------------------- Magical Girl: soul gem in a filigree cage + crown
def ci_magicalgirl():
    def solid(x, y):
        gem = ell(x, y, 6.5, 9.6, 4.0, 5.2) < 1.0
        crown = 2.0 < y < 4.0 and abs(x - 6.5) < 3.3
        prongs = any(seg(x, y, 6.5 + dx, 3, 6.5 + dx * 1.15, 0.6) < 0.55 for dx in (-2.6, 0, 2.6))
        base = abs(y - 15.2) < 0.7 and abs(x - 6.5) < 2.2
        return gem or crown or prongs or base
    def cut(x, y):
        facet = ell(x, y, 6.5, 9.6, 2.7, 3.9) < 1.0 and not (diamond(x, y, 6.5, 9.6, 1.6, 2.8) < 1.0)
        glint = math.hypot(x - 5.1, y - 7.7) < 0.7
        band = abs(y - 3.0) < 0.35 and abs(x - 6.5) < 2.6 and abs(x - 6.5) > 0.6
        return facet or (glint and False) or band
    return sil(solid, cut)


# ---------------------------------------------------------------- Madoka: bow drawn with a feathered arrow, rose on grip
def ci_madoka():
    def solid(x, y):
        r = math.hypot(x - 0.5, y - 8)
        limb = abs(r - 9.4) < 0.9 - abs(y - 8) * 0.035 and x > 2.5
        tips = math.hypot(x - 4.2, y - 0.9) < 1.0 or math.hypot(x - 4.2, y - 15.1) < 1.0
        string = seg(x, y, 4.0, 1.0, 3.2, 8) < 0.4 or seg(x, y, 3.2, 8, 4.0, 15) < 0.4
        shaft = abs(y - 8) < 0.45 and 1.5 < x < 11
        head = x > 9.5 and abs(y - 8) < (12.8 - x) * 0.7
        fletch = any(seg(x, y, 1.0 + k * 1.2, 8, 2.4 + k * 1.2, 8 + s * 2.0) < 0.4 for k in (0, 1) for s in (-1, 1))
        rose = math.hypot(x - 9.9, y - 8) < 2.0
        return limb or tips or string or shaft or head or fletch or rose
    def cut(x, y):
        return abs(math.hypot(x - 9.9, y - 8) - 1.1) < 0.3 and not (abs(y - 8) < 0.4)
    return sil(solid, cut)


# ---------------------------------------------------------------- Homura: buckler with an hourglass and gear teeth
def ci_homura():
    def solid(x, y):
        r = math.hypot(x - 6.5, y - 8)
        a = math.atan2(y - 8, x - 6.5)
        teeth = r < 6.4 + (0.5 if math.cos(a * 8) > 0.3 else 0)
        return teeth
    def cut(x, y):
        r = math.hypot(x - 6.5, y - 8)
        ring = abs(r - 5.0) < 0.4
        inner = r < 4.0
        dy = y - 8
        glass = abs(dy) < 2.9 and abs(x - 6.5) < abs(dy) * 0.75 + 0.35 and r < 4.0
        sand = (dy > 0.6 and abs(x - 6.5) < abs(dy) * 0.75 + 0.35 - 0.7 and dy < 2.6)
        return ring or (inner and not glass) or (glass and not sand and abs(dy) > 0.5 and dy < 0)
    return sil(solid, cut)


# ---------------------------------------------------------------- Fate: Bardiche scythe with a lightning glyph
def ci_fate():
    def solid(x, y):
        shaft = seg(x, y, 1.6, 15.4, 8.6, 3.8) < 0.75
        head = math.hypot(x - 8.6, y - 3.8) < 1.6
        r = math.hypot(x - 7.0, y - 7.6)
        a = math.atan2(y - 7.6, x - 7.0)
        blade = -2.6 < a < -0.2 and r > 3.4 + max(0, a + 0.9) * 2.2 and r < 6.6 - max(0, -2.0 - a) * 3.0
        pommel = math.hypot(x - 1.6, y - 15.0) < 1.0
        return shaft or head or blade or pommel
    def cut(x, y):
        bolt = seg(x, y, 8.0, 2.8, 9.2, 3.8) < 0.3 or seg(x, y, 9.2, 3.8, 8.3, 4.8) < 0.3
        return bolt
    return sil(solid, cut)


# ---------------------------------------------------------------- Witch: crooked hat with a buckle and a star
def ci_witch():
    def solid(x, y):
        brim = ell(x, y, 6.5, 13.0, 6.3, 1.5) < 1.0
        t = (13 - y) / 12
        cx = 6.5 + t * t * 3.2 - t * 1.0
        cone = 1 < y < 13 and abs(x - cx) < (1 - t) * 3.8 + 0.4
        tip = math.hypot(x - 9.6, y - 1.4) < 0.9
        return brim or cone or tip
    def cut(x, y):
        band = abs(y - 11.0) < 0.6 and abs(x - 6.5) < 3.4
        buckle = abs(x - 6.5) < 1.1 and abs(y - 11.0) < 1.1 and not (abs(x - 6.5) < 0.5 and abs(y - 11) < 0.5)
        sp = math.hypot(x - 6.8, y - 6.6)
        star = sp < 1.3 and (abs(x - 6.8) < 0.35 or abs(y - 6.6) < 0.35)
        return (band and not buckle) or star
    return sil(solid, cut)


# ---------------------------------------------------------------- Half-Witch: soul gem split, half going dark spikes
def ci_halfwitch():
    def solid(x, y):
        egg = ell(x, y, 6.5, 9.4, 4.1, 5.4) < 1.0
        crown = 2.2 < y < 4.0 and abs(x - 6.5) < 3.2
        spikes = any(seg(x, y, 8.5, 7 + k * 2.4, 12.4, 5.6 + k * 2.6) < 0.45 for k in range(3))
        return egg or crown or spikes
    def cut(x, y):
        crack = abs(x - 6.5 - math.sin(y * 1.9) * 0.8) < 0.35 and 4.0 < y < 14.8
        left = ell(x, y, 4.6, 9.4, 0.7, 2.2) < 1.0
        return crack or left
    return sil(solid, cut)


# ---------------------------------------------------------------- Ultimate Madoka: goddess with layered wings + halo
def ci_ultmadoka():
    def solid(x, y):
        halo = abs(ell(x, y, 6.5, 2.0, 2.4, 1.0) - 1.0) < 0.3
        head = math.hypot(x - 6.5, y - 4.6) < 1.5
        robe = 6 < y < 16 and abs(x - 6.5) < 0.9 + (y - 6) * 0.42
        w = False
        for s in (-1, 1):
            for i in range(4):
                if seg(x, y, 6.5 + s * 1.4, 7.0 + i * 0.6, 6.5 + s * (6.2 - i * 0.6), 1.6 + i * 3.4) < 0.45 + i * 0.05:
                    w = True
        return halo or head or robe or w
    def cut(x, y):
        return abs(y - 11) < 0.35 and abs(x - 6.5) < 2.6 or (abs(x - 6.5) < 0.3 and y > 11.5)
    return sil(solid, cut)


# ---------------------------------------------------------------- Devil Homura: black wings, horned diamond heart
def ci_devilhomura():
    def solid(x, y):
        core = diamond(x, y, 6.5, 8.8, 2.1, 3.4) < 1.0
        horns = seg(x, y, 5.6, 6.2, 4.6, 2.2) < 0.5 or seg(x, y, 7.4, 6.2, 8.4, 2.2) < 0.5
        w = False
        for s in (-1, 1):
            if seg(x, y, 6.5 + s * 1.6, 7.6, 6.5 + s * 6.0, 1.8) < 0.7: w = True
            for i, ty in enumerate((7.0, 9.8, 12.6)):
                ex, ey = 6.5 + s * (6.0 - i * 1.2), ty
                if seg(x, y, 6.5 + s * 6.0, 1.8, ex, ey) < 0.55: w = True
                if seg(x, y, ex, ey, 6.5 + s * 2.0, 8.6 + i * 0.6) < 0.4: w = True
        tail = seg(x, y, 6.5, 12.0, 6.5, 15.2) < 0.45 or diamond(x, y, 6.5, 15.2, 1.0, 0.8) < 1.0
        return core or horns or w or tail
    def cut(x, y):
        return diamond(x, y, 6.5, 8.8, 0.9, 1.6) < 1.0 and not diamond(x, y, 6.5, 8.8, 0.4, 0.7) < 1.0
    return sil(solid, cut)


# ---------------------------------------------------------------- Kriemhild: towering veiled figure, branching crown
def ci_kriemhild():
    def solid(x, y):
        body = 6.5 < y < 16 and abs(x - 6.5) < 1.2 + (y - 6.5) * 0.5
        head = math.hypot(x - 6.5, y - 6.2) < 1.6
        crown = False
        for i in range(7):
            a = math.pi * (0.08 + i * 0.14)
            ex, ey = 6.5 - math.cos(a) * 6.0, 5.2 - math.sin(a) * 4.6
            if seg(x, y, 6.5, 5.2, ex, ey) < 0.38 or math.hypot(x - ex, y - ey) < 0.75:
                crown = True
        return body or head or crown
    def cut(x, y):
        folds = any(abs(x - 6.5 - k * (y - 8) * 0.28) < 0.28 for k in (-1, 1)) and y > 9
        return folds
    return sil(solid, cut)


# ---------------------------------------------------------------- Homulilly: doll with ribbon, lace skirt, button eyes
def ci_homulilly():
    def solid(x, y):
        head = math.hypot(x - 6.5, y - 6.2) < 3.0
        bow = any(diamond(x, y, 6.5 + s * 2.6, 2.0, 2.4, 1.4) < 1.0 for s in (-1, 1)) or math.hypot(x - 6.5, y - 2.0) < 0.9
        skirt = 9.0 < y < 15.2 and abs(x - 6.5) < (y - 8.4) * 0.85
        lace = 14.6 < y < 15.9 and abs(x - 6.5) < 5.6 and (math.cos((x - 6.5) * 2.6) > -0.2)
        return head or bow or skirt or lace
    def cut(x, y):
        eyes = any(abs(math.hypot(x - ex, y - 6.4) - 0.65) < 0.3 for ex in (5.2, 7.8))
        knot = abs(x - 6.5) < 0.25 and 1.2 < y < 2.8
        tiers = abs(y - 12.0) < 0.3 and abs(x - 6.5) < 2.8
        return eyes or knot or tiers
    return sil(solid, cut)


# ---------------------------------------------------------------- Witch race: witch in hat and tattered cape
def ri_witch():
    def solid(x, y):
        t = (6.0 - y) / 5.0
        hat = 1 < y < 6.0 and abs(x - 6.2 - t * t * 2.6) < (1 - t) * 2.6 + 0.3
        brim = ell(x, y, 6.5, 6.0, 4.8, 0.8) < 1.0
        head = math.hypot(x - 6.5, y - 7.8) < 1.7
        cape = 8.6 < y < 16 and abs(x - 6.5) < 1.4 + (y - 8.6) * 0.62
        return hat or brim or head or cape
    def cut(x, y):
        rag = y > 14.0 and (math.sin((x - 6.5) * 2.4) > 0.3 and y > 15.0 - abs(math.sin(x * 1.7)) * 1.2)
        eyes = abs(y - 7.9) < 0.35 and (abs(x - 5.8) < 0.3 or abs(x - 7.2) < 0.3)
        clasp = math.hypot(x - 6.5, y - 9.8) < 0.5
        return rag or eyes or clasp
    return sil(solid, cut)


def ri_girl():   # girl race: a girl with twin tails and a flared skirt
    def solid(x, y):
        head = math.hypot(x - 6.5, y - 5.0) < 3.0
        tails = (ell(x, y, 2.6, 7.0, 1.2, 2.8) < 1.0) or (ell(x, y, 10.4, 7.0, 1.2, 2.8) < 1.0)
        body = 7.6 < y < 11.2 and abs(x - 6.5) < 1.6 + (y - 7.6) * 0.15
        skirt = 10.8 < y < 13.6 and abs(x - 6.5) < 2.0 + (y - 10.8) * 0.9
        legs = 13.4 < y < 15.6 and (abs(x - 5.6) < 0.55 or abs(x - 7.4) < 0.55)
        return head or tails or body or skirt or legs
    def cut(x, y):
        eyes = abs(y - 5.6) < 0.45 and (abs(x - 5.3) < 0.35 or abs(x - 7.7) < 0.35)
        bow = abs(y - 8.4) < 0.4 and abs(x - 6.5) < 0.9
        return eyes or bow
    return sil(solid, cut)


def ci_sayaka():   # Sayaka: swept-guard cutlass crossed with an eighth note
    def solid(x, y):
        blade = seg(x, y, 2.5, 13.5, 11.2, 1.6) < 0.85 - max(0, (11.2 - x) * -0.04)
        curve = seg(x, y, 9.2, 4.2, 11.5, 1.4) < 0.95
        guard = abs(math.hypot(x - 4.2, y - 11.2) - 2.3) < 0.55 and (x - 4.2) + (y - 11.2) > -0.6
        cross = seg(x, y, 1.8, 10.2, 5.6, 13.2) < 0.55
        grip = seg(x, y, 1.6, 14.8, 3.5, 12.0) < 0.65
        note_head = ell(x, y, 9.2, 12.6, 1.7, 1.25) < 1.0
        note_stem = seg(x, y, 10.5, 12.4, 10.5, 6.8) < 0.45
        note_flag = seg(x, y, 10.5, 6.8, 12.2, 8.6) < 0.45
        return blade or curve or guard or cross or grip or note_head or note_stem or note_flag
    def cut(x, y):
        fuller = seg(x, y, 4.4, 10.8, 9.6, 3.8) < 0.22
        return fuller
    return sil(solid, cut)


def ci_envoysayaka():   # Envoy of the Cycles: twin crossed cutlasses beneath a winged cycle halo
    def solid(x, y):
        halo = abs(math.hypot(x - 6.5, y - 3.6) - 2.4) < 0.48
        wings = any(seg(x, y, 6.5 + s * 2.2, 3.6, 6.5 + s * 5.8, 1.6) < 0.55 or seg(x, y, 6.5 + s * 2.4, 4.2, 6.5 + s * 5.2, 3.4) < 0.45 for s in (-1, 1))
        b1 = seg(x, y, 2.0, 14.6, 10.8, 5.4) < 0.72
        b2 = seg(x, y, 11.0, 14.6, 2.2, 5.4) < 0.72
        g1 = seg(x, y, 1.4, 12.2, 4.4, 15.0) < 0.5
        g2 = seg(x, y, 11.6, 12.2, 8.6, 15.0) < 0.5
        star = star4(x, y, 6.5, 3.6, 1.5, 0.3)
        return halo or wings or b1 or b2 or g1 or g2 or star
    def cut(x, y):
        return math.hypot(x - 6.5, y - 10.0) < 0.55
    return sil(solid, cut)


def ci_oktavia():   # Oktavia: plumed knight helm in front of a spoked wheel of fate
    def solid(x, y):
        r = math.hypot(x - 6.5, y - 8.5)
        wheel = abs(r - 5.8) < 0.55
        spokes = any(seg(x, y, 6.5, 8.5, 6.5 + math.cos(k * math.pi / 4) * 5.8, 8.5 + math.sin(k * math.pi / 4) * 5.8) < 0.35 for k in range(8))
        helm = ell(x, y, 6.5, 9.2, 3.1, 3.8) < 1.0
        plume = seg(x, y, 6.5, 5.2, 9.8, 1.4) < 0.9 or seg(x, y, 7.5, 3.4, 11.2, 2.6) < 0.7
        return wheel or spokes or helm or plume
    def cut(x, y):
        visor = any(abs(y - yy) < 0.32 and abs(x - 6.5) < 2.1 for yy in (8.4, 9.6, 10.8))
        vsplit = abs(x - 6.5) < 0.28 and 7.6 < y < 11.5
        return visor and not vsplit
    return sil(solid, cut)


CLASS_ICONS = [ci_magicalgirl, ci_madoka, ci_homura, ci_fate, ci_witch, ci_halfwitch,
               ci_ultmadoka, ci_devilhomura, ci_kriemhild, ci_homulilly, ri_witch, ri_girl,
               ci_sayaka, ci_envoysayaka, ci_oktavia]

if __name__ == "__main__":
    import sys
    from PIL import Image
    S = 8
    sheet = Image.new("RGBA", (len(CLASS_ICONS) * 15 * S, 18 * S), (34, 30, 36, 255))
    for k, f in enumerate(CLASS_ICONS):
        c = f()
        for y in range(H):
            for x in range(W):
                if c[y][x] == "w":
                    for j in range(S):
                        for i in range(S):
                            sheet.putpixel((k * 15 * S + S + x * S + i, S + y * S + j), (240, 236, 244, 255))
    out = sys.argv[1] if len(sys.argv) > 1 else "class_v4.png"
    sheet.save(out); print(out)
