#include "../Tanuki/world.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/life.h"
#include "../Tanuki/city.h"
#include "../Tanuki/community.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/room_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {unsigned id,seed;BuildingKind role;float x,z,yaw,ax,az;} DynamicLot;
typedef struct {int wood,stone,tools,straw,active,work,required,builder,citycrew,count,straw_roads,stone_roads,culture_roads;CivicRoad project,latest;} DynamicRoadRow;
#include "fixtures/r39_dynamic_roads.h"
static bool same(const CivicRoad *a,const CivicRoad *b){
    return a->stage==b->stage&&fabsf(a->ax-b->ax)<.025f&&fabsf(a->az-b->az)<.025f&&
        fabsf(a->bx-b->bx)<.025f&&fabsf(a->bz-b->bz)<.025f&&fabsf(a->half-b->half)<.001f;
}
static const ColdCitizen *cold_id(const Game *g,uint32_t id){
    for(int i=0;i<g->cold_count;i++)if(g->cold_people[i].life.live&&g->cold_people[i].life.id==id)return &g->cold_people[i];
    return NULL;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    unsigned nc=0,bad=0,dynamic=0;int slots[sizeof dynamic_lots/sizeof *dynamic_lots];
    /* Install the same source-generated lots in deliberately descending slot
       order. Placement itself is covered by r39_city_lots_test. */
    for(unsigned k=0;k<sizeof dynamic_lots/sizeof *dynamic_lots;k++){
        const DynamicLot* a=&dynamic_lots[k];int slot=-1;
        for(int j=g->building_count-1;j>=0;j--)if(g->buildings[j].town==0&&!g->buildings[j].built&&!g->city_lots[j].assigned){slot=j;break;}
        assert(slot>=0);slots[k]=slot;
        bool cottage=a->role==HOME&&a->seed%2==0;
        Vec3 dims=village_blueprint(a->role,cottage,a->seed);
        if(a->role==HALL){Vec3 raw=village_blueprint(HALL,false,80);dims=V3(raw.x*1.22f,raw.y*1.12f,raw.z*1.12f);}
        g->buildings[slot]=(Building){.pos=V3(a->x,terrain_height(t,a->x,a->z),a->z),.width=dims.x,.length=dims.z,.height=dims.y,.yaw=a->yaw,
            .hp=a->role==HALL?40:28,.max_hp=a->role==HALL?40:28,.seed=a->seed,.town=0,.role=a->role,.built=true,.source_room=a->role!=FARM?0xA7:0,.source_cottage=cottage};
        g->source_building_ids[slot]=a->id;
        g->city_lots[slot]=(CityLot){.anchor=V3(a->ax,0,a->az),.district=a->role==FARM?CITY_AGRICULTURE:a->role==HALL?CITY_CIVIC:CITY_RESIDENTIAL,.assigned=true};
    }
    /* Every worker in this town is outside the actor budget. */
    for(int i=0;i<g->creature_count;i++){
        Creature*c=&g->creatures[i];const ResidentLife*l=life_record(g,c);if(!l||c->town)continue;
        ColdCitizen*q=&g->cold_people[g->cold_count++];
        *q=(ColdCitizen){.life=*l,.mind=g->resident_minds[i],.pos=c->body.pos,.hp=c->hp,.name_key=c->name_key,.role=c->role,.species=c->species,
                         .job=c->job,.temperament=c->temperament,.appearance=c->appearance,.flags=c->handborn?1:0,.home=g->households[i].home};
        c->alive=false;g->life[i]=(ResidentLife){0};g->households[i]=(Household){0};nc++;
    }
    assert(nc>0&&!g->civic_roads[0].count);
    g->towns[0].population=24;g->polity.research[0].wood=g->polity.research[0].stone=250;g->towns[0].tools=150;g->civic_status[0]=CIVIC_STABLE;
    for(int i=1;i<TOWN_COUNT;i++)g->towns[i].population=0;
    for(unsigned k=0;k<sizeof dynamic_rows/sizeof *dynamic_rows;k++){
        const DynamicRoadRow*q=&dynamic_rows[k];unsigned turn=k+1;g->time=20.f*turn;g->towns[0].turns=turn;
        if(turn==9)g->source_well_damage[0]=10;
        if(turn==20)g->buildings[slots[1]].hp=0;
        if(q->citycrew){
            uint32_t id=0;for(int j=0;j<g->cold_count;j++)if(g->cold_people[j].life.seed==(uint32_t)q->citycrew)id=g->cold_people[j].life.id;
            assert(id);g->city_projects[0].active=true;g->source_city_builder_id[0]=id;
        }else {g->city_projects[0].active=false;g->source_city_builder_id[0]=0;}
        civic_roads_tick(g);
        CivicRoadPlan*p=&g->civic_roads[0];TownResearch*r=&g->polity.research[0];int stage[4]={0};
        for(int j=0;j<p->count;j++)stage[p->built[j].stage]++;
        unsigned seed=0;const ColdCitizen*builder=NULL;
        if(p->active){
            assert(!p->builder);builder=cold_id(g,g->source_road_builder_id[0]);assert(builder);seed=builder->life.seed;
            assert(civic_road_builder_is(g,0,builder->life.id));
            Vec3 goal={0};assert(civic_road_cold_worker_goal(g,builder,&goal));
            Vec3 a=V3(p->project.ax,0,p->project.az),b=V3(p->project.bx,0,p->project.bz),dir=vunit(vsub(b,a));
            Vec3 expected=vadd(vlerp(a,b,.5f),V3(.8f*dir.z,0,-.8f*dir.x));
            assert(xzdist(goal,expected)<.01f);
        }
        DynamicRoadRow a={r->wood,r->stone,g->towns[0].tools,p->straw,p->active,p->active?p->work:0,p->active?p->required:0,
            seed,q->citycrew,p->count,stage[1],stage[2],stage[3],p->active?p->project:(CivicRoad){0},p->count?p->built[p->count-1]:(CivicRoad){0}};
        if(memcmp(&a,q,13*sizeof(int))||!same(&a.project,&q->project)||!same(&a.latest,&q->latest)){
            if(bad<12){fprintf(stderr,"turn %u: ",turn);const int *x=(const int*)&a,*y=(const int*)q;for(int j=0;j<13;j++)if(x[j]!=y[j])fprintf(stderr,"%d=%d/%d ",j,x[j],y[j]);
                fprintf(stderr,"road %.3f %.3f -> %.3f %.3f vs %.3f %.3f -> %.3f %.3f\n",a.project.ax,a.project.az,a.project.bx,a.project.bz,q->project.ax,q->project.az,q->project.bx,q->project.bz);}
            bad++;
        }
        if(q->project.key&&p->active)dynamic++;
        if(turn==36){
            uint32_t id=g->source_road_builder_id[0];g->source_city_builder_id[0]=0;
            assert(game_save(g,"build/r39-dynamic-roads.dat")&&game_load(g,t,"build/r39-dynamic-roads.dat"));
            assert(g->source_road_builder_id[0]==id&&t->road_height_index.valid);
        }
    }
    printf("Dynamic roads: %zu source town-turns, %u dynamic link projects, %u cold workers, %u mismatches.\n",
           sizeof dynamic_rows/sizeof *dynamic_rows,dynamic,nc,bad);
    assert(dynamic>0);remove("build/r39-dynamic-roads.dat");free(g);free(t);reference_terrain_close();reference_scenery_close();return bad?1:0;
}
