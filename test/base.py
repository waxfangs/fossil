#!/usr/bin/env python3
"""Looks at the print files as a stranger would (shares nothing with the app): test/base.py <folder from ./base>  [libcode.so]
   closed: every edge joins two triangles, the right way round.   code: looked at from below, square by square, against another QR maker.
   song: the body cut into slices again, from the triangles.      libcode.so (cc -shared -fPIC code.c): also all numbers from 1 to 1999."""
import sys, glob, struct, os, ctypes, numpy as np, cv2
N, MOD = 21, 1.7
def masks(r, c): return [(r+c)%2==0, r%2==0, c%3==0, (r+c)%3==0, (r//2+c//3)%2==0, r*c%2+r*c%3==0, (r*c%2+r*c%3)%2==0, ((r+c)%2+r*c%3)%2==0]
R, C = np.mgrid[0:N, 0:N]; MASK = masks(R, C)
FIX = np.zeros((N, N), bool); FIX[6] = FIX[:, 6] = True; FIX[:9, :9] = FIX[:9, -8:] = FIX[-8:, :9] = True
def other(text):
    """the other QR maker: OpenCV's. Its choice of pattern may be another one, so: what's left without the pattern, and which level"""
    p = cv2.QRCodeEncoder_Params(); p.version = 1; p.mode = cv2.QRCodeEncoder_MODE_ALPHANUMERIC
    p.correction_level = cv2.QRCodeEncoder_CORRECT_LEVEL_H if len(text) <= 10 else cv2.QRCodeEncoder_CORRECT_LEVEL_Q
    m = cv2.QRCodeEncoder_create(p).encode(text) < 128; r = np.where(m.any(1))[0]; c = np.where(m.any(0))[0]; m = m[r[0]:r[-1]+1, c[0]:c[-1]+1]; k = len(m) // N
    return m[k//2::k, k//2::k]
def form(m):
    v = 0
    for i in range(15): v |= int(m[(i if i < 6 else i + 1 if i < 8 else 8), 8] if i < 8 else m[8, 7 if i == 8 else 14 - i]) << i
    return (v ^ 0x5412) >> 10
def plain(m): f = form(m); return f >> 3, np.where(FIX, False, m ^ MASK[f & 7])
def same(m, text):
    o = other(text); a, b = plain(m), plain(o); return a[0] == b[0] and (a[1] == b[1]).all() and (m[FIX] == o[FIX]).sum() >= FIX.sum() - 30 and finder(m)
Q = np.maximum(abs(R[:7, :7] - 3), abs(C[:7, :7] - 3)) != 2
def finder(m): return (m[:7, :7] == Q).all() and (m[:7, -7:] == Q).all() and (m[-7:, :7] == Q).all() and not (m[-7:, -7:] == Q).all()       # the corner without a square is at the bottom right
def load(p):
    b = open(p, 'rb').read(); n = struct.unpack('<I', b[80:84])[0]; assert len(b) == 84 + 50 * n
    return np.frombuffer(b, dtype=[('n', '<3f4'), ('v', '<9f4'), ('a', '<u2')], offset=84)['v'].reshape(-1, 3, 3)
def closed(T):
    v, i = np.unique(T.reshape(-1, 3), axis=0, return_inverse=True); t = i.reshape(-1, 3).astype('i8')
    e = np.r_[t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]; k, r = e[:, 0] * len(v) + e[:, 1], e[:, 1] * len(v) + e[:, 0]
    return len(np.unique(k)) == len(k) and np.array_equal(np.sort(k), np.sort(r)) and (t[:, 0] != t[:, 1]).all() and (t[:, 1] != t[:, 2]).all() and (t[:, 0] != t[:, 2]).all()
def from_below(T, z, mid):
    """which squares have a flat face at this height that looks down. The eye is under the plate: the picture's right is -x, its top is +y"""
    f = T[np.abs(T[:, :, 2] - z).max(1) < 1e-4]; n = np.cross(f[:, 1] - f[:, 0], f[:, 2] - f[:, 0])[:, 2]; f = f[n < 0]; m = np.zeros((N, N), bool)
    for r in range(N):
        for c in range(N):
            x, y = mid[0] - (c - 10) * MOD, mid[1] - (r - 10) * MOD; a, b, d = f[:, 0], f[:, 1], f[:, 2]
            s = [(q[:, 0] - p[:, 0]) * (y - p[:, 1]) - (q[:, 1] - p[:, 1]) * (x - p[:, 0]) for p, q in ((a, b), (b, d), (d, a))]
            m[r, c] = ((s[0] <= 0) & (s[1] <= 0) & (s[2] <= 0)).any()
    return m
def cut(T, z):
    a = T[(T[:, :, 2].min(1) < z) & (T[:, :, 2].max(1) > z)]; img = np.zeros((1100, 1100), 'u1'); S = []
    for t in a:
        p = [t[i][:2] + (z - t[i][2]) / (t[(i+1) % 3][2] - t[i][2]) * (t[(i+1) % 3][:2] - t[i][:2]) for i in range(3) if (t[i][2] < z) != (t[(i+1) % 3][2] < z)]
        if len(p) == 2: S.append(np.round((np.array(p) + 55) * 10).astype(int).reshape(-1, 1, 2))
    cv2.polylines(img, S, False, 255, 1); cs, _ = cv2.findContours(img, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE); o = []
    for c in cs:
        A = cv2.contourArea(c)
        if A < 600: continue
        M = cv2.moments(c); o.append((M['m10'] / M['m00'] / 10 - 55, M['m01'] / M['m00'] / 10 - 55, np.sqrt(A / 100 / np.pi)))
    return sorted(o, key=lambda q: -q[2])
bad = codes = unread = 0; F = sorted(glob.glob(sys.argv[1] + '/*-body.stl')); off = []; count = [0, 0]; detector = cv2.QRCodeDetector()
for p in F:
    q = p[:-9]; B = load(p); ok = closed(B); say = []
    if os.path.exists(q + '-code.stl'):
        text = open(q + '-text.txt').read().strip(); I = load(q + '-code.stl'); ok &= closed(I); mid = (I.reshape(-1, 3).min(0) + I.reshape(-1, 3).max(0))[:2] / 2; codes += 1
        a, b, light = from_below(B, .6, mid), from_below(I, 0, mid), from_below(B, 0, mid); say.append(f'{text} at {mid.round(1)}')
        good = (a == b).all() and (a != light).all() and same(a, text) and not same(a[:, ::-1], text) and not same(a[::-1], text)
        im = cv2.copyMakeBorder(cv2.resize((~a * 255).astype('u1'), None, fx=8, fy=8, interpolation=0), 40, 40, 40, 40, cv2.BORDER_CONSTANT, value=255); got = detector.detectAndDecode(im)[0]; unread += got == ''; good &= got in (text, '')        # (OpenCV's reader misses a few perfect ones: 1 in 100 or so)
        ok &= good
        if not good: say.append('THE CODE IS WRONG')
    L = open(q + '-song.txt').read().split('\n'); ok &= L[0] == 'fossil-song 1' and L[-2] == 'end'
    rows = [l.split(' t ') for l in L[5:-2]]; ok &= len(rows) == int(L[4].split()[1])
    for r in rows[4::9]:
        z = float(r[0].split()[0]) / 10; mine = [[int(x) / 10 for x in t.split(' o ')[0].split()[1:4]] for t in r[1:]]; other_ = cut(B, z + .003)
        for x, y, rad in mine:
            d = min((np.hypot(x - u, y - v) + abs(rad - w) for u, v, w in other_), default=99); off.append(d); count[1] += 1; count[0] += d > 1.5
            if d > 1.5 and os.environ.get('LOUD'): print('   ', os.path.basename(q), z, (x, y, rad), 'd %.1f' % d, [tuple(np.round(w, 1)) for w in other_])
    bad += not ok
    if not ok or os.environ.get('LOUD'): print('ok  ' if ok else 'BAD ', os.path.basename(q), *say)
off = np.array(off); print(f'{len(F)} objects, {codes} with a code ({unread} of them OpenCV misses, though every square is right), {bad} bad. Towers: {count[1]} looked at, off by {np.median(off):.2f} mm on average, {count[0]} by more than 1.5'); bad += count[0] > count[1] * .06          # (where two parts just touch, a hair higher or lower makes them one or two)
if len(sys.argv) > 2:
    lib = ctypes.CDLL(os.path.abspath(sys.argv[2])); wrong = 0; b = (ctypes.c_uint8 * (N * N))()
    for i in range(1, 2000):
        t = f'FOSSIL-{i:03d}'; lib.code_make(t.encode(), b); m = np.array(b).reshape(N, N) > 0; wrong += not same(m, t)
    print('numbers 1 to 1999:', wrong, 'wrong'); bad += wrong
sys.exit(int(bad > 0))          # (a numpy true or false here would count as a failure)
