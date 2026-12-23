#!/usr/bin/env python3
"""The whole app with picture files for a camera and a list of buttons: all three ways, keeping, the table, the phone's page, stopping halfway.
   test/app.py <folder with .ppm photos, 1024 x 768> <folder to work in>      Needs ./pretend (make pretend)."""
import glob, os, re, shutil, struct, subprocess, sys, threading, time, urllib.request
src, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
app = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'pretend'))
shutil.rmtree(out, ignore_errors=True); os.makedirs(out + '/shots')
UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, R1, START, MENU = 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 14
P = sorted(glob.glob(src + '/*.ppm')); S = float(os.environ.get('SLOW', 1))
bad = 0
def check(what, ok):
    global bad
    print('  ok  ' if ok else '  FAIL', what); bad += not ok
class Run:
    def __init__(self, name): self.t, self.show, self.act, self.name = 0, [], [], name
    def see(self, f): self.show.append((self.t, f))
    def wait(self, s): self.t += s
    def press(self, b, after=.6): self.act.append((self.t, f'press {b}')); self.t += after
    def stick(self, x, y=0): self.act.append((self.t, f'stick {x} {y}'))
    def shot(self, name): self.act.append((self.t, f'shot shots/{self.name}-{name}')); self.t += .15
    def go(self, expect=0):
        self.act.append((self.t, 'quit')); self.act.sort(key=lambda a: a[0])
        open(out + '/show.txt', 'w').writelines(f'{t:.2f} {f}\n' for t, f in self.show)
        open(out + '/script.txt', 'w').writelines(f'{t:.2f} {a}\n' for t, a in self.act)
        r = subprocess.run([app], cwd=out, env=dict(os.environ, SHOW='show.txt', SCRIPT='script.txt', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'), stdout=subprocess.DEVNULL, timeout=self.t + 120)
        log = open(out + '/fossil-log.txt').read(); shutil.copy(out + '/fossil-log.txt', f'{out}/log-{self.name}.txt')
        check(f'{self.name}: closed cleanly ({r.returncode})', r.returncode == 0); return log
def stl(path):
    d = open(path, 'rb').read(); n = struct.unpack('<I', d[80:84])[0]; return n if len(d) == 84 + 50 * n else 0

# nothing plugged in, an empty table
r = Run('empty'); r.wait(1); r.shot('camera'); r.press(A); r.shot('no-camera'); r.press(Y); r.shot('table'); r.press(B); r.go()
check('no object was made', not glob.glob(out + '/things/*'))

got = []
def visitor(at, name, start):
    ask = urllib.request.build_opener(urllib.request.ProxyHandler({})).open
    time.sleep(max(0, start + at - time.time()))
    for _ in range(12):
        try:
            u = 'http://127.0.0.1:8080/' + open(out + '/send-code.txt').read().strip() + '/'
            got.append((name, name.encode() in ask(u, timeout=5).read(), ask(u + name + '.stl', timeout=30).read(), ask(u + name + '.bmp', timeout=5).read())); return
        except OSError: time.sleep(.5)
# each way once, kept, and fetched by a phone
r = Run('three'); r.see(P[0]); r.wait(1.5); start = time.time(); at = []
for i, w in enumerate(('lift', 'slice', 'pieces')):
    r.see(P[i % len(P)]); r.wait(1); r.shot(w + '-1-camera'); r.press(A, 0)
    for k, d in enumerate((.35, .6, 1.2, 1.6, 1.2, .8, .6, .6)): r.wait(d * S); r.shot(f'{w}-2-form{k}')
    r.wait(1.5 * S)
    for k in range(4): r.wait(1.3 * S); r.shot(f'{w}-3-make{k}')
    r.wait(9 * S); r.shot(w + '-4-object'); r.stick(.8); r.wait(.8); r.stick(0); r.wait(1); r.shot(w + '-5-turned')
    r.press(A); r.wait(1.6); at.append(r.t); r.wait(3); r.shot(w + '-6-take'); r.press(A); r.wait(.6); r.press(RIGHT)
r.press(Y); r.shot('table'); r.press(RIGHT); r.shot('table-2'); r.press(A); r.wait(3 * S); r.shot('opened'); r.press(A); r.wait(1.5); r.shot('opened-take'); r.press(A); r.wait(.5)
r.press(Y); r.press(X); r.shot('delete'); r.press(X); r.shot('deleted'); r.press(B)
for i, t in enumerate(at): threading.Thread(target=visitor, args=(t, f'object-{i + 1:03d}', time.time()), daemon=True).start()
log = r.go()
check('three objects were made', len(re.findall(r'^object \d+: ', log, re.M)) == 3)
check('their files are whole', stl(out + '/STL/object-001.stl') > 1000 and stl(out + '/STL/object-003.stl') > 1000)
check('no surface was open', 'open edges' not in log)
check('all three got to the phone, with a picture', len(got) == 3 and all(g[1] and len(g[2]) > 50000 and g[3][:2] == b'BM' for g in got))
check('one could be opened again', re.search(r'^object \d+ opened', log, re.M) is not None)
check('one was deleted', len(glob.glob(out + '/things/*')) == 2 and len(glob.glob(out + '/STL/object-*')) == 2)
check('it remembers the way', open(out + '/settings.txt').read().strip() == 'way = 0')

# impatient hands: stopping everywhere, another one, throwing away
r = Run('hands'); r.see(P[-1]); r.wait(1.2)
for d in (.05, .7, 2.0, 4.5, 7.5, 9.5): r.press(A, d); r.press(B, 1.2 * S); r.press(RIGHT, .3)
r.press(A, 0); r.wait(18 * S); r.shot('one'); r.press(B, 0); r.wait(18 * S); r.shot('another'); r.press(X); r.wait(1); r.shot('back')
r.press(A, 3.5); r.press(MENU, .4); r.press(MENU, 5)
log = r.go()
check('stopping left nothing behind', not os.path.exists(out + '/STL/new.part') and len(glob.glob(out + '/STL/*')) == 2)
check('it came back to the camera every time', log.count('-> camera') >= 7 and 'closed' in log)
sys.exit(bad > 0)
