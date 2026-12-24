#include "../Tanuki/combat.h"
#include "../Tanuki/hero_models.h"
#include "../Leaf/fxgeo.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,123,TANUKI,TRAINING);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.body.pos=V3(0,terrain_height(t,0,0),0);g->hero.body.grounded=true;g->hero.yaw=0;
    Creature *a=game_spawn(g,WOLF,V3(0,0,2),true,false,-1);
    Creature *b=game_spawn(g,WOLF,V3(0,0,-2),true,false,-1);assert(a&&b);
    a->body.pos.y=b->body.pos.y=g->hero.body.pos.y;
    game_attack(g);assert(g->combat.slashing&&g->hero.combo==1);
    g->time+=.06f;combat_tick(g);assert(a->hp==a->max_hp);
    game_attack(g);assert(g->combat.buffered&&g->hero.combo==1);
    g->time+=.08f;combat_tick(g);assert(a->hp<a->max_hp&&b->hp==b->max_hp&&g->combat.hitstop>.04f);
    float hp=a->hp;combat_tick(g);assert(a->hp==hp&&g->combat.strikes==1);
    float frozen=g->time;game_step(g,(MoveInput){0},.02f);assert(g->time==frozen);
    g->time+=.05f;combat_tick(g);assert(g->hero.combo==2&&g->combat.slash_index==2&&!g->combat.buffered);
    g->time+=.14f;combat_tick(g);assert(g->combat.strikes==2);
    assert(!combat_start_roll(g,V3(1,0,0))); /* before .5 cancel */
    g->time+=.05f;combat_tick(g);assert(combat_start_roll(g,V3(1,0,0)));
    assert(g->combat.rolling&&g->hero.dodge==ROLL_IFRAMES&&!combat_vulnerable(g));
    g->time+=.34f;g->hero.dodge=0;combat_tick(g);
    assert(g->combat.rolling&&combat_vulnerable(g)); /* exposed recovery */
    assert(combat_receive(g,a,a->body.pos,9));assert(!combat_receive(g,a,a->body.pos,9));
    assert(!g->combat.rolling&&g->time<g->combat.hurt_until);
    Mesh m={0};leaf_fx_crescent(&m,V3(0,0,0),0,2,LEAF_PI,.5f,.12f,0,.30f,RGBA(1,1,.5f,1));
    assert(m.count>100&&!m.failed);
    for(size_t i=0;i<m.count;i++){assert(isfinite(m.v[i].position.x)&&isfinite(m.v[i].color.a));}
    mesh_clear(&m);Vec3 paw=V3(NAN,NAN,NAN);
    model_poko_motion(&m,(ModelRoot){V3(0,0,0),0,1},.6f,0,0,0,0,false,NULL,0,0,
        (HeroMotion){.combo=1,.slash_progress=.38f,.strike_contact=&paw});
    assert(isfinite(paw.x)&&isfinite(paw.y)&&isfinite(paw.z)&&vlen(paw)>.2f);
    mesh_free(&m);hero_models_destroy();free(t);free(g);
    puts("Source combat timeline: buffered claw, single delayed contact, hit-stop, roll cancel/recovery, hurt, solved-paw effect and tapered crescent passed.");
}
