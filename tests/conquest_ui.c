#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/conquest.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void click(App *a,int x,int y){Input in={.mx=x,.my=y,.click=true};app_update(a,&in,1.f/60);}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *w=SDL_CreateWindow("Fortress UI",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w);
    SDL_GLContext gl=SDL_GL_CreateContext(w);assert(gl);
    App *a=calloc(1,sizeof *a);assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-conquest-ui-save",false));
    app_start(a,SANDBOX,TANUKI,0);a->low_end=true;
    int site=TOWN_COUNT;Game *g=&a->game;assert(g->conquest.enabled);
    g->hero.body.pos=conquest_marker(g,site);
    camera_reset_game(&a->camera,g);
    app_render(a,1280,720);
    assert(renderer_capture(&a->renderer,"build/conquest-world.ppm"));
    Input interact={.interact=true};app_update(a,&interact,1.f/60);
    assert(a->screen==FORTRESS_MENU&&a->visiting_fortress==site);
    app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/conquest-council.ppm"));
    click(a,500,343);
    assert(g->conquest.sites[site].challenger&&g->conquest.pledge==g->conquest.sites[site].challenger);
    app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/conquest-active.ppm"));
    click(a,500,568);assert(a->screen==PLAY);
    /* Mobile uses the same hitboxes and actual touch-driven click path. */
    a->mobile=true;g->hero.body.pos=conquest_marker(g,site);
    app_update(a,&interact,1.f/60);assert(a->screen==FORTRESS_MENU);
    app_render(a,1280,720);click(a,500,523);assert(!g->conquest.pledge);
    click(a,500,568);assert(a->screen==PLAY);
    app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(w);SDL_Quit();
    puts("Fortress UI: desktop and mobile interaction, council choices and actual rendering passed.");return 0;
}
