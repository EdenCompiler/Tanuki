#include "../Tanuki/land_use.h"
#include "../Tanuki/woodland.h"
#include "../Tanuki/models.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,7104,TANUKI,SANDBOX);
    unsigned initial=t->land_count;assert(initial>0&&initial<MAX_BUILDINGS);
    uint32_t rev=t->land_revision;land_use_sync(g);assert(t->land_revision==rev);
    /* Isolated, rotated footprint: reserve nothing until construction starts. */
    Building *b=&g->buildings[0];*b=(Building){.pos=V3(800,0,100),.width=4,.length=12,.yaw=LEAF_PI*.5f,.hp=10};
    land_use_sync(g);assert(!land_use_clearance(t,800,100,0));
    b->built=true;land_use_sync(g);
    assert(land_use_clearance(t,805,100,0)&&!land_use_clearance(t,800,105,0));
    b->hp=0;land_use_sync(g);assert(land_use_clearance(t,805,100,0));
    CivicRoadPlan *r=&g->civic_roads[0];r->built[0]=(CivicRoad){820,100,840,100,3,1,1,0};r->count=1;
    land_use_sync(g);assert(land_use_clearance(t,830,100.5f,.1f)&&!land_use_clearance(t,830,102.6f,.1f));
    r->built[0].stage=3;land_use_sync(g);assert(land_use_clearance(t,830,102.6f,.1f));
    g->chronicle.monuments[0]=(HistoryMonument){V3(850,0,100),0,20,true};land_use_sync(g);
    assert(land_use_clearance(t,851,100,0));
    const WoodlandLayout *w=woodland_layout(t);
    WoodlandPlant plant={0};for(size_t i=0;i<w->count;i++)if(w->plants[i].radius>0&&w->plants[i].kind==WOOD_QUOTE){plant=w->plants[i];break;}
    assert(plant.radius>0&&woodland_blocks(t,plant.position,.1f));
    Mesh before={0},after={0};model_terrain_detail(&before,t,plant.position,8,g->seed);
    Field fire={.pos=plant.position,.radius=2,.height=2,.power=3,.life=4,.source=NATURAL,.element=FIRE,.active=true};
    land_use_field(g,&fire);assert(g->scar_count==1&&!woodland_blocks(t,plant.position,.1f));
    land_use_field(g,&fire);assert(g->scar_count==1);
    model_terrain_detail(&after,t,plant.position,8,g->seed);
    assert(before.count>after.count&&!after.failed);
    assert(game_save(g,"build/land-use-save.bin")&&game_load(g,t,"build/land-use-save.bin"));
    assert(g->scar_count==1&&land_use_clearance(t,plant.position.x,plant.position.z,0)&&!woodland_blocks(t,plant.position,.1f));
    printf("Land use: %u initial footprints; rotated lots, staged road width, memorial and persistent spell clearing validated; mesh %zu -> %zu vertices.\n",initial,before.count,after.count);
    mesh_free(&before);mesh_free(&after);remove("build/land-use-save.bin");free(g);free(t);
}
