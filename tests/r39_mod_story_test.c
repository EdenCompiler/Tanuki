#include "../Tanuki/mod_api.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int cleared;const char*speaker,*text;bool shop;} WickCase;
#include "fixtures/r39_mod_story.h"
static void check(bool ok,const char*err){if(!ok){fprintf(stderr,"%s\n",err);abort();}}
static const char*script=
 "mod moon { api = 8; author = \"Dev\"; license = \"MIT\"; "
 "creature dancer { species = tanuki; name = \"Dancer\"; at = (5,0,8); hostile = false; } "
 "conversation branching { title = \"The Dancer\"; actor = dancer; do flag(\"visited\", \"\", 1); "
 "page choicepage { entry = true; when (\"hero.mon\", ge, 3); text = \"Choose a gift.\"; "
 "choice buy { label = \"Buy\"; next = thanks; do gain(\"mon\", \"\", -3); } "
 "choice secret { label = \"Secret\"; next = thanks; when (\"flag.unlocked\", eq, 1); } "
 "choice no { label = \"No\"; next = end; } } "
 "page poor { entry = true; text = \"Come back later.\"; next = end; } "
 "page thanks { text = \"Thank you.\"; next = end; do set(\"self\", \"custom-gift\", 1); shop = true; } } "
 "story afterword { title = \"Afterword\"; page first { text = \"One.\"; } page next { text = \"Two.\"; } } "
 "story broken { title = \"Bad cost\"; do gain(\"mon\", \"\", 1); page finish { text = \"This will fail.\"; do spend(\"ink\", \"\", 999); } } }";
static uint32_t hash(const char*kind,const char*id){uint32_t h=2166136261u;for(;*kind;kind++)h=(h^(unsigned char)*kind)*16777619u;for(;*id;id++)h=(h^(unsigned char)*id)*16777619u;return h?h:1;}
static float flag(Game*g,const char*ns,const char*key){float v=0;assert(mod_world_flag(g,ns,key,&v));return v;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    ModRegistry*r=calloc(1,sizeof*r);Game*g=calloc(1,sizeof*g),*load=calloc(1,sizeof*load);Terrain*t=calloc(1,sizeof*t),*t2=calloc(1,sizeof*t2);assert(r&&g&&load&&t&&t2);
    char err[160]={0};check(mod_load_file(r,"mods/lantern-moth/mod.mc",err),err);check(mod_compile(r,script,err),err);
    game_init(g,t,0,TANUKI,STORY);mod_apply(r,g);
    uint32_t active=3;ModStoryState*s=&g->mod_story;ModStoryView v;
    /* Actual source story opened by the same public effect queue. */
    assert(mod_world_action(g,"lantern-moth","story","wisp-ring","",0,V3(0,0,0)));
    assert(mod_story_poll(&r->stories,active,g,s));assert(mod_story_view(&r->stories,active,g,s,&v));
    for(unsigned i=0;i<sizeof wisp_pages/sizeof*wisp_pages;i++){assert(!v.conversation&&!strcmp(v.title,"The Wisp Ring")&&!strcmp(v.text,wisp_pages[i]));ModStoryResult res=mod_story_advance(&r->stories,active,g,s,-1);if(i+1<sizeof wisp_pages/sizeof*wisp_pages){assert(res==MOD_STORY_NEXT);assert(mod_story_view(&r->stories,active,g,s,&v));}else assert(res==MOD_STORY_CLOSED);}
    assert(!mod_story_poll(&r->stories,active,g,s));
    /* Actual original Lisp callback's two possible world states. */
    ModWorldEntity wick;assert(mod_world_entity(g,"lantern-moth.wick",&wick));g->hero.body.pos=wick.position;
    for(unsigned i=0;i<sizeof wick_cases/sizeof*wick_cases;i++){const WickCase*c=wick_cases+i;assert(mod_world_action(g,"lantern-moth","flag","cleared-wisp-ring","",c->cleared,wick.position));assert(mod_story_begin_near(&r->stories,active,g,s,3.4f));assert(mod_story_view(&r->stories,active,g,s,&v));assert(v.conversation&&!strcmp(v.speaker,c->speaker)&&!strcmp(v.text,c->text)&&v.shop==c->shop);assert(mod_story_advance(&r->stories,active,g,s,-1)==MOD_STORY_SHOP);}
    /* Encounter itself queues the original intro and publishes the flag on the
       final turn, rather than relying on a separately hardcoded story trigger. */
    assert(mod_world_action(g,"lantern-moth","flag","cleared-wisp-ring","",0,wick.position));
    g->completed_mod_quests[60]=hash("region","lantern-moth.moth-meadow");
    g->completed_mod_quests[61]=hash("","lantern-moth.moth-meadow-restored");
    g->hero.body.pos=V3(-56,0,-24);uint32_t encounter_key=hash("encounter","lantern-moth.wisp-ring");
    mod_step(r,g);assert(mod_story_poll(&r->stories,active,g,s));assert(mod_story_view(&r->stories,active,g,s,&v)&&!strcmp(v.text,wisp_pages[0]));
    assert(mod_story_advance(&r->stories,active,g,s,-1)==MOD_STORY_NEXT&&mod_story_advance(&r->stories,active,g,s,-1)==MOD_STORY_CLOSED);
    for(int wave=0;wave<2;wave++){unsigned count=0;for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].mod_actor==encounter_key){g->creatures[i].alive=false;count++;}assert(count==(wave?5u:3u));mod_step(r,g);}
    assert(flag(g,"lantern-moth","cleared-wisp-ring")==1&&!mod_story_poll(&r->stories,active,g,s));
    /* Branches, dynamic choice visibility, pending costs and NPC effect timing. */
    ModWorldEntity dancer;assert(mod_world_entity(g,"moon.dancer",&dancer));g->hero.body.pos=dancer.position;g->hero.coins=5;
    assert(mod_story_begin_near(&r->stories,active,g,s,3.4f));assert(mod_story_view(&r->stories,active,g,s,&v)&&v.nchoices==2&&!strcmp(v.choice[0],"Buy")&&!strcmp(v.choice[1],"No"));
    assert(flag(g,"moon","visited")==0);assert(mod_story_advance(&r->stories,active,g,s,2)==MOD_STORY_REJECTED);
    assert(mod_story_advance(&r->stories,active,g,s,0)==MOD_STORY_NEXT&&g->hero.coins==5);
    assert(mod_story_state_valid(s)&&game_save(g,"/tmp/r39-mod-story.sav")&&game_load(load,t2,"/tmp/r39-mod-story.sav"));
    s=&load->mod_story;assert(mod_story_view(&r->stories,active,load,s,&v)&&!strcmp(v.text,"Thank you."));
    assert(mod_story_advance(&r->stories,active,load,s,-1)==MOD_STORY_SHOP&&load->hero.coins==2&&flag(load,"moon","visited")==1);
    float custom=0;assert(mod_world_query(load,"moon","moon.dancer","custom-gift",&custom)&&custom==1);
    assert(mod_story_begin_near(&r->stories,active,load,s,3.4f));assert(mod_story_view(&r->stories,active,load,s,&v)&&!strcmp(v.text,"Come back later."));
    assert(mod_story_dismiss(&r->stories,active,load,s)==MOD_STORY_CLOSED);
    assert(mod_story_begin(&r->stories,active,load,s,"moon.broken"));int money=load->hero.coins;assert(mod_story_advance(&r->stories,active,load,s,-1)==MOD_STORY_REJECTED&&load->hero.coins==money&&s->active);mod_story_cancel(s);
    assert(mod_world_action(load,"moon","story","afterword","",0,V3(0,0,0)));
    assert(mod_story_poll(&r->stories,active,load,s));assert(mod_story_view(&r->stories,active,load,s,&v)&&!strcmp(v.text,"One."));
    assert(mod_story_dismiss(&r->stories,active,load,s)==MOD_STORY_CLOSED&&!mod_story_poll(&r->stories,active,load,s));
    int old=r->count;assert(!mod_compile(r,"mod bad { api = 8; story unfinished { title = \"Bad\"; page a { text = \"Bad\"; next = missing; } } }",err));assert(r->count==old);
    remove("/tmp/r39-mod-story.sav");free(r);free(g);free(load);free(t);free(t2);reference_scenery_close();reference_terrain_close();
    puts("R39 2 exact Wisp Ring story cards, 2 exact conditional Old Wick dialogues, transactional branches, persistent page/callbacks, queue and rejection passed.");return 0;
}
