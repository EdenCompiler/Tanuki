#include "../Tanuki/kinetics.h"
#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/room_doors.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/elemental.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float x,z,qx,qz,r,u;} EntryCase;
typedef struct {Element a,b;float duration;Element result;float life;} MixCase;
#include "fixtures/r39_integrated_physics.h"
#define N(a) (sizeof(a)/sizeof*(a))
static void eq(float a,float b){if(fabsf(a-b)>.0001f){fprintf(stderr,"%g != %g\n",a,b);abort();}}
int main(void){
    for(size_t i=0;i<N(entries);i++){EntryCase q=entries[i];eq(source_circle_entry(V3(q.x,0,q.z),V3(q.qx,0,q.qz),V3(0,0,0),q.r),q.u);}
    for(size_t i=0;i<N(mixes);i++){MixCase q=mixes[i];assert(source_mix_element(q.a,q.b)==q.result);eq(matter_duration(q.result,q.duration),q.life);}
    eq(source_circle_entry(V3(-2,0,0),V3(-1,0,0),V3(0,0,0),1),1);
    eq(source_circle_entry(V3(0,0,0),V3(0,0,0),V3(0,0,0),1),0);
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    assert(source_physics_active(g));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    unsigned planned=0;for(int i=0;i<g->building_count;i++){
        Building *lot=g->buildings+i;if(!room_is_source(lot)||lot->built)continue;
        RoomCircle walls[512];size_t count=room_source_wall_circles(lot,0,walls,512);
        for(size_t j=0;j<count&&j<512;j++){
            Vec3 at=V3(walls[j].x,terrain_height(t,walls[j].x,walls[j].z),walls[j].z);
            assert(!reference_scenery_blocks(t,at,.01f));planned++;
        }
    }
    assert(planned>10000);reference_scenery_close();
    g->building_count=1;g->object_count=0;g->creature_count=0;
    memset(g->civic_plot_mask,0,sizeof g->civic_plot_mask);memset(g->chronicle.monuments,0,sizeof g->chronicle.monuments);
    Building *b=g->buildings;*b=(Building){.pos=V3(0,0,0),.role=HOME,.town=0,.source_room=0xA7,.seed=42,.hp=12,.built=true};
    Vec3 raw=room_blueprint(b);b->width=raw.x;b->length=raw.z;b->height=raw.y;RoomPlan r=room_plan(b);
    Vec3 outside=room_world(b,V3(0,0,room_front(r,false)+1)),inside=room_world(b,V3(0,0,room_front(r,false)-.5f));
    assert(source_world_entry(g,outside,inside,.15f)>=0);
    assert(source_world_sweep(g,outside,vsub(inside,outside),.15f).hit);
    g->room_doors[0]=(RoomDoorState){.initialized=true,.seed=b->seed,.target_open=true};
    assert(source_world_entry(g,outside,inside,.15f)<0);
    Vec3 wall=room_world(b,V3(0,0,-r.d-1)),wall_end=room_world(b,V3(0,0,-r.d+.5f));
    assert(source_world_entry(g,wall,wall_end,.15f)>=0);
    b->hp=0;assert(source_world_entry(g,wall,wall_end,.15f)<0);
    b->hp=12;b->built=false;assert(source_world_entry(g,wall,wall_end,.15f)<0);
    g->building_count=0;
    Vec3 p=g->hero.body.pos;
    for(int i=0;i<7;i++)assert(world_deposit_matter(g,vadd(p,V3(i*3,0,0)),WATER,true));
    assert(g->doses[5].life>0&&g->doses[6].life==0);
    Vec3 recent=vadd(p,V3(18,0,0));assert(world_deposit_matter(g,vadd(recent,V3(1.6f,0,0)),COLD,true));
    assert(g->doses[0].element==ICE&&g->doses[5].life>0);eq(world_ground_traction(g,g->doses[0].pos),.3f);
    memset(g->doses,0,sizeof g->doses);memset(g->fields,0,sizeof g->fields);
    Creature *c=game_spawn(g,COMMA,vadd(p,V3(0,0,3)),true,false,-1);assert(c);
    Creature *boss=game_spawn(g,REDACTOR,vadd(p,V3(0,0,6)),true,false,-1);assert(boss);
    assert(source_ordinary_foe(g,c)&&!source_ordinary_foe(g,boss));eq(c->body.radius,.5f);eq(boss->body.radius,1.55f);
    float hp=boss->hp;source_foe_add_momentum(g,boss,V3(2,0,0));eq(vlen(g->source_kinetic_foe[boss-g->creatures].momentum),0);
    Projectile s={.pos=p,.element=FIRE,.active=true,.power=4};Vec3 end=vadd(p,V3(0,0,8));
    ShotHit hit=source_shot_trace(g,&s,end);assert(hit.kind==SHOT_CREATURE&&hit.index==c-g->creatures);
    Field *f=g->fields;*f=(Field){.active=true,.atmospheric=true,.source=NATURAL,.shape=DISC,.flow=ORBIT,.pos=vadd(p,V3(0,0,1)),.radius=1,.height=6,.life=3,.power=2};
    hit=source_shot_trace(g,&s,end);assert(hit.kind==SHOT_FIELD);
    s.element=NONE;hit=source_shot_trace(g,&s,end);assert(hit.kind==SHOT_CREATURE);
    f->pos=boss->body.pos;f->radius=3;weave_begin(g,f,5);g->weave_runtime[0].next_hit=g->time;game_step_fields(g,.01f);eq(boss->hp,hp);
    memset(g->fields,0,sizeof g->fields);g->creature_count=0;
    assert(game_source_lay(g,FIRE,true));assert(g->source_ground_shot[0]);
    assert(game_save(g,"build/r148-integrated.dat")&&game_load(g,t,"build/r148-integrated.dat"));assert(g->source_ground_shot[0]);
    remove("build/r148-integrated.dat");
    printf("%zu original projectile intersections and %zu material mix/deadline combinations; live built/open/ruined/planned barriers, six patches, carrier priority, boss immunity and save verified.\n",N(entries),N(mixes));
    printf("%u planned source wall locations have no stale static obstacle.\n",planned);
    free(g);free(t);reference_terrain_close();return 0;
}
