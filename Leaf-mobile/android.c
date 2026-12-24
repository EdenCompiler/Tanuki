#include "../Tanuki/reference_scenery.h"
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
#include "../Leaf/mesh_bank.h"
#include "../Tanuki/reference_terrain.h"
#include "../Leaf/fixed_step.h"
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
    LeafFixedStep step;
    bool resume_saved;
    unsigned slow_frames,fast_frames;float frame_cost;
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
                m->resume_saved=game_save(&m->app->game,m->app->save_path);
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
    EGLint attrs[] = {EGL_RENDERABLE_TYPE,
                            0x0040, /* EGL_OPENGL_ES3_BIT_KHR */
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
    bool gles3=eglChooseConfig(m->display,attrs,&config,1,&count)&&count>0;
    if(!gles3){attrs[1]=EGL_OPENGL_ES2_BIT;if(!eglChooseConfig(m->display,attrs,&config,1,&count)||count<1)return false;}
    EGLint visual;
    eglGetConfigAttrib(m->display, config, EGL_NATIVE_VISUAL_ID, &visual);
    m->input_w = ANativeWindow_getWidth(m->os->window);
    m->input_h = ANativeWindow_getHeight(m->os->window);
    int w=m->input_w,h=m->input_h; /* native EGL surface resolution */
    ANativeWindow_setBuffersGeometry(m->os->window, w, h, visual);
    EGLint context_attrs[] = {EGL_CONTEXT_CLIENT_VERSION, gles3?3:2, EGL_NONE};
    m->surface = eglCreateWindowSurface(m->display, config, m->os->window, NULL);
    m->context = eglCreateContext(m->display, config, EGL_NO_CONTEXT, context_attrs);
    if(m->context==EGL_NO_CONTEXT&&gles3){context_attrs[1]=2;m->context=eglCreateContext(m->display,config,EGL_NO_CONTEXT,context_attrs);}
    if (m->surface == EGL_NO_SURFACE || m->context == EGL_NO_CONTEXT ||
        !eglMakeCurrent(m->display, m->surface, m->surface, m->context))
        return false;
    eglQuerySurface(m->display, m->surface, EGL_WIDTH, &m->width);
    eglQuerySurface(m->display, m->surface, EGL_HEIGHT, &m->height);
    eglSwapInterval(m->display, 1);
    char save[256];
    snprintf(save, sizeof save, "%s/tanuki-native-save.bin", m->os->activity->internalDataPath);
    /* Stock Lisp geometry is an ordinary binary asset, not an interpreter. */
    AAsset *bank=AAssetManager_open(m->os->activity->assetManager,"reference-sculpts.lmf6",AASSET_MODE_BUFFER);
    if(bank){
        const void *bytes=AAsset_getBuffer(bank);size_t size=(size_t)AAsset_getLength(bank);
        if(bytes&&leaf_reference_open_memory(bytes,size))LOG("%zu exact reference meshes",leaf_reference_count());
        AAsset_close(bank);
    }
    AAsset *grid=AAssetManager_open(m->os->activity->assetManager,"reference-terrain.ltg",AASSET_MODE_BUFFER);
    if(grid){
        const void *bytes=AAsset_getBuffer(grid);
        if(bytes)reference_terrain_open_memory(bytes,(size_t)AAsset_getLength(grid));
        AAsset_close(grid);
    }
    AAsset *scenery=AAssetManager_open(m->os->activity->assetManager,"reference-scenery-mobile.lsc",AASSET_MODE_BUFFER);
    if(scenery){const void *bytes=AAsset_getBuffer(scenery);if(bytes)reference_scenery_open_memory(bytes,(size_t)AAsset_getLength(scenery),false);AAsset_close(scenery);}
    m->app = calloc(1, sizeof *m->app);
    if (!m->app || !app_init(m->app, gl_proc, save, true)) {
        LOG("App initialization failed");
        return false;
    }
    assets(m);
    app_start(m->app, STORY, TANUKI, 0);
    m->app->screen = TITLE;
    if(m->resume_saved)app_resume_autosave(m->app);
    m->app->settings.meter=true;
    touch_init(&m->touch);leaf_fixed_reset(&m->step);
    m->audio = calloc(1, sizeof *m->audio);
    if (m->audio && !mobile_audio_start(m->audio))
        LOG("Audio unavailable; continuing silently");
    m->ready = true;
    LOG("Native C renderer ready: %dx%d : %s", m->width, m->height,m->app->renderer.gpu_name);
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
        leaf_fixed_reset(&m->step);
        if (m->audio)
            mobile_audio_pause(m->audio, false);
        break;
    case APP_CMD_LOST_FOCUS:
        m->focused = false;
        touch_init(&m->touch);leaf_fixed_reset(&m->step);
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
    double last=now(),deadline=last;
    ANativeActivity_setWindowFlags(os->activity,AWINDOW_FLAG_FULLSCREEN|AWINDOW_FLAG_KEEP_SCREEN_ON,0);
    while(!os->destroyRequested){
        struct android_poll_source *source=NULL;int events;
        int timeout=m.ready&&m.focused?(int)fmax(0,ceil((deadline-now())*1000)):-1;
        /* Bounded event drain; a busy touch stream cannot starve presentation. */
        for(unsigned event=0;event<64;event++){
            int ident=ALooper_pollOnce(event?0:timeout,NULL,&events,(void **)&source);
            if(ident<0||os->destroyRequested)break;
            if(source)source->process(os,source);
        }
        if(os->destroyRequested)break;
        double t=now();
        if(!m.ready||!m.focused){last=t;deadline=t;continue;}
        if(t+0.0002<deadline)continue;
        double elapsed=fmin(.25,fmax(0,t-last));last=t;deadline=t+1.0/30.0;
        Input in=touch_frame(&m.touch),step_input;float dt;
        double sim_begin=now();
        leaf_fixed_offer(&m.step,&in,elapsed);
        while(leaf_fixed_take(&m.step,&step_input,&dt))app_update(m.app,&step_input,dt);
        m.app->frame_sim_ms=(float)((now()-sim_begin)*1000);
        if(elapsed>0){float fps=(float)(1/elapsed);m.app->fps=m.app->present_fps>0?.86f*m.app->present_fps+.14f*fps:fps;m.app->present_fps=m.app->fps;}
        if(m.app->quit){ANativeActivity_finish(os->activity);break;}
        double render_begin=now();
        renderer_gpu_profile_begin(&m.app->renderer);app_render(m.app,m.width,m.height);renderer_gpu_profile_end(&m.app->renderer);
        m.app->frame_render_ms=(float)((now()-render_begin)*1000);
        double swap_begin=now();
        if(!eglSwapBuffers(m.display,m.surface)){LOG("EGL swap error");ANativeActivity_finish(os->activity);break;}
        m.app->frame_swap_ms=(float)((now()-swap_begin)*1000);
        /* Sustained pressure triggers a discrete scene-only resolution tier.
           HUD and controls always remain native. Ultra opts out. */
        Renderer *r=&m.app->renderer;
        float cost=m.app->frame_render_ms+m.app->frame_swap_ms+m.app->frame_sim_ms;
        m.frame_cost=m.frame_cost>0?.85f*m.frame_cost+.15f*cost:cost;
        unsigned maximum=m.app->settings.graphics<=1?2:0;
        if(r->mobile_resolution_tier>maximum)r->mobile_resolution_tier=maximum;
        if(!maximum){r->mobile_resolution_tier=0;m.slow_frames=m.fast_frames=0;}
        else if(m.frame_cost>46){
            m.fast_frames=0;
            if(++m.slow_frames>=8){if(r->mobile_resolution_tier<maximum&&(m.app->settings.graphics==0||r->mobile_resolution_tier==0||m.frame_cost>80))r->mobile_resolution_tier++;m.slow_frames=0;}
        }else if(m.frame_cost<25){
            m.slow_frames=0;
            if(++m.fast_frames>=120){if(r->mobile_resolution_tier>0)r->mobile_resolution_tier--;m.fast_frames=0;}
        }else m.slow_frames=m.fast_frames=0;
    }
    close_window(&m);
}
