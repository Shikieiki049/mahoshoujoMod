"""Familiar sprites (DredMod v3): five small creatures drawn in code, side view facing right.
Each familiar has 4 frames: 0-1 idle (breathing bob), 2-3 walk. 18x18, origin bottom centre (9, 17).
Shapes are drawn at 4x with PIL, reduced to 1x with a hard alpha threshold, then outlined in a dark tone,
so the result reads as hand-placed pixels next to the game's own creatures."""
from PIL import Image, ImageDraw

S = 4                 # supersampling
W = H = 18
OUTLINE = (24, 18, 30, 255)


def _new():
    return Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))


def _down(big):
    """4x -> 1x: majority colour of each 4x4 cell, transparent if less than half covered."""
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    px = big.load()
    for y in range(H):
        for x in range(W):
            cnt = {}
            solid = 0
            for j in range(S):
                for i in range(S):
                    c = px[x * S + i, y * S + j]
                    if c[3] > 127:
                        solid += 1
                        cnt[c[:3]] = cnt.get(c[:3], 0) + 1
            if solid * 2 >= S * S:
                col = max(cnt.items(), key=lambda kv: kv[1])[0]
                out.putpixel((x, y), col + (255,))
    return out


def _outline(im):
    src = im.copy()
    for y in range(H):
        for x in range(W):
            if src.getpixel((x, y))[3]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < W and 0 <= yy < H and src.getpixel((xx, yy))[3] and src.getpixel((xx, yy))[:3] != OUTLINE[:3]:
                    im.putpixel((x, y), OUTLINE)
                    break
    return im


def _e(d, x0, y0, x1, y1, col):     # ellipse in 1x coordinates (floats ok)
    d.ellipse([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], fill=col)


def _p(d, pts, col):
    d.polygon([(x * S, y * S) for x, y in pts], fill=col)


def _r(d, x0, y0, x1, y1, col):
    d.rectangle([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], fill=col)


def _px(im, x, y, col):             # single 1x pixel after reduction
    if 0 <= x < W and 0 <= y < H:
        im.putpixel((x, y), col + (255,) if len(col) == 3 else col)


def _legs(d, xs, y, step, col, h=2.0):
    for k, x in enumerate(xs):
        off = (step if k % 2 == 0 else -step) * 0.8
        _r(d, x + off, y, x + off + 1.2, y + h, col)


# ---------------------------------------------------------------- Kyubey: white cat-like, ear tufts with gold rings
def kyubey(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.5 if frame in (1, 3) else 0
    step = (1 if frame == 2 else -1) if frame >= 2 else 0
    white, shade, pink, red = (246, 244, 250, 255), (206, 204, 220, 255), (236, 150, 186, 255), (210, 30, 60, 255)
    _p(d, [(2, 9 + bob), (0.5, 5 + bob), (3.5, 8 + bob)], white)                     # fluffy tail
    _e(d, 1.2, 4.2 + bob, 4.6, 9 + bob, white)
    _e(d, 4, 9 + bob, 13, 15 + bob, white)                                           # body
    _legs(d, [5, 7.5, 10, 11.5], 14 + bob, step, shade)
    _e(d, 8.5, 4 + bob, 15.5, 11 + bob, white)                                       # head
    _p(d, [(10, 5 + bob), (9, 0.5 + bob), (12, 4.5 + bob)], white)                   # ears
    _p(d, [(13.5, 4.8 + bob), (15.5, 1 + bob), (15, 5.5 + bob)], white)
    _r(d, 9.2, 9 + bob, 10.6, 16 + bob, white)                                       # ear tufts hanging
    im = _down(big)
    y = int(10 + bob)
    _px(im, 9, y + 1, (240, 200, 90)); _px(im, 10, y + 1, (240, 200, 90))           # gold ring on the tuft
    _px(im, 12, int(7 + bob), red); _px(im, 14, int(7 + bob), red)                   # red eyes
    _px(im, 9, y + 3, pink[:3]); _px(im, 10, y + 4, pink[:3])
    _px(im, 7, int(11 + bob), (230, 120, 160))                                       # back mark
    return _outline(im)


# ---------------------------------------------------------------- Yuuno: tan ferret with a green gem
def yuuno(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.5 if frame in (1, 3) else 0
    step = (1 if frame == 2 else -1) if frame >= 2 else 0
    tan, cream, dark = (206, 162, 104, 255), (240, 222, 180, 255), (150, 108, 66, 255)
    _p(d, [(4, 12 + bob), (0.3, 9 + bob), (0.5, 11 + bob), (4, 14 + bob)], dark)    # tail
    _e(d, 3, 9.5 + bob, 13, 15 + bob, tan)                                           # long body
    _e(d, 5, 12 + bob, 12, 15 + bob, cream)
    _legs(d, [4.5, 6.5, 10, 12], 14.2 + bob, step, dark, 1.8)
    _e(d, 10.5, 6.5 + bob, 16.5, 12 + bob, tan)                                      # head
    _e(d, 13.5, 8.5 + bob, 17.5, 11.5 + bob, cream)                                  # snout
    _e(d, 10.5, 5.5 + bob, 12.5, 8 + bob, dark)                                      # ear
    im = _down(big)
    _px(im, 14, int(8 + bob), (30, 30, 40)); _px(im, 17, int(10 + bob), (60, 30, 30))
    _px(im, 11, int(11 + bob), (60, 210, 110)); _px(im, 11, int(12 + bob), (40, 160, 80))   # red-cord gem (green)
    return _outline(im)


# ---------------------------------------------------------------- Arf: orange wolf with a red gem on the brow
def arf(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.5 if frame in (1, 3) else 0
    step = (1.2 if frame == 2 else -1.2) if frame >= 2 else 0
    fur, belly, dark = (232, 128, 48, 255), (250, 210, 150, 255), (170, 80, 30, 255)
    _p(d, [(3.5, 8 + bob), (0, 6 + bob), (0.5, 9 + bob), (3.5, 11 + bob)], fur)      # tail
    _e(d, 2.5, 7 + bob, 13, 14 + bob, fur)                                           # body
    _e(d, 4, 11 + bob, 12, 14 + bob, belly)
    _legs(d, [3.5, 6, 9.5, 11.5], 12.5 + bob, step, dark, 4.0)
    _e(d, 10, 3 + bob, 16, 10 + bob, fur)                                            # head
    _p(d, [(14, 6 + bob), (18, 7.5 + bob), (14, 9.5 + bob)], fur)                    # muzzle
    _p(d, [(11, 4.5 + bob), (11.2, 0.5 + bob), (13.2, 3.5 + bob)], dark)             # ears
    _p(d, [(13, 3.8 + bob), (14.2, 0.8 + bob), (15, 4 + bob)], fur)
    im = _down(big)
    _px(im, 14, int(5 + bob), (40, 20, 20)); _px(im, 12, int(4 + bob), (230, 40, 60))   # eye, brow gem
    _px(im, 17, int(7 + bob), (40, 20, 20))
    return _outline(im)


# ---------------------------------------------------------------- choir familiar: black girl silhouette with a halo
def choir(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.6 if frame in (1, 3) else 0
    sway = (0.8 if frame == 2 else -0.8) if frame >= 2 else 0
    black, dim = (26, 20, 34, 255), (60, 48, 76, 255)
    _p(d, [(9, 7 + bob), (4 + sway, 16), (14 + sway, 16)], black)                    # long skirt
    _r(d, 7.5, 5.5 + bob, 10.5, 9 + bob, black)                                      # body
    _e(d, 6.5, 1.5 + bob, 11.5, 6.5 + bob, black)                                    # head
    _p(d, [(7.5, 6 + bob), (5, 9.5 + bob), (8, 8 + bob)], dim)                       # arms raised in song
    _p(d, [(10.5, 6 + bob), (13, 9.5 + bob), (10, 8 + bob)], dim)
    im = _down(big)
    for x in range(6, 13):                                                           # pale pink halo
        _px(im, x, 0 if 7 <= x <= 11 else 1, (255, 196, 226))
    _px(im, 15, int(4 + bob), (255, 140, 200)); _px(im, 15, int(3 + bob), (255, 140, 200)); _px(im, 16, int(3 + bob), (255, 140, 200))   # a note
    _px(im, 14, int(5 + bob), (255, 140, 200))
    return _outline(im)


# ---------------------------------------------------------------- Clara doll: big round head, button eyes, dark dress
def clara(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.5 if frame in (1, 3) else 0
    step = (1 if frame == 2 else -1) if frame >= 2 else 0
    skin, dress, hair, bow = (246, 228, 222, 255), (96, 40, 70, 255), (60, 30, 40, 255), (200, 50, 80, 255)
    _legs(d, [7, 10], 14 + bob, step, (40, 30, 36, 255), 2.5)
    _p(d, [(9, 8 + bob), (4.5, 15 + bob), (13.5, 15 + bob)], dress)                  # dress
    _e(d, 4, 1 + bob, 14, 10 + bob, hair)                                            # hair
    _e(d, 5, 2.5 + bob, 13, 10 + bob, skin)                                          # face
    _p(d, [(5, 1 + bob), (3, -0.5 + bob), (3.5, 3 + bob)], bow)                      # bow
    _p(d, [(13, 1 + bob), (15, -0.5 + bob), (14.5, 3 + bob)], bow)
    im = _down(big)
    y = int(6 + bob)
    for x in (7, 11):
        _px(im, x, y, (30, 20, 30))                                                  # button eyes
    _px(im, 9, int(8 + bob), (200, 80, 100))
    _px(im, 9, int(12 + bob), (230, 200, 120))                                       # gold button
    return _outline(im)


# ---------------------------------------------------------------- Orchestra familiar (Holger / Klarissa): shadowy tailcoat violinist + gold note
def orchestra(frame):
    big = _new(); d = ImageDraw.Draw(big)
    bob = 0.6 if frame in (1, 3) else 0
    sway = (0.9 if frame == 2 else -0.9) if frame >= 2 else 0
    coat, sea, gold, red = (26, 30, 52, 255), (56, 98, 152, 255), (242, 198, 92, 255), (210, 48, 76, 255)
    _p(d, [(8.5, 7 + bob), (3.5 + sway, 16.2), (9.0, 14.5 + bob), (13.5 + sway, 16.2)], coat)   # swallowtail coat
    _r(d, 7.0, 5.5 + bob, 10.6, 10.5 + bob, sea)                                                 # vest
    _e(d, 6.2, 1.5 + bob, 11.4, 6.5 + bob, coat)                                                 # shadowy head
    _p(d, [(5.0, 2.2 + bob), (12.6, 2.2 + bob), (11.0, 0.6 + bob), (6.6, 0.6 + bob)], coat)      # conductor cap
    _p(d, [(10.2, 6.5 + bob), (15.6, 4.2 + bob - sway * 0.5), (15.8, 5.2 + bob)], gold)          # golden bow / baton
    im = _down(big)
    _px(im, 10, int(4 + bob), red[:3])                                                           # glowing crimson eye
    _px(im, 9, int(7 + bob), gold[:3]); _px(im, 9, int(9 + bob), gold[:3])                       # brass buttons
    ny = int(2 + (1 if frame % 2 else 0))
    _px(im, 15, ny + 1, (120, 224, 255)); _px(im, 16, ny + 1, (120, 224, 255))                   # floating aqua note
    _px(im, 16, ny, (120, 224, 255)); _px(im, 16, ny - 1 if ny > 0 else 0, gold[:3])
    return _outline(im)


SAYAKA_FAMILIAR_SPRITES = [("mgfam_orchestra", [(lambda k=k: orchestra(k)) for k in range(4)])]


FAMILIARS = [("mgfam_kyubey", kyubey), ("mgfam_yuuno", yuuno), ("mgfam_arf", arf), ("mgfam_choir", choir), ("mgfam_clara", clara)]
# (name, frame functions) for gen_art.py
FAMILIAR_SPRITES = [(n, [(lambda f=f, k=k: f(k)) for k in range(4)]) for n, f in FAMILIARS]

if __name__ == "__main__":
    sheet = Image.new("RGBA", (W * 4 * 6 + 8, H * 5 * 6 + 8), (40, 36, 44, 255))
    for r, (n, f) in enumerate(FAMILIARS):
        for k in range(4):
            sheet.alpha_composite(f(k).resize((W * 6, H * 6), Image.NEAREST), (4 + k * W * 6, 4 + r * H * 6))
    import os, sys
    out = sys.argv[1] if len(sys.argv) > 1 else "familiars_preview.png"
    sheet.save(out); print(out)
