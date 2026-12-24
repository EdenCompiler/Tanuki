#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/mod_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void key(App*a,int k){Input in={0};in.pressed[k]=true;app_update(a,&in,1.f/60);}
static void idle(App*a){Input in={0};app_update(a,&in,1.f/60);}
static void click(App*a,int x,int y){Input in={.mx=x,.my=y,.click=true};app_update(a,&in,1.f/60);}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window*w=SDL_CreateWindow("ModC 8 UI",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w);SDL_GLContext gl=SDL_GL_CreateContext(w);assert(gl);
    App*a=calloc(1,sizeof *a);assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-mod-api8-ui",false));
    char err[160];const char*source=
      "mod ui-demo { api = 8; story welcome { title = \"A choice\"; page start { text = \"Choose your gift.\"; "
      "choice yes { label = \"Take three mon\"; next = end; do gain(\"mon\", \"\", 3); } choice no { label = \"Decline\"; next = end; } } } "
      "lesson first { title = \"A new school\"; description = \"A test lesson\"; step wait { text = \"Stay in practice mode\"; mode = play; done elapsed 1; } } }";
    if(!mod_compile(a->mods,source,err)){fprintf(stderr,"%s\n",err);return 1;}
    app_start(a,STORY,TANUKI,12345);a->low_end=true;a->settings.dialogue_speed=3;int before=a->game.hero.coins;
    assert(mod_world_action(&a->game,"ui-demo","story","welcome","",0,a->game.hero.body.pos));idle(a);
    assert(a->screen==MOD_STORY);app_render(a,1280,720);key(a,KEY_ENTER);app_render(a,1280,720);
    assert(renderer_capture(&a->renderer,"build/mod-api8-story.ppm"));click(a,400,449);assert(a->screen==PLAY&&a->game.hero.coins==before+3);
    a->mode=TRAINING;a->screen=LESSON_SELECT;key(a,KEY_TAB);assert(a->screen==MOD_LESSON_SELECT);
    app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/mod-api8-lessons.ppm"));
    click(a,450,155);assert(a->screen==CHARACTER_SELECT&&!strcmp(a->selected_mod_lesson,"ui-demo.first"));
    key(a,KEY_ENTER);assert(a->screen==PLAY&&a->game.mode==TRAINING&&a->training.custom);
    a->mobile=true;app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/mod-api8-coach.ppm"));
    for(int i=0;i<90;i++)idle(a);assert(a->training.finished&&mod_lesson_completed(&a->game.mod_lessons,"ui-demo.first"));
    app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(w);SDL_Quit();remove("/tmp/tanuki-mod-api8-ui");puts("ModC 8 actual game UI: story choice commits reward, registered lesson selection and mobile coach completion passed.");return 0;
}
