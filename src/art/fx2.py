"""DredMod v4 spell FX sprites (drawn by the DLL, src/dll/fx.cpp): beams, rails, towers, arrows, guns, slashes.

White sprites are tinted by the DLL (draw_sprite_ext colour) and drawn additively; the 'solid' ones (rail,
tower, casing, film) are drawn with normal blending and keep their own colours.
"""
import math
import numpy as np
from PIL import Image

SS = 4


def _grid(w, h):
    ys, xs = np.mgrid[0:h * SS, 0:w * SS]
    return (xs + 0.5) / SS, (ys + 0.5) / SS


def _down(a, w, h):
    return a.reshape(h, SS, w, SS).mean(axis=(1, 3))


def _img(rgb, alpha):
    h, w = alpha.shape
    out = np.zeros((h, w, 4), np.uint8)
    out[..., :3] = np.clip(rgb, 0, 255)
    out[..., 3] = np.clip(alpha * 255, 0, 255)
    return Image.fromarray(out, "RGBA")


def _white(alpha):
    a = np.clip(alpha, 0, 1)
    return _img(np.ones(a.shape + (3,)) * 255, a)


def _seg_d(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy or 1
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / L, 0, 1)
    return np.hypot(x - ax - t * dx, y - ay - t * dy)


def _poly_in(x, y, pts):
    inside = np.zeros(x.shape, bool); n = len(pts)
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        c = ((y0 > y) != (y1 > y)) & (x < (x1 - x0) * (y - y0) / ((y1 - y0) or 1e-9) + x0)
        inside ^= c
    return inside


# ---------------- additive (white, tinted) ----------------
def glow():          # 32x32 soft radial glow
    x, y = _grid(32, 32); r = np.hypot(x - 16, y - 16) / 16
    return _white(_down(np.clip(1 - r, 0, 1) ** 2.2, 32, 32))


def beam():          # 16x16 horizontal band, soft gaussian profile (stretched by the DLL)
    x, y = _grid(16, 16); d = (y - 8) / 8
    return _white(_down(np.exp(-d * d * 3.2) * (np.abs(d) < 1), 16, 16))


def beamcore():      # 16x16 hard white core band
    x, y = _grid(16, 16); d = np.abs(y - 8)
    return _white(_down(np.clip(1.6 - d / 2.2, 0, 1), 16, 16))


def shockring():     # 64x64 thin soft ring
    x, y = _grid(64, 64); r = np.hypot(x - 32, y - 32)
    a = np.exp(-((r - 28) / 2.2) ** 2) + 0.35 * np.exp(-((r - 24) / 4) ** 2)
    return _white(_down(np.clip(a, 0, 1), 64, 64))


def arrow():         # 48x16 arrow of light pointing right: diamond head, shaft, swept fletching
    x, y = _grid(48, 16)
    a = np.zeros_like(x)
    head = _poly_in(x, y, [(47.5, 8), (36, 2.5), (39, 8), (36, 13.5)])
    a = np.maximum(a, head * 1.0)
    a = np.maximum(a, np.clip(1.3 - _seg_d(x, y, 4, 8, 40, 8) / 0.9, 0, 1))
    for k in range(3):     # fletching: three swept feathers above and below
        ox = 3 + k * 4
        a = np.maximum(a, np.clip(1.2 - _seg_d(x, y, ox + 6, 8, ox, 1.5) / 0.7, 0, 1) * 0.9)
        a = np.maximum(a, np.clip(1.2 - _seg_d(x, y, ox + 6, 8, ox, 14.5) / 0.7, 0, 1) * 0.9)
    a = np.maximum(a, np.clip(1 - np.hypot(x - 38, y - 8) / 6, 0, 1) ** 2 * 0.8)   # glow at the head
    return _white(_down(a, 48, 16))


def muzzle():        # 16x16 muzzle flash, origin at the left (2, 8): long spike forward, short ones aside
    x, y = _grid(16, 16)
    dx, dy = x - 2, y - 8
    k = np.clip(1 - dx / 14, 0, 1)
    fwd = np.clip(1 - np.abs(dy) / (3.2 * k + 0.05), 0, 1) * (dx > 0) * k ** 0.5
    side = np.clip(1 - np.abs(dx - 4) / (2.2 * np.clip(1 - np.abs(dy) / 7.5, 0, 1) + 0.05), 0, 1) * np.clip(1 - np.abs(dy) / 7.5, 0, 1)
    core = np.clip(1.4 - np.hypot(dx - 3, dy) / 3.0, 0, 1)
    return _white(_down(np.clip(np.maximum(np.maximum(fwd, side * 0.85), core), 0, 1), 16, 16))


def slash():         # 32x32 crescent slash (bright edge, fading tail), opens to the right
    x, y = _grid(32, 32); r = np.hypot(x - 12, y - 16); ang = np.arctan2(y - 16, x - 12)
    band = np.exp(-((r - 12) / 1.6) ** 2) * (np.abs(ang) < 1.35)
    taper = np.clip(1 - np.abs(ang) / 1.35, 0, 1) ** 0.6
    return _white(_down(np.clip(band * taper * 1.3, 0, 1), 32, 32))


def grief():         # 16x32 kneeling, weeping girl of light (Kriemhild), origin bottom centre
    x, y = _grid(16, 32); a = np.zeros_like(x)
    a = np.maximum(a, (np.hypot(x - 8.5, y - 10) < 3.0) * 1.0)                                # bowed head
    a = np.maximum(a, _poly_in(x, y, [(5, 9), (12, 9), (13.5, 22), (11, 24), (6, 24), (3.5, 22)]) * 0.75)   # long hair
    a = np.maximum(a, _poly_in(x, y, [(6, 15), (11, 15), (14.5, 31.5), (1.5, 31.5)]) * 0.55)   # kneeling dress
    a = np.maximum(a, np.clip(1.3 - _seg_d(x, y, 6.5, 17, 9.5, 14.5) / 0.9, 0, 1))             # hands over the face
    a = np.maximum(a, np.clip(1.2 - _seg_d(x, y, 10.5, 17, 8.5, 14.5) / 0.9, 0, 1))
    for k in range(3):                                                                         # falling tears
        a = np.maximum(a, (np.hypot(x - (5 + k * 3), y - (19 + k * 2.5)) < 0.8) * 1.0)
    return _white(_down(np.clip(a, 0, 1), 16, 32))


# ---------------- solid (own colours, normal blending) ----------------
def rail():          # 16x16 track tile running right: wooden sleeper + two steel rails
    w = h = 16; x, y = _grid(w, h)
    rgb = np.zeros((h * SS, w * SS, 3)); a = np.zeros((h * SS, w * SS))
    sleeper = (x > 3) & (x < 9) & (y > 1) & (y < 15)
    grain = 0.85 + 0.15 * np.sin(y * 3.1 + x * 0.7)
    rgb[sleeper] = (np.array([96, 62, 38])[None, :] * grain[sleeper][:, None]); a[sleeper] = 1
    for ry in (4.5, 11.5):
        r = np.abs(y - ry) < 1.4
        shade = np.where(y < ry - 0.3, 205, np.where(y > ry + 0.6, 92, 150))
        rgb[r] = np.stack([shade[r], shade[r], shade[r] + 12], -1); a[r] = 1
        bolt = (np.hypot(x - 6, y - ry) < 0.9)
        rgb[bolt] = (60, 50, 45)
    rgb = rgb.reshape(h, SS, w, SS, 3).mean(axis=(1, 3)); a = _down(a, w, h)
    return _img(rgb, a)


def tower():         # 20x80 black spire of grief, origin bottom centre: tapered, crowned, red slits
    w, h = 20, 80; x, y = _grid(w, h)
    t = y / h                                     # 0 top .. 1 bottom
    half = 2.5 + 6.5 * t ** 0.7
    body = np.abs(x - 10) < half
    crown = _poly_in(x, y, [(10, 0), (12, 7), (15.5, 3), (14, 11), (6, 11), (4.5, 3), (8, 7)])
    m = (body & (y > 9)) | crown
    shade = 0.55 + 0.45 * np.clip(1 - np.abs(x - 10 + half * 0.35) / (half + 0.01), 0, 1)
    rgb = np.zeros((h * SS, w * SS, 3))
    rgb[..., 0] = 34 * shade; rgb[..., 1] = 18 * shade; rgb[..., 2] = 34 * shade
    a = m.astype(float)
    edge = m & (np.abs(np.abs(x - 10) - half) < 0.6) & (y > 9)
    rgb[edge] = (70, 30, 60)
    for sy in (20, 34, 50, 64):                   # glowing slits
        s = (np.abs(y - sy) < 3.2) & (np.abs(x - 10) < 0.9)
        rgb[s] = (235, 50, 60)
    eye = np.hypot(x - 10, y - 9) < 1.6
    rgb[eye] = (255, 90, 90)
    rgb = rgb.reshape(h, SS, w, SS, 3).mean(axis=(1, 3)); a = _down(a, w, h)
    return _img(rgb, a)


def casing():        # 4x2 brass shell casing
    im = Image.new("RGBA", (4, 2), (0, 0, 0, 0)); px = im.load()
    for i in range(4): px[i, 0] = (230, 190, 90, 255); px[i, 1] = (160, 120, 50, 255)
    px[0, 0] = px[0, 1] = (120, 90, 40, 255)
    return im


def film():          # 16x16 frame of film: dark strip, sprocket holes, pale picture
    im = Image.new("RGBA", (16, 16), (24, 20, 26, 235)); px = im.load()
    for yy in range(16):
        for xx in range(16):
            if 4 <= xx <= 11 and 3 <= yy <= 12: px[xx, yy] = (215, 200, 220, 220)
            if xx in (1, 14) and yy % 3 == 1: px[xx, yy] = (0, 0, 0, 0)
    for yy in range(16): px[0, yy] = px[15, yy] = (60, 50, 66, 255)
    return im


def cutlass_fx():    # 24x24 gleaming aqua-silver cutlass pointing up-right (origin 12, 12)
    w = h = 24; x, y = _grid(w, h)
    rgb = np.zeros((h * SS, w * SS, 3)); a = np.zeros((h * SS, w * SS))
    blade = _poly_in(x, y, [(7.5, 15.5), (9.2, 17.2), (19.5, 6.8), (22.2, 2.0), (17.2, 4.6)])
    edge = _seg_d(x, y, 8.8, 16.8, 21.8, 2.4) < 0.75
    guard = (_seg_d(x, y, 5.5, 13.5, 10.8, 18.8) < 0.9) | ((np.abs(np.hypot(x - 7.2, y - 16.8) - 2.6) < 0.7) & ((x - 7.2) + (y - 16.8) > -0.5))
    grip = _seg_d(x, y, 3.5, 20.5, 7.6, 16.4) < 0.95
    rgb[grip] = (46, 92, 168); a[grip] = 1
    rgb[guard] = (242, 198, 92); a[guard] = 1
    rgb[blade] = (130, 218, 255); a[blade] = 1
    rgb[blade & edge] = (248, 252, 255)
    rgb = rgb.reshape(h, SS, w, SS, 3).mean(axis=(1, 3)); a = _down(a, w, h)
    return _img(rgb, a)


def wheel_fx():      # 32x32 Oktavia's dark-gold & crimson 8-spoked Wheel of Fate (origin 16, 16)
    w = h = 32; x, y = _grid(w, h)
    rgb = np.zeros((h * SS, w * SS, 3)); a = np.zeros((h * SS, w * SS))
    dx, dy = x - 16, y - 16
    r = np.hypot(dx, dy); ang = np.arctan2(dy, dx)
    rim = (r >= 10.8) & (r <= 14.0)
    teeth = (r > 13.8) & (r <= 15.4) & (np.cos(ang * 12) > 0.35)
    hub = r <= 3.8
    spokes = np.zeros(x.shape, bool)
    for k in range(8):
        ka = k * math.pi / 4
        spokes |= (_seg_d(x, y, 16, 16, 16 + math.cos(ka) * 12.5, 16 + math.sin(ka) * 12.5) < 0.85)
    rgb[spokes] = (176, 122, 48); a[spokes] = 1
    rgb[rim] = (224, 166, 64); a[rim] = 1
    inner_rim = (r >= 11.4) & (r <= 12.6)
    rgb[inner_rim] = (186, 38, 66)
    rgb[teeth] = (250, 214, 118); a[teeth] = 1
    rgb[hub] = (210, 46, 74); a[hub] = 1
    rgb[r <= 1.8] = (255, 232, 160)
    rgb = rgb.reshape(h, SS, w, SS, 3).mean(axis=(1, 3)); a = _down(a, w, h)
    return _img(rgb, a)


SAYAKA_FX_SPRITES = [
    ("mgfx_cutlass", (12, 12), cutlass_fx),
    ("mgfx_wheel", (16, 16), wheel_fx),
]


FX2_ADD = [   # (name, (w, h) origin, fn) drawn additively, white
    ("mgfx_glow", (16, 16), glow), ("mgfx_beam", (8, 8), beam), ("mgfx_beamcore", (8, 8), beamcore),
    ("mgfx_shockring", (32, 32), shockring), ("mgfx_arrow", (24, 8), arrow), ("mgfx_muzzle", (2, 8), muzzle),
    ("mgfx_slash", (12, 16), slash), ("mgfx_grief", (8, 31), grief),
]
FX2_SOLID = [
    ("mgfx_rail", (8, 8), rail), ("mgfx_tower", (10, 79), tower), ("mgfx_casing", (2, 1), casing), ("mgfx_film", (8, 8), film),
]
FX2_SPRITES = FX2_ADD + FX2_SOLID

if __name__ == "__main__":
    import sys
    ims = [(n, f()) for n, _, f in FX2_SPRITES]
    W = sum(im.width * 3 + 10 for _, im in ims) + 10; H = max(im.height for _, im in ims) * 3 + 20
    pv = Image.new("RGBA", (W, H), (28, 24, 30, 255)); x = 10
    for n, im in ims:
        big = im.resize((im.width * 3, im.height * 3), Image.NEAREST)
        pv.alpha_composite(big, (x, 10)); x += big.width + 10
    pv.save(sys.argv[1] if len(sys.argv) > 1 else "fx2_preview.png")
