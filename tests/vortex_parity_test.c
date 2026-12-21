#include "../Tanuki/world.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/elemental.h"
#include "../Tanuki/matter_props.h"
#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/city.h"
#include "../Tanuki/water_magic.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

static bool near(float a,float b){return fabsf(a-b)<.001f;}
static Field storm(Vec3 p,Energy e){
    return (Field){.pos=p,.radius=e==NATURAL?4.7f:5.7f,.height=5,.power=e==NATURAL?2.6f:4,
        .life=e==NATURAL?4.5f:5.5f,.source=e,.flow=ORBIT,.shape=DISC,.active=true,.atmospheric=true};
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,TRAINING);
    g->object_count=g->building_count=0;game_reindex_buildings(g);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    Vec3 p=V3(0,water_magic_height(t,0,0),0);
    Field *f=&g->fields[0];*f=storm(p,NATURAL);
    Vec3 v=field_vector(f,vadd(p,V3(f->radius*.5f,0,0)));
    assert(near(v.x,-2.255f)&&near(v.z,-4.1f)&&v.y==0);
    assert(vlen(field_vector(f,p))==0&&vlen(field_vector(f,vadd(p,V3(f->radius,0,0))))==0);
    assert(!vortex_core_contains(f,vadd(p,V3(f->radius*.8f,0,0))));
    *f=storm(p,ARCANE);v=field_vector(f,vadd(p,V3(f->radius*.5f,0,0)));
    assert(near(v.x,-3.025f)&&near(v.z,-5.5f));
    assert(world_move_field(g,f,1)&&near(f->pos.z,p.z+.65f));

    *f=storm(p,NATURAL);g->hero.body.pos=vadd(p,V3(2,0,0));g->hero.body.mass=1;g->hero.body.velocity=V3(0,0,0);
    Creature *c=game_spawn(g,IMP,vadd(p,V3(1,0,0)),true,false,-1);assert(c);c->hp=c->max_hp=100;
    Creature *boss=game_spawn(g,REDACTOR,vadd(p,V3(-1,0,0)),true,false,-1);assert(boss);boss->hp=boss->max_hp=100;
    g->time=0;weave_begin(g,f,5);
    g->time=.69f;game_step_fields(g,.01f);assert(c->hp==100&&vlen(g->hero.body.velocity)>.01f&&vlen(c->body.velocity)>.01f);
    g->time=.70f;game_step_fields(g,.01f);assert(c->hp==96&&boss->hp==100&&vlen(boss->body.velocity)==0);
    g->time=.71f;game_step_fields(g,.01f);assert(c->hp==96);
    c->shield=true;g->time=2.2f;game_step_fields(g,.01f);assert(c->hp==96);
    c->shield=false;g->time=3.7f;game_step_fields(g,.01f);assert(c->hp==92);
    *f=storm(p,ARCANE);weave_begin(g,f,5);
    g->time+=.7f;game_step_fields(g,.01f);assert(c->hp==84);

    /* The outer band is force only. Only actual material bolts enter
       the storm's inner 72% cylinder. */
    c->alive=boss->alive=false;*f=storm(p,ARCANE);
    Projectile shot={.pos=vadd(p,V3(4.5f,2,-8)),.element=FIRE,.active=true,.vel=V3(0,0,16)};
    Vec3 end=vadd(p,V3(4.5f,2,8));
    assert(shot_trace(g,&shot,end).kind!=SHOT_FIELD);
    shot.pos=vadd(p,V3(0,2,-8));end=vadd(p,V3(0,2,8));
    ShotHit hit=shot_trace(g,&shot,end);
    assert(hit.kind==SHOT_FIELD&&near(hit.t,(8-.72f*f->radius)/16));
    shot.element=NONE;assert(shot_trace(g,&shot,end).kind!=SHOT_FIELD);

    /* One source status is consumed and the finite expiry is inherited. */
    c->alive=true;c->hp=100;c->body.pos=vadd(p,V3(1,0,0));
    elemental_contact(g,c,FIRE,1);assert(elemental_burning(g,c));
    weave_begin(g,f,5);game_step_fields(g,.01f);
    assert(f->element==FIRE&&g->field_dose_time[0]<=3&&!elemental_burning(g,c)&&g->vortex_absorbed_status[0]);
    float remaining=g->field_dose_time[0];
    g->object_count=1;matter_configure(&g->objects[0],OBJECT_CRATE,vadd(p,V3(-1,0,0)));
    g->time+=.7f;game_step_fields(g,.01f);
    assert(c->hp==84&&g->objects[0].element==FIRE&&g->objects[0].element_time<=remaining);
    g->field_dose_time[0]=.005f;g->objects[0].element=NONE;g->objects[0].element_time=0;
    elemental_contact(g,c,WATER,1);assert(elemental_wet(g,c));
    game_step_fields(g,.01f);assert(f->element==NONE&&elemental_wet(g,c));
    assert(game_save(g,"build/vortex-clock.bin")&&game_load(g,t,"build/vortex-clock.bin"));
    assert(g->vortex_absorbed_status[0]);remove("build/vortex-clock.bin");
    /* New storm may pick up a real finite carrier, not renew a copied
       dose; ground patches combine only inside the core. */
    f=&g->fields[0];*f=storm(p,NATURAL);weave_begin(g,f,5);
    g->objects[0].element=FIRE;g->objects[0].element_time=.4f;
    game_step_fields(g,.01f);assert(f->element==FIRE&&g->field_dose_time[0]<=.4f&&g->objects[0].element==NONE);
    g->doses[0]=(Dose){p,WATER,.3f,1};
    game_step_fields(g,.01f);assert(f->element==STEAM&&g->field_dose_time[0]<=.3f&&g->doses[0].life==0);
    f->life=.005f;game_step_fields(g,.01f);assert(!f->active);
    puts("Atmospheric source: exact force vectors, .65m/s drift, 4/8 native hit units on .7/1.5s cadence, guarded/boss-safe hits, swept core, finite transfer, status latch and save verified.");
    free(t);free(g);
}
