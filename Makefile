.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O3 -ffast-math
CFLAGS += -Wall -Wextra -std=gnu99
ifeq ($(shell uname -m),aarch64)
CFLAGS += -mcpu=cortex-a53
endif
FF     ?= third/ffmpeg-arm64
FFLIBS  = $(FF)/lib/libavformat.a $(FF)/lib/libavcodec.a $(FF)/lib/libswscale.a $(FF)/lib/libavutil.a
SDLCFG ?= sdl2-config
ENGINE  = photo.c body.c solid.c mesh.c par.c
OWN     = main.c show.c look.c store.c gfx.c input.c sound.c send.c link.c code.c song.c qr.c log.c $(ENGINE)
SRC     = $(OWN) cam.c video.c
HDR     = $(wildcard *.h)

fossil: $(SRC) $(HDR)
> $(CC) $(CFLAGS) $(shell $(SDLCFG) --cflags) -I$(FF)/include -o $@ $(SRC) $(FFLIBS) $(shell $(SDLCFG) --libs) -ldl -lpthread -lm

# the Brick Pro's own system: copy the Apps folder onto the SD card
trimui: fossil
> rm -rf dist && mkdir -p dist/Apps/FOSSIL
> cp -r fossil README.txt licenses trimui/launch.sh trimui/config.json trimui/icon.png trimui/controls.cfg dist/Apps/FOSSIL/
> chmod +x dist/Apps/FOSSIL/fossil dist/Apps/FOSSIL/launch.sh

# on a computer: pictures from files, buttons from a list (test/pretend.h, test/pretendcam.c). NOSDL=1 does without SDL
ifdef NOSDL
SDLINC = -Itest/nosdl
SDLLIB =
else
SDLINC ?= $(shell $(SDLCFG) --cflags)
SDLLIB ?= $(shell $(SDLCFG) --libs)
endif
pretend: $(OWN) test/pretendcam.c test/pretend.h $(HDR)
> $(CC) -O2 -g -ffast-math -Wall -Wextra -std=gnu99 $(TESTFLAGS) -DFOSSIL_TEST $(SDLINC) -o $@ $(OWN) test/pretendcam.c $(SDLLIB) -ldl -lpthread -lm

# many objects from picture files: are they all printable? ; pictures of the three ways at every moment
many: test/many.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -o $@ test/many.c $(ENGINE) -lm -lpthread
reel: test/reel.c show.c look.c gfx.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) -o $@ test/reel.c show.c look.c gfx.c $(ENGINE) -lm -lpthread
flight: test/flight.c show.c look.c gfx.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) -o $@ test/flight.c show.c look.c gfx.c $(ENGINE) -lm -lpthread
joints: test/joints.c
> $(CC) $(CFLAGS) -o $@ test/joints.c -lm
base: test/base.c code.c song.c code.h song.h $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -o $@ test/base.c code.c song.c $(ENGINE) -lm -lpthread
sheet: test/sheet.c look.c gfx.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) -o $@ test/sheet.c look.c gfx.c $(ENGINE) -lm -lpthread
sendtest: test/sendtest.c send.c code.c store.c log.c $(ENGINE) $(HDR)
> $(CC) $(CFLAGS) $(TESTFLAGS) -o $@ test/sendtest.c send.c code.c store.c log.c $(ENGINE) -lm -lpthread
camtest: test/camtest.c test/fakecam.h test/fakecam_ctl.h cam.c video.c log.c $(HDR)
> $(CC) -O2 -g -Wall -Wextra -std=gnu99 -DCAM_FAKE -I. -I$(FF)/include -o $@ test/camtest.c cam.c video.c log.c $(FFLIBS) -lpthread -lm

clean:
> rm -rf fossil dist pretend camtest many reel flight sheet joints base sendtest
.PHONY: trimui clean
