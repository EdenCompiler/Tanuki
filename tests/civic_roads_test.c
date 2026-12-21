#include "../Tanuki/roads.h"
#include "../Tanuki/community.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void fund(Game *g,int t){
    g->towns[t].food=80;g->towns[t].tools=70;g->towns[t].hunger=0;
    g->polity.research[t].stone=100;g->polity.research[t].wood=100;
}
int main(void){
    Terrain *t=calloc(1,sizeof *t);Game *g=calloc(1,sizeof *g);assert(t&&g);
    game_init(g,t,12345678,TANUKI,SANDBOX);
    for(int i=0;i<TOWN_COUNT;i++)assert(!g->civic_roads[i].count&&!t->road_count[i]);
    g->time=45;fund(g,0);
    CivicRoadPlan *p=&g->civic_roads[0];
    for(int n=0;n<5&&!p->active;n++)civic_roads_tick(g);
    assert(p->active&&!p->count&&p->builder);
    CivicRoad plan=p->project;Vec3 mid=V3((plan.ax+plan.bx)*.5f,0,(plan.az+plan.bz)*.5f),goal;
    assert(civic_road_worker_goal(g,&g->creatures[p->builder-1],&goal));
    assert(fabsf(civic_road_rise(t,mid.x,mid.z))<.0001f);
    float before=terrain_height(t,mid.x,mid.z);
    for(int n=0;n<10&&!p->count;n++)civic_roads_tick(g);
    assert(p->count==1&&p->built[0].stage==1&&t->road_count[0]==1);
    assert(terrain_height(t,mid.x,mid.z)>before+.04f);
    g->towns[0].population=24;g->towns[0].turns=30;
    for(int n=0;n<85;n++){fund(g,0);civic_roads_tick(g);}
    int straw=0,stone=0,culture=0;
    for(int i=0;i<p->count;i++){straw+=p->built[i].stage==1;stone+=p->built[i].stage==2;culture+=p->built[i].stage==3;}
    assert(p->count>2&&stone&&culture);
    Mesh m={0};civic_roads_model(&m,g,0,mid,100,true);assert(m.count>600&&!m.failed);
    assert(game_save(g,"build/civic-road-save.bin"));unsigned count=p->count;
    assert(game_load(g,t,"build/civic-road-save.bin")&&p->count==count&&t->road_count[0]==count);
    remove("build/civic-road-save.bin");
    printf("Civic roads: empty start, paid work, physical crown +%.3fm, %u built (%d straw/%d stone/%d cultural), saved and restored.\n",.046f,count,straw,stone,culture);
    mesh_free(&m);free(g);free(t);
}
