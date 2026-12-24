#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/resident_mind.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/life.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t seed;int strength;} Contact;
typedef struct {int turn;uint32_t seed;float x,z;int activity;uint32_t friend;Contact contacts[5];} SocialSample;
typedef struct {uint32_t id;Species species;float time;int near;float age,hunger,thirst;int migration;float px,pz;int memory,state,social;float gx,gz;} WildSample;
typedef struct {int kind;float time;uint32_t id;Species species;uint32_t qid;Species qspecies;uint32_t rid;Species rspecies;float qd,rd,age,hunger;int state,social;uint32_t target;float gx,gz;} GroupSample;
#include "fixtures/r39_intelligence.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
typedef struct {ResidentLife *life;ResidentMind *mind;Vec3 *pos;Creature *active;} Person;
static Person person(Game *g,uint32_t seed){
    for(int k=0;k<g->creature_count;k++)if(life_record(g,&g->creatures[k])&&g->creatures[k].seed==seed)
        return (Person){&g->life[k],&g->resident_minds[k],&g->creatures[k].body.pos,&g->creatures[k]};
    for(int k=0;k<g->cold_count;k++)if(g->cold_people[k].life.live&&g->cold_people[k].life.seed==seed)
        return (Person){&g->cold_people[k].life,&g->cold_people[k].mind,&g->cold_people[k].pos,NULL};
    return (Person){0};
}
static uint32_t seed_for_id(Game *g,uint32_t id){
    if(!id)return 0;
    for(int k=0;k<g->creature_count;k++)if(life_record(g,&g->creatures[k])&&g->life[k].id==id)return g->creatures[k].seed;
    for(int k=0;k<g->cold_count;k++)if(g->cold_people[k].life.live&&g->cold_people[k].life.id==id)return g->cold_people[k].life.seed;
    return 0;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    /* Layout must remain binary-compatible with v44 saves. */
    assert(sizeof(ResidentMind)==180&&sizeof(WildlifeMind)==168);
    Habitat base[HABITAT_COUNT];memcpy(base,g->ecology.habitats,sizeof base);
    unsigned bad=0,matched=0,friend_checked=0;uint32_t cold_seed=social_samples[0].seed;
    for(unsigned start=0;start<COUNT(social_samples);){
        int turn=social_samples[start].turn;unsigned end=start;while(end<COUNT(social_samples)&&social_samples[end].turn==turn)end++;
        g->time=(turn+1)*20.f;
        if(turn==12){
            Person a=person(g,cold_seed);assert(a.active);Creature *c=a.active;
            ColdCitizen *p=&g->cold_people[g->cold_count++];*p=(ColdCitizen){.life=*a.life,.mind=*a.mind,.pos=c->body.pos,
                .town=c->town,.role=c->role,.name_key=c->name_key,.species=c->species,.temperament=c->temperament,.home=g->households[c-g->creatures].home};
            c->alive=false;
        }
        for(unsigned i=start;i<end;i++){
            const SocialSample *a=&social_samples[i];Person p=person(g,a->seed);assert(p.life);
            *p.pos=V3(a->x,0,a->z);if(p.mind->id!=p.life->id)*p.mind=(ResidentMind){.id=p.life->id};
            p.mind->activity=a->activity;p.mind->activity_valid=1;
        }
        resident_reference_minds_tick(g);
        for(unsigned i=start;i<end;i++){
            const SocialSample *a=&social_samples[i];Person p=person(g,a->seed);bool ok=true;
            for(int k=0;k<5;k++)if(seed_for_id(g,p.mind->contacts[k].id)!=a->contacts[k].seed||p.mind->contacts[k].strength!=a->contacts[k].strength)ok=false;
            if(p.active&&(!a->friend||person(g,a->friend).active)){
                const Creature *f=resident_friend(g,p.active);if((f?f->seed:0)!=a->friend)ok=false;friend_checked++;
            }
            bad+=!ok;matched+=ok;
            if(!ok&&bad<12)fprintf(stderr,"social turn %d seed %u first %u/%u strength %d/%d\n",turn,a->seed,
                seed_for_id(g,p.mind->contacts[0].id),a->contacts[0].seed,p.mind->contacts[0].strength,a->contacts[0].strength);
        }
        start=end;
    }
    printf("Source social meetings, bounded contact order and strengths: %u/%zu; %u active friend queries.\n",matched,COUNT(social_samples),friend_checked);
    matched=0;g->creature_count=1;g->cold_count=0;
    for(unsigned i=0;i<COUNT(wild_samples);i++){
        const WildSample *a=&wild_samples[i];g->time=a->time;g->hero.body.pos=V3(a->px,0,a->pz);
        memcpy(g->ecology.habitats,base,sizeof base);Creature *c=&g->creatures[0];
        *c=(Creature){.seed=42,.species=a->species,.alive=true,.habitat=1,.migration=a->migration,.age=a->age,
            .hunger=a->hunger,.thirst=a->thirst,.eco_health=4,.eco_parent=-1,.eco_target=-1,.body.pos=base[0].center};
        WildlifeMind *m=&g->wildlife_minds[0];*m=(WildlifeMind){.seed=42,.source_id=a->id};
        if(a->memory)m->memories[0]=(WildlifeMemory){vadd(c->body.pos,V3(2,0,1)),1,g->time+100,a->memory};
        ecology_reference_decide(g,c,a->near);
        bool ok=c->eco_state==a->state&&m->social==a->social&&fabsf(c->eco_goal.x-a->gx)<.025f&&fabsf(c->eco_goal.z-a->gz)<.025f;
        bad+=!ok;matched+=ok;
        if(!ok&&bad<16)fprintf(stderr,"wild %u %d state %u/%d social %u/%d goal %.3f %.3f / %.3f %.3f\n",i,a->species,c->eco_state,a->state,m->social,a->social,c->eco_goal.x,c->eco_goal.z,a->gx,a->gz);
    }
    printf("Wildlife independent decisions: %u/%zu source cases.\n",matched,COUNT(wild_samples));
    matched=0;g->creature_count=3;
    for(unsigned i=0;i<COUNT(group_samples);i++){
        const GroupSample *a=&group_samples[i];g->time=a->time;Vec3 p=base[0].center;
        g->hero.body.pos=vadd(p,V3(90,0,0));memcpy(g->ecology.habitats,base,sizeof base);
        uint32_t ids[]={a->id,a->qid,a->rid};Species species[]={a->species,a->qspecies,a->rspecies};
        Vec3 positions[]={p,vadd(p,V3(a->qd,0,0)),vadd(p,V3(a->rd,0,1))};
        for(int j=0;j<3;j++){
            g->creatures[j]=(Creature){.seed=42+j,.species=species[j],.alive=true,.habitat=1,.age=j?300:a->age,
                .hunger=j?2:a->hunger,.thirst=2,.eco_health=j==2&&(a->kind==4||a->kind==5)?1:4,
                .eco_parent=-1,.eco_target=-1,.body.pos=positions[j]};
            g->wildlife_minds[j]=(WildlifeMind){.seed=42+j,.source_id=ids[j]};
        }
        if(a->kind==1){g->wildlife_minds[1].alarm_point=vadd(p,V3(3,0,2));g->wildlife_minds[1].alarm_until=g->time+4;}
        if(a->kind==3){g->creatures[1].eco_state=4;g->creatures[1].eco_target=2;g->creatures[1].eco_target_seed=44;}
        if(a->kind==6){g->creatures[0].eco_parent=1;g->creatures[0].eco_parent_seed=43;}
        Creature *c=&g->creatures[0];ecology_reference_decide(g,c,false);
        uint32_t target=c->eco_target>=0?ids[c->eco_target]:0;
        bool ok=c->eco_state==a->state&&g->wildlife_minds[0].social==a->social&&target==a->target&&
            fabsf(c->eco_goal.x-a->gx)<.025f&&fabsf(c->eco_goal.z-a->gz)<.025f;
        bad+=!ok;matched+=ok;
        if(!ok&&bad<20)fprintf(stderr,"group %u kind %d state %u/%d social %u/%d target %u/%u goal %.3f %.3f / %.3f %.3f\n",i,a->kind,c->eco_state,a->state,g->wildlife_minds[0].social,a->social,target,a->target,c->eco_goal.x,c->eco_goal.z,a->gx,a->gz);
    }
    printf("Wildlife group decisions, alarms, hunts, packs and parent following: %u/%zu.\n",matched,COUNT(group_samples));
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
