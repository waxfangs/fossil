#!/usr/bin/env python3
"""The whole app with picture files for a camera and a list of buttons: all five ways, keeping, the table, the laptop's page, stopping halfway.
   test/app.py <folder with .ppm photos, 1024 x 768> <folder to work in>      Needs ./pretend (make pretend)."""
import glob, io, os, re, shutil, struct, subprocess, sys, threading, time, urllib.request, zipfile
src, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
app = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'pretend'))
shutil.rmtree(out, ignore_errors=True); os.makedirs(out + '/shots')
UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, R1, START, MENU = 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 14
P = sorted(glob.glob(src + '/*.ppm')); S = float(os.environ.get('SLOW', 1))
bad = 0; ONLY = os.environ.get('ONLY')          # ONLY=wild: nothing but the wild hands
def check(what, ok):
    global bad
    print('  ok  ' if ok else '  FAIL', what); bad += not ok
class Run:
    def __init__(self, name): self.t, self.show, self.act, self.name = 0, [], [], name
    def see(self, f): self.show.append((self.t, f))
    def wait(self, s): self.t += s
    def press(self, b, after=.6): self.act.append((self.t, f'press {b}')); self.t += after
    def stick(self, x, y=0): self.act.append((self.t, f'stick {x} {y}'))
    def stick2(self, x, y=0): self.act.append((self.t, f'stick2 {x} {y}'))
    def shot(self, name): self.act.append((self.t, f'shot shots/{self.name}-{name}')); self.t += .15
    def go(self, expect=0):
        self.act.append((self.t, 'quit')); self.act.sort(key=lambda a: a[0])
        open(out + '/show.txt', 'w').writelines(f'{t:.2f} {f}\n' for t, f in self.show)
        open(out + '/script.txt', 'w').writelines(f'{t:.2f} {a}\n' for t, a in self.act)
        r = subprocess.run([app], cwd=out, env=dict(os.environ, SHOW='show.txt', SCRIPT='script.txt', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'), stdout=subprocess.DEVNULL, stderr=open(out + f"/err-{self.name}.txt", "w"), timeout=self.t + 120)
        log = open(out + '/fossil-log.txt').read(); shutil.copy(out + '/fossil-log.txt', f'{out}/log-{self.name}.txt')
        check(f'{self.name}: closed cleanly ({r.returncode})', r.returncode == 0); return log
def stl(path):
    d = open(path, 'rb').read(); n = struct.unpack('<I', d[80:84])[0]; return n if len(d) == 84 + 50 * n else 0

def body(i):          # its file to print, whether there's a code in it or not
    f = [p for p in (f'{out}/STL/FOSSIL-{i:03d}/FOSSIL-{i:03d}{e}' for e in ('-body.stl', '.stl')) if os.path.exists(p)]; return f[0] if len(f) == 1 else out + '/none'
def whole(i, any_switch=False):         # everything of it, in one folder, under one number (any_switch: made with Code off is whole too)
    d = f'{out}/STL/FOSSIL-{i:03d}/FOSSIL-{i:03d}'; coded = body(i).endswith('-body.stl'); f = sorted(os.path.basename(p) for p in glob.glob(os.path.dirname(d) + '/*'))
    want = sorted(f'FOSSIL-{i:03d}' + e for e in (['-body.stl', '-code.stl'] if coded else ['.stl']) + ['-photo.bmp', '-song.txt'])
    if any_switch and not coded and f == [f'FOSSIL-{i:03d}-photo.bmp', f'FOSSIL-{i:03d}.stl']: return stl(body(i)) > 1000
    if f != want: return False
    song = open(d + '-song.txt').read()
    return stl(body(i)) > 1000 and (not coded or stl(d + '-code.stl') > 1000) and open(d + '-photo.bmp', 'rb').read(2) == b'BM' and song.startswith(f'fossil-song 1\nnumber {i}\n') and song.endswith('\nend\n')

def everything():
    # nothing plugged in, an empty table
    r = Run('empty'); r.wait(1); r.shot('camera'); r.press(A); r.shot('no-camera'); r.press(Y); r.shot('table'); r.press(B); r.go()
    check('no object was made', not glob.glob(out + '/things/*'))

    got = []
    def laptop(at, start):
        ask = urllib.request.build_opener(urllib.request.ProxyHandler({})).open
        time.sleep(max(0, start + at - time.time()))
        for _ in range(12):
            try:
                u = 'http://127.0.0.1:8080/' + open(out + '/send-code.txt').read().strip() + '/'
                page = ask(u, timeout=5).read(); pics = [ask(u + n, timeout=5).read(2) for n in ('object-001.bmp', 'photo-001.bmp')]
                got.append((page, pics, zipfile.ZipFile(io.BytesIO(ask(u + 'new.zip', timeout=60).read())))); return
            except OSError: time.sleep(.5)
    # each way once, kept, straight back to the camera, then all fetched by a laptop
    r = Run('three'); r.see(P[0]); r.wait(1.5); r.press(X); r.shot('code-on'); start = time.time()
    for i, w in enumerate(('lift', 'slice', 'pieces', 'fold', 'melt')):
        r.see(P[i % len(P)]); r.wait(1); r.shot(w + '-1-camera'); r.press(A, 0)
        for k, d in enumerate((.35, .6, 1.2, 1.6, 1.2, .8, .6, .6)): r.wait(d * S); r.shot(f'{w}-2-form{k}')
        r.wait(1.5 * S)
        for k in range(4): r.wait(1.3 * S); r.shot(f'{w}-3-make{k}')
        r.wait(9 * S); r.shot(w + '-4-object'); r.stick(.8); r.wait(.8); r.stick(0); r.wait(1); r.shot(w + '-5-turned')
        r.press(A); r.wait(1.6); r.shot(w + '-6-camera-again'); r.press(RIGHT)
    r.press(Y); r.shot('table'); r.press(RIGHT); r.shot('table-2'); r.press(A); r.wait(3 * S); r.shot('opened')
    r.stick(.7, -.8); r.stick2(0, -.6); r.wait(1); r.stick(0); r.stick2(0); r.wait(.6); r.shot('round')          # round it, closer; fly into it; send it from there
    r.press(A, 1.2); r.stick(0, -1); r.wait(1.6); r.stick2(.5); r.wait(.5); r.stick(0); r.stick2(0); r.wait(.5); r.shot('flying'); r.press(B, 1.4); r.shot('landed')
    r.press(Y, 1.6); r.shot('send-this'); r.press(B, 1.2); r.shot('back-at-it'); r.press(B); r.wait(.5)
    r.press(Y); at = r.t; r.wait(1); r.shot('send'); r.wait(8); r.shot('sent'); r.press(B, 1)
    r.press(X); r.shot('delete'); r.press(X); r.shot('deleted'); r.press(B)
    threading.Thread(target=laptop, args=(at, time.time()), daemon=True).start()
    log = r.go()
    check('five objects were made', len(re.findall(r'^object \d+: ', log, re.M)) == 5)
    check('their files are whole', all(whole(i) for i in (1, 2, 3, 5))); check('a wide base has a code, and the screen knows when there is none', os.path.exists(out + '/STL/FOSSIL-001/FOSSIL-001-code.stl') and len(re.findall('(is in|fit in) the base', log)) == 5)
    check('no surface was open', 'open edges' not in log)
    check('keeping goes straight back to the camera', len(re.findall(r'^object \d+: .*\n-> camera', log, re.M)) == 5)
    check('all five got to the laptop in one zip', len(got) == 1 and got[0][2].testzip() is None and sorted({n.split('/')[0] for n in got[0][2].namelist()}) == [f'FOSSIL-{i:03d}' for i in (1, 2, 3, 4, 5)] and sum(n.endswith('-song.txt') for n in got[0][2].namelist()) == 5)
    check('the page shows them, with their photos', len(got) == 1 and got[0][0].count(b'<article>') == 5 and got[0][1] == [b'BM', b'BM'])
    check('they count as collected', open(out + '/collected.txt').read().split() == ['1', '2', '3', '4', '5'])
    check('one could be opened again', re.search(r'^object \d+ opened', log, re.M) is not None)
    check('one could be sent from where it stands', re.search(r'^-> object\n(?!-> table)(.*\n)*?-> send\n-> object\n-> table', log, re.M) is not None)
    check('one was deleted', len(glob.glob(out + '/things/*')) == 4 and len(glob.glob(out + '/STL/FOSSIL-*')) == 4)
    check('it remembers the way', open(out + '/settings.txt').read().split() == ['way', '=', '0', 'voice', '=', '1'])

    # impatient hands: stopping everywhere, another one, throwing away
    r = Run('hands'); r.see(P[-1]); r.wait(1.2)
    for d in (.05, .7, 2.0, 4.5, 7.5, 9.5): r.press(A, d); r.press(B, 1.2 * S); r.press(RIGHT, .3)
    r.press(A, 0); r.wait(18 * S); r.shot('one'); r.press(B, 0); r.wait(18 * S); r.shot('another'); r.press(X); r.wait(1); r.shot('back')
    r.press(A, 3.5); r.press(MENU, .4); r.press(MENU, 5)
    log = r.go()
    check('stopping left nothing behind', not os.path.exists(out + '/STL/new.part') and len(glob.glob(out + '/STL/*')) == 4)
    check('it came back to the camera every time', log.count('-> camera') >= 7 and 'closed' in log)
    # eager hands: A again and again. Every object is kept once
    n0 = len(glob.glob(out + '/things/*'))
    r = Run('eager'); r.see(P[0]); r.wait(1.2); r.press(A, 0)
    for _ in range(int(17 * S / .25)): r.press(A, .25)
    r.go(); log = open(out + '/log-eager.txt').read(); m = re.search(r'-> object\n(.*?)(-> camera|closed)', log, re.S)
    check('eager hands keep it once', len(glob.glob(out + '/things/*')) - n0 == len(re.findall(r'^\S*\s*object \d+: ', log, re.M)) >= 1)

    # a deleted number is never given again, whether the laptop had it or not
    top = max(int(os.path.basename(d)) for d in glob.glob(out + '/things/*')); os.path.exists(out + '/collected.txt') and os.remove(out + '/collected.txt')
    r = Run('numbers'); r.see(P[1]); r.wait(1.2); r.press(Y); r.press(X); r.press(X); r.wait(.5); r.press(B); r.wait(.5); r.go()
    r = Run('again'); r.see(P[1]); r.wait(1.2); r.press(A, 0); r.wait(18 * S); r.press(A); r.wait(1.6); r.go()
    check(f'number {top} was deleted, the next one is {top + 1}', not os.path.exists(f'{out}/things/{top:03d}') and not os.path.exists(f'{out}/STL/FOSSIL-{top:03d}') and whole(top + 1))

    # a table of 75: turning pages, holding on, looking at one and coming back to it
    one = sorted(glob.glob(out + '/things/*'))[0]
    for i in range(101, 173): shutil.copytree(one, f'{out}/things/{i}')
    r = Run('many'); r.see(P[0]); r.wait(1); r.press(Y, .8); r.shot('page-1'); r.press(R1); r.shot('page-2'); r.stick(1); r.wait(2); r.stick(0); r.wait(.3); r.shot('held')
    r.press(X); r.press(B); r.shot('left-alone'); r.press(A, 3 * S); r.press(B, 1); r.shot('back-on-the-table'); r.press(Y, 2.5); r.shot('send-many'); r.press(B, 1); r.press(B, 1)
    log = r.go(); check('done goes back to the table', re.search(r'-> send.*?-> table.*?-> camera', log, re.S) is not None)
    check('changing your mind deletes nothing', len(glob.glob(out + '/things/*')) >= 72 and 'deleted' not in log)

    # the switch off (X at the camera): just the sculpture, its photo and its number
    r = Run('off'); r.see(P[0]); r.wait(1.2); r.press(X); r.shot('camera'); r.press(A, 0); r.wait(18 * S); r.shot('object'); r.press(A); r.wait(1.6); log = r.go()
    d = max(glob.glob(out + '/STL/FOSSIL-*'), key=lambda p: int(p.rsplit('-', 1)[1])); n = os.path.basename(d)
    check('with the switch off: no code and no song', sorted(os.listdir(d)) == [n + '-photo.bmp', n + '.stl'] and 'has no code, as chosen' in log)
    check('and it stays off', 'voice' not in open(out + '/settings.txt').read())

if ONLY != 'wild': everything()

# wild hands: any button at any moment (WILD=seconds)
import random
W = float(os.environ.get('WILD', 40)); seed = int(os.environ.get('SEED', 1)); random.seed(seed); before = {}

r = Run('wild'); t = 0
for i in range(int(W / 7) + 1): r.see(random.choice(P)); r.wait(7)
end, r.t = r.t, 1.2; acts = 0
while r.t < min(end, W) and acts < 3500:
    q = random.random(); acts += 1
    if q < .015: r.wait(random.uniform(6, 16) * S)          # sometimes someone just watches
    elif q < .14: r.stick(random.uniform(-1, 1), random.uniform(-1, 1)); r.stick2(random.uniform(-1, 1), random.uniform(-1, 1)); r.wait(random.uniform(.1, 1.5)); r.stick(0); r.stick2(0)
    else: r.press(random.choice((A, A, A, A, B, B, X, Y, LEFT, RIGHT, UP, DOWN, L1, R1, START)), random.choice((.03, .1, .3, 1, 2.5)))
r.stick(0); r.go(); log = open(out + '/log-wild.txt').read()
ids = {os.path.basename(d) for d in glob.glob(out + '/things/*') if len(os.path.basename(d)) == 3 and int(os.path.basename(d)) < 100 or int(os.path.basename(d)) > 172}
check(f'wild hands: {acts} doings, {log.count("a shape")} shapes, nothing half made', all(whole(int(i), True) and all(os.path.exists(f'{out}/things/{i}/{n}') for n in ('thing', 'photo.raw', 'thumb.raw', 'big.raw')) for i in ids) and not os.path.exists(out + '/STL/new.part') and "couldn't" not in log)
sys.exit(int(bad > 0))
