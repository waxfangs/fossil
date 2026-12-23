/* FOSSIL - two small sounds: a click for every picture, and a chime when the object is ready */
#ifndef SOUND_H
#define SOUND_H
enum { S_CLICK, S_READY, S_COUNT };
void snd_start(void);           /* no sound on this Brick? Then it stays quiet, nothing else changes */
void snd_play(int which);
void snd_stop(void);
#endif
