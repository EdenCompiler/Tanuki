#include "../Tanuki/world.h"
#include "../Tanuki/city.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Independent old layout measured with the released 0.152 LP64 compiler.
   No dependency on current internal migration table. */
static void write_v61(const Game *g,const char *path){
    enum { OLD_SIZE=1026720, OLD_BUILD=52868, OLD_ROOM=249640, OLD_ROAD=253528,
           OLD_LOT=267952, OLD_DOOR=284464, OLD_IDS=1024296, OLD_PLAN=2336 };
    const unsigned char *src=(const unsigned char*)g;unsigned char *out=calloc(1,OLD_SIZE);assert(out);
    size_t end=OLD_BUILD+144*sizeof(Building);
    memcpy(out,src,end);
    memcpy(out+end,src+offsetof(Game,creatures),OLD_ROOM-end);
    end=OLD_ROOM+144*sizeof(RoomDoorState);memcpy(out+OLD_ROOM,g->room_doors,144*sizeof(RoomDoorState));
    memcpy(out+end,src+offsetof(Game,object_rotation),OLD_ROAD-end);
    for(int i=0;i<TOWN_COUNT;i++){
        const CivicRoadPlan *p=g->civic_roads+i;unsigned char *o=out+OLD_ROAD+i*OLD_PLAN;
        memcpy(o,p->built,96*sizeof(CivicRoad));
        memcpy(o+96*sizeof(CivicRoad),&p->project,OLD_PLAN-96*sizeof(CivicRoad));
    }
    end=OLD_ROAD+TOWN_COUNT*OLD_PLAN;
    memcpy(out+end,src+offsetof(Game,city_projects),OLD_LOT-end);
    end=OLD_LOT+144*sizeof(CityLot);memcpy(out+OLD_LOT,g->city_lots,144*sizeof(CityLot));
    memcpy(out+end,src+offsetof(Game,households),OLD_DOOR-end);
    end=OLD_DOOR+144*sizeof(bool);memcpy(out+OLD_DOOR,g->life_auto_doors,144*sizeof(bool));
    memcpy(out+end,src+offsetof(Game,life_serial),OLD_IDS-end);
    end=OLD_IDS+144*sizeof(uint32_t);memcpy(out+OLD_IDS,g->source_building_ids,144*sizeof(uint32_t));
    memcpy(out+end,src+offsetof(Game,source_object_ids),OLD_SIZE-end);
    memset(out,0,sizeof(void*)); /* terrain pointer is never persisted */
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},61,g->seed,OLD_SIZE};
    FILE *f=fopen(path,"wb");assert(f&&fwrite(&h,sizeof h,1,f)==1&&fwrite(out,OLD_SIZE,1,f)==1&&fclose(f)==0);free(out);
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    assert(g->building_count==144&&MAX_BUILDINGS>=512&&CIVIC_ROAD_LIMIT>=512);
    g->hero.coins=123;g->source_building_ids[0]=555;g->room_doors[0].seed=12345;
    g->civic_roads[5].count=1;g->civic_roads[5].built[0]=(CivicRoad){.ax=535,.az=-260,.bx=539,.bz=-260,.half=1,.key=345,.stage=2,.kind=1};
    if(sizeof(void*)==8){
        write_v61(g,"build/r39-city-old61.dat");
        assert(game_load(g,t,"build/r39-city-old61.dat"));
        assert(g->hero.coins==123&&g->source_building_ids[0]==555&&g->room_doors[0].seed==12345&&g->civic_roads[5].count==1&&g->civic_roads[5].built[0].key==345);
        remove("build/r39-city-old61.dat");
        printf("Original released v61 binary layout relocated: doors, registry, roads and hero resources.\n");
    }
    /* Exercise data beyond both old capacities and the older 256-entry spatial index. */
    for(int i=g->building_count;i<300;i++){
        float x=-1200+(i-144)%16*8,z=1200+(i-144)/16*8;
        g->buildings[i]=(Building){.pos=V3(x,terrain_height(t,x,z),z),.width=4,.length=5,.height=3,.hp=10,.max_hp=10,.role=HOME,.town=0,.built=true,.seed=(uint32_t)i+10000};
        g->city_lots[i]=(CityLot){.anchor=V3(x,0,z-4),.assigned=true,.district=CITY_RESIDENTIAL};
        g->source_building_ids[i]=source_entity_create(g);
    }
    g->building_count=300;game_reindex_buildings(g);
    Vec3 p=g->buildings[299].pos;uint32_t indices[MAX_BUILDINGS];size_t n=game_building_candidates(g,(RectXZ){p.x-1,p.z-1,p.x+1,p.z+1},indices,MAX_BUILDINGS);
    bool found=false;for(size_t i=0;i<n;i++)found|=indices[i]==299;assert(found&&n<10&&t->building_grid.count==300);
    CivicRoadPlan *plan=g->civic_roads+5;plan->count=160;
    for(unsigned i=0;i<plan->count;i++)plan->built[i]=(CivicRoad){.ax=500+i%20*5,.az=-300+i/20*5,.bx=504+i%20*5,.bz=-300+i/20*5,.half=1.7f,.key=(uint16_t)(12000+i),.stage=2,.kind=1};
    civic_roads_sync(g);assert(t->road_count[5]==160&&t->road_height_index.valid);
    uint32_t logical=g->source_building_ids[299];
    assert(game_save(g,"build/r39-city-capacity.dat")&&game_load(g,t,"build/r39-city-capacity.dat"));
    assert(g->building_count==300&&g->source_building_ids[299]==logical&&g->civic_roads[5].count==160&&g->civic_roads[5].built[159].key==12159);
    remove("build/r39-city-capacity.dat");
    printf("300 buildings and 160 roads persisted, spatial search found building 299; no old 144/96/256-slot caps.\n");
    free(g);free(t);reference_scenery_close();reference_terrain_close();
}
