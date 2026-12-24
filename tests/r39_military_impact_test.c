#include "../Tanuki/world.h"
#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/military.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "fixtures/r39_military_impacts.h"
/* Original source registry sorts guards by authored ID, not native slots.
   Keep a reversed actor array and verify deactivation from the first hit. */
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);game_init(g,t,0,TANUKI,STORY);
    g->building_count=g->object_count=g->creature_count=0;
    for(int i=0;i<TOWN_COUNT;i++){g->towns[i].army=0;g->towns[i].destroyed=false;}
    g->towns[0].army=3;g->towns[0].weapons=6;g->towns[0].armor=0;g->towns[0].casualties=0;
    Vec3 p=V3(0,terrain_height(t,0,0),0);
    for(int role=2;role>=0;role--){
        Creature*c=game_spawn_existing(g,FOX,vadd(p,V3(.25f*role,0,0)),false,true,0);
        assert(c);c->role=role;c->citizen=c->soldier=c->handborn=true;c->hp=c->max_hp=32;
        military_guard_capture(g,c);
    }
    assert(g->creature_count==3&&g->creatures[0].role==2&&g->creatures[2].role==0);
    assert(source_civic_area(g,p,2,8,false,0));
    /* Role zero dies -> 2 remain; role one dies -> only role zero remains
       in the active numeric range but dead. Role two never received damage. */
    assert(g->source_soldier_damage[0][0]==source_guard_damage[0]&&g->source_soldier_damage[0][1]==source_guard_damage[1]&&g->source_soldier_damage[0][2]==source_guard_damage[2]);
    assert(g->towns[0].army==source_guard_damage[3]&&g->towns[0].casualties==source_guard_damage[4]&&g->towns[0].weapons==source_guard_damage[5]);
    assert(!g->creatures[0].alive&&!g->creatures[1].alive&&!g->creatures[2].alive);
    assert(g->source_military_guards[0][2].initialized&&xzdist(g->source_military_guards[0][2].pos,vadd(p,V3(.5f,0,0)))<.01f);
    printf("Source-order fictional civic damage deactivated higher roster before its turn, preserving untouched guard state.\n");
    free(g);free(t);reference_scenery_close();reference_terrain_close();
}
