#include "../Tanuki/city.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/community.h"
#include "../Tanuki/room_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void fund(Game *g,int t){
    g->towns[t].food=160;g->towns[t].tools=70;g->towns[t].hunger=0;
    g->polity.research[t].stone=120;g->polity.research[t].wood=120;
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,SANDBOX);assert(city_district_count(g,0,0)==0);
    int initial=0;for(int i=0;i<g->building_count;i++)initial+=g->buildings[i].built&&g->buildings[i].town==0;
    unsigned assigned=0;for(int i=0;i<g->creature_count;i++)assigned+=g->households[i].home>0;
    assert(assigned>0);
    g->towns[0].population=24;g->towns[0].turns=30;g->time=45;fund(g,0);
    city_growth_tick(g);CityProject *p=&g->city_projects[0];assert(p->active&&p->district==CITY_RESIDENTIAL);
    int slot=p->slot-1;assert(!g->buildings[slot].built);
    Vec3 goal;assert(city_worker_goal(g,&g->creatures[p->builder-1],&goal));
    Mesh m={0};city_construction_model(&m,g,p->building.pos,100);assert(m.count>100&&!m.failed);mesh_free(&m);
    city_growth_tick(g);city_growth_tick(g);assert(!p->active&&g->buildings[slot].built&&g->city_lots[slot].assigned);
    Vec3 anchor;assert(city_road_anchor(g,slot,&anchor));
    uint32_t hits[MAX_BUILDINGS];Building *b=&g->buildings[slot];size_t n=game_building_candidates(g,(RectXZ){b->pos.x-1,b->pos.z-1,b->pos.x+1,b->pos.z+1},hits,MAX_BUILDINGS);
    bool found=false;for(size_t i=0;i<n;i++)found|=hits[i]==(uint32_t)slot;assert(found);
    for(int k=0;k<25;k++){fund(g,0);city_growth_tick(g);}
    int districts=city_district_count(g,0,0);assert(districts>=3);
    city_households(g);int load[MAX_BUILDINGS]={0};
    for(int i=0;i<g->creature_count;i++)if(g->households[i].home)assert(++load[g->households[i].home-1]<=4);
    assert(game_save(g,"build/city-growth-save.bin")&&game_load(g,t,"build/city-growth-save.bin")&&city_district_count(g,0,0)==districts);
    remove("build/city-growth-save.bin");
    printf("City growth: %d founding buildings, %d demand-led buildings, assigned home capacity, road anchors, construction meshes and reindexed collisions; save roundtrip.\n",initial,districts);
    free(g);free(t);
}
