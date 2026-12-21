/* NativeActivity desktop-independent runtime. No Java sources or Lisp. */
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <android/input.h>
#include <android/window.h>
#include <EGL/egl.h>
#include <unistd.h>
#include <time.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Tanuki/app.h"
#include "touch.h"
#include "audio_android.h"
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "LeafNative", __VA_ARGS__)
typedef struct {
    struct android_app *os;
    App *app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    bool ready, focused;
    int width, height, input_w, input_h;
    Touch touch;
    MobileAudio *audio;
} Mobile;
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static void *gl_proc(const char *n) {
    void *p = (void *)eglGetProcAddress(n);
    if (!p) {
        static void *lib = NULL;
        if (!lib)
            lib = dlopen("libGLESv2.so", RTLD_NOW);
        if (lib)
            p = dlsym(lib, n);
    }
    return p;
}
static void close_window(Mobile *m) {
    if (m->ready) {
        if (m->audio) {
            mobile_audio_stop(m->audio);
            free(m->audio);
            m->audio = NULL;
        }
        if (m->app) {
            if (m->app->screen != TITLE)
                game_save(&m->app->game, m->app->save_path);
            app_destroy(m->app);
            free(m->app);
            m->app = NULL;
        }
        eglMakeCurrent(m->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroyContext(m->display, m->context);
        eglDestroySurface(m->display, m->surface);
        eglTerminate(m->display);
        m->ready = false;
    }
}
static void assets(Mobile *m) {
    static const char *paths[] = {"mods/paper-crane/mod.mc", "mods/salt-flats/mod.mc",
                                  "mods/lantern-moth/mod.mc", "mods/tea-house/mod.mc"};
    for (unsigned i = 0; i < sizeof paths / sizeof *paths; i++) {
        AAsset *a = AAssetManager_open(m->os->activity->assetManager, paths[i], AASSET_MODE_BUFFER);
        if (a) {
            size_t n = AAsset_getLength(a);
            if (n < 65536) {
                char *b = malloc(n + 1);
                if (b) {
                    int len = AAsset_read(a, b, n);
                    if (len >= 0) {
                        b[len] = 0;
                        char err[160];
                        if (!mod_compile(m->app->mods, b, err))
                            LOG("Mod: %s", err);
                    }
                    free(b);
                }
            }
            AAsset_close(a);
        }
    }
}
static bool open_window(Mobile *m) {
    if (!m->os->window)
        return false;
    m->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (m->display == EGL_NO_DISPLAY || !eglInitialize(m->display, NULL, NULL))
        return false;
    const EGLint attrs[] = {EGL_RENDERABLE_TYPE,
                            EGL_OPENGL_ES2_BIT,
                            EGL_SURFACE_TYPE,
                            EGL_WINDOW_BIT,
                            EGL_RED_SIZE,
                            8,
                            EGL_GREEN_SIZE,
                            8,
                            EGL_BLUE_SIZE,
                            8,
                            EGL_DEPTH_SIZE,
                            16,
                            EGL_NONE};
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig(m->display, attrs, &config, 1, &count) || count < 1)
        return false;
    EGLint visual;
    eglGetConfigAttrib(m->display, config, EGL_NATIVE_VISUAL_ID, &visual);
    m->input_w = ANativeWindow_getWidth(m->os->window);
    m->input_h = ANativeWindow_getHeight(m->os->window);
    int w = m->input_w, h = m->input_h;
    if (w > 1152) {
        h = h * 1152 / w;
        w = 1152;
    }
    ANativeWindow_setBuffersGeometry(m->os->window, w, h, visual);
    const EGLint context_attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    m->surface = eglCreateWindowSurface(m->display, config, m->os->window, NULL);
    m->context = eglCreateContext(m->display, config, EGL_NO_CONTEXT, context_attrs);
    if (m->surface == EGL_NO_SURFACE || m->context == EGL_NO_CONTEXT ||
        !eglMakeCurrent(m->display, m->surface, m->surface, m->context))
        return false;
    eglQuerySurface(m->display, m->surface, EGL_WIDTH, &m->width);
    eglQuerySurface(m->display, m->surface, EGL_HEIGHT, &m->height);
    eglSwapInterval(m->display, 1);
    char save[256];
    snprintf(save, sizeof save, "%s/tanuki-native-save.bin", m->os->activity->internalDataPath);
    m->app = calloc(1, sizeof *m->app);
    if (!m->app || !app_init(m->app, gl_proc, save, true)) {
        LOG("App initialization failed");
        return false;
    }
    assets(m);
    app_start(m->app, STORY, TANUKI, 0);
    m->app->screen = TITLE;
    touch_init(&m->touch);
    m->audio = calloc(1, sizeof *m->audio);
    if (m->audio && !mobile_audio_start(m->audio))
        LOG("Audio unavailable; continuing silently");
    m->ready = true;
    LOG("Native C renderer ready: %dx%d", m->width, m->height);
    return true;
}
static void command(struct android_app *os, int32_t cmd) {
    Mobile *m = os->userData;
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (!m->ready && !open_window(m)) {
            LOG("Could not open GLES2 context");
            ANativeActivity_finish(os->activity);
        }
        break;
    case APP_CMD_TERM_WINDOW:
        close_window(m);
        break;
    case APP_CMD_GAINED_FOCUS:
        m->focused = true;
        if (m->audio)
            mobile_audio_pause(m->audio, false);
        break;
    case APP_CMD_LOST_FOCUS:
        m->focused = false;
        if (m->audio)
            mobile_audio_pause(m->audio, true);
        if (m->app && m->app->screen != TITLE)
            game_save(&m->app->game, m->app->save_path);
        break;
    default:
        break;
    }
}
static int32_t input(struct android_app *os, AInputEvent *event) {
    Mobile *m = os->userData;
    if (!m->ready)
        return 0;
    int type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_KEY && AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN) {
        int k = AKeyEvent_getKeyCode(event);
        if (k == AKEYCODE_BACK) {
            m->touch.input.pressed[KEY_ESC] = true;
            return 1;
        }
        if (k == AKEYCODE_ENTER) {
            m->touch.input.pressed[KEY_ENTER] = true;
            return 1;
        }
        if (k == AKEYCODE_DEL) {
            m->touch.input.pressed[KEY_BACKSPACE] = true;
            return 1;
        }
        if (k >= AKEYCODE_0 && k <= AKEYCODE_9) {
            m->touch.input.text[0] = '0' + k - AKEYCODE_0;
            m->touch.input.text[1] = 0;
            return 1;
        }
        return 0;
    }
    if (type != AINPUT_EVENT_TYPE_MOTION)
        return 0;
    int action = AMotionEvent_getAction(event), kind = action & AMOTION_EVENT_ACTION_MASK,
        index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    int count = AMotionEvent_getPointerCount(event);
    for (int i = 0; i < count; i++) {
        int id = AMotionEvent_getPointerId(event, i);
        float x = AMotionEvent_getX(event, i) * m->width / fmaxf(1, m->input_w),
              y = AMotionEvent_getY(event, i) * m->height / fmaxf(1, m->input_h);
        if (i == index &&
            (kind == AMOTION_EVENT_ACTION_DOWN || kind == AMOTION_EVENT_ACTION_POINTER_DOWN))
            touch_press(&m->touch, id, x, y, m->width, m->height, m->app->screen == PLAY);
        else if (kind == AMOTION_EVENT_ACTION_MOVE)
            touch_motion(&m->touch, id, x, y, m->width, m->height);
        else if (kind == AMOTION_EVENT_ACTION_CANCEL ||
                 (i == index &&
                  (kind == AMOTION_EVENT_ACTION_UP || kind == AMOTION_EVENT_ACTION_POINTER_UP)))
            touch_release(&m->touch, id);
    }
    return 1;
}
void android_main(struct android_app *os) {
    Mobile m = {.os = os, .focused = true};
    os->userData = &m;
    os->onAppCmd = command;
    os->onInputEvent = input;
    double last = now();
    ANativeActivity_setWindowFlags(os->activity,
                                   AWINDOW_FLAG_FULLSCREEN | AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    while (!os->destroyRequested) {
        struct android_poll_source *source;
        int events;
        int ident;
        while ((ident = ALooper_pollOnce(m.ready && m.focused ? 0 : -1, NULL, &events,
                                         (void **)&source)) >= 0) {
            if (source)
                source->process(os, source);
            if (os->destroyRequested)
                break;
        }
        if (os->destroyRequested)
            break;
        double t = now();
        float dt = clampf((float)(t - last), .001f, .05f);
        last = t;
        if (!m.ready || !m.focused)
            continue;
        Input in = touch_frame(&m.touch);
        app_update(m.app, &in, dt);
        if (m.app->quit) {
            ANativeActivity_finish(os->activity);
            break;
        }
        app_render(m.app, m.width, m.height);
        if (!eglSwapBuffers(m.display, m.surface)) {
            LOG("EGL swap error");
            ANativeActivity_finish(os->activity);
            break;
        }
    }
    close_window(&m);
}
