#include "../Tanuki/city.h"
#include "../Tanuki/world.h"
#include "../Tanuki/elemental.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/water_magic.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);g->object_count=0;g->building_count=0;game_reindex_buildings(g);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    Vec3 p=V3(0,water_magic_height(t,0,0),0);
    g->hero.body.pos=p;g->hero.body.mass=1;g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;
    Field *f=&g->fields[0];
    *f=(Field){.pos=p,.radius=3,.height=2,.power=2,.life=4,.source=NATURAL,.flow=JET,.shape=BEAM,.active=true};
    assert(fabsf(field_vector(f,p).z-5.76f)<.001f);
    Vec3 q=vadd(p,V3(0,0,2.5f));assert(fabsf(field_vector(f,q).z-5.76f)<.001f);
    assert(weave_price_native(f)==2);f->source=ARCANE;assert(weave_price_native(f)==6);
    f->shape=DISC;f->flow=ORBIT;Vec3 v=field_vector(f,vadd(p,V3(1.5f,0,0)));
    assert(fabsf(v.x+1.5552f)<.001f&&fabsf(v.z+4.32f)<.001f&&v.y==0);
    f->flow=UPDRAFT;assert(field_vector(f,p).y==24);f->flow=JET;
    float dx=1.5f,dz=0;
    Vec3 floor=V3(p.x+dx,water_magic_height(t,p.x+dx,p.z+dz),p.z+dz);
    assert(field_contains_world(g,f,floor)&&!field_contains_world(g,f,vadd(floor,V3(0,2.2f,0))));
    Creature *c=game_spawn(g,IMP,p,true,false,-1);assert(c);c->hp=c->max_hp=100;c->body.pos=p;
    elemental_mark(g,c);weave_begin(g,f,5);
    g->time=.20f;game_step_fields(g,.01f);assert(c->hp==100&&g->hero.body.velocity.z>0);
    g->time=.45f;game_step_fields(g,.01f);assert(c->hp==96);
    g->time=.46f;game_step_fields(g,.01f);assert(c->hp==96);
    g->time=1.70f;game_step_fields(g,.01f);assert(c->hp==92);
    f->speed=1;weave_launched(g,f);g->time=1.71f;game_step_fields(g,.01f);assert(c->hp==88);
    g->time=1.72f;game_step_fields(g,.01f);assert(c->hp==88);
    c->seed+=1;g->time=1.73f;game_step_fields(g,.01f);assert(c->hp==84);
    f->speed=0;f->source=NATURAL;f->element=FIRE;g->field_dose_time[0]=2;weave_begin(g,f,5);
    g->time+=.45f;game_step_fields(g,.01f);assert(c->hp==80&&!elemental_burning(g,c));
    elemental_field_contact(g,c,WATER,4);assert(elemental_wet(g,c));elemental_field_contact(g,c,COLD,4);assert(elemental_frozen(g,c)&&!elemental_wet(g,c));
    g->time+=.81f;elemental_tick(g,c,.81f);assert(!elemental_frozen(g,c));
    float due=g->weave_runtime[0].next_hit;assert(game_save(g,"build/weave-clock.bin")&&game_load(g,t,"build/weave-clock.bin"));assert(g->weave_runtime[0].next_hit==due);remove("build/weave-clock.bin");
    puts("Source Loom: natural/arcane cost, beam/orbit profiles, terrain-relative 3D height, player momentum, stationary pulse cadence, moving single-hit IDs, capped material contact and saved clocks.");
    free(t);free(g);
}
