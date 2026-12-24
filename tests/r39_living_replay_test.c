#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/community.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/village_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int kind,town;uint32_t serial,id;int child_or_female;} LivingRow;
#include "fixtures/r39_living_replay.h"
static Creature *person(Game *g,uint32_t serial){
    for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])&&resident_source_serial(&g->creatures[i])==serial)return &g->creatures[i];
    return NULL;
}
static Creature *animal(Game *g,uint32_t id){
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].habitat&&ecology_source_identity(g,&g->creatures[i])==id)return &g->creatures[i];
    return NULL;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(g->source_living_next==SOURCE_INITIAL_NEXT);
    Creature *mother=animal(g,794);assert(mother&&mother->eco_female);
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].habitat&&&g->creatures[i]!=mother)g->creatures[i].alive=false;
    for(unsigned k=0;k<sizeof living_rows/sizeof *living_rows;k++){
        const LivingRow *a=&living_rows[k];
        if(a->kind==0){
            g->towns[a->town].turns=1;g->towns[a->town].population++;
            g->civic_birth_due[a->town]=a->child_or_female;
            life_reconcile_town(g,a->town);
            Creature *p=person(g,a->serial);assert(p);
            assert(resident_reference_identity(g,p,life_record(g,p))==a->id);
            assert((life_record(g,p)->stage==LIFE_CHILD)==a->child_or_female);
        }else{
            g->time+=20;g->ecology.timer=0;mother->gestation=g->time;mother->hunger=mother->thirst=2;
            ecology_tick(g,20);
            Creature *p=animal(g,a->id);assert(p&&p->eco_female==a->child_or_female);
            assert(g->source_wild_ids[p-g->creatures].parent==a->serial&&p->eco_parent_seed==mother->seed);
            assert(p->age==0);p->alive=false; /* exercise reused slots without losing chronological IDs */
        }
    }
    printf("24 source interleaved citizen/wildlife allocations, sexes and parent IDs matched.\n");
    /* Two same-culture refugee origins: a later donor cannot bypass the earliest identity. */
    life_remove_people(g,0,1,0);life_remove_people(g,5,1,0);g->towns[0].population--;g->towns[5].population--;
    uint32_t oldest=UINT32_MAX,seed=0;
    for(int i=0;i<g->creature_count;i++)if(g->life_journey[i]==UINT32_MAX){
        uint32_t id=resident_reference_identity(g,&g->creatures[i],&g->life[i]);
        if(id<oldest){oldest=id;seed=g->creatures[i].seed;}
    }
    g->towns[3].population++;g->source_immigrants[3]=1;life_reconcile_town(g,3);
    bool received=false;
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].seed==seed&&life_record(g,&g->creatures[i])){
        assert(g->creatures[i].town==3&&resident_reference_identity(g,&g->creatures[i],&g->life[i])==oldest);received=true;
    }
    assert(received);
    /* Force a birth outside the active actor capacity, then advance its actual route. */
    for(int i=0;i<g->creature_count;i++)if(!g->creatures[i].alive&&!g->life_journey[i])g->creatures[i]=(Creature){.alive=true,.species=WOLF,.town=-1};
    while(g->creature_count<MAX_CREATURES-24)g->creatures[g->creature_count++]=(Creature){.alive=true,.species=WOLF,.town=-1};
    g->towns[0].population++;g->civic_birth_due[0]=0;
    life_reconcile_town(g,0);assert(g->cold_count>0);
    ColdCitizen *p=&g->cold_people[g->cold_count-1];Vec3 before=p->pos;
    for(int k=0;k<120;k++){g->time+=.1f;life_cold_step(g,.1f);}
    assert(xzdist(before,p->pos)>.2f&&p->mind.activity_valid);
    uint32_t next=g->source_living_next,id=p->life.id;Vec3 pos=p->pos;
    assert(game_save(g,"build/r39-living-replay.dat")&&game_load(g,t,"build/r39-living-replay.dat"));
    assert(g->source_living_next==next&&p->life.id==id&&xzdist(p->pos,pos)<.001f);
    printf("Global refugee identity retained, dormant resident moved %.2f m, route and allocator survive save.\n",xzdist(before,pos));
    remove("build/r39-living-replay.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();
}
