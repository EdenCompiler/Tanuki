/* SDL/GL regression fixture for context overlays and shared input hitboxes. */
#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/hud_state.h"
#include "../Tanuki/gear.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void key(App *a, int k) {
    Input in = {0};
    in.pressed[k] = true;
    app_update(a,&in,1.f/60);
}
static void click(App *a,int x,int y) {
    Input in={.mx=x,.my=y,.click=true};
    app_update(a,&in,1.f/60);
}
static void draw(App *a,const char *f) {
    app_render(a,1280,720);
    if(f) assert(renderer_capture(&a->renderer,f));
}
int main(int argc,char **argv) {
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *win=SDL_CreateWindow("HUD regression",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(win);
    SDL_GLContext gl=SDL_GL_CreateContext(win);
    assert(gl);
    App *a=calloc(1,sizeof *a);
    assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-hud-ui-save",false));
    app_start(a,STORY,TANUKI,12345678);
    a->settings.hud=1;
    a->settings.hud_detail=0;
    a->settings.minimap=true;
    a->low_end=true;
    draw(a,argc>1?argv[1]:NULL);
    assert(!a->renderer.blighted); /* Original living world is initially restored. */
    a->classic_visual_reference=true;draw(a,NULL);assert(a->renderer.blighted);
    a->classic_visual_reference=false;
    click(a,1148,126);assert(a->screen==MAP);
    key(a,KEY_M);assert(a->screen==PLAY);
    click(a,382,682);assert(a->screen==CONTROLS);
    click(a,501,161);assert(a->screen==CONTROLS); /* No accidental close on body clicks. */
    draw(a,argc>2?argv[2]:NULL);
    click(a,624,640);assert(a->screen==PLAY);
    click(a,901,684);assert(a->screen==INVENTORY);
    key(a,KEY_ESC);assert(a->screen==PLAY);
    /* Native mapping uses the original source readout and actual input,
       not an isolated draw-only fixture. Existing internal HP is normalized. */
    int hp,cap,day,hour,minute;char label[32];Vec3 goal;
    hud_health(&a->game,&hp,&cap);assert(hp==8&&cap==8);
    hud_life_clock(150,&day,&hour,&minute);assert(day==2&&hour==6&&minute==0);
    assert(hud_living_world(&a->game,false)&&!hud_has_goal(&a->game,&goal));
    hud_spell_label(&a->game,0,label);assert(!strcmp(label,"Light clause"));
    hud_spell_label(&a->game,1,label);assert(!strcmp(label,"R3 Bloom"));
    hud_spell_label(&a->game,2,label);assert(!strcmp(label,"Wind Jet"));
    key(a,KEY_E);assert(a->screen==GRIMOIRE);key(a,KEY_ESC);assert(a->screen==PLAY);
    key(a,KEY_F1);assert(a->screen==GRIMOIRE&&strstr(a->source,"nearest-lantern"));
    key(a,KEY_ESC);assert(a->screen==PLAY);
    int old_range=a->settings.minimap_range;key(a,KEY_B);assert(a->settings.minimap_range==(old_range+1)%3);
    a->game.hero.hp=50;int rice=a->game.hero.rice;key(a,KEY_Q);assert(a->game.hero.rice==rice-1&&a->game.hero.hp>50&&!a->cast_pending);
    key(a,KEY_1);assert(a->cast_pending&&strstr(a->queued_source,"nearest-lantern"));
    Input still={0};for(int j=0;j<80;j++)app_update(a,&still,1.f/60);
    assert(a->game.deeds.casts>0);
    key(a,KEY_F9);assert(a->screen==CONTROLS);
    key(a,KEY_ESC);assert(a->screen==PLAY);
    printf("Source HUD: E editor, F1 book recall, Q rice, B map, 1 instant slot, F9 help; living world has no goal.\n");

    a->training_lesson=2;
    app_start(a,TRAINING,TANUKI,0);
    a->settings.hud=1;
    a->low_end=true;
    a->game.hero.body.pos=V3(0,terrain_height(&a->terrain,0,3),3);
    Input idle={0};
    for(int i=0;i<42;++i) app_update(a,&idle,1.f/60);
    key(a,KEY_F1);
    for(int i=0;i<42;++i) app_update(a,&idle,1.f/60);
    assert(a->screen==GRIMOIRE&&training_step(&a->training)->recipe);
    Input typed={0};
    snprintf(typed.text,sizeof typed.text,"inscribe ");
    a->source[0]=0;a->caret=0;
    app_update(a,&typed,1.f/60);
    draw(a,argc>3?argv[3]:NULL);
    key(a,KEY_F1);
    for(int i=0;i<43;++i) app_update(a,&idle,1.f/60);
    assert(a->training.index>=3);
    app_start(a,WAVES,TANUKI,37);a->settings.hud=2;a->settings.hud_detail=0;a->low_end=true;
    trial_start(&a->game,TRIAL_SIEGE,TRIAL_NORMAL,1);
    for(int i=0;i<150;i++)app_update(a,&idle,1.f/60);
    assert(a->game.trial.phase==TRIAL_FIGHT);
    draw(a,NULL);a->game.hero.hp=70;
    unsigned casts=a->game.duel_stats.casts;
    click(a,232+3*165+40,630);
    for(int i=0;i<45;i++)app_update(a,&idle,1.f/60);
    assert(a->game.duel_stats.casts>casts);
    click(a,1100,625);assert(a->screen==GRIMOIRE);key(a,KEY_ESC);assert(a->screen==PLAY);
    click(a,1203,625);assert(a->screen==SPELL_ARCHIVE);
    key(a,KEY_ESC);assert(a->screen==PLAY);
    click(a,1120,655);assert(a->screen==PAUSE);
        app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(win);SDL_Quit();
    puts("Native HUD: atlas click, grouped controls and Back, inventory quick link, shared training recipe coach.");
}
