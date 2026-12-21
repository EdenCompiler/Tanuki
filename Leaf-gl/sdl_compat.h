#ifndef LEAF_SDL_COMPAT_H
#define LEAF_SDL_COMPAT_H
/* SDL2 public ABI subset. With the SDK installed, use its full headers.
   The fallback lets Linux builds use the already-installed SDL2 runtime. */
#ifdef LEAF_SYSTEM_SDL
#include <SDL.h>
#else
#include <stdint.h>
typedef uint32_t Uint32;
typedef uint16_t Uint16;
typedef uint8_t Uint8;
typedef int32_t Sint32;
typedef uint32_t SDL_AudioDeviceID;
typedef struct SDL_Window SDL_Window;
typedef void *SDL_GLContext;
typedef struct {
    int scancode, sym;
    Uint16 mod;
    Uint32 unused;
} SDL_Keysym;
typedef struct {
    Uint32 type, timestamp, windowID;
    Uint8 state, repeat, padding2, padding3;
    SDL_Keysym keysym;
} SDL_KeyboardEvent;
typedef struct {
    Uint32 type, timestamp, windowID;
    char text[32];
} SDL_TextInputEvent;
typedef struct {
    Uint32 type, timestamp, windowID, which, state;
    Sint32 x, y, xrel, yrel;
} SDL_MouseMotionEvent;
typedef struct {
    Uint32 type, timestamp, windowID, which;
    Uint8 button, state, clicks, padding1;
    Sint32 x, y;
} SDL_MouseButtonEvent;
typedef union {
    Uint32 type;
    SDL_KeyboardEvent key;
    SDL_TextInputEvent text;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    uint64_t align;
    Uint8 padding[56];
} SDL_Event;
typedef struct {
    int freq;
    Uint16 format;
    Uint8 channels, silence;
    Uint16 samples, padding;
    Uint32 size;
    void (*callback)(void *, Uint8 *, int);
    void *userdata;
} SDL_AudioSpec;
enum {
    SDL_INIT_AUDIO = 0x10,
    SDL_INIT_VIDEO = 0x20,
    SDL_WINDOW_OPENGL = 2,
    SDL_WINDOW_RESIZABLE = 32,
    SDL_WINDOW_ALLOW_HIGHDPI = 0x2000,
    SDL_WINDOW_HIDDEN = 8,
    SDL_WINDOWPOS_CENTERED = 0x2fff0000,
    SDL_GL_DOUBLEBUFFER = 5,
    SDL_GL_DEPTH_SIZE = 6,
    SDL_GL_CONTEXT_MAJOR_VERSION = 17,
    SDL_GL_CONTEXT_MINOR_VERSION = 18,
    SDL_GL_CONTEXT_PROFILE_MASK = 21,
    SDL_GL_CONTEXT_PROFILE_ES = 4,
    SDL_QUIT = 0x100,
    SDL_KEYDOWN = 0x300,
    SDL_KEYUP = 0x301,
    SDL_TEXTINPUT = 0x303,
    SDL_MOUSEMOTION = 0x400,
    SDL_MOUSEBUTTONDOWN = 0x401,
    SDL_BUTTON_LEFT = 1,
    SDL_BUTTON_RIGHT = 3,
    AUDIO_F32SYS = 0x8120
};
int SDL_Init(Uint32);
int SDL_InitSubSystem(Uint32);
void SDL_Quit(void);
const char *SDL_GetError(void);
int SDL_GL_SetAttribute(int, int);
SDL_Window *SDL_CreateWindow(const char *, int, int, int, int, Uint32);
void SDL_DestroyWindow(SDL_Window *);
SDL_GLContext SDL_GL_CreateContext(SDL_Window *);
void SDL_GL_DeleteContext(SDL_GLContext);
int SDL_GL_SetSwapInterval(int);
void SDL_GL_SwapWindow(SDL_Window *);
extern void SDL_GetWindowSize(SDL_Window *window,int *w,int *h);
void SDL_GL_GetDrawableSize(SDL_Window *, int *, int *);
void *SDL_GL_GetProcAddress(const char *);
int SDL_PollEvent(SDL_Event *);
const Uint8 *SDL_GetKeyboardState(int *);
Uint32 SDL_GetMouseState(int *, int *);
int SDL_SetClipboardText(const char *);
char *SDL_GetClipboardText(void);
void SDL_free(void *);
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);
uint64_t SDL_GetPerformanceCounter(void);
uint64_t SDL_GetPerformanceFrequency(void);
void SDL_Delay(Uint32);
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *, int, const SDL_AudioSpec *, SDL_AudioSpec *,
                                      int);
void SDL_CloseAudioDevice(SDL_AudioDeviceID);
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int);
int SDL_QueueAudio(SDL_AudioDeviceID, const void *, Uint32);
Uint32 SDL_GetQueuedAudioSize(SDL_AudioDeviceID);
#endif
#endif
