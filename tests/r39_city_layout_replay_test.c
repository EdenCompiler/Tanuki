#include "../Tanuki/world.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/city.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int town;uint32_t seed;BuildingKind role;int district;float x,z,yaw,ax,az;} ReplayLot;
typedef struct {int town,stage;float ax,az,bx,bz,half;} ReplayRoad;
#include "fixtures/r39_city_layout_replay.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    for(int k=0;k<360;k++){g->time=(k+1)*20.f;game_economy(g);}
    unsigned good=0,road_good=0;
    for(unsigned i=0;i<sizeof layout_lots/sizeof *layout_lots;i++){
        const ReplayLot *q=layout_lots+i;bool found=false;
        for(int j=0;j<g->building_count;j++){
            const Building *b=g->buildings+j;if(!b->built||!g->city_lots[j].assigned||b->seed!=q->seed||b->town!=q->town)continue;
            Vec3 a=g->city_lots[j].anchor;
            found=b->role==q->role&&g->city_lots[j].district==q->district&&xzdist(b->pos,V3(q->x,0,q->z))<.08f&&
                xzdist(a,V3(q->ax,0,q->az))<.08f&&fabsf(remainderf(b->yaw-q->yaw,LEAF_TAU))<.005f;
            if(!found&&i-good<12)fprintf(stderr,"lot %u town %d %f,%f versus %f,%f\n",q->seed,q->town,b->pos.x,b->pos.z,q->x,q->z);
            break;
        }good+=found;
    }
    bool road_seen[TOWN_COUNT][CIVIC_ROAD_LIMIT]={0};
    for(unsigned i=0;i<sizeof layout_roads/sizeof *layout_roads;i++){
        const ReplayRoad *q=layout_roads+i;const CivicRoadPlan *p=g->civic_roads+q->town;
        bool found=false;for(int j=0;j<p->count;j++){
            const CivicRoad *r=p->built+j;if(road_seen[q->town][j]||r->stage!=q->stage)continue;
            if(fabsf(r->ax-q->ax)<.08f&&fabsf(r->az-q->az)<.08f&&fabsf(r->bx-q->bx)<.08f&&fabsf(r->bz-q->bz)<.08f&&fabsf(r->half-q->half)<.08f){
                road_seen[q->town][j]=true;found=true;break;
            }
        }road_good+=found;
    }
    size_t lots=sizeof layout_lots/sizeof *layout_lots,roads=sizeof layout_roads/sizeof *layout_roads;
    printf("360-turn final world layout: %u/%zu original city placements and %u/%zu original road strips.\n",good,lots,road_good,roads);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return good!=lots||road_good!=roads;
}
