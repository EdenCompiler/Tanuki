#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/story.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/community.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void key(App*a,int k){Input in={0};in.pressed[k]=true;app_update(a,&in,1.f/60);}
static void interact(App*a){Input in={.interact=true};app_update(a,&in,1.f/60);}
static void click(App*a,int x,int y){Input in={.mx=x,.my=y,.click=true};app_update(a,&in,1.f/60);}
int main(void){
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 SDL_Window*w=SDL_CreateWindow("Story UI",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w);
 SDL_GLContext gl=SDL_GL_CreateContext(w);assert(gl);
 App*a=calloc(1,sizeof *a);assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-story-ui-save",false));
 assert(reference_terrain_open("assets/reference-terrain.ltg")&&reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
 app_start(a,STORY,TANUKI,0);a->low_end=true;a->settings.dialogue_speed=3;
 a->screen=CHARACTER_SELECT;a->selection=0;a->mode=STORY;a->launch_story_kind=1;key(a,KEY_ENTER);
 assert(a->screen==STORY_CARD);app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/story-intro-card.ppm"));
 for(int i=0;i<4;i++)key(a,KEY_ENTER);assert(a->screen==PLAY);
 key(a,KEY_J);assert(a->screen==JOURNAL&&a->journal_tab==JOURNAL_QUESTS);
 assert(journal_count(&a->game,NULL,JOURNAL_QUESTS)==29);app_render(a,1280,720);
 assert(renderer_capture(&a->renderer,"build/story-objective-journal.ppm"));key(a,KEY_ESC);
 a->game.hero.body.pos=pilgrimage_target(&a->game,&a->game.pilgrimage);camera_reset_game(&a->camera,&a->game);
 interact(a);assert(a->screen==PILGRIMAGE_DIALOGUE);assert(a->game.pilgrimage.stage==1);app_render(a,1280,720);
 assert(renderer_capture(&a->renderer,"build/story-cho-dialogue.ppm"));key(a,KEY_ESC);
 while(a->screen==PILGRIMAGE_DIALOGUE)key(a,KEY_ESC);
 assert(a->screen==PLAY);
 app_start(a,STORY,TANUKI,0);a->settings.dialogue_speed=3;int who=-1;
 for(int i=0;i<a->game.creature_count;i++)if(a->game.creatures[i].alive&&a->game.creatures[i].citizen&&!a->game.creatures[i].soldier&&a->game.creatures[i].town>=0){who=i;break;}
 /* Spawn roster if streaming hasn't exposed a resident yet. */
 if(who<0){community_spawn_resident(&a->game,0,0);for(int i=0;i<a->game.creature_count;i++)if(a->game.creatures[i].alive&&a->game.creatures[i].citizen&&!a->game.creatures[i].soldier&&a->game.creatures[i].town>=0){who=i;break;}}
 assert(who>=0);a->game.creatures[who].body.pos=V3(1050,terrain_height(&a->terrain,1050,850),850);a->game.hero.body.pos=vadd(a->game.creatures[who].body.pos,V3(1.4f,0,0));camera_reset_game(&a->camera,&a->game);
 interact(a);assert(a->screen==DIALOGUE);assert(a->resident_intro_count>0);
 for(int i=0;i<40&&a->resident_social_phase!=1;i++)key(a,KEY_ENTER);
 assert(a->resident_social_phase==1);app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/story-kindred-hub.ppm"));
 click(a,450,614);assert(a->resident_social_phase==2);
 key(a,KEY_ESC);assert(a->resident_social_phase==1);
 a->mobile=true;click(a,450,506);assert(a->resident_social_phase==3);
 key(a,KEY_ENTER);assert(a->resident_social_phase==1);
 key(a,KEY_ESC);assert(a->screen==PLAY);
 a->game.source_last_weaving_town=2;a->game.source_last_weaving_loss=-18;a->game.source_last_weaving_heat=28;
 a->game.source_last_weaving_until=a->game.time+5;a->game.towns[1].suspicion=28;a->game.source_suspicion_at[1]=a->game.time;
 app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/story-law-alert.ppm"));
 key(a,KEY_J);a->journal_tab=JOURNAL_REPUTATION;app_render(a,1280,720);assert(renderer_capture(&a->renderer,"build/story-reputation.ppm"));
 key(a,KEY_ESC);a->mobile=false;
 a->screen=CHARACTER_SELECT;a->selection=0;a->mode=STORY;a->launch_story_kind=2;key(a,KEY_ENTER);
 assert(a->screen==STORY_CARD&&a->story_card_kind==2);app_render(a,1280,720);
 assert(renderer_capture(&a->renderer,"build/story-accord-chapter.ppm"));
 app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(w);SDL_Quit();
 puts("Story UI: source chapter card, 29-item journal, committed Cho dialogue, resident hub, mobile response, law alert, reputation and cinematic Accord card passed.");return 0;
}
