#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void key(App *a,int k) {Input i={0};i.pressed[k]=true;app_update(a,&i,1.f/60);}
static void click(App *a,int x,int y) {Input i={.click=true,.mx=x,.my=y};app_update(a,&i,1.f/60);}
static void image(App *a,const char *f) {app_render(a,1280,720);if(f) assert(renderer_capture(&a->renderer,f));}
int main(int argc,char **argv) {
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *win=SDL_CreateWindow("Atlas tree",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(win);
    SDL_GLContext gl=SDL_GL_CreateContext(win);
    assert(gl);
    App *a=calloc(1,sizeof *a);
    assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-atlas-save.dat",false));
    app_start(a,SANDBOX,TANUKI,12345678);
    a->low_end=true;a->settings.hud=1;
    image(a,argc>1?argv[1]:NULL);
    click(a,1148,127);assert(a->screen==MAP);
    image(a,argc>2?argv[2]:NULL);
    click(a,371,346);assert(a->screen==PLAY&&a->game.hero.body.pos.z>130);
    key(a,KEY_M);assert(a->screen==MAP);
    key(a,KEY_ESC);assert(a->screen==PLAY);
    key(a,KEY_F1);assert(a->screen==GRIMOIRE);
    click(a,1070,660);assert(a->screen==SKILLS);
    image(a,argc>3?argv[3]:NULL);
    School initial=a->game.hero.school; key(a,KEY_TAB);
    assert(a->pattern_index==LOOM&&a->game.hero.school==initial);
    click(a,640,382);assert(a->selection==3);
    key(a,KEY_ENTER);assert(a->game.hero.skill_tier[LOOM][1]==1&&a->game.hero.school==LOOM);
    key(a,KEY_UP);assert(a->selection==4);
    click(a,900,660);assert(a->game.hero.skill_tier[LOOM][1]==2);
    image(a,argc>4?argv[4]:NULL);
    key(a,KEY_ESC);assert(a->screen==COMPENDIUM);
    app_start(a,STORY,TANUKI,12345678);
    a->game.creature_count=0;
    a->game.shrine_solved=1u;
    key(a,KEY_M);assert(a->screen==MAP);
    key(a,KEY_DOWN);assert(a->selection==1);
    key(a,KEY_ENTER);assert(a->screen==PLAY&&a->game.hero.body.pos.x==-30&&a->game.hero.body.pos.z==18);
    app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(win);SDL_Quit();
    puts("Native atlas/skill UI: circular terrain, north-up creative click, restored waystone, preview, both trees, click and keyboard purchase.");
}
