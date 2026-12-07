"""DredMod sound effects, synthesised from scratch (no game samples): python gen_sfx.py <out dir>
Every sound is 44.1 kHz 16-bit mono WAV. Played by the DLL (sfx.cpp, XAudio2) at the game's sound volume.
Building blocks: oscillators, noise, filters, envelopes, a small reverb; each skill's sound layers them so it
fits the spell: chimes and choirs for Madoka, clockwork for Homura, crackling lightning for Fate, deep
magical cannons for Nanoha, detuned drones and glass for the witches."""
import sys, os, wave
import numpy as np

SR = 44100
rng = np.random.default_rng(20261205)


# ---------------------------------------------------------------- basics
def T(d): return np.arange(int(SR * d)) / SR
def silence(d): return np.zeros(int(SR * d))
def pad(x, n): return np.concatenate([x, np.zeros(max(0, n - len(x)))])
def mix(*xs):
    n = max(len(x) for x in xs); out = np.zeros(n)
    for x in xs: out[:len(x)] += x
    return out
def at(x, t, total=None):  # x placed t seconds in
    out = np.concatenate([np.zeros(int(SR * t)), x])
    return pad(out, int(SR * total)) if total else out
def phase(freq, d):  # freq: number or array (Hz) -> phase in radians
    n = int(SR * d)
    f = np.full(n, float(freq)) if np.isscalar(freq) else pad(np.asarray(freq, float), n)[:n]
    return 2 * np.pi * np.cumsum(f) / SR
def sine(f, d): return np.sin(phase(f, d))
def saw(f, d): p = phase(f, d) / (2 * np.pi); return 2 * (p - np.floor(p + 0.5))
def square(f, d): return np.sign(np.sin(phase(f, d)))
def tri(f, d): return 2 * np.abs(saw(f, d)) - 1
def fm(fc, fm_, idx, d):  # carrier fc, modulator fm_, index idx (number or envelope)
    mod = idx * np.sin(phase(fm_, d))
    return np.sin(phase(fc, d) + mod)
def noise(d): return rng.uniform(-1, 1, int(SR * d))
def sweep(f0, f1, d, curve='exp'):
    n = int(SR * d); k = np.linspace(0, 1, n)
    return f0 * (f1 / f0) ** k if curve == 'exp' else f0 + (f1 - f0) * k

# ---------------------------------------------------------------- envelopes
def env_exp(d, decay, attack=0.002):
    t = T(d); e = np.exp(-t / decay)
    a = int(SR * attack)
    if a > 0: e[:a] *= np.linspace(0, 1, a)
    return e
def env_adsr(d, a, dcy, s, r):
    n = int(SR * d); e = np.zeros(n)
    A, D, R = int(SR * a), int(SR * dcy), int(SR * r)
    S = max(0, n - A - D - R)
    seg = [np.linspace(0, 1, A, endpoint=False), np.linspace(1, s, D, endpoint=False), np.full(S, s), np.linspace(s, 0, R)]
    c = np.concatenate(seg)[:n]; e[:len(c)] = c
    return e
def env_lin(d, pts):  # pts: [(time, value), ...]
    t = T(d); ts, vs = zip(*pts)
    return np.interp(t, ts, vs)

# ---------------------------------------------------------------- filters
def lowpass(x, fc):  # one pole, fc number or array
    fc = np.broadcast_to(np.asarray(fc, float), x.shape) if not np.isscalar(fc) else np.full(len(x), float(fc))
    a = 1 - np.exp(-2 * np.pi * fc / SR)
    y = np.empty_like(x); s = 0.0
    for i in range(len(x)): s += a[i] * (x[i] - s); y[i] = s
    return y
def lp2(x, fc): return lowpass(lowpass(x, fc), fc)
def highpass(x, fc): return x - lowpass(x, fc)
def bandpass(x, f, q=5.0):  # RBJ biquad, f fixed
    w = 2 * np.pi * f / SR; al = np.sin(w) / (2 * q)
    b0, b1, b2 = al, 0, -al; a0, a1, a2 = 1 + al, -2 * np.cos(w), 1 - al
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y = np.zeros_like(x); x1 = x2 = y1 = y2 = 0.0
    for i in range(len(x)):
        v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, x[i], y1, v; y[i] = v
    return y
def svf_band(x, fc, q=4.0):  # state variable band-pass with a moving centre (array fc)
    fc = np.full(len(x), float(fc)) if np.isscalar(fc) else pad(np.asarray(fc, float), len(x))
    f = 2 * np.sin(np.pi * np.minimum(fc, SR / 6) / SR); damp = 1 / q
    low = band = 0.0; y = np.empty_like(x)
    for i in range(len(x)):
        low += f[i] * band; high = x[i] - low - damp * band; band += f[i] * high; y[i] = band
    return y
def drive(x, k): return np.tanh(k * x) / np.tanh(k)

# ---------------------------------------------------------------- space
def comb(x, delay, fb):
    d = int(SR * delay); y = np.concatenate([x, np.zeros(d * 6)])
    for i in range(d, len(y)): y[i] += fb * y[i - d]
    return y
def reverb(x, size=1.0, wet=0.3, tail=1.2):
    x = pad(x, len(x) + int(SR * tail))
    out = np.zeros(len(x))
    for dly, fb in [(0.0297, 0.77), (0.0371, 0.75), (0.0411, 0.73), (0.0437, 0.71)]:
        c = comb(x, dly * size, fb)[:len(x)]; out += c
    out = lowpass(out, 5000) * 0.25
    for dly, g in [(0.005, 0.7), (0.0017, 0.7)]:  # allpass diffusion
        d = int(SR * dly); y = np.zeros(len(out))
        for i in range(len(out)):
            xd = out[i - d] if i >= d else 0; yd = y[i - d] if i >= d else 0
            y[i] = -g * out[i] + xd + g * yd
        out = y
    return x * (1 - wet) + out * wet
def echo(x, delay, fb, n=4):
    out = pad(x, len(x) + int(SR * delay * n))
    for k in range(1, n + 1): out[int(SR * delay * k):int(SR * delay * k) + len(x)] += x * fb ** k
    return out

# ---------------------------------------------------------------- instruments
def bell(f, d=1.6, bright=1.0):  # inharmonic partials, FM shimmer
    out = np.zeros(int(SR * d))
    for r, a, dc in [(1, 1, 0.9), (2.76, 0.5 * bright, 0.45), (5.4, 0.25 * bright, 0.25), (8.93, 0.12 * bright, 0.15), (0.5, 0.2, 1.2)]:
        out += a * sine(f * r, d) * env_exp(d, dc * d / 1.6, 0.001)
    return out
def chime(f, d=0.8): return bell(f, d, 0.6) * 0.7 + fm(f * 2, f * 3.5, env_exp(d, 0.05) * 3, d) * env_exp(d, 0.2) * 0.3
def pluck(f, d=0.6):  # Karplus-Strong
    n = int(SR * d); p = int(SR / f); buf = rng.uniform(-1, 1, p); out = np.zeros(n)
    for i in range(n):
        out[i] = buf[i % p]; buf[i % p] = 0.5 * (buf[i % p] + buf[(i + 1) % p]) * 0.996
    return out
def pad_voice(f, d, detune=0.006, voices=5, bright=2500):  # warm supersaw pad
    out = np.zeros(int(SR * d))
    for k in range(voices):
        out += saw(f * (1 + detune * (k - voices // 2)), d)
    return lp2(out / voices, bright)
def choir(freqs, d, vib=5.0):  # "aah" formants over a vibrato saw chord
    out = np.zeros(int(SR * d)); t = T(d)
    for f in freqs:
        v = f * (1 + 0.006 * np.sin(2 * np.pi * vib * t + rng.uniform(0, 6)))
        src = sum(saw(v * (1 + 0.004 * k), d) for k in (-1, 0, 1)) / 3
        out += sum(g * bandpass(src, fo, 6) for fo, g in [(800, 1.0), (1150, 0.6), (2900, 0.25)])
    return out / len(freqs)
def whoosh(d, f0, f1, q=2.0): return svf_band(noise(d), sweep(f0, f1, d), q)
def crackle(d, density=300, decay=0.0015):  # electric crackle: sparse sharp clicks through a bright filter
    n = int(SR * d); x = np.zeros(n)
    idx = rng.integers(0, n, int(density * d)); x[idx] = rng.uniform(-1, 1, len(idx))
    k = np.exp(-np.arange(int(SR * 0.01)) / (SR * decay))
    return highpass(np.convolve(x, k)[:n], 1500)
def thump(f0=120, f1=40, d=0.35, decay=0.12):
    return sine(sweep(f0, f1, d), d) * env_exp(d, decay, 0.001)
def sparkle(d, n=14, lo=2200, hi=6000):  # scattered tiny chimes
    out = np.zeros(int(SR * d))
    for _ in range(n):
        f = rng.uniform(lo, hi); s = sine(f, 0.25) * env_exp(0.25, 0.05) * rng.uniform(0.3, 1)
        out = mix(out, at(s, rng.uniform(0, max(0.01, d - 0.25))))
    return out
def gliss(notes, step, d_each=0.5, inst=chime):
    out = np.zeros(1)
    for i, f in enumerate(notes): out = mix(out, at(inst(f, d_each), i * step))
    return out
def tick(f=3200, d=0.03): return bandpass(noise(d), f, 8) * env_exp(d, 0.004)
def metal(f, d=1.0):  # clang: dense inharmonic partials
    out = np.zeros(int(SR * d))
    for r in [1, 1.41, 1.73, 2.28, 2.71, 3.3, 4.1]:
        out += sine(f * r * rng.uniform(0.99, 1.01), d) * env_exp(d, d * rng.uniform(0.15, 0.4)) / r
    return out
def reverse(x): return x[::-1].copy()
def norm(x, peak=0.8):
    m = np.max(np.abs(x)) or 1
    x = x / m * peak
    f = int(SR * 0.004)  # fade the very end
    x[-f:] *= np.linspace(1, 0, f)
    return x

N = lambda m: 440 * 2 ** ((m - 69) / 12)   # midi note -> Hz

# ---------------------------------------------------------------- the sounds
S = {}
def snd(name):
    def deco(fn): S[name] = fn; return fn
    return deco

# ---- shared
@snd('toggle_on')
def _():  # a soft magic circle opening: rising two-note chime + glow
    return reverb(mix(chime(N(84), 0.6) * 0.6, at(chime(N(91), 0.7) * 0.7, 0.07), whoosh(0.35, 600, 3000, 3) * env_lin(0.35, [(0, 0), (0.2, 0.4), (0.35, 0)])), 0.8, 0.3, 0.6)
@snd('toggle_off')
def _():  # light gathering back in: falling chime, reversed shimmer
    return reverb(mix(reverse(sparkle(0.35, 8)) * 0.5, at(chime(N(86), 0.5) * 0.6, 0.28), at(chime(N(79), 0.6) * 0.5, 0.36)), 0.8, 0.3, 0.5)
@snd('transform')
def _():  # magical-girl transformation: sparkling arpeggio up, a sweeping shimmer, a bright final bell
    arp = gliss([N(m) for m in (72, 76, 79, 84, 88, 91, 96)], 0.07, 0.6)
    sw = whoosh(1.0, 300, 6000, 4) * env_lin(1.0, [(0, 0), (0.7, 0.5), (1.0, 0)])
    pad_ = pad_voice(N(60), 1.6, bright=3000) * env_adsr(1.6, 0.4, 0.3, 0.6, 0.8) * 0.35
    fin = at(bell(N(96), 1.4) * 0.8 + bell(N(84), 1.4) * 0.5, 0.55)
    return reverb(mix(arp * 0.6, sw, pad_, fin, at(sparkle(1.0, 24), 0.4) * 0.5), 1.2, 0.35, 1.4)
@snd('dressup')
def _(): return reverb(mix(sparkle(0.6, 18) * 0.7, whoosh(0.5, 1000, 5000, 3) * env_exp(0.5, 0.2) * 0.5, chime(N(88), 0.6) * 0.5), 1, 0.3, 0.6)
@snd('wall_fizz')
def _():  # a spell dying against a wall
    return mix(crackle(0.12, 900) * env_exp(0.12, 0.04) * 0.6, bandpass(noise(0.15), 2500, 3) * env_exp(0.15, 0.03))
@snd('kill_purify')
def _(): return reverb(mix(chime(N(93), 0.4) * 0.5, sine(N(105), 0.3) * env_exp(0.3, 0.06) * 0.2), 0.7, 0.3, 0.4)

# ---- Nanoha (pink cannon magic: round, powerful, mechanical-voice-of-a-device feel)
@snd('nanoha_shoot')
def _():  # Divine Shooter: a round "fwoom" sphere with a bright tail
    d = 0.45
    body = fm(sweep(520, 880, d), sweep(260, 440, d), env_exp(d, 0.08) * 4, d) * env_exp(d, 0.12, 0.004)
    return reverb(mix(body * 0.7, whoosh(0.3, 2500, 800, 3) * env_exp(0.3, 0.08) * 0.4, at(sparkle(0.3, 4, 3000, 5000), 0.05) * 0.4), 0.7, 0.25, 0.4)
@snd('nanoha_buster')
def _():  # Divine Buster: a short charge, then a thick roaring beam with a sub drop
    ch = sine(sweep(300, 1400, 0.35), 0.35) * env_lin(0.35, [(0, 0), (0.3, 0.4), (0.35, 0)])
    d = 1.3
    roar = lp2(noise(d), sweep(5000, 900, d)) * env_adsr(d, 0.01, 0.2, 0.6, 0.7)
    hum = drive(saw(sweep(110, 82, d), d) + saw(sweep(111, 83, d), d), 2) * env_adsr(d, 0.01, 0.3, 0.5, 0.7) * 0.4
    return reverb(mix(ch * 0.5, at(mix(roar * 0.8, lp2(hum, 1800), thump(160, 35, 0.6, 0.25)), 0.33)), 1.2, 0.3, 1.0)
@snd('starlight_charge')
def _():  # 2 s: magic from everywhere spiralling in: rising swirl of many tiny chimes + a swelling hum
    d = 2.0
    swirl = svf_band(noise(d), 1200 + 3000 * (0.5 + 0.5 * np.sin(2 * np.pi * sweep(2, 9, d, 'lin').cumsum() / SR)) * np.linspace(0.5, 1.2, int(SR * d)), 6)
    hum = pad_voice(N(48), d, bright=sweep(400, 3000, d)) * np.linspace(0, 1, int(SR * d)) ** 2
    rise = sine(sweep(200, 1600, d), d) * np.linspace(0, 0.5, int(SR * d)) ** 2
    return reverb(mix(swirl * env_lin(d, [(0, 0), (1.8, 0.6), (2, 0.3)]), hum * 0.6, rise, sparkle(d, 60, 2000, 8000) * np.linspace(0.2, 1, int(SR * d)) * 0.6), 1.3, 0.35, 0.5)
@snd('starlight_fire')
def _():  # the breaker: a colossal boom, a roaring beam full of choir, rings racing away
    d = 3.0
    boom = mix(thump(90, 25, 1.4, 0.6) * 1.4, lp2(noise(1.2), 600) * env_exp(1.2, 0.35))
    roar = lp2(noise(d), sweep(7000, 1200, d)) * env_adsr(d, 0.005, 0.4, 0.55, 1.4)
    ch = choir([N(m) for m in (57, 64, 69, 73, 76)], d) * env_adsr(d, 0.2, 0.4, 0.7, 1.4) * 1.6
    rings = mix(*[at(whoosh(0.4, 4000, 500, 5) * env_exp(0.4, 0.1) * 0.4, k * 0.22) for k in range(10)])
    return reverb(mix(boom, roar * 0.7, ch, rings, crackle(d, 120) * env_exp(d, 1.0) * 0.3), 1.6, 0.35, 1.8)

# ---- Madoka (pink and gold: chimes, harp, choir)
@snd('madoka_arrow')
def _():  # Arrow of Light: a bowstring twang, an airy flight, a chime of light
    tw = pluck(N(45), 0.4) * 0.8
    fl = whoosh(0.35, 3000, 1200, 4) * env_lin(0.35, [(0, 0), (0.05, 0.6), (0.35, 0)])
    return reverb(mix(tw, at(fl, 0.03), at(chime(N(88), 0.6) * 0.5, 0.05), at(chime(N(95), 0.5) * 0.3, 0.09)), 0.9, 0.3, 0.6)
@snd('madoka_heal')
def _():  # Light of Hope: a warm major choir chord and a soft bell
    d = 1.6
    return reverb(mix(choir([N(m) for m in (64, 68, 71, 76)], d) * env_adsr(d, 0.25, 0.3, 0.7, 0.8) * 1.5,
                      bell(N(88), 1.4) * 0.4, at(gliss([N(m) for m in (76, 80, 83, 88)], 0.08, 0.6, chime), 0.1) * 0.3), 1.3, 0.4, 1.2)
@snd('madoka_rain_up')
def _(): return reverb(mix(pluck(N(47), 0.4), whoosh(0.6, 800, 7000, 4) * env_lin(0.6, [(0, 0), (0.1, 0.6), (0.6, 0)]), at(chime(N(96), 0.5) * 0.4, 0.4)), 1, 0.3, 0.6)
@snd('petal_hit')
def _():  # one arrow of the rain landing: a soft pluck of light
    f = N(rng.choice([79, 83, 86, 88, 91]))
    return reverb(mix(chime(f, 0.35) * 0.6, bandpass(noise(0.08), 3000, 3) * env_exp(0.08, 0.015) * 0.6), 0.6, 0.25, 0.3)
@snd('salvation_arrow')
def _():  # Arrow of Salvation: an arrow to the heavens, a beat of silence, the giant arrow falls: boom + choir pillar
    up = mix(pluck(N(43), 0.5), whoosh(0.7, 600, 8000, 5) * env_lin(0.7, [(0, 0), (0.1, 0.6), (0.7, 0)]))
    fall = whoosh(0.35, 8000, 900, 4) * env_lin(0.35, [(0, 0), (0.3, 0.8), (0.35, 0.2)])
    d = 2.2
    hit = mix(thump(140, 30, 1.0, 0.4) * 1.2, lp2(noise(0.8), 1500) * env_exp(0.8, 0.2) * 0.7, choir([N(m) for m in (60, 67, 72, 76, 79)], d) * env_adsr(d, 0.05, 0.3, 0.6, 1.0) * 1.4,
              bell(N(84), 2.0) * 0.5, sparkle(d, 30) * 0.4)
    return reverb(mix(up * 0.6, at(fall, 0.38), at(hit, 0.7)), 1.5, 0.35, 1.6)
@snd('law_of_cycles')
def _():  # the goddess: an enormous swelling choir in E major, harp glissando, a bright wash of light
    d = 3.2
    ch = choir([N(m) for m in (52, 59, 64, 68, 71, 76, 80)], d) * env_adsr(d, 0.8, 0.5, 0.75, 1.4) * 2.0
    harp = gliss([N(m) for m in (64, 68, 71, 76, 80, 83, 88, 92, 95, 100)], 0.06, 1.2, pluck) * 0.35
    wash = whoosh(d, 400, 9000, 2) * env_lin(d, [(0, 0), (1.2, 0.35), (d, 0)])
    return reverb(mix(ch, at(harp, 0.3), wash, at(bell(N(88), 2.2) * 0.6 + bell(N(76), 2.2) * 0.5, 0.9)), 1.8, 0.45, 2.0)
@snd('angel_wings')
def _():  # wings unfolding: soft feathery flaps + a harp glissando up
    flaps = mix(*[at(lp2(noise(0.18), 1800) * env_lin(0.18, [(0, 0), (0.06, 0.8), (0.18, 0)]) * 0.6, k * 0.16) for k in range(4)])
    return reverb(mix(flaps, gliss([N(m) for m in (72, 76, 79, 84, 88, 91)], 0.05, 1.0, pluck) * 0.4, at(choir([N(76), N(83)], 1.2) * env_adsr(1.2, 0.3, 0.2, 0.6, 0.6), 0.2)), 1.4, 0.4, 1.2)

# ---- Homura (purple and silver: clockwork, guns, glass)
@snd('timestop')
def _():  # Time Stop: ticking clock speeds up, a reverse swell, a crystal "ting" as everything freezes, a low warp
    ticks = mix(*[at(tick(3200 if k % 2 else 2400) * 0.8, 0.5 * (1 - (k / 8) ** 0.7)) for k in range(8)])
    swell = reverse(reverb(metal(N(60), 0.8) * 0.4, 1, 0.5, 0.4)) * 0.6
    ting = bell(N(100), 2.0, 1.4) * 0.8 + bell(N(93), 2.0) * 0.5
    warp = sine(sweep(400, 60, 1.2), 1.2) * env_exp(1.2, 0.5) * 0.5
    return reverb(mix(ticks, swell, at(mix(ting, warp, lp2(noise(1.0), sweep(8000, 200, 1.0)) * env_exp(1.0, 0.3) * 0.4), 0.55)), 1.5, 0.4, 1.6)
@snd('pistol')
def _():  # a sharp handgun: crack, body thump, metallic action
    d = 0.35
    crack = lp2(highpass(noise(d), 1200), 7000) * env_exp(d, 0.012, 0.0005)
    body = lp2(noise(d), 900) * env_exp(d, 0.05) + thump(180, 60, d, 0.05)
    act = at(metal(N(84), 0.12) * 0.25, 0.04)
    return echo(mix(drive(crack * 1.3, 2) * 0.7, body * 0.8, act), 0.09, 0.25, 3)
@snd('smg')
def _():
    d = 0.14
    return mix(drive(highpass(noise(d), 1500) * env_exp(d, 0.008, 0.0004) * 1.2, 2) * 0.6, thump(200, 80, d, 0.03) * 0.6, lp2(noise(d), 1200) * env_exp(d, 0.03) * 0.4)
@snd('casing')
def _(): return mix(metal(N(96), 0.15) * 0.3, at(metal(N(98), 0.12) * 0.2, 0.08))
@snd('rewind')
def _():  # Rewind: the clock runs backwards: reversed bell and swirl, ticks running back
    b = reverse(reverb(bell(N(84), 1.0) + bell(N(91), 1.0) * 0.6, 1.2, 0.5, 0.5))
    ticks = mix(*[at(tick(2800) * 0.5, k * 0.07) for k in range(12)])
    swirl = reverse(whoosh(1.0, 300, 4000, 3) * env_exp(1.0, 0.3)) * 0.5
    return reverb(mix(b * 0.6, ticks, swirl, at(chime(N(88), 0.6) * 0.5, 1.0)), 1, 0.3, 0.6)
@snd('bomb_throw')
def _(): return mix(whoosh(0.3, 600, 1800, 2) * env_lin(0.3, [(0, 0), (0.1, 0.5), (0.3, 0)]), crackle(0.4, 200) * 0.2)
@snd('explosion')
def _():
    d = 1.4
    return reverb(mix(thump(110, 30, 1.0, 0.35) * 1.3, drive(lp2(noise(d), sweep(2800, 160, d)) * env_exp(d, 0.3, 0.001), 1.5) * 1.1, crackle(d, 80) * env_exp(d, 0.5) * 0.3), 1.2, 0.25, 0.8)

# ---- Fate (gold and blue: lightning, speed, a scythe)
@snd('lancer')
def _():  # Photon Lancer: a quick bright electric zap (a falling sine "pew" wrapped in crackle)
    d = 0.3
    pew = sine(sweep(2400, 700, d), d) * env_exp(d, 0.06)
    zz = bandpass(drive(saw(sweep(180, 90, d), d), 2), 1800, 2) * env_exp(d, 0.05)
    return reverb(mix(pew * 0.5, zz * 0.35, crackle(d, 1400, 0.0008) * env_exp(d, 0.07) * 0.6), 0.5, 0.12, 0.25)
@snd('spark')
def _():  # a small electric snap (lightning on a weapon hit)
    d = 0.16
    return mix(highpass(noise(d), 2500) * env_exp(d, 0.012) * 0.7, crackle(d, 2200, 0.0006) * env_exp(d, 0.04) * 0.6,
               bandpass(saw(N(64), d), 3000, 3) * env_exp(d, 0.03) * 0.25)
@snd('sonic_move')
def _():  # Sonic Move: a sharp air rip + electric tail
    d = 0.5
    return reverb(mix(whoosh(d, 300, 6000, 2.5) * env_lin(d, [(0, 0), (0.12, 1), (d, 0)]), crackle(d, 400) * env_exp(d, 0.2) * 0.5, sine(sweep(900, 2200, 0.2), 0.2) * env_exp(0.2, 0.05) * 0.2), 0.8, 0.2, 0.4)
@snd('thunder')
def _():  # one lightning strike: a sharp white crack, a short electric buzz, a brief low snap (no long rumble)
    d = 0.7
    crack = drive(highpass(noise(d), 1800) * env_exp(d, 0.035, 0.0005) + crackle(d, 2600, 0.0007) * env_exp(d, 0.09) * 1.2, 2.5)
    buzz = bandpass(drive(saw(sweep(140, 70, d), d) + saw(sweep(141, 71, d), d), 3), 1400, 1.5) * env_exp(d, 0.08)
    return reverb(mix(crack * 0.55, buzz * 0.3, thump(95, 40, 0.3, 0.07) * 0.6), 0.7, 0.15, 0.4)
@snd('riot_slash')
def _():  # Riot Zamber: an electric blade cut: swish + buzz
    d = 0.3
    sw = whoosh(d, 5000, 900, 3) * env_lin(d, [(0, 0), (0.04, 1), (d, 0)])
    buzz = lp2(drive(saw(N(40), d) + saw(N(40) * 1.01, d), 3), 3000) * env_exp(d, 0.08)
    return mix(sw * 0.8, buzz * 0.4, crackle(d, 800) * env_exp(d, 0.08) * 0.5)
@snd('riot_blink')
def _(): return reverb(mix(reverse(whoosh(0.25, 800, 6000, 3) * env_exp(0.25, 0.08)) * 0.8, at(crackle(0.25, 900) * env_exp(0.25, 0.07) * 0.6, 0.22)), 0.8, 0.2, 0.3)
@snd('electric_on')
def _():  # Sonic Drive / Haken: power surging into the blade
    d = 0.9
    surge = lp2(drive(saw(sweep(55, 110, d), d), 3), sweep(300, 4000, d)) * env_adsr(d, 0.05, 0.3, 0.6, 0.4)
    return reverb(mix(surge * 0.6, crackle(d, 500) * np.linspace(0.2, 1, int(SR * d)) * 0.5, at(sine(N(88), 0.3) * env_exp(0.3, 0.08) * 0.3, 0.6)), 0.9, 0.25, 0.5)

# ---- Excellion / Blaster
@snd('excellion')
def _():  # four spheres lock on (pings), then buster + explosion
    pings = mix(*[at(fm(N(84 + k * 3), N(84 + k * 3) * 2, env_exp(0.3, 0.05) * 2, 0.3) * env_exp(0.3, 0.08) * 0.5, k * 0.07) for k in range(4)])
    d = 1.6
    beam = mix(lp2(noise(d), sweep(6000, 1200, d)) * env_adsr(d, 0.01, 0.3, 0.6, 0.8) * 0.7, lp2(drive(saw(N(41), d) + saw(N(41) * 1.008, d), 2), 2000) * env_adsr(d, 0.01, 0.3, 0.5, 0.8) * 0.4)
    boom = mix(thump(100, 28, 1.2, 0.45) * 1.3, drive(lp2(noise(1.2), 2500) * env_exp(1.2, 0.3), 2) * 0.6, sparkle(1.0, 20) * 0.4)
    return reverb(mix(pings, at(beam, 0.4), at(boom, 1.17)), 1.5, 0.3, 1.4)
@snd('blaster_on')
def _():  # Blaster System: limit break: a heavy power-up, a heartbeat, a mechanical lock
    d = 1.2
    up = lp2(drive(saw(sweep(40, 160, d), d) + square(sweep(40.5, 161, d), d) * 0.5, 3), sweep(200, 5000, d)) * env_adsr(d, 0.02, 0.4, 0.7, 0.3)
    beat = mix(thump(90, 40, 0.3, 0.07), at(thump(80, 40, 0.3, 0.07) * 0.7, 0.18))
    lock = at(metal(N(72), 0.4) * 0.4, 1.05)
    return reverb(mix(up * 0.6, at(beat, 0.6), lock), 1.1, 0.25, 0.6)

# ---- witches (black, purple, red: detuned drones, glass, distorted)
@snd('witch_on')
def _():  # the soul gem turns black: a glass crack, a sinking detuned drone, whispers
    d = 2.0
    crack = mix(highpass(noise(0.15), 4000) * env_exp(0.15, 0.02), metal(N(103), 0.4) * 0.4)
    drone = lp2(sum(saw(sweep(N(45) * (1 + 0.012 * k), N(33) * (1 + 0.015 * k), d), d) for k in (-2, -1, 0, 1, 2)) / 5, 1200) * env_adsr(d, 0.3, 0.4, 0.7, 0.9)
    whis = svf_band(noise(d), 1800 + 900 * np.sin(2 * np.pi * 3 * T(d)), 8) * env_adsr(d, 0.5, 0.4, 0.5, 0.8) * 0.6
    return reverb(mix(crack * 0.7, drive(drone, 2) * 0.6, whis, at(bell(N(51), 1.5, 0.7) * 0.4, 0.15)), 1.6, 0.45, 1.6)
@snd('halfwitch_on')
def _():
    d = 1.4
    crack = highpass(noise(0.1), 4000) * env_exp(0.1, 0.02)
    drone = lp2(sum(saw(sweep(N(52) * (1 + 0.01 * k), N(45) * (1 + 0.012 * k), d), d) for k in (-1, 0, 1)) / 3, 1500) * env_adsr(d, 0.2, 0.3, 0.6, 0.7)
    return reverb(mix(crack * 0.5, drone * 0.6, at(chime(N(76), 0.8) * 0.3, 0.1), at(bell(N(63), 1.0) * 0.3, 0.3)), 1.4, 0.4, 1.2)
@snd('grief_orb')
def _():  # a heavy dark orb: low whoom + distorted impact + a minor bell
    d = 1.2
    whoom = lp2(noise(0.5), sweep(300, 1500, 0.5)) * env_lin(0.5, [(0, 0), (0.4, 0.8), (0.5, 0)])
    hit = mix(drive(thump(90, 35, 0.8, 0.25), 4) * 0.7, lp2(noise(0.6), 800) * env_exp(0.6, 0.12) * 0.6)
    return reverb(mix(whoom * 0.5, at(hit, 0.38), at(bell(N(58), 1.0, 0.6) * 0.35 + bell(N(61), 1.0, 0.6) * 0.25, 0.4)), 1.4, 0.4, 1.0)
@snd('familiar')
def _():  # a familiar appears: a crooked music-box phrase + a papery poof
    box = gliss([N(m) for m in (84, 87, 91, 90, 86)], 0.11, 0.6, lambda f, d: bell(f, d, 1.3) * 0.6)
    poof = lp2(noise(0.4), 2500) * env_lin(0.4, [(0, 0), (0.03, 0.8), (0.4, 0)])
    return reverb(mix(box * 0.6, at(poof * 0.6, 0.45), at(crackle(0.3, 300) * 0.2, 0.45)), 1.1, 0.4, 0.8)
@snd('fangs')
def _():  # a fang stance: a wet bite snap + a growl
    d = 0.5
    snap = mix(highpass(noise(0.05), 2000) * env_exp(0.05, 0.006), metal(N(70), 0.12) * 0.3)
    growl = lp2(drive(saw(N(33) * (1 + 0.05 * np.sin(2 * np.pi * 23 * T(d))), d), 3), 900) * env_adsr(d, 0.03, 0.2, 0.5, 0.2)
    return mix(snap * 0.8, at(growl * 0.6, 0.03))
@snd('devil_wings')
def _():  # black wings: heavy leathery flaps and a dark minor choir
    flaps = mix(*[at(lp2(noise(0.22), 900) * env_lin(0.22, [(0, 0), (0.07, 1), (0.22, 0)]) * 0.8, k * 0.2) for k in range(3)])
    return reverb(mix(flaps, at(choir([N(m) for m in (50, 53, 57, 62)], 1.6) * env_adsr(1.6, 0.3, 0.3, 0.6, 0.7) * 1.4, 0.15), at(bell(N(62), 1.4, 0.6) * 0.3, 0.2)), 1.5, 0.4, 1.2)
@snd('order_of_love')
def _():  # rules rewritten: a dissonant organ-like chord, chains locking around the enemies
    d = 1.8
    chord = sum(pad_voice(N(m), d, 0.004, 3, 2500) for m in (50, 56, 61, 65)) / 4 * env_adsr(d, 0.15, 0.4, 0.6, 0.8)
    chains = mix(*[at(metal(N(rng.integers(76, 88)), 0.3) * 0.25, 0.25 + k * 0.09) for k in range(7)])
    return reverb(mix(chord * 1.2, chains, at(thump(80, 35, 0.6, 0.2) * 0.7, 0.2)), 1.5, 0.4, 1.2)
@snd('drain')
def _():  # Salvation: the life of everything nearby sucked in: reversed swirls into a deep pulse
    d = 1.4
    suck = reverse(reverb(whoosh(1.0, 400, 5000, 3) * env_exp(1.0, 0.4), 1.2, 0.5, 0.3)) * 0.8
    return reverb(mix(suck, at(thump(70, 30, 0.6, 0.25) * 0.8, len(suck) / SR - 0.05), at(choir([N(57), N(60), N(64)], 1.0) * env_adsr(1.0, 0.3, 0.2, 0.5, 0.4) * 0.8, 0.2)), 1.4, 0.4, 0.8)
@snd('tower')
def _():  # Tower of Grief: stone grinding up, then a weeping wail with a vibrato
    d = 2.4
    grind = lp2(noise(1.0), 500) * (0.6 + 0.4 * np.sin(2 * np.pi * 13 * T(1.0))) * env_lin(1.0, [(0, 0), (0.2, 1), (1.0, 0)])
    t = T(d); f = N(69) * (1 + 0.02 * np.sin(2 * np.pi * 5.5 * t)) * np.interp(t, [0, 0.5, 1.6, d], [1, 1.06, 0.94, 0.9])
    wail = sum(g * bandpass(saw(f, d), fo, 7) for fo, g in [(600, 1), (1000, 0.6), (2600, 0.2)]) * env_adsr(d, 0.4, 0.3, 0.7, 0.9)
    return reverb(mix(grind * 0.8, at(wail * 1.8, 0.4), at(thump(60, 30, 0.8, 0.3), 0.05)), 1.8, 0.5, 1.5)
@snd('rail')
def _():  # Guillotine Rail: iron sliding in fast and slamming shut
    d = 0.7
    slide = svf_band(noise(0.25), sweep(800, 4000, 0.25), 6) * env_lin(0.25, [(0, 0), (0.2, 0.6), (0.25, 0)])
    slam = mix(metal(N(57), d) * 0.7, thump(150, 50, 0.4, 0.08), highpass(noise(0.06), 2000) * env_exp(0.06, 0.008) * 0.6)
    return reverb(mix(slide * 0.6, at(slam, 0.22)), 1.0, 0.3, 0.6)
@snd('film')
def _():  # Film of Memories: projector clatter
    return mix(*[at(mix(tick(1800, 0.025) * 0.5, tick(900, 0.02) * 0.3), k * 0.045) for k in range(14)])

# ---- curse gauge (permanent witch)
@snd('curse_level')
def _():  # the curse deepens: a tolling low bell with a sinister minor chord rising out of it
    d = 2.4
    toll = bell(N(38), d, 0.8) * 0.9 + bell(N(50), d, 0.8) * 0.5
    ch = choir([N(m) for m in (50, 53, 57, 60)], d) * env_adsr(d, 0.6, 0.4, 0.6, 1.0) * 1.3
    return reverb(mix(toll, at(ch, 0.3), at(reverse(sparkle(0.6, 10, 800, 2400)) * 0.4, 0.0)), 1.8, 0.5, 1.8)


# ---- second-row kits (design v2) ----
@snd('axel_on')
def _():  # Axel Fin: two quick wing flutters and a light upward chime
    flap = lambda: whoosh(0.12, 1500, 4000, 2) * env_exp(0.12, 0.04)
    return reverb(mix(flap() * 0.6, at(flap() * 0.5, 0.09), at(gliss([84, 88, 91, 96], 0.05, 0.4), 0.05) * 0.5, sparkle(0.4, 8) * 0.3), 0.8, 0.3, 0.5)
@snd('rose_on')
def _():  # rose bow blooming: a soft harp roll and a breathy bloom
    harp = mix(*[at(pluck(N(m), 0.8) * 0.5, i * 0.05) for i, m in enumerate((67, 71, 74, 79, 83))])
    bloom = whoosh(0.6, 600, 2400, 2) * env_lin(0.6, [(0, 0), (0.25, 0.5), (0.6, 0)])
    return reverb(mix(harp, bloom * 0.5, at(chime(N(91), 0.6) * 0.4, 0.25)), 1.0, 0.35, 0.8)
@snd('clock_on')
def _():  # Slow Flow: an hourglass turned: a low clock tick slowing down, a stretched glassy tone
    ticks = mix(*[at(tick(2400 - k * 250, 0.03) * 0.8, sum(0.12 + 0.05 * j for j in range(k))) for k in range(7)])
    glass = sine(sweep(N(84), N(79), 1.4), 1.4) * env_adsr(1.4, 0.2, 0.3, 0.5, 0.8) * 0.3
    return reverb(mix(ticks, glass, thump(90, 45, 0.5, 0.2) * 0.4), 1.3, 0.4, 1.0)
@snd('kiss_on')
def _():  # Witch's Kiss: a breathy kiss, a dark detuned bell, whispering thorns
    d = 1.4
    breath = bandpass(noise(0.3), 1800, 2) * env_lin(0.3, [(0, 0), (0.1, 0.5), (0.3, 0)])
    dark = (bell(N(50), d, 0.7) + bell(N(50) * 1.03, d, 0.7)) * 0.4
    whisper = svf_band(noise(d), sweep(3000, 900, d), 6) * env_adsr(d, 0.3, 0.2, 0.4, 0.6) * 0.3
    return reverb(mix(breath, at(dark, 0.1), whisper), 1.4, 0.45, 1.2)
@snd('chain_on')
def _():  # Suppressed Despair: shining chains wrapping: link clinks and a lock
    clinks = mix(*[at(metal(N(90 + (k % 3) * 2), 0.15) * 0.35, k * 0.06) for k in range(8)])
    lock = mix(metal(N(64), 0.4) * 0.6, thump(200, 80, 0.15, 0.04))
    return reverb(mix(clinks, at(lock, 0.5), at(chime(N(88), 0.6) * 0.3, 0.55)), 0.9, 0.3, 0.6)
@snd('advent_on')
def _():  # Advent: huge wings open: a rising major choir and a bright wash of bells
    d = 2.4
    ch = choir([N(m) for m in (64, 68, 71, 76)], d) * env_adsr(d, 0.7, 0.3, 0.8, 1.0) * 1.2
    flaps = mix(*[at(whoosh(0.3, 400, 1800, 2) * env_exp(0.3, 0.1) * 0.6, k * 0.35) for k in range(2)])
    return reverb(mix(ch, flaps, at(gliss([76, 80, 83, 88, 92, 95], 0.06, 0.8), 0.6) * 0.5), 2.0, 0.5, 1.6)
@snd('domain_on')
def _():  # Domain of Love: ink spreading: a deep swelling drone, a reversed dark bell, cobweb shimmer
    d = 2.2
    drone = mix(saw(N(33), d), saw(N(33) * 1.01, d), saw(N(40), d) * 0.6)
    drone = lp2(drone, np.interp(T(d), [0, 1.2, d], [200, 900, 300])) * env_adsr(d, 0.8, 0.3, 0.7, 0.8) * 0.5
    return reverb(mix(drone, reverse(bell(N(45), 1.2, 0.8)) * 0.6, at(sparkle(1.0, 8, 900, 2200) * 0.3, 0.6)), 1.8, 0.5, 1.6)
@snd('heaven_on')
def _():  # Heaven of Salvation: a cathedral chord falling from above, pillars humming
    d = 2.4
    ch = choir([N(m) for m in (57, 64, 69, 73, 76)], d) * env_adsr(d, 0.5, 0.4, 0.7, 1.0)
    hum = sine(N(45), d) * env_adsr(d, 0.4, 0.2, 0.6, 1.0) * 0.4
    return reverb(mix(ch * 1.2, hum, at(gliss([88, 85, 81, 76], 0.08, 0.7), 0.1) * 0.4), 2.2, 0.55, 1.8)
@snd('march_on')
def _():  # March of the Nutcracker: a little snare roll and a toy fanfare
    snare = mix(*[at(bandpass(noise(0.05), 2500, 1.5) * env_exp(0.05, 0.015) * 0.5, k * 0.06) for k in range(6)])
    toy = mix(*[at(square(N(m), 0.14) * env_exp(0.14, 0.06) * 0.15, 0.4 + i * 0.12) for i, m in enumerate((72, 72, 76, 79))])
    return reverb(mix(snare, lowpass(toy, 3500)), 0.7, 0.25, 0.4)
@snd('accel_on')
def _():  # Accel Shooter: spheres appearing one by one: rising "ting"s
    return reverb(mix(*[at(mix(chime(N(84 + k * 3), 0.4) * 0.5, sine(N(60 + k * 3), 0.2) * env_exp(0.2, 0.05) * 0.2), k * 0.07) for k in range(6)]), 0.8, 0.3, 0.5)
@snd('flash_on')
def _():  # Flash Strike: a crackling electric burst behind you
    return reverb(mix(crackle(0.5, 600) * env_exp(0.5, 0.15) * 0.6, whoosh(0.3, 3000, 800, 2) * env_exp(0.3, 0.1) * 0.6, thump(160, 60, 0.3, 0.08) * 0.5), 0.7, 0.2, 0.3)
@snd('afterimage')
def _():  # Afterimage: a whoosh that leaves a ghostly echo
    w = whoosh(0.25, 2000, 600, 2) * env_exp(0.25, 0.08)
    return echo(mix(w, crackle(0.2, 400) * env_exp(0.2, 0.05) * 0.3), 0.09, 0.5, 4)
@snd('guard_hit')
def _():  # Wide Area Protection absorbing a hit: a glassy "tung"
    return reverb(mix(bell(N(79), 0.5, 1.2) * 0.6, thump(300, 120, 0.12, 0.03) * 0.5), 0.6, 0.25, 0.3)
@snd('loop_save')
def _():  # Countless Loops: a heartbeat, the clock hands snapping back, a determined chord
    beat = mix(thump(70, 40, 0.2, 0.06), at(thump(70, 40, 0.2, 0.06) * 0.7, 0.22))
    ch = mix(*[pad_voice(N(m), 1.2) for m in (57, 60, 64)]) * env_adsr(1.2, 0.05, 0.2, 0.5, 0.6) * 0.25
    return reverb(mix(beat, at(ch, 0.5), at(reverse(chime(N(84), 0.6)) * 0.5, 0.0)), 1.2, 0.4, 0.9)
@snd('feast')
def _():  # Feeding on Despair: a dark slurp into a low pulse
    s1 = svf_band(noise(0.35), sweep(2400, 300, 0.35), 5) * env_exp(0.35, 0.15)
    return reverb(mix(s1 * 0.7, at(sine(N(40), 0.3) * env_exp(0.3, 0.1) * 0.5, 0.2)), 0.8, 0.3, 0.5)
@snd('prayer')
def _():  # Gentle Prayer: a soft rising choir "ah" and a flower opening chime
    d = 1.6
    ch = choir([N(m) for m in (72, 76, 79)], d) * env_adsr(d, 0.3, 0.3, 0.6, 0.8)
    return reverb(mix(ch, at(gliss([84, 88, 91], 0.08, 0.6), 0.2) * 0.5), 1.4, 0.5, 1.2)
@snd('reason')
def _():  # Lingering Reason: a glass breath clearing the dark, a pure high tone
    d = 1.4
    clear = whoosh(0.6, 400, 6000, 3) * env_lin(0.6, [(0, 0), (0.3, 0.6), (0.6, 0)])
    tone = mix(sine(N(88), d) * env_adsr(d, 0.2, 0.3, 0.5, 0.8) * 0.4, sine(N(95), d) * env_adsr(d, 0.3, 0.3, 0.3, 0.8) * 0.2)
    return reverb(mix(clear * 0.6, at(tone, 0.25), at(chime(N(96), 0.8) * 0.4, 0.3)), 1.4, 0.45, 1.1)
@snd('sphere_shot')
def _():  # one Accel sphere firing: a small bright "pew"
    return mix(sine(sweep(2200, 900, 0.12), 0.12) * env_exp(0.12, 0.04) * 0.6, tick(4000, 0.02) * 0.3)
@snd('bind_lock')
def _():  # Restrict Lock: three rings snapping shut, a crystalline lock
    snaps = mix(*[at(mix(chime(N(86 + k * 2), 0.4) * 0.5, tick(3500, 0.02) * 0.4), k * 0.08) for k in range(3)])
    return reverb(mix(snaps, at(metal(N(76), 0.4) * 0.3, 0.24)), 0.8, 0.3, 0.6)
@snd('barrier')
def _():  # Guardian Barrier: a warm dome humming into place
    d = 1.6
    hum = mix(*[pad_voice(N(m), d, bright=1800) for m in (60, 67, 72)]) * env_adsr(d, 0.3, 0.3, 0.6, 0.8) * 0.25
    return reverb(mix(hum, whoosh(0.5, 300, 2000, 2) * env_exp(0.5, 0.2) * 0.4, at(chime(N(84), 0.8) * 0.4, 0.3)), 1.4, 0.45, 1.0)
@snd('bomb_tick')
def _(): return mix(tick(2600, 0.03) * 0.8, sine(N(93), 0.06) * env_exp(0.06, 0.02) * 0.3)
@snd('phalanx')
def _():  # Phalanx Shift: dozens of spheres charging: a swelling electric hum and a chant-like drone
    d = 1.4
    hum = lp2(mix(saw(N(45), d), saw(N(52), d) * 0.6), np.interp(T(d), [0, d], [300, 2400])) * env_adsr(d, 0.6, 0.2, 0.8, 0.4) * 0.5
    return reverb(mix(hum, crackle(d, 250) * env_lin(d, [(0, 0), (1.2, 0.5), (d, 0)]), sparkle(d, 16, 1500, 4000) * 0.3), 1.0, 0.35, 0.7)
@snd('space_arrow')
def _():  # Arrow Through Space: a long airy draw, a release that tears the air, a celestial wash
    d = 1.8
    draw = sine(sweep(N(60), N(72), 0.4), 0.4) * env_lin(0.4, [(0, 0), (0.4, 0.4)])
    tear = whoosh(0.8, 300, 8000, 2) * env_exp(0.8, 0.3) * 0.9
    ch = choir([N(m) for m in (64, 71, 76, 80)], d) * env_adsr(d, 0.1, 0.4, 0.5, 1.0) * 0.8
    return reverb(mix(draw, at(tear, 0.4), at(thump(90, 30, 0.6, 0.2), 0.4), at(ch, 0.45)), 2.0, 0.5, 1.5)
@snd('feathers')
def _():  # Black Feathers: a sharp flurry of dark feathers
    return reverb(mix(*[at(whoosh(0.15, 2500, 900, 3) * env_exp(0.15, 0.05) * 0.4, k * 0.025) for k in range(10)], sine(N(45), 0.6) * env_exp(0.6, 0.2) * 0.3), 0.8, 0.3, 0.4)
@snd('ascend')
def _():  # Ascension: pillars of light from the sky: a rising shimmer, a held angelic chord
    d = 2.4
    rise = whoosh(1.2, 200, 4000, 3) * env_lin(1.2, [(0, 0), (1.0, 0.6), (1.2, 0)])
    ch = choir([N(m) for m in (62, 66, 69, 74)], d) * env_adsr(d, 0.4, 0.3, 0.7, 1.0)
    return reverb(mix(rise, at(ch, 0.3), sparkle(d, 20, 2000, 6000) * 0.3), 2.0, 0.5, 1.6)
@snd('guillotine')
def _():  # Guillotine of Despair: a heavy blade dropping, a crushing slam, a toll
    fall = svf_band(noise(0.3), sweep(5000, 600, 0.3), 5) * env_lin(0.3, [(0, 0), (0.25, 0.7), (0.3, 0)])
    slam = mix(metal(N(45), 1.2) * 0.8, thump(110, 35, 0.6, 0.15), highpass(noise(0.08), 1500) * env_exp(0.08, 0.01) * 0.6)
    return reverb(mix(fall, at(slam, 0.28), at(bell(N(38), 1.6, 0.6) * 0.4, 0.3)), 1.3, 0.4, 1.0)
@snd('wide_guard')
def _():  # Wide Area Protection: a big round shield ringing out + a push
    return reverb(mix(bell(N(67), 1.2, 1.0) * 0.6, bell(N(74), 1.0, 1.0) * 0.3, whoosh(0.4, 300, 2500, 2) * env_exp(0.4, 0.12) * 0.6, thump(140, 60, 0.3, 0.08) * 0.6), 1.1, 0.35, 0.8)
@snd('zamber_breaker')
def _():  # Zamber Breaker: a giant blade charging with lightning, then the roar of the first cut
    d = 1.2
    charge = lp2(saw(sweep(N(40), N(52), 0.6), 0.6), 1200) * env_lin(0.6, [(0, 0), (0.6, 0.6)])
    crack = mix(crackle(d, 800) * env_exp(d, 0.3) * 0.6, thump(120, 40, 0.6, 0.15) * 0.8, whoosh(0.5, 4000, 500, 2) * env_exp(0.5, 0.15) * 0.6)
    return reverb(mix(charge, at(crack, 0.25)), 1.2, 0.35, 0.8)

# ---- Sayaka Miki / Oktavia / Envoy (cutlass steel, water waves, cello/strings, concert-hall percussion)
@snd('sayaka_slash')
def _():  # crisp cutlass steel swish + bright water spray
    d = 0.28
    sw = whoosh(d, 5600, 1100, 3) * env_lin(d, [(0, 0), (0.03, 1.0), (d, 0)])
    ring = metal(N(88), 0.24) * env_exp(0.24, 0.05) * 0.45
    splash = bandpass(noise(0.22), 2600, 2.5) * env_exp(0.22, 0.05) * 0.35
    return reverb(mix(sw * 0.8, ring, splash), 0.5, 0.2, 0.25)

@snd('sayaka_rondo')
def _():  # projecting orbiting cutlasses: ascending crystalline chimes + steel draw
    notes = [N(m) for m in (74, 77, 81, 86, 89, 93)]
    draw = mix(*[at(mix(metal(f, 0.35) * 0.3, chime(f, 0.5) * 0.45), k * 0.055) for k, f in enumerate(notes)])
    wave = whoosh(0.5, 900, 4200, 3) * env_lin(0.5, [(0, 0), (0.15, 0.5), (0.5, 0)])
    return reverb(mix(draw, wave), 1.0, 0.35, 0.6)

@snd('sayaka_pain')
def _():  # Pain Suppression: deep heartbeat thump + cold crystalline resolve chord
    d = 1.4
    hb = mix(thump(95, 36, 0.22, 0.08) * 1.1, at(thump(85, 32, 0.28, 0.1) * 0.9, 0.16))
    chord = choir([N(m) for m in (57, 62, 65, 69)], d) * env_adsr(d, 0.12, 0.3, 0.65, 0.6) * 0.9
    shatter = mix(metal(N(92), 0.6) * 0.35, sparkle(0.9, 18, 2200, 6500) * 0.35)
    return reverb(mix(hb, at(chord, 0.08), at(shatter, 0.14)), 1.3, 0.35, 0.8)

@snd('sayaka_tempo')
def _():  # Aqua Tempo toggle: flowing water swirl + bright D-minor/major arpeggio
    swirl = whoosh(0.6, 500, 3400, 2.5) * env_lin(0.6, [(0, 0), (0.2, 0.7), (0.6, 0)])
    arp = gliss([N(m) for m in (69, 74, 78, 81, 86)], 0.05, 0.6, chime) * 0.5
    return reverb(mix(swirl, arp, sparkle(0.6, 12, 1800, 5000) * 0.25), 0.9, 0.3, 0.5)

@snd('sayaka_aria')
def _():  # Cycle Aria / Mermaid Concerto: lyrical harp + soaring soprano strings
    d = 1.3
    str_pad = choir([N(m) for m in (62, 69, 74, 78, 81)], d) * env_adsr(d, 0.2, 0.3, 0.65, 0.7) * 1.2
    harp = gliss([N(m) for m in (74, 78, 81, 86, 90, 93)], 0.05, 0.9, pluck) * 0.4
    return reverb(mix(str_pad, harp, bell(N(86), 1.1) * 0.35), 1.5, 0.4, 1.0)

@snd('sayaka_symphony')
def _():  # Sword Saint Symphony (ultimate): orchestral swell + rapid radiant blade chimes
    d = 2.0
    swell = choir([N(m) for m in (50, 57, 62, 66, 69, 74)], d) * env_adsr(d, 0.25, 0.35, 0.7, 0.9) * 1.5
    blades = mix(*[at(mix(whoosh(0.18, 5200, 1400, 3) * 0.45, chime(N(74 + (k % 6) * 2), 0.35) * 0.35), 0.18 + k * 0.09) for k in range(12)])
    return reverb(mix(thump(110, 36, 0.5, 0.16) * 1.1, swell, blades), 1.6, 0.4, 1.2)

@snd('oktavia_wheel')
def _():  # Wheel of Fate: heavy iron gear rumble + dark cello grind
    d = 0.55
    grind = lp2(drive(saw(sweep(N(38), N(34), d), d) + saw(sweep(N(45), N(41), d), d) * 0.7, 2.5), 1400) * env_adsr(d, 0.03, 0.12, 0.7, 0.2) * 0.55
    clank = mix(metal(N(50), 0.35) * 0.5, thump(95, 32, 0.35, 0.12) * 0.9)
    return reverb(mix(grind, clank, whoosh(d, 1600, 350, 2) * 0.4), 0.9, 0.3, 0.5)

@snd('oktavia_hall')
def _():  # Concert Hall / Orchestra: brooding minor cello chord + timpani roll
    d = 1.5
    cello = lp2(mix(*[saw(N(m), d) + saw(N(m) * 1.006, d) * 0.8 for m in (38, 45, 50, 53)]), 1100) * env_adsr(d, 0.25, 0.3, 0.7, 0.7) * 0.45
    timp = mix(thump(115, 52, 0.5, 0.18) * 1.0, at(thump(105, 48, 0.5, 0.18) * 0.8, 0.22))
    return reverb(mix(cello, timp, bell(N(62), 1.3, 0.7) * 0.35), 1.6, 0.45, 1.2)

@snd('oktavia_cleave')
def _():  # Lovestruck Cleave: massive heavy knight sword sweep + tragic bell
    d = 0.75
    sw = whoosh(0.45, 3600, 320, 2.5) * env_lin(0.45, [(0, 0), (0.08, 1.0), (0.45, 0)])
    impact = mix(thump(120, 32, 0.55, 0.16) * 1.2, metal(N(48), 0.6) * 0.55, bell(N(50), 0.9, 0.8) * 0.45)
    return reverb(mix(sw, at(impact, 0.08)), 1.3, 0.35, 0.9)

@snd('oktavia_finale')
def _():  # Finale: Rhapsody Maelstrom (ultimate): storm surf, dark orchestra brass/cello & crashing wheels
    d = 2.6
    cello = lp2(mix(*[saw(N(m), d) + saw(N(m) * 1.008, d) * 0.7 for m in (38, 41, 45, 50, 53, 57)]), 1600) * env_adsr(d, 0.2, 0.4, 0.75, 1.1) * 0.55
    surf = svf_band(noise(d), sweep(300, 2600, d), 1.8) * env_adsr(d, 0.3, 0.3, 0.65, 1.0) * 0.6
    boom = mix(thump(100, 26, 0.9, 0.3) * 1.3, at(metal(N(45), 1.2) * 0.6, 0.2), at(bell(N(50), 1.8, 0.7) * 0.5, 0.25))
    return reverb(mix(cello, surf, boom), 1.8, 0.45, 1.5)

# ---- Endless Spire mode (gates, rewards, relics, elites, bosses, enchantment forge) ----
@snd('spire_enter')
def _():  # entering a Spire node: resonant stone portal whoosh + ascending harmonic chime
    sw = whoosh(0.45, 280, 2400, 2.5) * env_lin(0.45, [(0, 0), (0.15, 0.7), (0.45, 0)])
    ch = gliss([N(m) for m in (62, 69, 74, 81)], 0.05, 0.55, chime) * 0.55
    return reverb(mix(sw, ch, thump(110, 48, 0.28, 0.1) * 0.6), 1.1, 0.35, 0.6)

@snd('spire_lock')
def _():  # arena doors sealing shut: heavy stone slam + metallic latch
    slam = mix(thump(130, 38, 0.32, 0.1) * 1.2, metal(N(46), 0.3) * 0.55, lowpass(noise(0.18), 900) * env_exp(0.18, 0.04) * 0.6)
    return reverb(slam, 0.8, 0.28, 0.4)

@snd('spire_clear')
def _():  # room cleared: bright triumphant major triad fanfare + unlocking shimmer
    arp = gliss([N(m) for m in (64, 68, 71, 76, 80)], 0.06, 0.85, bell) * 0.55
    sh = sparkle(0.7, 14, 2200, 6200) * 0.3
    return reverb(mix(arp, sh), 1.2, 0.35, 0.7)

@snd('spire_relic_open')
def _():  # relic draft card fan: crisp crystalline reveal chord
    ch = mix(*[chime(N(m), 0.65) * 0.35 for m in (69, 73, 76, 81)])
    return reverb(mix(ch, whoosh(0.28, 800, 3800, 3) * 0.45), 1.0, 0.32, 0.5)

@snd('spire_relic_pick')
def _():  # picking a relic / clicking confirm: snappy golden chime + tactile click
    return reverb(mix(tick(2400, 0.025) * 0.7, chime(N(76), 0.35) * 0.55, at(chime(N(83), 0.4) * 0.5, 0.06)), 0.7, 0.25, 0.35)

@snd('spire_elite')
def _():  # elite enemy wave warning: ominous brass horn fifth + drum hit
    d = 0.85
    horn = lp2(mix(saw(N(41), d), saw(N(48), d) * 0.75), 1100) * env_adsr(d, 0.05, 0.15, 0.7, 0.35) * 0.6
    return reverb(mix(horn, thump(100, 35, 0.4, 0.12) * 1.1), 1.2, 0.35, 0.6)

@snd('spire_boss')
def _():  # Act Boss entrance: deep tolling cathedral bell + dramatic dark chord
    d = 1.6
    ch = lp2(mix(*[saw(N(m), d) for m in (33, 40, 45, 48)]), 1300) * env_adsr(d, 0.08, 0.3, 0.7, 0.7) * 0.55
    return reverb(mix(bell(N(45), 1.6, 0.7) * 0.75, thump(90, 28, 0.65, 0.2) * 1.3, ch), 1.7, 0.45, 1.2)

@snd('spire_witch_act')
def _():  # entering Witch Labyrinth Act: eerie detuned glass bells + dark swirl
    d = 1.5
    sw = svf_band(noise(d), sweep(220, 2200, d), 2.2) * env_adsr(d, 0.2, 0.3, 0.6, 0.6) * 0.5
    bells = mix(bell(N(57), 1.4, 0.7) * 0.45, at(bell(N(58), 1.3, 0.7) * 0.4, 0.14), at(bell(N(64), 1.2, 0.7) * 0.35, 0.28))
    return reverb(mix(sw, bells, thump(85, 30, 0.5, 0.18) * 0.8), 1.8, 0.48, 1.3)

@snd('spire_enchant')
def _():  # Forge upgrade / GivePrefix enchantment: metallic anvil strike + shimmering arcane infusion
    strike = mix(metal(N(74), 0.45) * 0.75, metal(N(86), 0.35) * 0.45, thump(160, 55, 0.2, 0.06) * 0.9)
    infuse = gliss([N(m) for m in (72, 76, 79, 84, 88)], 0.04, 0.65, chime) * 0.45
    return reverb(mix(strike, at(infuse, 0.08), sparkle(0.65, 16, 2000, 6000) * 0.3), 1.1, 0.35, 0.6)


def write(path, x):
    x = np.clip(x, -1, 1)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x * 32767).astype('<i2').tobytes())


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'build/sfx'
    only = sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    for name, fn in S.items():
        if only and name not in only: continue
        x = norm(fn())
        write(os.path.join(out, name + '.wav'), x)
        print('sfx %-18s %.2f s' % (name, len(x) / SR))
