#!/usr/bin/env python3
"""Photos to test with, 1024 x 768 .ppm: a few that come with scikit-learn and scikit-image, and some nobody would take: photos.py folder [many]"""
import os, sys, numpy as np
from PIL import Image
from sklearn.datasets import load_sample_images
from skimage import data
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
def save(n, a):
    im = Image.fromarray(np.asarray(a).astype('u1')).convert('RGB'); s = max(1024 / im.width, 768 / im.height); im = im.resize((round(im.width * s), round(im.height * s)), 3)
    x, y = (im.width - 1024) // 2, (im.height - 768) // 2; im.crop((x, y, x + 1024, y + 768)).save(f'{out}/{n}.ppm')
t, f = load_sample_images().images
save('1-flower', f); save('2-temple', t); save('3-coffee', data.coffee())
r = np.random.default_rng(1)
save('4-black', np.zeros((768, 1024, 3))); save('5-white', np.full((768, 1024, 3), 255)); save('6-noise', r.integers(0, 256, (768, 1024, 3))); save('7-dark', r.integers(0, 9, (768, 1024, 3)))
y, x = np.mgrid[0:768, 0:1024]
save('8-stripes', (x // 64 % 2) * 255); save('9-spot', 255 * (np.hypot(x - 700, y - 250) < 40)); save('10-fade', x / 4); save('11-grey', np.full((768, 1024, 3), 128)); save('12-half', (y > 384) * 230)
if len(sys.argv) > 2:           # many: everything else that's there without downloading
    for i, n in enumerate('astronaut brick camera cat checkerboard clock coins colorwheel grass gravel horse hubble_deep_field immunohistochemistry logo page retina rocket text'.split()):
        try: a = np.asarray(getattr(data, n)()); a = a[..., :3] if a.ndim == 3 else a; save(f'{20 + i}-{n}', a * (255 if a.dtype == bool else 1))
        except Exception as e: print('without', n)
