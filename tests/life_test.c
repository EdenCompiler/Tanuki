#include "../Tanuki/life.h"
#include "../Tanuki/city.h"
#include "../Tanuki/community.h"
#include "../Tanuki/room_doors.h"
#include "../Tanuki/refugees.h"
#include "../Tanuki/economy.h"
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
static void large_census(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,7104,TANUKI,STORY);
    for(int k=0;k<TOWN_COUNT;k++){g->towns[k].turns=2;g->towns[k].population=96;life_reconcile_town(g,k);}
    city_households(g);
    int dormant=0,active=0;
    for(int k=0;k<TOWN_COUNT;k++){
        int count=life_citizen_count(g,k),cold=life_cold_count(g,k);
        assert(count==96&&fabsf(economy_workforce(g,k)-1.15f)<.0001f);
        dormant+=cold;active+=count-cold;
        printf("NATIVE %s %d %.5f\n",town_defs[k].name,count,economy_workforce(g,k));
    }
    assert(active+dormant==576&&g->creature_count<=MAX_CREATURES&&dormant>0);
    uint32_t tracked=0,seed=0;uint16_t name=0;
    for(int i=0;i<g->cold_count;i++)if(g->cold_people[i].life.live&&g->cold_people[i].town==5){
        ColdCitizen *p=&g->cold_people[i];tracked=p->life.id;seed=p->life.seed;name=p->name_key;
        p->relation=29;g->hero.body.pos=p->pos;break;
    }
    assert(tracked);
    g->time=40;life_stream(g);
    bool visible=false;for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])&&g->life[i].id==tracked){
        assert(g->creatures[i].seed==seed&&g->creatures[i].name_key==name&&g->creatures[i].relation==29);visible=true;}
    assert(visible&&life_citizen_count(g,5)==96);
    for(int k=0;k<TOWN_COUNT;k++)assert(life_citizen_count(g,k)==96);
    /* Source loss oracle: last-born death and departure from Ironvale.
       They are in the dormant tier in this fixture. */
    g->towns[5].population-=2;life_remove_people(g,5,1,1);
    int waiting=0;uint32_t refugee=0,refugee_seed=0;
    for(int i=0;i<g->cold_count;i++)if(g->cold_people[i].life.live&&g->cold_people[i].journey==UINT32_MAX&&g->cold_people[i].town==5){
        waiting++;refugee=g->cold_people[i].life.id;refugee_seed=g->cold_people[i].life.seed;}
    assert(waiting==1&&life_citizen_count(g,5)==94&&g->life_census[5].deaths==1&&g->life_memorial_count==1);
    printf("NATIVE LOSS %d %u %d\n",life_citizen_count(g,5),g->life_census[5].deaths,waiting);
    g->towns[0].population--;life_remove_people(g,0,0,1);
    RefugeeJourney *j=&g->refugees[0];*j=(RefugeeJourney){.serial=++g->refugee_serial,.from=5,.to=0,.people=1,.active=true,.pos=town_defs[0].pos};
    life_claim_refugees(g,5,j->serial,1);
    Creature snapshot;assert(life_journey_snapshot(g,j->serial,0,&snapshot,NULL)&&snapshot.seed==refugee_seed);
    assert(game_save(g,"build/large-census.bin")&&game_load(g,t,"build/large-census.bin"));
    assert(life_journey_snapshot(g,j->serial,0,&snapshot,NULL)&&snapshot.seed==refugee_seed);
    life_arrive_refugees(g,j->serial,0,j->pos);j->active=false;g->towns[0].population++;
    bool same=false;for(int i=0;i<g->cold_count;i++)if(g->cold_people[i].life.live&&g->cold_people[i].life.id==refugee)
        same=g->cold_people[i].town==0&&g->cold_people[i].life.seed==refugee_seed&&!g->cold_people[i].journey;
    assert(same&&life_citizen_count(g,0)==96);
    g->economy[0].deficit=2;life_needs_tick(g);
    for(int i=0;i<g->cold_count;i++)if(g->cold_people[i].life.live&&g->cold_people[i].life.id==refugee)assert(g->cold_people[i].life.hunger==2);
    printf("Large census: %d active citizens + %d dormant citizens = 576; %zu bytes per dormant resident; streamed identity, cold casualty, refugee, hunger, save passed.\n",active,dormant,sizeof(ColdCitizen));
    remove("build/large-census.bin");free(t);free(g);
}
int main(void){
    source_cohort();
    large_census();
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
