#include "../Tanuki/room_doors.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    Game *g=calloc(1,sizeof *g),*loaded=calloc(1,sizeof *loaded);Terrain *t=calloc(1,sizeof *t);
    assert(g&&loaded&&t);game_init(g,t,12345678,TANUKI,STORY);
    Building *b=&g->buildings[0];RoomPlan p=room_plan(b);float front=room_front(p,false);
    Vec3 outside=V3(0,p.deck,front+1.35f),inside=V3(0,p.deck,front-.7f);
    g->hero.body.pos=room_world(b,outside);
    assert(room_door_near(g)==b&&room_door_angle(g,b)==0);
    assert(room_door_crossed(g,b,outside,inside,.25f));
    Body body=g->hero.body;body.radius=.25f;body.pos=room_world(b,inside);
    game_room_resolve(g,&body,room_world(b,outside));assert(xzdist(body.pos,room_world(b,outside))<.001f);
    assert(room_door_interact(g));
    for(int i=0;i<20;i++)room_doors_step(g,.03f);
    float angle=room_door_angle(g,b);assert(angle>1.45f);
    assert(!room_door_crossed(g,b,outside,inside,.25f));
    body.pos=room_world(b,inside);game_room_resolve(g,&body,room_world(b,outside));
    assert(room_local(b,body.pos).z<front);
    Mesh shut={0},open={0};
    model_room_door(&shut,b,0);model_room_door(&open,b,angle);
    assert(shut.count>500&&shut.count==open.count);
    assert(vlen(vsub(shut.v[0].position,open.v[0].position))>.01f);
    mesh_free(&shut);mesh_free(&open);
    g->hero.body.pos=room_world(b,V3(0,p.deck,front));
    assert(room_door_interact(g)&&g->room_doors[0].target_open);
    g->hero.body.pos=room_world(b,outside);assert(room_door_interact(g)&&!g->room_doors[0].target_open);
    for(int i=0;i<20;i++)room_doors_step(g,.03f);
    assert(fabsf(room_door_angle(g,b))<.001f);
    assert(room_door_interact(g));for(int i=0;i<20;i++)room_doors_step(g,.03f);
    /* Mid-close someone steps into the leaf path: stop and reopen. */
    g->room_doors[0].angle=.30f;g->room_doors[0].target_open=false;
    g->hero.body.pos=room_world(b,V3(0,p.deck,front));
    room_doors_step(g,.03f);assert(g->room_doors[0].target_open);
    g->hero.body.pos=room_world(b,outside);
    for(int i=0;i<20;i++)room_doors_step(g,.03f);
    assert(game_save(g,"/tmp/tanuki-door-state.bin"));
    assert(game_load(loaded,t,"/tmp/tanuki-door-state.bin"));
    assert(fabsf(room_door_angle(loaded,&loaded->buildings[0])-1.5f)<.001f);
    remove("/tmp/tanuki-door-state.bin");
    /* Old v7 append-only prefix loads with an uninitialized closed door. */
    FILE *legacy=fopen("/tmp/tanuki-v7-room.bin","wb");assert(legacy);
    struct {char magic[8];uint32_t version,seed,size;} header={{'T','A','N','U','K','I','C',0},7,g->seed,(uint32_t)offsetof(Game,room_doors)};
    assert(fwrite(&header,sizeof header,1,legacy)==1&&fwrite(g,header.size,1,legacy)==1);fclose(legacy);
    assert(game_load(loaded,t,"/tmp/tanuki-v7-room.bin")&&room_door_angle(loaded,&loaded->buildings[0])==0);
    remove("/tmp/tanuki-v7-room.bin");
    Vec3 floor=V3(0,p.deck,0);body.pos=room_world(b,V3(0,p.deck+p.level-.15f,0));body.velocity.y=4;
    game_room_resolve(g,&body,room_world(b,floor));
    assert(room_local(b,body.pos).y<=p.deck+p.level-1.14f&&body.velocity.y<=0);
    printf("Hinged door physics: closed block, animated opening, safe close, save persistence and indoor headroom.\n");
    free(g);free(loaded);free(t);
}
