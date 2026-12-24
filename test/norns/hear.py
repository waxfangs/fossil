#!/usr/bin/env python3
"""eng.log to a .wav, WITHOUT SuperCollider: the same sums as Engine_FossilVoices.sc, written again in numpy, only roughly the room.
Good for how loud it gets and which tones sound together; the real engine will sound a bit different.   hear.py eng.log out.wav [end]"""
import sys, numpy as np, scipy.io.wavfile as W
from scipy.signal import lfilter, butter, sosfilt, fftconvolve
sr = 24000; ev = [l.split() for l in open(sys.argv[1])]; ev = [(float(l[0]), l[1], [float(x) for x in l[2:]]) for l in ev]
T = float(sys.argv[3]) if len(sys.argv) > 3 else max(e[0] for e in ev) + 8; N = int(T * sr); K = 64; n = N // K + 1; tk = np.arange(n) * K / sr; ts = np.arange(N) / sr
out = np.zeros((N, 2)); wet = np.zeros((N, 2)); rg = np.random.default_rng(1)
def lag(x, s, first=True): a = np.exp(np.log(.001) * K / sr / s); return lfilter([1 - a], [1, -a], x, zi=[a * x[0] if first else 0])[0]
def wander(rate, lo, hi): p = np.arange(int(T * rate) + 4); return lo + (hi - lo) * (np.interp(tk * rate, p, rg.uniform(-1, 1, len(p))) + 1) / 2
def up(x, a, b): return np.interp(np.arange(a, b), np.arange(n) * K, x)
def note(t, f, amp, pan, at, dec, lev):
    a = int(t * sr); m = min(int((at + dec) * sr), N - a)
    if m <= 0: return
    u = np.arange(m) / sr; perc = lambda d: np.where(u < at, (1 - np.exp(-4 * u / at)) / (1 - np.exp(-4)), 1 - (1 - np.exp(-4 * np.clip((u - at) / d, 0, 1))) / (1 - np.exp(-4)))
    s = .5 * (np.sin(6.2832 * f * u) + np.sin(6.2832 * (f + .35) * u + 1))
    for i in range(6): h = i + 2; s += np.sin(6.2832 * min(f * h, 10000) * u + i) * (lev[i] + .12 / h) * perc(dec / (1 + i * .5)) / (1 + i * .3)
    s = np.tanh(s * .8) * perc(dec) * amp * (330 / max(f, 110)) ** .35 * .4
    st = s[:, None] * [np.cos((pan + 1) * .7854), np.sin((pan + 1) * .7854)]; out[a:a+m] += st; wet[a:a+m] += st * .9
def tower(sets, t0, t1, fall):
    a, b = int(t0 * sr), min(int((t1 + fall) * sr), N)
    if b <= a: return
    g = lambda k: np.array([s[1][k] for s in sets])[np.clip(np.searchsorted([s[0] for s in sets], tk, 'right') - 1, 0, None)]
    f = lag(g(0), .5); amp = lag(g(1), 1.5); pan = lag(g(2), 1.5); d = wander(.09, .12, .5); sw = wander(.07, .7, 1)
    env = np.clip((tk - t0) / 2.5, 0, 1) * np.where(tk > t1, np.clip(1 - (tk - t1) / fall, 0, 1) ** 2, 1)
    F, Dd = up(f, a, b), up(d, a, b); ph = 6.2832 * np.cumsum(F) / sr; pd = 6.2832 * np.cumsum(Dd) / sr
    s = .5 * (np.sin(ph) + np.sin(ph + pd + 1)) + .16 * np.sin(2 * ph + 2)
    for i in range(6): s += np.sin((i + 2) * ph + .3 * i * pd + i) * up(lag(g(3 + i), 2) * wander(.11 + i * .017, .5, 1), a, b) / (1 + i * .3)
    s = np.tanh(s * .8) * up(sw * env * amp * (220 / np.maximum(f, 90)) ** .4 * .32, a, b); p = (up(pan, a, b) + 1) * .7854
    st = np.c_[s * np.cos(p), s * np.sin(p)]; out[a:b] += st; wet[a:b] += st * .6
on = {}; level = room = .5; made = most = 0
for t, c, a in ev + [(T, 'fade', [s, .1]) for s in range(4)]:
    if t > T: break
    if c == 'tower':
        k = (int(a[0]), int(a[1]))
        if a[3] > 0: on.setdefault(k, []).append((t, a[2:])); most = max(most, len(on))
        elif k in on: s = on.pop(k); tower(s, s[0][0], t, 4)
    elif c == 'fade':
        for v in range(6):
            if (int(a[0]), v) in on: s = on.pop((int(a[0]), v)); tower(s, s[0][0], t, a[1])
    elif c == 'note': note(t, a[0], a[1], a[2], a[3], a[4], a[5:]); made += 1
    elif c == 'level': level = a[0]
    elif c == 'room': room = a[0]
L = int(3.5 * sr); ir = rg.normal(size=(L, 2)) * np.exp(-np.arange(L) / sr * 1.8)[:, None]; ir = sosfilt(butter(2, [70, 3600], 'bandpass', fs=sr, output='sos'), ir, axis=0); ir /= np.sqrt((ir ** 2).sum(0))
y = (out + np.stack([fftconvolve(wet[:, c], ir[:, c])[:N] for c in (0, 1)], 1) * 1.6 * room) * level
peak = np.abs(y).max(); hit = (np.abs(y) > .7).mean() * 100; g = np.minimum(1, .7 / np.maximum(np.abs(y).max(1), 1e-9)); y *= g[:, None]
W.write(sys.argv[2], sr, (y * 32767).astype('i2')); r = [20 * np.log10(np.sqrt((y[i:i+sr*5] ** 2).mean()) + 1e-9) for i in range(0, N - sr * 5 + 1, sr * 5)]
print(f'{T:.0f} s, at most {most} towers at once, {made} notes; peak before the limiter {peak:.2f}, over it {hit:.2f}% of the time; loudness {min(r):.0f} to {max(r):.0f} dB')
