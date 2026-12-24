#!/usr/bin/env python3
"""Drives harness.lua: play.py <folder for the results> < lines of Lua.   Pictures of the screen go there, and eng.log for hear.py.
With NET=1 it also passes real network messages on, so the pretend app and the script can talk to each other: LOSE=.2 loses a fifth of them."""
import os, random, select, socket, struct, subprocess, sys, time
from PIL import Image, ImageDraw, ImageFont
out = sys.argv[1]; os.makedirs(out, exist_ok=True); here = os.path.dirname(os.path.abspath(__file__)); N = os.environ['NORNS']
L = subprocess.Popen(['texlua', here + '/harness.lua'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1, env=dict(os.environ, SCRIPTS=os.path.abspath(here + '/../../norns') + '/', DATA=os.path.abspath(out) + '/data/'))
eng = open(out + '/eng.log', 'w'); F = ImageFont.truetype(N + '/resources/norns.ttf', 8); bad = 0; S = None
def st(x): b = x.encode() + b'\0'; return b + b'\0' * (-len(b) % 4)
def enc(path, a): return st(path) + st(',' + ''.join(x[0] for x in a)) + b''.join(struct.pack('>f', float(x[1:])) if x[0] == 'f' else st(x[1:]) for x in a)
def dec(b):
    def rs(p): e = b.index(b'\0', p); return b[p:e].decode('latin1'), (e + 4) & ~3
    path, p = rs(0); t, p = rs(p); a = []
    for c in t[1:]:
        if c == 'i': a.append(str(struct.unpack('>i', b[p:p+4])[0])); p += 4
        else: x, p = rs(p); a.append('"' + ''.join('\\%03d' % ord(c) if not c.isalnum() else c for c in x) + '"')
    return path, a
def take(l):
    global bad, im, D, P, lv, rects, name
    if l.startswith('ENG'): eng.write(l[4:] + '\n')
    elif l.startswith('OSC') and S: q = l.split(' '); S.sendto(enc(q[3], [x for x in q[4:] if x]), (q[1], int(q[2])))
    elif l.startswith('SCR'):
        k, *a = l[4:].split('\t')
        if k == 'begin': im = Image.new('L', (128, 64)); D = ImageDraw.Draw(im); lv = 0; rects = []; P = (0, 0); name = a[0]
        elif k == 'end': im.resize((1024, 512), Image.NEAREST).save(f'{out}/{name}.png')
        elif k == 'level': lv = int(a[0]) * 17
        elif k == 'move': P = (float(a[0]), float(a[1]))
        elif k == 'rect': rects.append([float(x) for x in a])
        elif k == 'fill': [D.rectangle([x, y, x + w - 1, y + h - 1], fill=lv) for x, y, w, h in rects]; rects = []
        elif k == 'text_center': D.text((P[0] - D.textlength(a[0], font=F) / 2, P[1]), a[0], font=F, fill=lv, anchor='ls')
    elif l not in ('.', 'READY'): print(l); bad += l.startswith('ERR') or 'attempt' in l
def wait(end):
    while True:
        l = L.stdout.readline().rstrip('\n')
        if l == end: return
        if not l and L.poll() is not None: print('lua died'); sys.exit(1)
        take(l)
def do(c): L.stdin.write(c + '\n'); L.stdin.flush(); wait('.')
wait('READY')
if os.environ.get('NET'):
    S = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); S.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); S.bind(('0.0.0.0', 10111)); t0 = time.time(); lose = float(os.environ.get('LOSE', 0)); random.seed(1)
    while time.time() - t0 < float(os.environ['NET']):
        if select.select([S], [], [], .02)[0]:
            b, f = S.recvfrom(4000)
            if random.random() >= lose: p, a = dec(b); do('osc.event("%s",{%s},{"%s","%d"})' % (p, ','.join(a), *f))
        do('tick(%f)' % (time.time() - t0))
for l in sys.stdin:
    if l.strip(): do(l.strip())
eng.close(); sys.exit(bad > 0)
