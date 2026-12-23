/* FOSSIL - two small sounds (see sound.h), made here, no files */
#include <SDL.h>
#include <math.h>
#include <stdlib.h>
#include "sound.h"
#include "log.h"

static SDL_AudioDeviceID dev;
static SDL_AudioSpec have;
static float *wave[S_COUNT];
static int len[S_COUNT];
static struct { int which, at, on; } voice[4];

static void SDLCALL fill(void *u, Uint8 *out, int bytes)
{
    (void)u;
    Sint16 *o = (Sint16 *)out;
    int n = bytes / 2 / have.channels;
    for (int i = 0; i < n; i++) {
        float s = 0;
        for (int v = 0; v < 4; v++) if (voice[v].on) { s += wave[voice[v].which][voice[v].at++]; if (voice[v].at >= len[voice[v].which]) voice[v].on = 0; }
        s = s > 1 ? 1 : s < -1 ? -1 : s;
        for (int c = 0; c < have.channels; c++) *o++ = (Sint16)(s * 32000);
    }
}

static void make(int hz)
{
    /* the click: a fingernail on wood */
    len[S_CLICK] = hz * 60 / 1000;
    wave[S_CLICK] = calloc(len[S_CLICK], sizeof(float));
    float lp = 0; unsigned r = 7;
    for (int i = 0; i < len[S_CLICK] && wave[S_CLICK]; i++) {
        float t = i / (float)hz, in = t < .001f ? t / .001f : 1;
        r = r * 1664525 + 1013904223;
        lp += .25f * ((int)(r >> 16) / 32768.f - 1 - lp);
        wave[S_CLICK][i] = in * (.30f * lp * expf(-t * 420) + .26f * sinf(6.2832f * 1150 * t) * expf(-t * 160) + .16f * sinf(6.2832f * 520 * t) * expf(-t * 95));
    }
    /* the round: two small bells, a fifth apart, the second one a little later */
    len[S_ROUND] = hz * 1700 / 1000;
    wave[S_ROUND] = calloc(len[S_ROUND], sizeof(float));
    for (int i = 0; i < len[S_ROUND] && wave[S_ROUND]; i++) {
        float s = 0;
        for (int b = 0; b < 2; b++) {
            float t = i / (float)hz - b * .19f, f = b ? 880 : 587.33f;
            if (t < 0) continue;
            float in = t < .004f ? t / .004f : 1;
            s += in * (.16f * sinf(6.2832f * f * t) * expf(-t * 3.6f) + .05f * sinf(6.2832f * f * 2.76f * t) * expf(-t * 9) + .03f * sinf(6.2832f * f * 5.4f * t) * expf(-t * 22));
        }
        float left = (len[S_ROUND] - i) / (hz * .1f);
        wave[S_ROUND][i] = s * (left < 1 ? left : 1);
    }
}

void snd_start(void)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { nlog("no sound: %s", SDL_GetError()); return; }
    SDL_AudioSpec want = { .freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024, .callback = fill };
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
    if (!dev) { nlog("no sound: %s", SDL_GetError()); return; }
    make(have.freq);
    if (!wave[S_CLICK] || !wave[S_ROUND]) { SDL_CloseAudioDevice(dev); dev = 0; return; }
    SDL_PauseAudioDevice(dev, 0);
    nlog("sound: %s, %d Hz, %d channels", SDL_GetCurrentAudioDriver(), have.freq, have.channels);
}
void snd_play(int which)
{
    nlog("sound: %s", which == S_CLICK ? "click" : "round complete");
    if (!dev) return;
    SDL_LockAudioDevice(dev);
    int v = 0;
    for (int i = 0; i < 4; i++) if (!voice[i].on) v = i;
    voice[v].which = which; voice[v].at = 0; voice[v].on = 1;
    SDL_UnlockAudioDevice(dev);
}
void snd_stop(void)
{
    if (dev) SDL_CloseAudioDevice(dev);
    dev = 0;
    for (int i = 0; i < S_COUNT; i++) { free(wave[i]); wave[i] = NULL; }
}
