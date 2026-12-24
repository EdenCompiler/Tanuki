#include "../Tanuki/reference_scenery.h"
/* NativeActivity desktop-independent runtime. No Java sources or Lisp. */
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <android/input.h>
#include <android/window.h>
/* API 30+ thermal symbols are resolved dynamically to keep API 26 support. NDK r27 thermal.h is C++-only for enum names. */
typedef struct AThermalManager AThermalManager;
#include "../Leaf/mobile_budget.h"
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
    LeafMobileBudget budget;AThermalManager *thermal;double last_thermal,last_headroom;
    int thermal_status;float thermal_headroom;
    void (*thermal_release)(AThermalManager*);
    int (*thermal_get)(AThermalManager*);
    float (*thermal_head)(AThermalManager*,int);
    float probe_values[2][5];unsigned probe_count[2],probe_serial,probe_level,probe_resolution;
    int probe_thermal;unsigned probe_mode;double probe_since;Vec3 probe_eye,probe_forward;bool probe_valid;


} Mobile;
/* Only an explicit grimoire Copy/Paste requests OS clipboard access.
   NativeActivity gives the underlying Android Context; no Java app code. */
static void mobile_spell_clipboard(Mobile *m){
    int request=m->app->spell_clipboard_request;if(!request)return;
    m->app->spell_clipboard_request=0;
    ANativeActivity *activity=m->os->activity;JavaVM *vm=activity->vm;JNIEnv *e=NULL;
    bool attached=(*vm)->GetEnv(vm,(void **)&e,JNI_VERSION_1_6)==JNI_EDETACHED;
    if(attached&&(*vm)->AttachCurrentThread(vm,&e,NULL)!=JNI_OK)e=NULL;
    if(!e){snprintf(m->app->status,sizeof m->app->status,"Clipboard unavailable.");return;}
    bool ok=false;if((*e)->PushLocalFrame(e,24)<0)goto finish;
    jclass context=(*e)->GetObjectClass(e,activity->clazz);
    jmethodID get=(*e)->GetMethodID(e,context,"getSystemService","(Ljava/lang/String;)Ljava/lang/Object;");
    if(!get)goto pop;
    jstring key=(*e)->NewStringUTF(e,"clipboard");jobject manager=(*e)->CallObjectMethod(e,activity->clazz,get,key);
    if(!manager||(*e)->ExceptionCheck(e))goto pop;
    jclass cls=(*e)->GetObjectClass(e,manager);
    if(request==1){
        School school;const char *source=app_spell_clipboard_source(m->app,&school);char out[SPELL_MAX_SOURCE+32];
        if(!source||!*source||!spell_share_encode(school,source,out))goto pop;
        jclass clip=(*e)->FindClass(e,"android/content/ClipData");if(!clip)goto pop;
        jmethodID make=(*e)->GetStaticMethodID(e,clip,"newPlainText","(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
        jmethodID set=(*e)->GetMethodID(e,cls,"setPrimaryClip","(Landroid/content/ClipData;)V");
        if(!make||!set)goto pop;
        jstring label=(*e)->NewStringUTF(e,"Tanuki spell"),text=(*e)->NewStringUTF(e,out);
        jobject data=(*e)->CallStaticObjectMethod(e,clip,make,label,text);if(!data||(*e)->ExceptionCheck(e))goto pop;
        (*e)->CallVoidMethod(e,manager,set,data);ok=!(*e)->ExceptionCheck(e);
        if(ok)snprintf(m->app->status,sizeof m->app->status,"Spell copied to clipboard.");
    }else if(request==2){
        jmethodID read=(*e)->GetMethodID(e,cls,"getPrimaryClip","()Landroid/content/ClipData;");
        if(!read)goto pop;jobject data=(*e)->CallObjectMethod(e,manager,read);if(!data||(*e)->ExceptionCheck(e))goto pop;
        jclass clip=(*e)->GetObjectClass(e,data);
        jmethodID count=(*e)->GetMethodID(e,clip,"getItemCount","()I"),item=(*e)->GetMethodID(e,clip,"getItemAt","(I)Landroid/content/ClipData$Item;");
        if(!count||!item||(*e)->CallIntMethod(e,data,count)<1||(*e)->ExceptionCheck(e))goto pop;
        jobject entry=(*e)->CallObjectMethod(e,data,item,0);if(!entry||(*e)->ExceptionCheck(e))goto pop;
        jclass ec=(*e)->GetObjectClass(e,entry);jmethodID text=(*e)->GetMethodID(e,ec,"getText","()Ljava/lang/CharSequence;");
        if(!text)goto pop;jobject chars=(*e)->CallObjectMethod(e,entry,text);if(!chars||(*e)->ExceptionCheck(e))goto pop;
        jclass cc=(*e)->GetObjectClass(e,chars);jmethodID stringify=(*e)->GetMethodID(e,cc,"toString","()Ljava/lang/String;");
        if(!stringify)goto pop;jstring value=(jstring)(*e)->CallObjectMethod(e,chars,stringify);if(!value||(*e)->ExceptionCheck(e))goto pop;
        if((*e)->GetStringUTFLength(e,value)>8192){snprintf(m->app->status,sizeof m->app->status,"Import blocked: clipboard code is too long.");ok=true;goto pop;}
        const char *str=(*e)->GetStringUTFChars(e,value,NULL);if(!str)goto pop;
        app_spell_clipboard_paste(m->app,m->app->editor_school,str);(*e)->ReleaseStringUTFChars(e,value,str);ok=true;
    }
pop:
    (*e)->PopLocalFrame(e,NULL);
finish:
    if((*e)->ExceptionCheck(e)){(*e)->ExceptionClear(e);ok=false;}
    if(!ok)snprintf(m->app->status,sizeof m->app->status,request==1?"Cannot copy this spell.":"Clipboard has no readable spell text.");
    if(attached)(*vm)->DetachCurrentThread(vm);
}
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
static void thermal_open(Mobile *m){
    m->thermal_status=-1;m->thermal_headroom=-1;
    AThermalManager *(*acquire)(void)=NULL;
    void *sym=dlsym(RTLD_DEFAULT,"AThermal_acquireManager");memcpy(&acquire,&sym,sizeof acquire);
    sym=dlsym(RTLD_DEFAULT,"AThermal_releaseManager");memcpy(&m->thermal_release,&sym,sizeof m->thermal_release);
    sym=dlsym(RTLD_DEFAULT,"AThermal_getCurrentThermalStatus");memcpy(&m->thermal_get,&sym,sizeof m->thermal_get);
    sym=dlsym(RTLD_DEFAULT,"AThermal_getThermalHeadroom");memcpy(&m->thermal_head,&sym,sizeof m->thermal_head);
    if(acquire&&m->thermal_release&&m->thermal_get)m->thermal=acquire();
    m->last_thermal=m->last_headroom=0;m->probe_valid=false;m->probe_count[0]=m->probe_count[1]=0;leaf_mobile_budget_reset(&m->budget);
}
static void thermal_sample(Mobile *m,double t){
    if(m->thermal&&t-m->last_thermal>=1.0){m->thermal_status=(int)m->thermal_get(m->thermal);m->last_thermal=t;}
    if(m->thermal&&m->thermal_head&&t-m->last_headroom>=10.0){
        float h=m->thermal_head(m->thermal,0);m->thermal_headroom=isfinite(h)&&h>0?h:-1;m->last_headroom=t;
    }
    m->app->renderer.thermal_status=m->thermal_status;m->app->renderer.thermal_headroom=m->thermal_headroom;
}
static float five_median(const float *a){
    float v[5];memcpy(v,a,sizeof v);for(int i=1;i<5;i++){float q=v[i];int j=i;while(j&&v[j-1]>q){v[j]=v[j-1];j--;}v[j]=q;}return v[2];
}
/* Device-specific selection, comparing both shaders only with the same
   stable camera, settled chunk set, pressure, and resolution. No
   assumptions from a desktop software renderer are used to pick Mali's
   sustained rendering path. */
static void shader_probe(Mobile *m,double t){
    Renderer *r=&m->app->renderer;
    if(r->mobile_shader_probe_done||!r->mobile_forward_program||!r->mobile_terrain_program||!r->gpu_timing||m->app->settings.graphics>1)return;
    bool steady=m->app->screen==PLAY&&m->app->chunk_uploads==0&&m->app->terrain_uploads==0&&
        vlen(m->app->game.hero.body.velocity)<.2f;
    bool same=m->probe_valid&&m->probe_level==r->mobile_pressure&&m->probe_resolution==r->mobile_resolution_tier&&m->probe_thermal==m->thermal_status&&
        vlen(vsub(r->eye,m->probe_eye))<.25f&&vdot(r->forward,m->probe_forward)>.998f;
    if(!steady||!same){
        m->probe_valid=steady;m->probe_since=t;m->probe_level=r->mobile_pressure;m->probe_resolution=r->mobile_resolution_tier;m->probe_thermal=m->thermal_status;
        m->probe_eye=r->eye;m->probe_forward=r->forward;m->probe_count[0]=m->probe_count[1]=0;m->probe_mode=0;r->mobile_shader_mode=0;m->probe_serial=r->gpu_serial;
        return;
    }
    if(t-m->probe_since<.55||r->gpu_serial==m->probe_serial)return;
    m->probe_serial=r->gpu_serial;
    unsigned k=m->probe_mode;
    if(r->gpu_variant!=k||r->gpu_phase_ms[1]<=0||m->probe_count[k]>=5)return;
    m->probe_values[k][m->probe_count[k]++]=r->gpu_phase_ms[1];
    if(m->probe_count[k]<5)return;
    if(k==0){m->probe_mode=1;r->mobile_shader_mode=1;m->probe_since=t;return;}
    float full=five_median(m->probe_values[0]),eco=five_median(m->probe_values[1]);
    /* Need a measurable gain to keep the texture-backed variant. */
    r->mobile_shader_mode=eco<full*.95f?1:0;r->mobile_shader_probe_done=true;
    LOG("Shader calibration: solid full %.2f ms eco %.2f ms selected %u",full,eco,r->mobile_shader_mode);
}
static void close_window(Mobile *m) {
    if (m->ready) {
        if(m->thermal&&m->thermal_release)m->thermal_release(m->thermal);m->thermal=NULL;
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
static bool android_reference_paint_read(void *context,const char *path,uint8_t *out,size_t n){
    AAsset *a=AAssetManager_open((AAssetManager*)context,path,AASSET_MODE_BUFFER);
    if(!a)return false;
    const void *buf=AAsset_getBuffer(a);bool ok=buf&&(size_t)AAsset_getLength(a)==n;
    if(ok)memcpy(out,buf,n);AAsset_close(a);return ok;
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
    renderer_reference_paint_load(&m->app->renderer,android_reference_paint_read,m->os->activity->assetManager);
    assets(m);
    app_start(m->app, STORY, TANUKI, 0);
    m->app->screen = TITLE;
    if(m->resume_saved)app_resume_autosave(m->app);
    m->app->settings.meter=true;
    touch_init(&m->touch);leaf_fixed_reset(&m->step);
    m->audio = calloc(1, sizeof *m->audio);
    if (m->audio && !mobile_audio_start(m->audio))
        LOG("Audio unavailable; continuing silently");
    thermal_open(m);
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
            touch_press(&m->touch, id, x, y, m->width, m->height, m->app->screen == PLAY&&!m->app->recovering_spell);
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
        while(leaf_fixed_take(&m.step,&step_input,&dt)){
            Screen previous=m.app->screen;
            app_update(m.app,&step_input,dt);
            mobile_spell_clipboard(&m);
            if((previous==PLAY)!=(m.app->screen==PLAY)){
                /* A finger captured before opening a modal must never steer
                   the hero after that modal has closed. */
                touch_init(&m.touch);leaf_fixed_reset(&m.step);break;
            }
        }
        m.app->frame_sim_ms=(float)((now()-sim_begin)*1000);
        if(elapsed>0){float fps=(float)(1/elapsed);m.app->fps=m.app->present_fps>0?.86f*m.app->present_fps+.14f*fps:fps;m.app->present_fps=m.app->fps;}
        if(m.app->quit){ANativeActivity_finish(os->activity);break;}
        double render_begin=now();thermal_sample(&m,render_begin);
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
        int thermal=m.thermal_status;if(m.thermal_headroom>=.9f&&thermal<2)thermal=2;
        r->mobile_pressure=leaf_mobile_budget_update(&m.budget,(float)elapsed,cost,r->gpu_time_ms,thermal,maximum>0&&m.app->screen==PLAY);
        shader_probe(&m,now());
        if(r->mobile_resolution_tier>maximum)r->mobile_resolution_tier=maximum;
        if(!maximum){r->mobile_resolution_tier=0;m.slow_frames=m.fast_frames=0;}
        else if(m.frame_cost>46){
            m.fast_frames=0;
            if(++m.slow_frames>=8){if(r->mobile_resolution_tier<maximum&&(m.app->settings.graphics==0||r->mobile_resolution_tier==0||m.frame_cost>80))r->mobile_resolution_tier++;m.slow_frames=0;}
        }else if(m.frame_cost<25){
            m.slow_frames=0;
            if(++m.fast_frames>=120){if(r->mobile_resolution_tier>0)r->mobile_resolution_tier--;m.fast_frames=0;}
        }else m.slow_frames=m.fast_frames=0;
        /* Avoid spending extra power drawing 60/90fps when the user chooses
           low-end/Performance mode; maintain a 30fps ceiling only if faster. */
        if(maximum&&m.app->screen==PLAY){double remain=1.0/30.0-(now()-sim_begin);if(remain>.001){struct timespec nap={.tv_sec=0,.tv_nsec=(long)(remain*1e9)};nanosleep(&nap,NULL);}}
    }
    close_window(&m);
}
