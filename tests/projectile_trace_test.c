#include "../Tanuki/city.h"
#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/room_doors.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/matter_props.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,TRAINING);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->object_count=0;g->building_count=0;game_reindex_buildings(g);
    float y=terrain_height(t,0,0);Vec3 p=V3(0,y+1,0),q=V3(0,y+1,10);
    assert(fabsf(shot_cylinder_entry(p,q,V3(0,y,5),1,y,y+2)-.4f)<.001f);
    assert(shot_cylinder_entry(p,q,V3(0,y,5),1,y+2,y+3)<0);
    Creature *rear=game_spawn(g,WOLF,V3(0,y,5.05f),true,false,-1);
    Creature *front=game_spawn(g,WOLF,V3(0,y,5),true,false,-1);assert(front&&rear);
    Projectile s={.pos=p,.vel=V3(0,0,200),.life=1,.power=2,.element=FIRE,.active=true};
    ShotHit hit=shot_trace(g,&s,q);
    assert(hit.kind==SHOT_CREATURE&&hit.index==front-g->creatures&&hit.t<.5f);
    /* A nearer physical carrier wins even if the target is earlier in the actor array. */
    g->object_count=1;matter_configure(&g->objects[0],OBJECT_STONE,V3(0,y,2));
    hit=shot_trace(g,&s,q);assert(hit.kind==SHOT_OBJECT&&hit.index==0);
    g->objects[0].active=false;
    g->fields[0]=(Field){.pos=V3(0,y,3),.radius=.8f,.height=3,.shape=DISC,.active=true};
    hit=shot_trace(g,&s,q);assert(hit.kind==SHOT_FIELD);
    g->fields[0].active=false;front->alive=rear->alive=false;
    /* A rotated inhabited building is open volume, not a filled AABB. */
    g->building_count=1;Building *b=&g->buildings[0];
    *b=(Building){.pos=V3(0,y,0),.width=9,.length=6,.height=3,.hp=40,.max_hp=40,.role=HOME,.town=1,.yaw=.68f,.built=true,.seed=42};
    game_reindex_buildings(g);
    RoomPlan room=room_plan(b);float z=room_front(room,false),h=room.deck+.9f;
    s.pos=room_world(b,V3(0,h,z+2));q=room_world(b,V3(0,h,z-2));
    g->room_doors[0]=(RoomDoorState){.initialized=true,.seed=b->seed,.side=1,.angle=0};
    hit=shot_trace(g,&s,q);assert(hit.kind==SHOT_BUILDING);
    g->room_doors[0].angle=1.5f;g->room_doors[0].target_open=true;
    hit=shot_trace(g,&s,q);assert(hit.kind==SHOT_NONE);
    s.pos=room_world(b,V3(room.w*.72f,h,z+2));q=room_world(b,V3(room.w*.72f,h,z-2));
    hit=shot_trace(g,&s,q);assert(hit.kind==SHOT_BUILDING);
    combat_spell_impact(g,hit.point,V3(0,0,1),FIRE,4,true);
    assert(g->combat.impacts[0].kind==5+FIRE);
    printf("Projectile tracing: %.3f first wall contact, exact cylinder overlap ordering, field/prop precedence, rotated walls, closed/open door and elemental impact verified.\n",hit.t);
    free(t);free(g);return 0;
}
