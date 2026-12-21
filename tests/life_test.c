#include "../Tanuki/life.h"
#include "../Tanuki/city.h"
#include "../Tanuki/community.h"
#include "../Tanuki/room_doors.h"
#include "../Tanuki/refugees.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
/* Same ledger changes as the source life-sync-population fixture.
 * Compare counts separately from implementation-specific IDs. */
static void cohort(const Game *g,const char *name,int pop,int children,int dead,int away,int destination){
    int young=0,travel=0;
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];const ResidentLife *l=life_record(g,c);
        if(c->town==0&&l&&l->stage==LIFE_CHILD)young++;
        if(c->town==0&&g->life_journey[i])travel++;
    }
    assert(life_citizen_count(g,0)==pop&&g->towns[0].population==pop&&young==children&&
        g->life_census[0].deaths==(unsigned)dead&&travel==away&&life_citizen_count(g,3)==destination);
    printf("NATIVE %s %d %d %d %d %d %d\n",name,pop,young,dead,away,destination,pop);
}
static void source_cohort(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,7104,TANUKI,STORY);
    cohort(g,"INITIAL",4,0,0,0,4);
    g->towns[0].turns=2;g->towns[0].population+=2;life_reconcile_town(g,0);city_households(g);
    cohort(g,"SETTLERS",6,0,0,0,4);
    g->towns[0].turns=6;g->towns[0].population++;g->civic_birth_due[0]=1;
    life_reconcile_town(g,0);city_households(g);
    cohort(g,"BIRTH",7,1,0,0,4);
    int child=-1,traveler=-1;uint32_t recent=0;
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].town==0&&life_record(g,&g->creatures[i])){
        if(g->life[i].stage==LIFE_CHILD)child=i;
        else if(g->life[i].id>recent){recent=g->life[i].id;traveler=i;}
    }
    assert(child>=0&&traveler>=0&&g->life[child].parent[0]&&g->households[child].home);
    uint32_t dead=g->life[child].id,alive=g->life[traveler].id,seed=g->creatures[traveler].seed;
    char name[48];snprintf(name,sizeof name,"%s",resident_name(&g->creatures[traveler]));
    g->creatures[traveler].relation=37;
    g->towns[0].population-=2;life_remove_people(g,0,1,1);g->economy[0].refugees++;
    cohort(g,"DISASTER",5,0,1,1,4);
    assert(life_remembered(g,dead)&&life_remembered(g,dead)->parent[0]);
    refugee_tick(g);
    RefugeeJourney *j=&g->refugees[0];
    assert(j->active&&life_journey_person(g,j->serial,0)==&g->creatures[traveler]);
    /* Reserved slot survives other actors and actual save/load. */
    Creature *other=game_spawn(g,WOLF,g->hero.body.pos,true,false,-1);assert(other&&other!=&g->creatures[traveler]);
    assert(game_save(g,"build/life-cohort.bin")&&game_load(g,t,"build/life-cohort.bin"));
    assert(life_journey_person(g,j->serial,0)==&g->creatures[traveler]&&life_remembered(g,dead));
    g->towns[3].food=100;g->towns[3].hunger=0;g->towns[5].destroyed=true;
    j->to=3;j->length=1;j->progress=0;
    for(int i=0;i<25;i++){j->route[i]=town_defs[3].pos;j->distance[i]=i/24.f;}
    refugee_advance(g,2);
    cohort(g,"ARRIVAL",5,0,1,0,5);
    assert(g->creatures[traveler].alive&&g->creatures[traveler].town==3&&g->life[traveler].id==alive&&
       g->creatures[traveler].seed==seed&&g->creatures[traveler].relation==37&&!strcmp(name,resident_name(&g->creatures[traveler]))&&g->households[traveler].home);
    assert(life_remembered(g,dead)&&g->life_serial>=alive);
    remove("build/life-cohort.bin");
    free(g);free(t);
}
int main(void){
    source_cohort();
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,SANDBOX);
    int i=-1;
    for(int k=0;k<g->creature_count;k++)if(g->creatures[k].town==0&&g->households[k].home){i=k;break;}
    assert(i>=0);Creature *c=&g->creatures[i];ResidentLife *l=&g->life[i];int h=g->households[i].home;
    const Building *b=&g->buildings[h-1];RoomPlan plan=room_plan(b);
    c->body.pos=room_world(b,V3(0,0,room_front(plan,false)+1.35f));
    c->body.pos.y=terrain_height(t,c->body.pos.x,c->body.pos.z);c->body.velocity=V3(0,0,0);
    g->hero.body.pos=vadd(b->pos,V3(25,0,20));g->time=1;
    bool opened=false,entered=false,closed=false;
    for(int n=0;n<260;n++){
        game_step(g,(MoveInput){0},.05f);
        opened|=room_door_angle(g,b)>1;
        entered|=l->room==h&&fabsf(c->body.pos.y-(b->pos.y+plan.deck))<.05f;
        closed|=entered&&fabsf(room_door_angle(g,b))<.1f;
    }
    printf("Door path open %d enter %d close %d room %u local %.2f %.2f.\n",opened,entered,closed,l->room,room_local(b,c->body.pos).x,room_local(b,c->body.pos).z);
    assert(opened&&entered);
    g->time=36;bool exited=false;
    for(int n=0;n<260;n++){game_step(g,(MoveInput){0},.05f);exited|=l->room==0;}
    assert(exited);
    g->towns[0].turns=1;int child=-1;
    for(int role=6;role<12&&child<0;role++){
        community_spawn_resident(g,0,role);
        for(int j=0;j<g->creature_count;j++)if(g->creatures[j].town==0&&g->life[j].stage==LIFE_CHILD&&g->life[j].live){child=j;break;}
    }
    assert(child>=0&&g->life[child].parent[0]&&life_stature(g,&g->creatures[child])<.7f);
    uint32_t id=g->life[child].id;g->time=(g->life[child].born_day+6)*120.f;life_needs_tick(g);
    assert(g->life[child].stage==LIFE_ADULT&&life_stature(g,&g->creatures[child])==1);
    g->towns[0].hunger=4;g->economy[0].deficit=1;life_needs_tick(g);assert(g->life[child].hunger>=2);
    assert(game_save(g,"build/life-save.bin")&&game_load(g,t,"build/life-save.bin")&&g->life[child].id==id);
    remove("build/life-save.bin");printf("Resident life: doorway traversal, parent identity, maturation, hunger, and save roundtrip.\n");
    free(g);free(t);
}
