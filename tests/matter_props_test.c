#include "../Tanuki/matter_props.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/room_doors.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static float slope(const void *ctx,float x,float z){(void)z;return *(const float*)ctx*x;}
int main(void){
    float grade=.08f;Body b={.pos={0,0,0},.mass=2,.radius=.62f,.friction=.65f,.gravity_scale=1,.grounded=true};
    PropPhysics spec={18,.22f,10};
    assert(!body_prop_step(&b,V3(0,0,0),slope,&grade,.04f,1,spec));
    grade=.65f;
    assert(body_prop_step(&b,V3(0,0,0),slope,&grade,.04f,1,spec)&&b.pos.x<0);
    grade=0;b.pos=V3(0,1,0);b.velocity=V3(0,-6,0);
    bool bounced=false;
    for(int i=0;i<30;i++){body_prop_step(&b,V3(0,0,0),slope,&grade,.025f,1,spec);if(b.velocity.y>.2f)bounced=true;}
    assert(bounced);
    b.velocity=V3(40,0,0);body_prop_step(&b,V3(0,0,0),slope,&grade,.04f,1,spec);
    assert(hypotf(b.velocity.x,b.velocity.z)*b.mass<=10.001f);
    Terrain *t=calloc(1,sizeof *t);Game *g=calloc(1,sizeof *g);assert(t&&g);
    game_init(g,t,12345678,TANUKI,STORY);
    unsigned crates=0,barrels=0,pots=0;
    for(int i=0;i<g->object_count;i++){
        WorldObject *o=&g->objects[i];crates+=o->kind==OBJECT_CRATE;barrels+=o->kind==OBJECT_BARREL;pots+=o->kind==OBJECT_POT;
    }
    assert(crates&&barrels&&pots);
    Mesh m={0};const ObjectKind types[]={OBJECT_CRATE,OBJECT_BARREL,OBJECT_POT,OBJECT_STONE,OBJECT_ARCANE_STONE};
    for(int i=0;i<5;i++){
        WorldObject o;matter_configure(&o,types[i],V3(0,0,0));
        assert(o.movable&&o.body.mass>0);assert(matter_model(&m,&o,(Quat){0,0,0,1},0)&&m.count>300&&!m.failed);
        mesh_clear(&m);
    }
    // A closed, rotated building leaf must obstruct fast matter too.
    Building *hall=&g->buildings[0];RoomPlan plan=room_plan(hall);
    g->object_count=1;g->creature_count=0;
    Vec3 start=room_world(hall,V3(0,plan.deck,room_front(plan,false)+.9f));
    matter_configure(&g->objects[0],OBJECT_POT,start);
    g->objects[0].body.velocity=rotate_y(V3(0,0,-8),hall->yaw);
    g->hero.body.pos=V3(0,100,0);
    for(int i=0;i<10;i++)objects_step(g,.025f);
    assert(room_local(hall,g->objects[0].body.pos).z>=room_front(plan,false)-.04f);
    printf("Matter: material bounce/slope/sleep/momentum, generated %u crates/%u barrels/%u pots, five meshes, closed-door sweep.\n",crates,barrels,pots);
    mesh_free(&m);free(t);free(g);
}
