/* Capture actual UI entry points in the native renderer at 960x540.
   This is an executable visual audit, never a mocked UI drawing. */
#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/community.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void shot(App *a,const char *dir,const char *name){
    char p[1024];snprintf(p,sizeof p,"%s/%s.png",dir,name);
    app_render(a,960,540);assert(renderer_capture(&a->renderer,p));
    printf("CAPTURED %s\n",name);fflush(stdout);
}
int main(int argc,char **argv){
    assert(argc==2&&SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *win=SDL_CreateWindow("UI parity",0,0,960,540,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(win);SDL_GLContext gl=SDL_GL_CreateContext(win);assert(gl);
    App *a=calloc(1,sizeof *a);assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-parity-save",false));
    a->low_end=true;a->selection=0;a->screen=TITLE;shot(a,argv[1],"title");
    a->screen=OPTIONS;shot(a,argv[1],"settings");
    app_start(a,STORY,TANUKI,12345678);a->classic_visual_reference=true;a->low_end=true;a->settings.minimap=true;a->settings.hud_detail=0;
    a->screen=PLAY;a->settings.hud=1;shot(a,argv[1],"exploration");
    assert(a->renderer.blighted&&a->renderer.zone_count==0);
    a->game.shrine_solved=1;shot(a,argv[1],"restored-shrine");
    assert(a->renderer.zone_count==1&&a->renderer.pigment_zones[0][2]>30);
    a->game.shrine_solved=0;
    a->settings.hud=2;shot(a,argv[1],"combat");
    a->settings.hud=3;shot(a,argv[1],"programmer");
    a->settings.hud=1;a->screen=PAUSE;a->selection=0;shot(a,argv[1],"pause");
    a->screen=SPELL_ARCHIVE;shot(a,argv[1],"grimoire");
    a->screen=GRIMOIRE;Input idle={0};for(int k=0;k<45;++k)app_update(a,&idle,1.f/60);shot(a,argv[1],"workbench");
    app_editor_paste(a,MANDALA,"");shot(a,argv[1],"scribe-empty");
    app_editor_paste(a,MANDALA,"inscribe Lantern\nradiance of nearest-lantern becomes 1");shot(a,argv[1],"scribe-edit");
    app_editor_paste(a,MANDALA,"inscribe Judgment\nwhen health of nearest-foe below 6\n  health of nearest-foe falls by 5\notherwise\n  shelter 1\nend");shot(a,argv[1],"scribe-condition");
    app_editor_paste(a,MANDALA,"radiance of nearest-lantern ");shot(a,argv[1],"scribe-choices");
    app_editor_paste(a,LOOM,"warp 2 2 2\nthread wind\nform disc\nflow orbit 3\nhold 4\nbind");shot(a,argv[1],"loom-edit");
    app_editor_paste(a,LOOM,"warp 2 2 2\nthread ");shot(a,argv[1],"loom-operands");
    Input test={0};test.down[KEY_CTRL]=true;test.pressed[KEY_T]=true;
    app_editor_paste(a,LOOM,spell_recipe(LOOM,0));app_update(a,&test,1.f/60);shot(a,argv[1],"loom-trial");
    a->screen=INVENTORY;shot(a,argv[1],"satchel");
    a->screen=JOURNAL;shot(a,argv[1],"journal");
    a->screen=MODS;a->selection=0;for(int k=0;k<a->mods->count;k++)if(!strcmp(a->mods->mods[k].id,"lantern-moth"))a->selection=k;shot(a,argv[1],"mods");
    a->screen=SKILLS;a->pattern_index=MANDALA;a->selection=0;a->game.mode=SANDBOX;shot(a,argv[1],"skill-tree");a->game.mode=STORY;
    a->screen=MARKET;a->visiting_town=0;a->market_buy=true;a->selection=0;a->game.hero.coins=0;a->game.notice_time=0;a->game.towns[0].trust=0;shot(a,argv[1],"market");
    a->game.hero.coins=20;shot(a,argv[1],"market-buy");
    Input trade={0};trade.pressed[KEY_ENTER]=true;app_update(a,&trade,1.f/60);
    assert(market_held(&a->game,TRADE_MOTH)==1);
    trade=(Input){.click=true,.mx=380,.my=126};app_update(a,&trade,1.f/60);assert(!a->market_buy);shot(a,argv[1],"market-sell");
    trade=(Input){.click=true,.mx=690,.my=430};app_update(a,&trade,1.f/60);
    assert(market_held(&a->game,TRADE_MOTH)==0);
    a->screen=OUTFIT;a->selection=0;
    Input open={0};open.pressed[KEY_RIGHT]=true;app_update(a,&open,1.f/60);assert(a->screen==WARDROBE);
    for(int k=0;k<30;k++)app_update(a,&idle,1.f/60);
    shot(a,argv[1],"wardrobe");
    open=(Input){0};open.pressed[KEY_ESC]=true;app_update(a,&open,1.f/60);assert(a->screen==OUTFIT);
    a->screen=DIALOGUE;a->training_talk=false;a->selection=0;
    for(int k=0;k<a->game.creature_count;k++)if(a->game.creatures[k].alive&&a->game.creatures[k].town>=0&&!a->game.creatures[k].hostile){a->talking_to=k;break;}
    snprintf(a->dialogue,sizeof a->dialogue,"Welcome, traveler. Our lanterns are lit with the small magics of this valley.");
    a->dialogue_reveal=60;shot(a,argv[1],"dialogue");
    a->dialogue_reveal=200;shot(a,argv[1],"social");
    app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(win);SDL_Quit();
}
