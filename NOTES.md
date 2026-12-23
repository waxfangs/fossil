# Notes for whoever works on FOSSIL next

A TrimUI Brick Pro app: a photo becomes a printable abstract object. What it does for people: README.txt.

## What the owner wants
- Abstract, dreamy, weird, and very easy to use. No moons, owls, demons, ghosts, dice, dark or fog, and no personality added: plain words on screen.
- For an art show: visitors make their own object, and the finished ones stand on a table.
- Few supports, easy to reach, none trapped. No blobs, vases, scraggly towers or things full of little holes.
- The three ways (LIFT, SLICE, PIECES) are loved as they look. Left and right choose; no menu.

## The parts
| File | What it does |
|---|---|
| photo.c | reads the picture: six colours, patches (they become cut-outs), light and dark |
| body.c | thinks up a shape: 13 bodies, 12 rules, two or three rules each |
| solid.c | dots (0.5 mm), carving, legs, the judge, colours, the mesh. `carve` turns ceilings into vaults, `judge` counts supports, `v->good` is the pass mark |
| look.c | live drawing: light and shade are baked once for 24 places of the sun, then it's only triangles |
| show.c | the three ways, moment by moment |
| store.c | kept objects: STL/ to print, things/ to show them again |
| main.c | screens, buttons, the worker thread |
| cam, video, input, gfx, sound, send, qr, log, mesh | from SCANNER (and Raster, DROP before it) |

## Good to know
- Layers are 208-bit rows, so growing and comparing them costs almost nothing. The big static buffers in solid.c belong to the one worker thread; the ones in look.c and show.c to the screen's.
- `READY`/`IS` in main.c: flags between the threads need a barrier on ARM.
- While the worker has no object yet, the screen must not touch `body`.
- A still object is drawn 8 times, a fraction of a dot apart, and averaged: smooth edges for free. After that nothing is drawn at all.

## Testing without the hardware
- `make many && ./many - 40 photos/*.ppm`: are they all printable? 560 of 560 were (14 photos, also black, white and noise), 358 without supports.
- `make NOSDL=1 pretend && python3 test/app.py <photos> <folder>`: the whole app with picture files and a list of buttons, screens as pictures. SLOW=1.6 for slow computers.
- `make reel`: the three ways at every moment.

## Where it stands
0.1.0: everything works with the pretend camera. Never yet run on a real Brick Pro, never sliced or printed. First things to look at in fossil-log.txt there:
"a shape", "its light and shade", "the file" (how long each takes; guess: 10, 4 and 3 s) and "screen: ... ms of work each" (guess: 30 to 50 ms).
