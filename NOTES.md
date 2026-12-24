# Notes for whoever works on FOSSIL next

A TrimUI Brick Pro app: a photo becomes a printable abstract object. What it does for people: README.txt.

## What the owner wants
- Abstract, dreamy, weird, and very easy to use. No moons, owls, demons, ghosts, dice, dark or fog, and no personality added: plain words on screen.
- For now the owner is the only one using it, building a collection of sculptures: keeping must be quick, and the laptop collects them in one go. Later an art show: visitors make their own object, and the finished ones stand on a table.
- Everything already kept must keep working in every new version.
- Few supports, easy to reach, none trapped. No blobs, vases, scraggly towers or things full of little holes.
- The forming of LIFT, SLICE and PIECES is loved as it looks. Left and right choose; no menu. FOLD is loved too. No CARVE (shapes full of holes).
- Next, in this order, the owner tries each on the Brick: the opening (The Skin) as a speed test, then the rest of the look (The Ground). 25 to 30 pictures a second, cool when nobody touches it.

## The parts
| File | What it does |
|---|---|
| photo.c | reads the picture: six colours, patches (they become cut-outs), light and dark |
| body.c | thinks up a shape. Every way has its own: `rise` (6 kinds), `sheets` (6 forms, 4 ways of cutting, always a spine put back after the cuts), `smash` (two big forms in the same steep cracks, the chunks moved and turned), `fold` (tower, castle, crown), `melt` (statue, pair, gathering, parting, veil). Then at most one rule |
| solid.c | dots (0.5 mm), carving, legs, the judge, colours, the mesh. `carve` turns ceilings into vaults, `judge` counts supports, `v->good` is the pass mark. `trim` takes splinters off; `hangs`, `snaps`, `wobbles` and `holes` look at the finished dots. `carve` runs three times: big gestures stay, little ledges become slopes. `blunt` cuts hanging tips flat, `footing` widens what stands on a point |
| look.c | live drawing: light and shade are baked once for 24 places of the sun, then it's only triangles |
| show.c | the five ways, moment by moment. FOLD and MELT borrow SLICE's buffers, so they need no memory of their own |
| store.c | kept objects: STL/ to print, things/ to show them again, collected.txt: which ones a computer already has |
| send.c | the laptop's page: catalogue, one file, new.zip, all.zip. Only while the Send screen is open |
| main.c | screens, buttons, the worker thread |
| cam, video, input, gfx, sound, qr, log, mesh | from SCANNER (and Raster, DROP before it) |

## Good to know
- The ways must look different from across a table: LIFT a little world, wide and low; SLICE thin sheets with air, one colour; PIECES big sharp chunks caught mid-fall; FOLD mirrored; MELT cloth that pools on the ground, no foot. The owner chose this from a mockup (24 Dec 2026).
- Prints may become gifts or be sold: supports are fine if they are few, big and easy to reach, never in a gap or under a tiny tip.
- The way numbers (shape.h) are written into every kept object: only add at the end.
- `Photo.hill` always goes from 0 to 1, also for dark or empty photos: LIFT's heights come from it.
- FOLD's number of sides comes from the seed (`fold_sides`), so the mirror on screen and the object have the same; it's kept in `Thing.rules`.
- `model_bend` bends the next drawings (FOLD unwinds, MELT flows). Set it back to NULL.
- Layers are 208-bit rows, so growing and comparing them costs almost nothing. The big static buffers in solid.c belong to the one worker thread; the ones in look.c and show.c to the screen's.
- `READY`/`IS` in main.c: flags between the threads need a barrier on ARM.
- While the worker has no object yet, the screen must not touch `body`.
- An object counts as collected only when the other side has received every byte and hung up (`landed` in send.c). A broken-off zip leaves all of it new.
- A number in collected.txt is never given to another object, or the laptop would get two different files of one name.
- `Thing` and `Head` are written to the card as they are in memory: changing them breaks everything kept. New facts go in a new file (like big.raw, which older objects get when they're looked at).
- The zip is made while it's sent, sizes known beforehand, not squeezed; past 4 GB it uses the long fields.
- A still object is drawn 8 times, a fraction of a dot apart, and averaged: smooth edges for free. After that nothing is drawn at all.

## Testing without the hardware
- On GitHub the download is built first (about 6 minutes) and the tests run beside it: a test build is there before they are done, so look whether they passed. On main the release waits for both.
- `make many && ./many - 8 photos/*.ppm`: are they all printable? 1200 of 1200 were (30 photos, also black, white, noise; `test/photos.py folder many`). WAY=3: only that way.
- `make joints`, `./many folder ...`, `./joints folder/*.grid`: weak necks, what could snap off, wide ceilings, holes, supports as a slicer sees them (and whether they are in a gap), swaying while printing. Shares nothing with the app's own judge. 24 Dec 2026, last version, 90 of every way: none weak, swaying, or with an awkward support. Without supports: LIFT 90, SLICE 89, PIECES 54, FOLD 90, MELT 87; the others need one or two. A ceiling up to 3.5 x 3.5 mm in a crack is not counted: it bridges.
- `make sheet && ./sheet out.ppm 7 1 photos/*.ppm`: a page full of objects, to see whether they vary.
- `make NOSDL=1 pretend && python3 test/app.py <photos> <folder>`: the whole app with picture files and a list of buttons, screens as pictures. SLOW=1.6 for slow computers.
- `sh test/sendtest.sh`: the page and the zips with curl; HUGE=1 also more than 4 GB.
- `make reel`: one way at every moment.

- `ONLY=wild WILD=470 SEED=2 python3 test/app.py ...`: random buttons for minutes. Build with TESTFLAGS="-fsanitize=address,undefined" for it; it found a read past the shadow map that nothing else did.
- `-ffast-math` may round the same sum differently in a test and right after it. So limit the whole number used as an index, not the float.

## Where it stands
0.4.1: an object can be looked at from all sides, flown around and through (`eye_` in show.c: never closer than 1.9 mm to anything solid, pushed towards what's open), and sent from there (`send_front`). `make flight`: pictures and times of a flight.
0.4.0: five ways, far apart from each other; stronger checks; FOLD and MELT form in their own way. Tried with objects kept by 0.3.0. Not yet sliced or printed.
0.3.0: keeping goes straight back to the camera; the table has Send, one code and address for everything; the page is a catalogue with "Get the new ones". Tried with objects kept by 0.2.0. Not yet on a real Brick Pro.
0.2.0: tidied up. Buttons wait a moment on a new screen (`calm`), so eager hands don't skip the code; "Keeping it" shows before the card is written; Done goes back to the table if you came from there; stopping also stops light and shade; a chime when the object is ready; old logs are kept.
0.1.0: the first whole one. Never yet run on a real Brick Pro, never sliced or printed. First things to look at in fossil-log.txt there:
"a shape", "its light and shade", "the file" (how long each takes; guess: 10, 4 and 3 s) and "screen: ... ms of work each" (guess: 30 to 50 ms).
