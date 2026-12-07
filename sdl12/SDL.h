/*
 * SDL 1.2 API (the subset DOSBox uses) implemented on SDL3, for the MS-DOS
 * (DJGPP) build of DOSBox. The SDL3 underneath is the DOS port from
 * SDLPoP-DOS / WarpNES: VESA/VGA video, Sound Blaster, keyboard, INT 33h
 * mouse, gameport joystick, cooperative threads.
 *
 * Every 1.2 type and function here is really SDL12_*; the SDL_* names are
 * macros, so the shim's implementation (sdl12.c) can include SDL3's own
 * headers next to this one without clashes.
 */
#ifndef SDL12_SDL_H
#define SDL12_SDL_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------ basic types */
#ifndef SDL12_IMPL
typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef uint64_t Uint64;
typedef int64_t  Sint64;
#endif

#define SDL12_MAJOR_VERSION 1
#define SDL12_MINOR_VERSION 2
#define SDL12_PATCHLEVEL    15
#define SDL12_LIL_ENDIAN 1234
#define SDL12_BIG_ENDIAN 4321

#ifndef SDL12_IMPL
#define SDL_MAJOR_VERSION SDL12_MAJOR_VERSION
#define SDL_MINOR_VERSION SDL12_MINOR_VERSION
#define SDL_PATCHLEVEL    SDL12_PATCHLEVEL
#define SDL_VERSIONNUM(X, Y, Z) ((X)*1000 + (Y)*100 + (Z))
#define SDL_COMPILEDVERSION SDL_VERSIONNUM(SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL)
#define SDL_VERSION_ATLEAST(X, Y, Z) (SDL_COMPILEDVERSION >= SDL_VERSIONNUM(X, Y, Z))
#define SDL_LIL_ENDIAN SDL12_LIL_ENDIAN
#define SDL_BIG_ENDIAN SDL12_BIG_ENDIAN
#define SDL_BYTEORDER  SDL_LIL_ENDIAN
#define SDL_Swap16(x) ((Uint16)(((x) << 8) | ((x) >> 8)))
#define SDL_Swap32(x) __builtin_bswap32(x)
#define SDL_SwapLE16(x) (x)
#define SDL_SwapLE32(x) (x)
#define SDL_SwapBE16(x) SDL_Swap16(x)
#define SDL_SwapBE32(x) SDL_Swap32(x)
#define SDLCALL
#define DECLSPEC
typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;
#endif

/* ------------------------------------------------------------ init */
#define SDL12_INIT_TIMER       0x00000001
#define SDL12_INIT_AUDIO       0x00000010
#define SDL12_INIT_VIDEO       0x00000020
#define SDL12_INIT_CDROM       0x00000100
#define SDL12_INIT_JOYSTICK    0x00000200
#define SDL12_INIT_NOPARACHUTE 0x00100000
#define SDL12_INIT_EVENTTHREAD 0x01000000
#define SDL12_INIT_EVERYTHING  0x0000FFFF

int    SDL12_Init(Uint32 flags);
int    SDL12_InitSubSystem(Uint32 flags);
void   SDL12_QuitSubSystem(Uint32 flags);
Uint32 SDL12_WasInit(Uint32 flags);
void   SDL12_Quit(void);
char  *SDL12_GetError(void);
void   SDL12_SetError(const char *fmt, ...);
void   SDL12_ClearError(void);
Uint32 SDL12_GetTicks(void);
void   SDL12_Delay(Uint32 ms);
char  *SDL12_getenv(const char *name);
int    SDL12_putenv(const char *variable);

/* ------------------------------------------------------------ video */
typedef struct SDL12_Rect { Sint16 x, y; Uint16 w, h; } SDL12_Rect;
typedef struct SDL12_Color { Uint8 r, g, b, unused; } SDL12_Color;
typedef struct SDL12_Palette { int ncolors; SDL12_Color *colors; } SDL12_Palette;

typedef struct SDL12_PixelFormat {
    SDL12_Palette *palette;
    Uint8  BitsPerPixel, BytesPerPixel;
    Uint8  Rloss, Gloss, Bloss, Aloss;
    Uint8  Rshift, Gshift, Bshift, Ashift;
    Uint32 Rmask, Gmask, Bmask, Amask;
    Uint32 colorkey;
    Uint8  alpha;
} SDL12_PixelFormat;

typedef struct SDL12_Surface {
    Uint32 flags;
    SDL12_PixelFormat *format;
    int w, h;
    Uint16 pitch;
    void *pixels;
    int offset;
    void *hwdata;       /* the SDL3 surface behind it */
    SDL12_Rect clip_rect;
    Uint32 unused1;
    Uint32 locked;
    void *map;
    unsigned int format_version;
    int refcount;
} SDL12_Surface;

typedef struct SDL12_VideoInfo {
    Uint32 hw_available:1, wm_available:1, UnusedBits1:6, UnusedBits2:1,
           blit_hw:1, blit_hw_CC:1, blit_hw_A:1, blit_sw:1, blit_sw_CC:1, blit_sw_A:1,
           blit_fill:1, UnusedBits3:16;
    Uint32 video_mem;
    SDL12_PixelFormat *vfmt;
    int current_w, current_h;
} SDL12_VideoInfo;

typedef struct SDL12_Overlay {
    Uint32 format; int w, h; int planes; Uint16 *pitches; Uint8 **pixels;
    void *hwfuncs; void *hwdata; Uint32 hw_overlay:1, UnusedBits:31;
} SDL12_Overlay;

#define SDL12_SWSURFACE   0x00000000
#define SDL12_HWSURFACE   0x00000001
#define SDL12_ASYNCBLIT   0x00000004
#define SDL12_ANYFORMAT   0x10000000
#define SDL12_HWPALETTE   0x20000000
#define SDL12_DOUBLEBUF   0x40000000
#define SDL12_FULLSCREEN  0x80000000
#define SDL12_OPENGL      0x00000002
#define SDL12_OPENGLBLIT  0x0000000A
#define SDL12_RESIZABLE   0x00000010
#define SDL12_NOFRAME     0x00000020
#define SDL12_HWACCEL     0x00000100
#define SDL12_SRCCOLORKEY 0x00001000
#define SDL12_RLEACCEL    0x00004000
#define SDL12_SRCALPHA    0x00010000
#define SDL12_PREALLOC    0x01000000
#define SDL12_LOGPAL 0x01
#define SDL12_PHYSPAL 0x02
#define SDL12_YV12_OVERLAY 0x32315659
#define SDL12_IYUV_OVERLAY 0x56555949
#define SDL12_YUY2_OVERLAY 0x32595559
#define SDL12_UYVY_OVERLAY 0x59565955
#define SDL12_YVYU_OVERLAY 0x55595659

typedef enum { SDL12_GRAB_QUERY = -1, SDL12_GRAB_OFF = 0, SDL12_GRAB_ON = 1 } SDL12_GrabMode;

SDL12_Surface *SDL12_SetVideoMode(int width, int height, int bpp, Uint32 flags);
int  SDL12_VideoModeOK(int width, int height, int bpp, Uint32 flags);
SDL12_Rect **SDL12_ListModes(SDL12_PixelFormat *format, Uint32 flags);
const SDL12_VideoInfo *SDL12_GetVideoInfo(void);
SDL12_Surface *SDL12_GetVideoSurface(void);
char *SDL12_VideoDriverName(char *namebuf, int maxlen);
void SDL12_UpdateRects(SDL12_Surface *screen, int numrects, SDL12_Rect *rects);
void SDL12_UpdateRect(SDL12_Surface *screen, Sint32 x, Sint32 y, Uint32 w, Uint32 h);
int  SDL12_Flip(SDL12_Surface *screen);
int  SDL12_SetColors(SDL12_Surface *surface, SDL12_Color *colors, int firstcolor, int ncolors);
int  SDL12_SetPalette(SDL12_Surface *surface, int flags, SDL12_Color *colors, int firstcolor, int ncolors);
Uint32 SDL12_MapRGB(const SDL12_PixelFormat *fmt, Uint8 r, Uint8 g, Uint8 b);
Uint32 SDL12_MapRGBA(const SDL12_PixelFormat *fmt, Uint8 r, Uint8 g, Uint8 b, Uint8 a);
void SDL12_GetRGB(Uint32 pixel, const SDL12_PixelFormat *fmt, Uint8 *r, Uint8 *g, Uint8 *b);
SDL12_Surface *SDL12_CreateRGBSurface(Uint32 flags, int width, int height, int depth,
                                      Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask);
SDL12_Surface *SDL12_CreateRGBSurfaceFrom(void *pixels, int width, int height, int depth, int pitch,
                                          Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask);
void SDL12_FreeSurface(SDL12_Surface *surface);
int  SDL12_LockSurface(SDL12_Surface *surface);
void SDL12_UnlockSurface(SDL12_Surface *surface);
int  SDL12_SetColorKey(SDL12_Surface *surface, Uint32 flag, Uint32 key);
int  SDL12_SetAlpha(SDL12_Surface *surface, Uint32 flag, Uint8 alpha);
int  SDL12_UpperBlit(SDL12_Surface *src, SDL12_Rect *srcrect, SDL12_Surface *dst, SDL12_Rect *dstrect);
int  SDL12_FillRect(SDL12_Surface *dst, SDL12_Rect *dstrect, Uint32 color);
SDL12_Surface *SDL12_DisplayFormat(SDL12_Surface *surface);
SDL12_Overlay *SDL12_CreateYUVOverlay(int width, int height, Uint32 format, SDL12_Surface *display);
int  SDL12_LockYUVOverlay(SDL12_Overlay *overlay);
void SDL12_UnlockYUVOverlay(SDL12_Overlay *overlay);
int  SDL12_DisplayYUVOverlay(SDL12_Overlay *overlay, SDL12_Rect *dstrect);
void SDL12_FreeYUVOverlay(SDL12_Overlay *overlay);
void SDL12_WM_SetCaption(const char *title, const char *icon);
void SDL12_WM_SetIcon(SDL12_Surface *icon, Uint8 *mask);
int  SDL12_WM_IconifyWindow(void);
int  SDL12_WM_ToggleFullScreen(SDL12_Surface *surface);
SDL12_GrabMode SDL12_WM_GrabInput(SDL12_GrabMode mode);
int  SDL12_ShowCursor(int toggle);
void *SDL12_GL_GetProcAddress(const char *proc);
int  SDL12_GL_SetAttribute(int attr, int value);
void SDL12_GL_SwapBuffers(void);

/* ------------------------------------------------------------ keyboard */
typedef enum {
    SDLK12_UNKNOWN = 0, SDLK12_FIRST = 0,
    SDLK12_BACKSPACE = 8, SDLK12_TAB = 9, SDLK12_CLEAR = 12, SDLK12_RETURN = 13,
    SDLK12_PAUSE = 19, SDLK12_ESCAPE = 27, SDLK12_SPACE = 32, SDLK12_EXCLAIM = 33,
    SDLK12_QUOTEDBL = 34, SDLK12_HASH = 35, SDLK12_DOLLAR = 36, SDLK12_AMPERSAND = 38,
    SDLK12_QUOTE = 39, SDLK12_LEFTPAREN = 40, SDLK12_RIGHTPAREN = 41, SDLK12_ASTERISK = 42,
    SDLK12_PLUS = 43, SDLK12_COMMA = 44, SDLK12_MINUS = 45, SDLK12_PERIOD = 46, SDLK12_SLASH = 47,
    SDLK12_0 = 48, SDLK12_1, SDLK12_2, SDLK12_3, SDLK12_4, SDLK12_5, SDLK12_6, SDLK12_7, SDLK12_8, SDLK12_9,
    SDLK12_COLON = 58, SDLK12_SEMICOLON = 59, SDLK12_LESS = 60, SDLK12_EQUALS = 61,
    SDLK12_GREATER = 62, SDLK12_QUESTION = 63, SDLK12_AT = 64,
    SDLK12_LEFTBRACKET = 91, SDLK12_BACKSLASH = 92, SDLK12_RIGHTBRACKET = 93,
    SDLK12_CARET = 94, SDLK12_UNDERSCORE = 95, SDLK12_BACKQUOTE = 96,
    SDLK12_a = 97, SDLK12_b, SDLK12_c, SDLK12_d, SDLK12_e, SDLK12_f, SDLK12_g, SDLK12_h, SDLK12_i,
    SDLK12_j, SDLK12_k, SDLK12_l, SDLK12_m, SDLK12_n, SDLK12_o, SDLK12_p, SDLK12_q, SDLK12_r,
    SDLK12_s, SDLK12_t, SDLK12_u, SDLK12_v, SDLK12_w, SDLK12_x, SDLK12_y, SDLK12_z,
    SDLK12_DELETE = 127,
    SDLK12_WORLD_0 = 160, SDLK12_WORLD_95 = 255,
    SDLK12_KP0 = 256, SDLK12_KP1, SDLK12_KP2, SDLK12_KP3, SDLK12_KP4,
    SDLK12_KP5, SDLK12_KP6, SDLK12_KP7, SDLK12_KP8, SDLK12_KP9,
    SDLK12_KP_PERIOD = 266, SDLK12_KP_DIVIDE, SDLK12_KP_MULTIPLY, SDLK12_KP_MINUS,
    SDLK12_KP_PLUS, SDLK12_KP_ENTER, SDLK12_KP_EQUALS,
    SDLK12_UP = 273, SDLK12_DOWN, SDLK12_RIGHT, SDLK12_LEFT, SDLK12_INSERT,
    SDLK12_HOME, SDLK12_END, SDLK12_PAGEUP, SDLK12_PAGEDOWN,
    SDLK12_F1 = 282, SDLK12_F2, SDLK12_F3, SDLK12_F4, SDLK12_F5, SDLK12_F6, SDLK12_F7, SDLK12_F8,
    SDLK12_F9, SDLK12_F10, SDLK12_F11, SDLK12_F12, SDLK12_F13, SDLK12_F14, SDLK12_F15, SDLK12_F16,
    SDLK12_NUMLOCK = 300, SDLK12_CAPSLOCK, SDLK12_SCROLLOCK, SDLK12_RSHIFT, SDLK12_LSHIFT,
    SDLK12_RCTRL, SDLK12_LCTRL, SDLK12_RALT, SDLK12_LALT, SDLK12_RMETA, SDLK12_LMETA,
    SDLK12_LSUPER, SDLK12_RSUPER, SDLK12_MODE, SDLK12_COMPOSE,
    SDLK12_HELP = 315, SDLK12_PRINT, SDLK12_SYSREQ, SDLK12_BREAK, SDLK12_MENU, SDLK12_POWER,
    SDLK12_EURO, SDLK12_UNDO,
    SDLK12_LAST
} SDL12Key;

typedef enum {
    KMOD12_NONE = 0x0000, KMOD12_LSHIFT = 0x0001, KMOD12_RSHIFT = 0x0002,
    KMOD12_LCTRL = 0x0040, KMOD12_RCTRL = 0x0080, KMOD12_LALT = 0x0100, KMOD12_RALT = 0x0200,
    KMOD12_LMETA = 0x0400, KMOD12_RMETA = 0x0800, KMOD12_NUM = 0x1000, KMOD12_CAPS = 0x2000,
    KMOD12_MODE = 0x4000, KMOD12_RESERVED = 0x8000
} SDL12Mod;

typedef struct SDL12_keysym {
    Uint8 scancode;
    SDL12Key sym;
    SDL12Mod mod;
    Uint16 unicode;
} SDL12_keysym;

#define SDL12_DEFAULT_REPEAT_DELAY    500
#define SDL12_DEFAULT_REPEAT_INTERVAL 30

int  SDL12_EnableUNICODE(int enable);
int  SDL12_EnableKeyRepeat(int delay, int interval);
Uint8 *SDL12_GetKeyState(int *numkeys);
SDL12Mod SDL12_GetModState(void);
void SDL12_SetModState(SDL12Mod modstate);
char *SDL12_GetKeyName(SDL12Key key);

/* ------------------------------------------------------------ mouse */
#define SDL12_BUTTON(X) (1 << ((X) - 1))
#define SDL12_BUTTON_LEFT      1
#define SDL12_BUTTON_MIDDLE    2
#define SDL12_BUTTON_RIGHT     3
#define SDL12_BUTTON_WHEELUP   4
#define SDL12_BUTTON_WHEELDOWN 5
Uint8 SDL12_GetMouseState(int *x, int *y);
void SDL12_WarpMouse(Uint16 x, Uint16 y);

/* ------------------------------------------------------------ joystick */
typedef struct SDL12_Joystick SDL12_Joystick;
#define SDL12_HAT_CENTERED  0x00
#define SDL12_HAT_UP        0x01
#define SDL12_HAT_RIGHT     0x02
#define SDL12_HAT_DOWN      0x04
#define SDL12_HAT_LEFT      0x08
#define SDL12_HAT_RIGHTUP   (SDL12_HAT_RIGHT | SDL12_HAT_UP)
#define SDL12_HAT_RIGHTDOWN (SDL12_HAT_RIGHT | SDL12_HAT_DOWN)
#define SDL12_HAT_LEFTUP    (SDL12_HAT_LEFT | SDL12_HAT_UP)
#define SDL12_HAT_LEFTDOWN  (SDL12_HAT_LEFT | SDL12_HAT_DOWN)
int  SDL12_NumJoysticks(void);
const char *SDL12_JoystickName(int device_index);
SDL12_Joystick *SDL12_JoystickOpen(int device_index);
int  SDL12_JoystickOpened(int device_index);
int  SDL12_JoystickIndex(SDL12_Joystick *joystick);
int  SDL12_JoystickNumAxes(SDL12_Joystick *joystick);
int  SDL12_JoystickNumBalls(SDL12_Joystick *joystick);
int  SDL12_JoystickNumHats(SDL12_Joystick *joystick);
int  SDL12_JoystickNumButtons(SDL12_Joystick *joystick);
void SDL12_JoystickUpdate(void);
int  SDL12_JoystickEventState(int state);
Sint16 SDL12_JoystickGetAxis(SDL12_Joystick *joystick, int axis);
Uint8 SDL12_JoystickGetHat(SDL12_Joystick *joystick, int hat);
Uint8 SDL12_JoystickGetButton(SDL12_Joystick *joystick, int button);
void SDL12_JoystickClose(SDL12_Joystick *joystick);

/* ------------------------------------------------------------ events */
enum {
    SDL12_NOEVENT = 0, SDL12_ACTIVEEVENT, SDL12_KEYDOWN, SDL12_KEYUP, SDL12_MOUSEMOTION,
    SDL12_MOUSEBUTTONDOWN, SDL12_MOUSEBUTTONUP, SDL12_JOYAXISMOTION, SDL12_JOYBALLMOTION,
    SDL12_JOYHATMOTION, SDL12_JOYBUTTONDOWN, SDL12_JOYBUTTONUP, SDL12_QUIT, SDL12_SYSWMEVENT,
    SDL12_EVENT_RESERVEDA, SDL12_EVENT_RESERVEDB, SDL12_VIDEORESIZE, SDL12_VIDEOEXPOSE,
    SDL12_USEREVENT = 24, SDL12_NUMEVENTS = 32
};
#define SDL12_EVENTMASK(X) (1u << (X))
#define SDL12_ALLEVENTS 0xFFFFFFFF
#define SDL12_ACTIVEEVENTMASK SDL12_EVENTMASK(SDL12_ACTIVEEVENT)
#define SDL12_APPMOUSEFOCUS 0x01
#define SDL12_APPINPUTFOCUS 0x02
#define SDL12_APPACTIVE     0x04
#define SDL12_RELEASED 0
#define SDL12_PRESSED  1
#define SDL12_QUERY   -1
#define SDL12_IGNORE   0
#define SDL12_DISABLE  0
#define SDL12_ENABLE   1

typedef struct { Uint8 type, gain, state; } SDL12_ActiveEvent;
typedef struct { Uint8 type, which, state; SDL12_keysym keysym; } SDL12_KeyboardEvent;
typedef struct { Uint8 type, which, state; Uint16 x, y; Sint16 xrel, yrel; } SDL12_MouseMotionEvent;
typedef struct { Uint8 type, which, button, state; Uint16 x, y; } SDL12_MouseButtonEvent;
typedef struct { Uint8 type, which, axis; Sint16 value; } SDL12_JoyAxisEvent;
typedef struct { Uint8 type, which, ball; Sint16 xrel, yrel; } SDL12_JoyBallEvent;
typedef struct { Uint8 type, which, hat, value; } SDL12_JoyHatEvent;
typedef struct { Uint8 type, which, button, state; } SDL12_JoyButtonEvent;
typedef struct { Uint8 type; int w, h; } SDL12_ResizeEvent;
typedef struct { Uint8 type; } SDL12_ExposeEvent;
typedef struct { Uint8 type; } SDL12_QuitEvent;
typedef struct { Uint8 type; int code; void *data1, *data2; } SDL12_UserEvent;
typedef struct { Uint8 type; void *msg; } SDL12_SysWMEvent;

typedef union SDL12_Event {
    Uint8 type;
    SDL12_ActiveEvent active;
    SDL12_KeyboardEvent key;
    SDL12_MouseMotionEvent motion;
    SDL12_MouseButtonEvent button;
    SDL12_JoyAxisEvent jaxis;
    SDL12_JoyBallEvent jball;
    SDL12_JoyHatEvent jhat;
    SDL12_JoyButtonEvent jbutton;
    SDL12_ResizeEvent resize;
    SDL12_ExposeEvent expose;
    SDL12_QuitEvent quit;
    SDL12_UserEvent user;
    SDL12_SysWMEvent syswm;
} SDL12_Event;

typedef enum { SDL12_ADDEVENT, SDL12_PEEKEVENT, SDL12_GETEVENT } SDL12_eventaction;

void SDL12_PumpEvents(void);
int  SDL12_PeepEvents(SDL12_Event *events, int numevents, SDL12_eventaction action, Uint32 mask);
int  SDL12_PollEvent(SDL12_Event *event);
int  SDL12_WaitEvent(SDL12_Event *event);
int  SDL12_PushEvent(SDL12_Event *event);
Uint8 SDL12_EventState(Uint8 type, int state);
Uint8 SDL12_GetAppState(void);

/* ------------------------------------------------------------ audio */
typedef struct SDL12_AudioSpec {
    int freq;
    Uint16 format;
    Uint8 channels;
    Uint8 silence;
    Uint16 samples;
    Uint16 padding;
    Uint32 size;
    void (*callback)(void *userdata, Uint8 *stream, int len);
    void *userdata;
} SDL12_AudioSpec;
#define AUDIO12_U8     0x0008
#define AUDIO12_S8     0x8008
#define AUDIO12_U16LSB 0x0010
#define AUDIO12_S16LSB 0x8010
#define AUDIO12_U16MSB 0x1010
#define AUDIO12_S16MSB 0x9010
typedef enum { SDL12_AUDIO_STOPPED = 0, SDL12_AUDIO_PLAYING, SDL12_AUDIO_PAUSED } SDL12_audiostatus;
int  SDL12_OpenAudio(SDL12_AudioSpec *desired, SDL12_AudioSpec *obtained);
void SDL12_PauseAudio(int pause_on);
SDL12_audiostatus SDL12_GetAudioStatus(void);
void SDL12_LockAudio(void);
void SDL12_UnlockAudio(void);
void SDL12_CloseAudio(void);
char *SDL12_AudioDriverName(char *namebuf, int maxlen);

/* ------------------------------------------------------------ CD-ROM (none) */
#define SDL12_MAX_TRACKS 99
#define SDL12_AUDIO_TRACK 0x00
#define SDL12_DATA_TRACK  0x04
typedef enum { CD12_TRAYEMPTY, CD12_STOPPED, CD12_PLAYING, CD12_PAUSED, CD12_ERROR = -1 } CD12status;
typedef struct { Uint8 id, type; Uint16 unused; Uint32 length, offset; } SDL12_CDtrack;
typedef struct SDL12_CD {
    int id; CD12status status; int numtracks, cur_track, cur_frame;
    SDL12_CDtrack track[SDL12_MAX_TRACKS + 1];
} SDL12_CD;
#define CD12_FPS 75
int  SDL12_CDNumDrives(void);
const char *SDL12_CDName(int drive);
SDL12_CD *SDL12_CDOpen(int drive);
CD12status SDL12_CDStatus(SDL12_CD *cdrom);
int  SDL12_CDPlay(SDL12_CD *cdrom, int start, int length);
int  SDL12_CDPlayTracks(SDL12_CD *cdrom, int start_track, int start_frame, int ntracks, int nframes);
int  SDL12_CDPause(SDL12_CD *cdrom);
int  SDL12_CDResume(SDL12_CD *cdrom);
int  SDL12_CDStop(SDL12_CD *cdrom);
int  SDL12_CDEject(SDL12_CD *cdrom);
void SDL12_CDClose(SDL12_CD *cdrom);

/* ------------------------------------------------------------ threads */
typedef struct SDL12_mutex SDL12_mutex;
typedef struct SDL12_cond SDL12_cond;
typedef struct SDL12_sem SDL12_sem;
typedef struct SDL12_Thread SDL12_Thread;
SDL12_mutex *SDL12_CreateMutex(void);
int  SDL12_mutexP(SDL12_mutex *m);
int  SDL12_mutexV(SDL12_mutex *m);
void SDL12_DestroyMutex(SDL12_mutex *m);
SDL12_sem *SDL12_CreateSemaphore(Uint32 initial_value);
void SDL12_DestroySemaphore(SDL12_sem *sem);
int  SDL12_SemWait(SDL12_sem *sem);
int  SDL12_SemTryWait(SDL12_sem *sem);
int  SDL12_SemPost(SDL12_sem *sem);
SDL12_cond *SDL12_CreateCond(void);
void SDL12_DestroyCond(SDL12_cond *c);
int  SDL12_CondSignal(SDL12_cond *c);
int  SDL12_CondWait(SDL12_cond *c, SDL12_mutex *m);
SDL12_Thread *SDL12_CreateThread(int (*fn)(void *), void *data);
void SDL12_WaitThread(SDL12_Thread *thread, int *status);
void SDL12_KillThread(SDL12_Thread *thread);

/* ------------------------------------------------------------ DOS extras
   No title bar on DOS: a message shown for a moment in the top-right corner
   of the screen instead, in a 8x16 font (256 glyphs, 16 bytes each). */
void SDL12_DOS_SetMessageFont(const Uint8 *font8x16);
void SDL12_DOS_ShowMessage(const char *text, Uint32 ms);

/* ------------------------------------------------------------ the SDL_* names */
#ifndef SDL12_IMPL
#define SDL_INIT_TIMER       SDL12_INIT_TIMER
#define SDL_INIT_AUDIO       SDL12_INIT_AUDIO
#define SDL_INIT_VIDEO       SDL12_INIT_VIDEO
#define SDL_INIT_CDROM       SDL12_INIT_CDROM
#define SDL_INIT_JOYSTICK    SDL12_INIT_JOYSTICK
#define SDL_INIT_NOPARACHUTE SDL12_INIT_NOPARACHUTE
#define SDL_INIT_EVENTTHREAD SDL12_INIT_EVENTTHREAD
#define SDL_INIT_EVERYTHING  SDL12_INIT_EVERYTHING
#define SDL_Init          SDL12_Init
#define SDL_InitSubSystem SDL12_InitSubSystem
#define SDL_QuitSubSystem SDL12_QuitSubSystem
#define SDL_WasInit       SDL12_WasInit
#define SDL_Quit          SDL12_Quit
#define SDL_GetError      SDL12_GetError
#define SDL_SetError      SDL12_SetError
#define SDL_ClearError    SDL12_ClearError
#define SDL_GetTicks      SDL12_GetTicks
#define SDL_Delay         SDL12_Delay
#define SDL_getenv        SDL12_getenv
#define SDL_putenv        SDL12_putenv

#define SDL_Rect        SDL12_Rect
#define SDL_Color       SDL12_Color
#define SDL_Colour      SDL12_Color
#define SDL_Palette     SDL12_Palette
#define SDL_PixelFormat SDL12_PixelFormat
#define SDL_Surface     SDL12_Surface
#define SDL_VideoInfo   SDL12_VideoInfo
#define SDL_Overlay     SDL12_Overlay
#define SDL_GrabMode    SDL12_GrabMode
#define SDL_SWSURFACE   SDL12_SWSURFACE
#define SDL_HWSURFACE   SDL12_HWSURFACE
#define SDL_ASYNCBLIT   SDL12_ASYNCBLIT
#define SDL_ANYFORMAT   SDL12_ANYFORMAT
#define SDL_HWPALETTE   SDL12_HWPALETTE
#define SDL_DOUBLEBUF   SDL12_DOUBLEBUF
#define SDL_FULLSCREEN  SDL12_FULLSCREEN
#define SDL_OPENGL      SDL12_OPENGL
#define SDL_OPENGLBLIT  SDL12_OPENGLBLIT
#define SDL_RESIZABLE   SDL12_RESIZABLE
#define SDL_NOFRAME     SDL12_NOFRAME
#define SDL_HWACCEL     SDL12_HWACCEL
#define SDL_SRCCOLORKEY SDL12_SRCCOLORKEY
#define SDL_RLEACCEL    SDL12_RLEACCEL
#define SDL_SRCALPHA    SDL12_SRCALPHA
#define SDL_PREALLOC    SDL12_PREALLOC
#define SDL_LOGPAL      SDL12_LOGPAL
#define SDL_PHYSPAL     SDL12_PHYSPAL
#define SDL_YV12_OVERLAY SDL12_YV12_OVERLAY
#define SDL_IYUV_OVERLAY SDL12_IYUV_OVERLAY
#define SDL_YUY2_OVERLAY SDL12_YUY2_OVERLAY
#define SDL_UYVY_OVERLAY SDL12_UYVY_OVERLAY
#define SDL_YVYU_OVERLAY SDL12_YVYU_OVERLAY
#define SDL_GRAB_QUERY  SDL12_GRAB_QUERY
#define SDL_GRAB_OFF    SDL12_GRAB_OFF
#define SDL_GRAB_ON     SDL12_GRAB_ON
#define SDL_MUSTLOCK(s) (0)
#define SDL_SetVideoMode    SDL12_SetVideoMode
#define SDL_VideoModeOK     SDL12_VideoModeOK
#define SDL_ListModes       SDL12_ListModes
#define SDL_GetVideoInfo    SDL12_GetVideoInfo
#define SDL_GetVideoSurface SDL12_GetVideoSurface
#define SDL_VideoDriverName SDL12_VideoDriverName
#define SDL_UpdateRects     SDL12_UpdateRects
#define SDL_UpdateRect      SDL12_UpdateRect
#define SDL_Flip            SDL12_Flip
#define SDL_SetColors       SDL12_SetColors
#define SDL_SetPalette      SDL12_SetPalette
#define SDL_MapRGB          SDL12_MapRGB
#define SDL_MapRGBA         SDL12_MapRGBA
#define SDL_GetRGB          SDL12_GetRGB
#define SDL_CreateRGBSurface     SDL12_CreateRGBSurface
#define SDL_AllocSurface         SDL12_CreateRGBSurface
#define SDL_CreateRGBSurfaceFrom SDL12_CreateRGBSurfaceFrom
#define SDL_FreeSurface     SDL12_FreeSurface
#define SDL_LockSurface     SDL12_LockSurface
#define SDL_UnlockSurface   SDL12_UnlockSurface
#define SDL_SetColorKey     SDL12_SetColorKey
#define SDL_SetAlpha        SDL12_SetAlpha
#define SDL_BlitSurface     SDL12_UpperBlit
#define SDL_UpperBlit       SDL12_UpperBlit
#define SDL_FillRect        SDL12_FillRect
#define SDL_DisplayFormat   SDL12_DisplayFormat
#define SDL_CreateYUVOverlay  SDL12_CreateYUVOverlay
#define SDL_LockYUVOverlay    SDL12_LockYUVOverlay
#define SDL_UnlockYUVOverlay  SDL12_UnlockYUVOverlay
#define SDL_DisplayYUVOverlay SDL12_DisplayYUVOverlay
#define SDL_FreeYUVOverlay    SDL12_FreeYUVOverlay
#define SDL_WM_SetCaption       SDL12_WM_SetCaption
#define SDL_WM_SetIcon          SDL12_WM_SetIcon
#define SDL_WM_IconifyWindow    SDL12_WM_IconifyWindow
#define SDL_WM_ToggleFullScreen SDL12_WM_ToggleFullScreen
#define SDL_WM_GrabInput        SDL12_WM_GrabInput
#define SDL_ShowCursor          SDL12_ShowCursor
#define SDL_GL_GetProcAddress   SDL12_GL_GetProcAddress
#define SDL_GL_SetAttribute     SDL12_GL_SetAttribute
#define SDL_GL_SwapBuffers      SDL12_GL_SwapBuffers
#define SDL_GL_DOUBLEBUFFER 5
#define SDL_GL_SWAP_CONTROL 16

#define SDLKey   SDL12Key
#define SDLMod   SDL12Mod
#define SDL_keysym SDL12_keysym
#define SDLK_UNKNOWN SDLK12_UNKNOWN
#define SDLK_FIRST SDLK12_FIRST
#define SDLK_BACKSPACE SDLK12_BACKSPACE
#define SDLK_TAB SDLK12_TAB
#define SDLK_CLEAR SDLK12_CLEAR
#define SDLK_RETURN SDLK12_RETURN
#define SDLK_PAUSE SDLK12_PAUSE
#define SDLK_ESCAPE SDLK12_ESCAPE
#define SDLK_SPACE SDLK12_SPACE
#define SDLK_EXCLAIM SDLK12_EXCLAIM
#define SDLK_QUOTEDBL SDLK12_QUOTEDBL
#define SDLK_HASH SDLK12_HASH
#define SDLK_DOLLAR SDLK12_DOLLAR
#define SDLK_AMPERSAND SDLK12_AMPERSAND
#define SDLK_QUOTE SDLK12_QUOTE
#define SDLK_LEFTPAREN SDLK12_LEFTPAREN
#define SDLK_RIGHTPAREN SDLK12_RIGHTPAREN
#define SDLK_ASTERISK SDLK12_ASTERISK
#define SDLK_PLUS SDLK12_PLUS
#define SDLK_COMMA SDLK12_COMMA
#define SDLK_MINUS SDLK12_MINUS
#define SDLK_PERIOD SDLK12_PERIOD
#define SDLK_SLASH SDLK12_SLASH
#define SDLK_0 SDLK12_0
#define SDLK_1 SDLK12_1
#define SDLK_2 SDLK12_2
#define SDLK_3 SDLK12_3
#define SDLK_4 SDLK12_4
#define SDLK_5 SDLK12_5
#define SDLK_6 SDLK12_6
#define SDLK_7 SDLK12_7
#define SDLK_8 SDLK12_8
#define SDLK_9 SDLK12_9
#define SDLK_COLON SDLK12_COLON
#define SDLK_SEMICOLON SDLK12_SEMICOLON
#define SDLK_LESS SDLK12_LESS
#define SDLK_EQUALS SDLK12_EQUALS
#define SDLK_GREATER SDLK12_GREATER
#define SDLK_QUESTION SDLK12_QUESTION
#define SDLK_AT SDLK12_AT
#define SDLK_LEFTBRACKET SDLK12_LEFTBRACKET
#define SDLK_BACKSLASH SDLK12_BACKSLASH
#define SDLK_RIGHTBRACKET SDLK12_RIGHTBRACKET
#define SDLK_CARET SDLK12_CARET
#define SDLK_UNDERSCORE SDLK12_UNDERSCORE
#define SDLK_BACKQUOTE SDLK12_BACKQUOTE
#define SDLK_a SDLK12_a
#define SDLK_b SDLK12_b
#define SDLK_c SDLK12_c
#define SDLK_d SDLK12_d
#define SDLK_e SDLK12_e
#define SDLK_f SDLK12_f
#define SDLK_g SDLK12_g
#define SDLK_h SDLK12_h
#define SDLK_i SDLK12_i
#define SDLK_j SDLK12_j
#define SDLK_k SDLK12_k
#define SDLK_l SDLK12_l
#define SDLK_m SDLK12_m
#define SDLK_n SDLK12_n
#define SDLK_o SDLK12_o
#define SDLK_p SDLK12_p
#define SDLK_q SDLK12_q
#define SDLK_r SDLK12_r
#define SDLK_s SDLK12_s
#define SDLK_t SDLK12_t
#define SDLK_u SDLK12_u
#define SDLK_v SDLK12_v
#define SDLK_w SDLK12_w
#define SDLK_x SDLK12_x
#define SDLK_y SDLK12_y
#define SDLK_z SDLK12_z
#define SDLK_DELETE SDLK12_DELETE
#define SDLK_WORLD_0 SDLK12_WORLD_0
#define SDLK_WORLD_95 SDLK12_WORLD_95
#define SDLK_KP0 SDLK12_KP0
#define SDLK_KP1 SDLK12_KP1
#define SDLK_KP2 SDLK12_KP2
#define SDLK_KP3 SDLK12_KP3
#define SDLK_KP4 SDLK12_KP4
#define SDLK_KP5 SDLK12_KP5
#define SDLK_KP6 SDLK12_KP6
#define SDLK_KP7 SDLK12_KP7
#define SDLK_KP8 SDLK12_KP8
#define SDLK_KP9 SDLK12_KP9
#define SDLK_KP_PERIOD SDLK12_KP_PERIOD
#define SDLK_KP_DIVIDE SDLK12_KP_DIVIDE
#define SDLK_KP_MULTIPLY SDLK12_KP_MULTIPLY
#define SDLK_KP_MINUS SDLK12_KP_MINUS
#define SDLK_KP_PLUS SDLK12_KP_PLUS
#define SDLK_KP_ENTER SDLK12_KP_ENTER
#define SDLK_KP_EQUALS SDLK12_KP_EQUALS
#define SDLK_UP SDLK12_UP
#define SDLK_DOWN SDLK12_DOWN
#define SDLK_RIGHT SDLK12_RIGHT
#define SDLK_LEFT SDLK12_LEFT
#define SDLK_INSERT SDLK12_INSERT
#define SDLK_HOME SDLK12_HOME
#define SDLK_END SDLK12_END
#define SDLK_PAGEUP SDLK12_PAGEUP
#define SDLK_PAGEDOWN SDLK12_PAGEDOWN
#define SDLK_F1 SDLK12_F1
#define SDLK_F2 SDLK12_F2
#define SDLK_F3 SDLK12_F3
#define SDLK_F4 SDLK12_F4
#define SDLK_F5 SDLK12_F5
#define SDLK_F6 SDLK12_F6
#define SDLK_F7 SDLK12_F7
#define SDLK_F8 SDLK12_F8
#define SDLK_F9 SDLK12_F9
#define SDLK_F10 SDLK12_F10
#define SDLK_F11 SDLK12_F11
#define SDLK_F12 SDLK12_F12
#define SDLK_F13 SDLK12_F13
#define SDLK_F14 SDLK12_F14
#define SDLK_F15 SDLK12_F15
#define SDLK_F16 SDLK12_F16
#define SDLK_NUMLOCK SDLK12_NUMLOCK
#define SDLK_CAPSLOCK SDLK12_CAPSLOCK
#define SDLK_SCROLLOCK SDLK12_SCROLLOCK
#define SDLK_RSHIFT SDLK12_RSHIFT
#define SDLK_LSHIFT SDLK12_LSHIFT
#define SDLK_RCTRL SDLK12_RCTRL
#define SDLK_LCTRL SDLK12_LCTRL
#define SDLK_RALT SDLK12_RALT
#define SDLK_LALT SDLK12_LALT
#define SDLK_RMETA SDLK12_RMETA
#define SDLK_LMETA SDLK12_LMETA
#define SDLK_LSUPER SDLK12_LSUPER
#define SDLK_RSUPER SDLK12_RSUPER
#define SDLK_MODE SDLK12_MODE
#define SDLK_COMPOSE SDLK12_COMPOSE
#define SDLK_HELP SDLK12_HELP
#define SDLK_PRINT SDLK12_PRINT
#define SDLK_SYSREQ SDLK12_SYSREQ
#define SDLK_BREAK SDLK12_BREAK
#define SDLK_MENU SDLK12_MENU
#define SDLK_POWER SDLK12_POWER
#define SDLK_EURO SDLK12_EURO
#define SDLK_UNDO SDLK12_UNDO
#define SDLK_LAST SDLK12_LAST
#define KMOD_NONE   KMOD12_NONE
#define KMOD_LSHIFT KMOD12_LSHIFT
#define KMOD_RSHIFT KMOD12_RSHIFT
#define KMOD_LCTRL  KMOD12_LCTRL
#define KMOD_RCTRL  KMOD12_RCTRL
#define KMOD_LALT   KMOD12_LALT
#define KMOD_RALT   KMOD12_RALT
#define KMOD_LMETA  KMOD12_LMETA
#define KMOD_RMETA  KMOD12_RMETA
#define KMOD_NUM    KMOD12_NUM
#define KMOD_CAPS   KMOD12_CAPS
#define KMOD_MODE   KMOD12_MODE
#define KMOD_CTRL  (KMOD12_LCTRL | KMOD12_RCTRL)
#define KMOD_SHIFT (KMOD12_LSHIFT | KMOD12_RSHIFT)
#define KMOD_ALT   (KMOD12_LALT | KMOD12_RALT)
#define KMOD_META  (KMOD12_LMETA | KMOD12_RMETA)
#define SDL_DEFAULT_REPEAT_DELAY    SDL12_DEFAULT_REPEAT_DELAY
#define SDL_DEFAULT_REPEAT_INTERVAL SDL12_DEFAULT_REPEAT_INTERVAL
#define SDL_EnableUNICODE   SDL12_EnableUNICODE
#define SDL_EnableKeyRepeat SDL12_EnableKeyRepeat
#define SDL_GetKeyState     SDL12_GetKeyState
#define SDL_GetModState     SDL12_GetModState
#define SDL_SetModState     SDL12_SetModState
#define SDL_GetKeyName      SDL12_GetKeyName

#define SDL_BUTTON(X)        SDL12_BUTTON(X)
#define SDL_BUTTON_LEFT      SDL12_BUTTON_LEFT
#define SDL_BUTTON_MIDDLE    SDL12_BUTTON_MIDDLE
#define SDL_BUTTON_RIGHT     SDL12_BUTTON_RIGHT
#define SDL_BUTTON_WHEELUP   SDL12_BUTTON_WHEELUP
#define SDL_BUTTON_WHEELDOWN SDL12_BUTTON_WHEELDOWN
#define SDL_GetMouseState    SDL12_GetMouseState
#define SDL_WarpMouse        SDL12_WarpMouse

#define SDL_Joystick SDL12_Joystick
#define SDL_HAT_CENTERED  SDL12_HAT_CENTERED
#define SDL_HAT_UP        SDL12_HAT_UP
#define SDL_HAT_RIGHT     SDL12_HAT_RIGHT
#define SDL_HAT_DOWN      SDL12_HAT_DOWN
#define SDL_HAT_LEFT      SDL12_HAT_LEFT
#define SDL_HAT_RIGHTUP   SDL12_HAT_RIGHTUP
#define SDL_HAT_RIGHTDOWN SDL12_HAT_RIGHTDOWN
#define SDL_HAT_LEFTUP    SDL12_HAT_LEFTUP
#define SDL_HAT_LEFTDOWN  SDL12_HAT_LEFTDOWN
#define SDL_NumJoysticks        SDL12_NumJoysticks
#define SDL_JoystickName        SDL12_JoystickName
#define SDL_JoystickOpen        SDL12_JoystickOpen
#define SDL_JoystickOpened      SDL12_JoystickOpened
#define SDL_JoystickIndex       SDL12_JoystickIndex
#define SDL_JoystickNumAxes     SDL12_JoystickNumAxes
#define SDL_JoystickNumBalls    SDL12_JoystickNumBalls
#define SDL_JoystickNumHats     SDL12_JoystickNumHats
#define SDL_JoystickNumButtons  SDL12_JoystickNumButtons
#define SDL_JoystickUpdate      SDL12_JoystickUpdate
#define SDL_JoystickEventState  SDL12_JoystickEventState
#define SDL_JoystickGetAxis     SDL12_JoystickGetAxis
#define SDL_JoystickGetHat      SDL12_JoystickGetHat
#define SDL_JoystickGetButton   SDL12_JoystickGetButton
#define SDL_JoystickClose       SDL12_JoystickClose

#define SDL_NOEVENT         SDL12_NOEVENT
#define SDL_ACTIVEEVENT     SDL12_ACTIVEEVENT
#define SDL_KEYDOWN         SDL12_KEYDOWN
#define SDL_KEYUP           SDL12_KEYUP
#define SDL_MOUSEMOTION     SDL12_MOUSEMOTION
#define SDL_MOUSEBUTTONDOWN SDL12_MOUSEBUTTONDOWN
#define SDL_MOUSEBUTTONUP   SDL12_MOUSEBUTTONUP
#define SDL_JOYAXISMOTION   SDL12_JOYAXISMOTION
#define SDL_JOYBALLMOTION   SDL12_JOYBALLMOTION
#define SDL_JOYHATMOTION    SDL12_JOYHATMOTION
#define SDL_JOYBUTTONDOWN   SDL12_JOYBUTTONDOWN
#define SDL_JOYBUTTONUP     SDL12_JOYBUTTONUP
#define SDL_QUIT            SDL12_QUIT
#define SDL_SYSWMEVENT      SDL12_SYSWMEVENT
#define SDL_VIDEORESIZE     SDL12_VIDEORESIZE
#define SDL_VIDEOEXPOSE     SDL12_VIDEOEXPOSE
#define SDL_USEREVENT       SDL12_USEREVENT
#define SDL_NUMEVENTS       SDL12_NUMEVENTS
#define SDL_EVENTMASK(X)    SDL12_EVENTMASK(X)
#define SDL_ALLEVENTS       SDL12_ALLEVENTS
#define SDL_ACTIVEEVENTMASK SDL12_ACTIVEEVENTMASK
#define SDL_APPMOUSEFOCUS   SDL12_APPMOUSEFOCUS
#define SDL_APPINPUTFOCUS   SDL12_APPINPUTFOCUS
#define SDL_APPACTIVE       SDL12_APPACTIVE
#define SDL_RELEASED        SDL12_RELEASED
#define SDL_PRESSED         SDL12_PRESSED
#define SDL_QUERY           SDL12_QUERY
#define SDL_IGNORE          SDL12_IGNORE
#define SDL_DISABLE         SDL12_DISABLE
#define SDL_ENABLE          SDL12_ENABLE
#define SDL_ActiveEvent      SDL12_ActiveEvent
#define SDL_KeyboardEvent    SDL12_KeyboardEvent
#define SDL_MouseMotionEvent SDL12_MouseMotionEvent
#define SDL_MouseButtonEvent SDL12_MouseButtonEvent
#define SDL_JoyAxisEvent     SDL12_JoyAxisEvent
#define SDL_JoyBallEvent     SDL12_JoyBallEvent
#define SDL_JoyHatEvent      SDL12_JoyHatEvent
#define SDL_JoyButtonEvent   SDL12_JoyButtonEvent
#define SDL_ResizeEvent      SDL12_ResizeEvent
#define SDL_ExposeEvent      SDL12_ExposeEvent
#define SDL_QuitEvent        SDL12_QuitEvent
#define SDL_UserEvent        SDL12_UserEvent
#define SDL_SysWMEvent       SDL12_SysWMEvent
#define SDL_Event            SDL12_Event
#define SDL_eventaction      SDL12_eventaction
#define SDL_ADDEVENT  SDL12_ADDEVENT
#define SDL_PEEKEVENT SDL12_PEEKEVENT
#define SDL_GETEVENT  SDL12_GETEVENT
#define SDL_PumpEvents  SDL12_PumpEvents
#define SDL_PeepEvents  SDL12_PeepEvents
#define SDL_PollEvent   SDL12_PollEvent
#define SDL_WaitEvent   SDL12_WaitEvent
#define SDL_PushEvent   SDL12_PushEvent
#define SDL_EventState  SDL12_EventState
#define SDL_GetAppState SDL12_GetAppState

#define SDL_AudioSpec SDL12_AudioSpec
#define AUDIO_U8     AUDIO12_U8
#define AUDIO_S8     AUDIO12_S8
#define AUDIO_U16LSB AUDIO12_U16LSB
#define AUDIO_S16LSB AUDIO12_S16LSB
#define AUDIO_U16MSB AUDIO12_U16MSB
#define AUDIO_S16MSB AUDIO12_S16MSB
#define AUDIO_U16    AUDIO12_U16LSB
#define AUDIO_S16    AUDIO12_S16LSB
#define AUDIO_U16SYS AUDIO12_U16LSB
#define AUDIO_S16SYS AUDIO12_S16LSB
#define SDL_audiostatus     SDL12_audiostatus
#define SDL_AUDIO_STOPPED   SDL12_AUDIO_STOPPED
#define SDL_AUDIO_PLAYING   SDL12_AUDIO_PLAYING
#define SDL_AUDIO_PAUSED    SDL12_AUDIO_PAUSED
#define SDL_OpenAudio       SDL12_OpenAudio
#define SDL_PauseAudio      SDL12_PauseAudio
#define SDL_GetAudioStatus  SDL12_GetAudioStatus
#define SDL_LockAudio       SDL12_LockAudio
#define SDL_UnlockAudio     SDL12_UnlockAudio
#define SDL_CloseAudio      SDL12_CloseAudio
#define SDL_AudioDriverName SDL12_AudioDriverName

#define SDL_MAX_TRACKS SDL12_MAX_TRACKS
#define SDL_AUDIO_TRACK SDL12_AUDIO_TRACK
#define SDL_DATA_TRACK SDL12_DATA_TRACK
#define CDstatus CD12status
#define CD_TRAYEMPTY CD12_TRAYEMPTY
#define CD_STOPPED CD12_STOPPED
#define CD_PLAYING CD12_PLAYING
#define CD_PAUSED CD12_PAUSED
#define CD_ERROR CD12_ERROR
#define CD_INDRIVE(status) ((int)(status) > 0)
#define CD_FPS CD12_FPS
#define FRAMES_TO_MSF(f, M, S, F) { int value = f; *(F) = value % CD_FPS; value /= CD_FPS; *(S) = value % 60; value /= 60; *(M) = value; }
#define MSF_TO_FRAMES(M, S, F) ((M) * 60 * CD_FPS + (S) * CD_FPS + (F))
#define SDL_CDtrack SDL12_CDtrack
#define SDL_CD SDL12_CD
#define SDL_CDNumDrives  SDL12_CDNumDrives
#define SDL_CDName       SDL12_CDName
#define SDL_CDOpen       SDL12_CDOpen
#define SDL_CDStatus     SDL12_CDStatus
#define SDL_CDPlay       SDL12_CDPlay
#define SDL_CDPlayTracks SDL12_CDPlayTracks
#define SDL_CDPause      SDL12_CDPause
#define SDL_CDResume     SDL12_CDResume
#define SDL_CDStop       SDL12_CDStop
#define SDL_CDEject      SDL12_CDEject
#define SDL_CDClose      SDL12_CDClose

#define SDL_mutex  SDL12_mutex
#define SDL_cond   SDL12_cond
#define SDL_sem    SDL12_sem
#define SDL_Thread SDL12_Thread
#define SDL_CreateMutex     SDL12_CreateMutex
#define SDL_mutexP          SDL12_mutexP
#define SDL_mutexV          SDL12_mutexV
#define SDL_LockMutex       SDL12_mutexP
#define SDL_UnlockMutex     SDL12_mutexV
#define SDL_DestroyMutex    SDL12_DestroyMutex
#define SDL_CreateSemaphore SDL12_CreateSemaphore
#define SDL_DestroySemaphore SDL12_DestroySemaphore
#define SDL_SemWait         SDL12_SemWait
#define SDL_SemTryWait      SDL12_SemTryWait
#define SDL_SemPost         SDL12_SemPost
#define SDL_CreateCond      SDL12_CreateCond
#define SDL_DestroyCond     SDL12_DestroyCond
#define SDL_CondSignal      SDL12_CondSignal
#define SDL_CondWait        SDL12_CondWait
#define SDL_CreateThread    SDL12_CreateThread
#define SDL_WaitThread      SDL12_WaitThread
#define SDL_KillThread      SDL12_KillThread
#endif /* !SDL12_IMPL */

#ifdef __cplusplus
}
#endif

/* SDL 1.2 programs define main(); the DOS SDL3 needs nothing before it. */

#endif
