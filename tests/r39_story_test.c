#include "../Tanuki/story.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/magic.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {int route,stage,kind;float x,z;int rank,radius,rice,pots;} StoryStageCase;
#include "fixtures/r39_story.h"
typedef struct{int race,stage,page;const char *text;} DialogueCase;
#include "fixtures/r39_story_dialogue.h"
typedef struct {uint8_t route,stage,wave;Species species;float x,z;} StoryWavePoint;
#include "../Tanuki/r39_story.h"
static unsigned points;
static void approach(Game *g){g->hero.body.pos=pilgrimage_target(g,&g->pilgrimage);}
static void dialogue(Game *g){unsigned n=0;while(pilgrimage_dialogue(&g->pilgrimage)){assert(++n<8);assert(pilgrimage_interact(g,&g->pilgrimage));}}
static void battle(Game *g,int route){
    Pilgrimage *p=&g->pilgrimage;unsigned stage=p->stage;
    const float radius=route==2?(stage==2?5.f:8.5f):(stage==27?8.5f:12.f);
    Vec3 center=pilgrimage_target(g,p);g->hero.body.pos=vadd(center,V3(radius*.78f+.01f,0,0));
    pilgrimage_tick(g,p);assert(!p->started);approach(g);pilgrimage_tick(g,p);assert(p->started&&p->count);
    int coins=g->hero.coins,praise=g->deeds.praise;
    while(p->stage==stage&&!p->accomplished){
        int expected=0;for(size_t j=0;j<sizeof source_story_points/sizeof *source_story_points;j++){
            const StoryWavePoint *q=source_story_points+j;if(q->route!=route||q->stage!=stage||q->wave!=p->wave)continue;
            bool match=false;
            for(int k=0;k<g->creature_count;k++){
                Creature *c=g->creatures+k;if(c->alive&&c->seed==p->enemies[expected]){
                    assert(c->species==q->species&&fabsf(c->body.pos.x-q->x)<.001f&&fabsf(c->body.pos.z-q->z)<.001f);
                    c->alive=false;match=true;points++;break;
                }
            }
            assert(match);expected++;
        }
        assert(expected==p->count&&expected>0);
        pilgrimage_tick(g,p);assert(!p->count);g->time+=1.39f;pilgrimage_tick(g,p);assert(!p->count&&p->stage==stage&&!p->accomplished);
        g->time+=.02f;pilgrimage_tick(g,p);
    }
    assert(g->hero.coins==coins+(route==2?(stage==2?12:24):21));
    assert(g->deeds.praise==praise+(route==2?(stage==2?1:2):3));
}
static void campaign(Game *g,Terrain *t,int route){
    game_init(g,t,17031986,route?SERPENT:TANUKI,STORY);assert(t->reference_grid);
    pilgrimage_start(g,&g->pilgrimage);Pilgrimage *p=&g->pilgrimage;
    for(unsigned i=0;i<29;i++){
        const StoryStageCase *q=stage_cases+route*29+i;
        const PilgrimageStage *s=pilgrimage_current(p);assert(s&&p->stage==i);
        assert(fabsf(s->x-q->x)<.001f&&fabsf(s->z-q->z)<.001f);
        assert((int)s->action==(q->kind==4?PILGRIM_LIGHT:q->kind));
        approach(g);g->hero.hp=20;g->hero.ink=0;g->hero.rice=g->hero.pots=0;
        int coins=g->hero.coins,praise=g->deeds.praise;
        if(q->kind==0){assert(pilgrimage_interact(g,p));}
        else if(q->kind==3){battle(g,route);}
        else if(q->kind==4){assert(!p->props[0]);pilgrimage_tick(g,p);assert(!p->page);g->shrine_solved|=1;pilgrimage_tick(g,p);}
        else {const float offset[3][2]={{-3,-2},{4,1.5f},{1,5}};
            for(int k=0;k<3;k++){assert(p->props[k]);WorldObject *o=&g->objects[p->props[k]-1];assert(fabsf(o->body.pos.x-s->x-offset[k][0])<.001f&&fabsf(o->body.pos.z-s->z-offset[k][1])<.001f);if(k==2){pilgrimage_tick(g,p);assert(!p->page);}if(q->kind==1)o->radiance=1;else o->growth=1;}
            pilgrimage_tick(g,p);}
        assert(p->page&&p->stage==i+1&&pilgrimage_dialogue_stage(p)==s&&!strcmp(pilgrimage_dialogue_speaker(p),"Cho"));
        assert(g->hero.coins==coins+5+(q->kind==3?16:0)&&g->deeds.praise==praise+1+(q->kind==3?2:0));
        unsigned base=0;while(base<6&&s->lines[base])base++;
        unsigned extra=(i==2||i==6||i==12||i==21);assert(pilgrimage_dialogue_count(p)==base+extra);
        if(i==6){assert(game_save(g,"build/r39-story.tmp")&&game_load(g,t,"build/r39-story.tmp"));assert(p->stage==7&&p->page==1&&pilgrimage_dialogue_count(p)==base+extra);remove("build/r39-story.tmp");}
        dialogue(g);assert(p->stage==i+1&&g->hero.rank==q->rank&&g->hero.hp==100&&g->hero.ink==g->hero.max_ink);
        assert(g->hero.rice>=q->rice&&g->hero.pots>=q->pots);
        assert(g->hero.coins==coins+5+(q->kind==3?16:0)&&g->deeds.praise==praise+1+(q->kind==3?2:0));
        PilgrimagePigment zone;assert(pilgrimage_pigment_at(p,i,&zone)&&zone.radius==q->radius);
    }
    assert(p->finished);
}
static void witness(Game *g,Terrain *t,bool remember){
    game_init(g,t,17031986,TANUKI,STORY);assert(t->reference_grid);
    witness_start(g,&g->pilgrimage);Pilgrimage *p=&g->pilgrimage;
    assert(pilgrimage_witness_demo(p));approach(g);assert(pilgrimage_interact(g,p));assert(g->hero.rice>=3&&g->hero.pots>=3&&p->stage==1);
    assert(!strcmp(pilgrimage_dialogue_speaker(p),"Bell Echo"));assert(pilgrimage_interact(g,p)&&!strcmp(pilgrimage_dialogue_speaker(p),"Cho"));assert(pilgrimage_interact(g,p)&&!strcmp(pilgrimage_dialogue_speaker(p),"Poko"));dialogue(g);
    approach(g);assert(pilgrimage_interact(g,p));assert(landmarks_lore_found(g,38));dialogue(g);
    battle(g,2);assert(p->stage==3);approach(g);g->hero.hp=10;g->hero.ink=0;assert(pilgrimage_interact(g,p));assert(g->hero.hp==100&&g->hero.ink==g->hero.max_ink&&landmarks_lore_found(g,39));dialogue(g);
    battle(g,2);assert(p->stage==5);approach(g);assert(pilgrimage_interact(g,p)&&witness_choice_pending(p));
    int coins=g->hero.coins,praise=g->deeds.praise,trust=g->towns[0].trust;float ink=g->hero.max_ink;
    assert(witness_choose(g,p,remember)&&!witness_choose(g,p,!remember)&&p->finished&&p->stage==6&&pilgrimage_dialogue_is_story(p));assert(landmarks_lore_found(g,40));
    assert(g->hero.coins==coins+18&&g->deeds.praise==praise+1+(remember?3:0)&&g->towns[0].trust==trust);
    assert(g->hero.max_ink==ink+(remember?0:1));
    assert(game_save(g,"build/r39-story.tmp"));assert(game_load(g,t,"build/r39-story.tmp"));assert(p->ending==(remember?1:2)&&!witness_choose(g,p,!remember));dialogue(g);assert(p->finished);remove("build/r39-story.tmp");
}
static void accord(Game *g,Terrain *t){
    game_init(g,t,17031986,TANUKI,STORY);lantern_accord_start(g,&g->pilgrimage);Pilgrimage *p=&g->pilgrimage;
    approach(g);assert(pilgrimage_interact(g,p));assert(!strcmp(pilgrimage_dialogue_speaker(p),"Bunbuku")&&p->stage==0);
    dialogue(g);assert(p->stage==1&&g->hero.pots>=5);assert(!p->props[0]);g->shrine_solved|=1;pilgrimage_tick(g,p);assert(p->page&&pilgrimage_dialogue_is_story(p));dialogue(g);
    assert(p->stage==2);approach(g);pilgrimage_tick(g,p);assert(p->stage==2);landmarks_record_lore(g,28);pilgrimage_tick(g,p);assert(p->stage==3&&!p->page);
    int money=g->hero.coins,praise=g->deeds.praise;approach(g);assert(pilgrimage_interact(g,p));dialogue(g);assert(p->stage==4&&g->hero.coins==money+12&&g->deeds.praise==praise+2);
    approach(g);assert(pilgrimage_interact(g,p));dialogue(g);assert(p->stage==5);approach(g);pilgrimage_tick(g,p);assert(p->started&&p->count==2&&pilgrimage_dialogue_is_story(p));dialogue(g);
    money=g->hero.coins;praise=g->deeds.praise;
    for(int wave=0;wave<2;wave++){
        int expected=0;for(size_t j=0;j<sizeof source_story_points/sizeof *source_story_points;j++){
            const StoryWavePoint *q=source_story_points+j;if(q->route!=3||q->wave!=wave)continue;
            bool match=false;for(int k=0;k<g->creature_count;k++){
                Creature *c=&g->creatures[k];if(c->alive&&c->seed==p->enemies[expected]){assert(c->species==q->species&&fabsf(c->body.pos.x-q->x)<.001f&&fabsf(c->body.pos.z-q->z)<.001f);c->alive=false;match=true;points++;break;}}
            assert(match);expected++;
        }
        assert(expected==p->count);pilgrimage_tick(g,p);g->time+=1.41f;pilgrimage_tick(g,p);
    }
    assert(g->hero.coins==money+20&&g->deeds.praise==praise+2&&p->page);dialogue(g);assert(p->stage==6);
    money=g->hero.coins;praise=g->deeds.praise;approach(g);assert(pilgrimage_interact(g,p));dialogue(g);assert(p->finished&&g->hero.coins==money+30&&g->deeds.praise==praise+3);
}
int main(void){
    unsigned exact=0,adapted=0;
    for(unsigned i=0;i<sizeof narrative_cases/sizeof *narrative_cases;i++){
        const DialogueCase *q=narrative_cases+i;Pilgrimage p={.serpent=q->race,.source_mode=PILGRIMAGE_SOURCE};
        const PilgrimageStage *s=pilgrimage_stage_at(&p,q->stage);assert(s&&s->lines[q->page]);
        if(!strcmp(s->lines[q->page],q->text))exact++;
        else {assert((q->stage==0&&q->page==2)||(q->stage==4&&q->page==0));adapted++;}
    }
    printf("%u verbatim R39 narrative lines, %u intentional C spell-language adaptations.\n",exact,adapted);
    assert(exact==133&&adapted==4);
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    campaign(g,t,0);campaign(g,t,1);witness(g,t,true);witness(g,t,false);accord(g,t);
    printf("58 original campaign stages, 7 Accord stages, %u source wave placements, exact committed dialogue/rewards and both persistent witness endings.\n",points);
    free(g);free(t);reference_terrain_close();
}
