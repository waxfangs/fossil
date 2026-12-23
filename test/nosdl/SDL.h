/* just enough of SDL's names to build the app on a computer without SDL: no window, no pad, no sound. Only for test/app.py */
#ifndef NOSDL
#define NOSDL
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef uint8_t Uint8; typedef uint16_t Uint16; typedef int16_t Sint16; typedef uint32_t Uint32; typedef uint64_t Uint64; typedef int32_t SDL_Keycode; typedef int SDL_AudioDeviceID;
#define SDLCALL
typedef struct SDL_Window SDL_Window; typedef struct SDL_Renderer SDL_Renderer; typedef struct SDL_Texture SDL_Texture; typedef struct SDL_GameController SDL_GameController; typedef struct SDL_Joystick SDL_Joystick;
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { Uint32 type; struct { Uint8 repeat; struct { SDL_Keycode sym; } keysym; } key; struct { Uint8 button; } cbutton, jbutton; struct { Uint8 axis; Sint16 value; } caxis, jaxis; struct { Uint8 hat, value; } jhat; struct { int which; } jdevice, cdevice; } SDL_Event;
enum { SDL_QUIT = 0x100, SDL_KEYDOWN = 0x300, SDL_KEYUP, SDL_JOYAXISMOTION = 0x600, SDL_JOYHATMOTION = 0x602, SDL_JOYBUTTONDOWN, SDL_JOYBUTTONUP, SDL_JOYDEVICEADDED, SDL_CONTROLLERAXISMOTION = 0x650, SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP, SDL_CONTROLLERDEVICEADDED };
enum { SDLK_RETURN = 13, SDLK_ESCAPE = 27, SDLK_BACKSPACE = 8, SDLK_1 = '1', SDLK_2, SDLK_a = 'a', SDLK_m = 'm', SDLK_q = 'q', SDLK_s = 's', SDLK_w = 'w', SDLK_x = 'x', SDLK_z = 'z', SDLK_UP = 1 << 30, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_MENU, SDLK_HOME, SDLK_AC_HOME };
typedef int SDL_GameControllerButton; enum { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_MAX };
enum { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_AXIS_TRIGGERRIGHT };
enum { SDL_HAT_UP = 1, SDL_HAT_RIGHT = 2, SDL_HAT_DOWN = 4, SDL_HAT_LEFT = 8 }; enum { SDL_CONTROLLER_BINDTYPE_NONE, SDL_CONTROLLER_BINDTYPE_BUTTON };
typedef struct { int bindType; union { int button; } value; } SDL_GameControllerButtonBind;
typedef void (*SDL_AudioCallback)(void *, Uint8 *, int); typedef struct { int freq; Uint16 format; Uint8 channels, silence; Uint16 samples, padding; Uint32 size; SDL_AudioCallback callback; void *userdata; } SDL_AudioSpec;
#define AUDIO_S16SYS 0x8010
#define SDL_AUDIO_ALLOW_FREQUENCY_CHANGE 1
#define SDL_AUDIO_ALLOW_CHANNELS_CHANGE 4
#define SDL_INIT_VIDEO 1
#define SDL_INIT_AUDIO 2
#define SDL_INIT_GAMECONTROLLER 4
#define SDL_INIT_JOYSTICK 8
#define SDL_WINDOWPOS_UNDEFINED 0
#define SDL_WINDOW_FULLSCREEN_DESKTOP 1
#define SDL_DISABLE 0
#define SDL_RENDERER_ACCELERATED 2
#define SDL_RENDERER_PRESENTVSYNC 4
#define SDL_RENDERER_SOFTWARE 1
#define SDL_PIXELFORMAT_ARGB8888 1
#define SDL_TEXTUREACCESS_STREAMING 1
#define N0(t, n, ...) static inline t n(__VA_ARGS__)
N0(int, SDL_Init, int f) { (void)f; return 0; } N0(int, SDL_InitSubSystem, int f) { (void)f; return -1; } N0(const char *, SDL_GetError, void) { return "no SDL"; }
N0(SDL_Window *, SDL_CreateWindow, const char *t, int x, int y, int w, int h, int f) { (void)t; (void)x; (void)y; (void)w; (void)h; (void)f; return (SDL_Window *)1; }
N0(void, SDL_ShowCursor, int a) { (void)a; } N0(void, SDL_DisableScreenSaver, void) { } N0(SDL_Renderer *, SDL_CreateRenderer, SDL_Window *w, int i, int f) { (void)w; (void)i; (void)f; return (SDL_Renderer *)1; }
N0(SDL_Texture *, SDL_CreateTexture, SDL_Renderer *r, int f, int a, int w, int h) { (void)r; (void)f; (void)a; (void)w; (void)h; return (SDL_Texture *)1; }
N0(void, SDL_GetRendererOutputSize, SDL_Renderer *r, int *w, int *h) { (void)r; *w = 1024; *h = 768; } N0(const char *, SDL_GetCurrentVideoDriver, void) { return "none"; } N0(const char *, SDL_GetCurrentAudioDriver, void) { return "none"; }
N0(Uint64, SDL_GetPerformanceCounter, void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (Uint64)t.tv_sec * 1000000000u + (Uint64)t.tv_nsec; } N0(Uint64, SDL_GetPerformanceFrequency, void) { return 1000000000u; }
N0(int, SDL_PollEvent, SDL_Event *e) { (void)e; return 0; } N0(void, SDL_UpdateTexture, SDL_Texture *t, const SDL_Rect *r, const void *p, int k) { (void)t; (void)r; (void)p; (void)k; } N0(void, SDL_RenderClear, SDL_Renderer *r) { (void)r; }
N0(void, SDL_RenderCopy, SDL_Renderer *r, SDL_Texture *t, const SDL_Rect *a, const SDL_Rect *b) { (void)r; (void)t; (void)a; (void)b; } N0(void, SDL_RenderPresent, SDL_Renderer *r) { (void)r; }
N0(void, SDL_Delay, Uint32 ms) { struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000 }; nanosleep(&t, NULL); } N0(void, SDL_Quit, void) { }
N0(int, SDL_NumJoysticks, void) { return 0; } N0(const char *, SDL_JoystickNameForIndex, int i) { (void)i; return ""; } N0(int, SDL_IsGameController, int i) { (void)i; return 0; } N0(SDL_GameController *, SDL_GameControllerOpen, int i) { (void)i; return NULL; } N0(SDL_Joystick *, SDL_JoystickOpen, int i) { (void)i; return NULL; }
N0(void, SDL_GameControllerClose, SDL_GameController *p) { (void)p; } N0(void, SDL_JoystickClose, SDL_Joystick *p) { (void)p; } N0(int, SDL_GameControllerAddMappingsFromFile, const char *p) { (void)p; return 0; }
N0(SDL_GameControllerButtonBind, SDL_GameControllerGetBindForButton, SDL_GameController *p, SDL_GameControllerButton b) { (void)p; (void)b; SDL_GameControllerButtonBind r = { 0, { 0 } }; return r; }
N0(SDL_AudioDeviceID, SDL_OpenAudioDevice, const char *n, int c, const SDL_AudioSpec *w, SDL_AudioSpec *h, int f) { (void)n; (void)c; (void)w; (void)h; (void)f; return 0; } N0(void, SDL_CloseAudioDevice, int d) { (void)d; } N0(void, SDL_PauseAudioDevice, int d, int p) { (void)d; (void)p; } N0(void, SDL_LockAudioDevice, int d) { (void)d; } N0(void, SDL_UnlockAudioDevice, int d) { (void)d; }
#endif
