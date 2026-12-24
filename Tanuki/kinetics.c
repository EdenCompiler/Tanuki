#include "kinetics.h"
#include "matter_props.h"
#include "water_magic.h"
#include "objects.h"
bool kinetic_natural(const WorldObject *o){
    return o&&o->active&&o->movable&&!o->shrine&&o->kind!=OBJECT_ARCANE_STONE&&matter_shape(o->kind);
}
Vec3 kinetic_axis(const Game *g,const Body *b,bool sideways){
    Vec3 axis=V3(sinf(g->hero.yaw),0,cosf(g->hero.yaw));
    if(b!=&g->hero.body){
        Vec3 d=vsub(b->pos,g->hero.body.pos);d.y=0;if(vlen(d)>.05f)axis=vunit(d);
    }
    return sideways?V3(axis.z,0,-axis.x):axis;
}
float kinetic_read(const Game *g,const Body *b,bool side,bool vertical){
    return b->mass*(vertical?b->velocity.y:vdot(b->velocity,kinetic_axis(g,b,side)));
}
void kinetic_set(const Game *g,Body *b,float momentum,bool side,bool vertical){
    float v=momentum/fmaxf(.2f,b->mass);
    if(vertical){b->velocity.y=clampf(v,0,7);if(v>0)b->grounded=false;return;}
    Vec3 axis=kinetic_axis(g,b,side);
    /* Change one resolved component only. A second clause may author a
       perpendicular component without erasing the first. */
    b->velocity=vadd(b->velocity,vmul(axis,v-vdot(b->velocity,axis)));
    float h=hypotf(b->velocity.x,b->velocity.z),cap=10/fmaxf(.2f,b->mass);
    if(h>cap){b->velocity.x*=cap/h;b->velocity.z*=cap/h;}
}
void kinetic_buoyancy(Game *g,WorldObject *o,Vec3 *force,float dt){
    Body *b=&o->body;const MatterShape *shape=matter_shape(o->kind);
    if(!shape||o->shrine||b->pos.y>=WATER_LEVEL)return;
    WaterSample s=water_sample(g->terrain,b->pos.x,b->pos.z);
    if(!s.wet)return;
    float fraction=clampf((s.level-b->pos.y)/shape->height,0,1);
    float gravity=18*g->gravity*(b->gravity_scale>0?b->gravity_scale:1);
    force->y+=gravity*shape->displacement*fraction;
    /* Buoyant and immersed bodies have drag relative to the moving water. */
    float drag=1-expf(-dt*fraction*4.5f);
    b->velocity.x=lerpf(b->velocity.x,s.current.x,drag);b->velocity.z=lerpf(b->velocity.z,s.current.z,drag);
    b->velocity.y*=1-drag;
}
void kinetic_water_contact(Game *g,WorldObject *o){
    Body *b=&o->body;
    if(b->pos.y>WATER_LEVEL+.08f)return;
    if(water_ice_at(g,b->pos)&&b->velocity.y<=0){b->pos.y=WATER_LEVEL+.045f;b->velocity.y=0;b->grounded=true;return;}
    if(!water_sample(g->terrain,b->pos.x,b->pos.z).wet)return;
    if(o->element==NONE||o->element==FIRE||o->element==COLD||o->element==CHARGE){
        o->element=object_mix_element(o->element,WATER);o->element_time=matter_duration(o->element,2);
    }else if(o->element==WATER)o->element_time=fmaxf(o->element_time,.5f);
}
bool kinetic_damage_prop(Game *g,WorldObject *o,float damage){
    if(!kinetic_natural(o)||damage<=0||(o->kind!=OBJECT_CRATE&&o->kind!=OBJECT_BARREL&&o->kind!=OBJECT_POT))return false;
    o->integrity=fmaxf(0,o->integrity-damage);
    if(o->integrity>0)return false;
    o->active=false;
    Color color=o->kind==OBJECT_POT?RGB(.72f,.48f,.33f):RGB(.59f,.40f,.21f);
    game_burst(g,vadd(o->body.pos,V3(0,.35f,0)),color,18);
    game_notice(g,o->kind==OBJECT_POT?"The clay pot shattered.":"The timber container broke apart.");
    return true;
}
bool kinetic_player_blow(Game *g,Vec3 forward,bool radial,float range,float impulse){
    bool hit=false;
    for(int i=0;i<g->object_count;i++){
        WorldObject *o=&g->objects[i];if(!kinetic_natural(o))continue;
        Vec3 d=vsub(o->body.pos,g->hero.body.pos);if(fabsf(d.y)>1.3f)continue;
        d.y=0;float r=vlen(d);if(r>range+o->body.radius||(!radial&&r>.05f&&vdot(d,forward)<.27f*r))continue;
        Vec3 axis=r>.05f?vunit(d):forward;
        o->body.velocity=vadd(o->body.velocity,vmul(axis,impulse/fmaxf(.2f,o->body.mass)));
        game_burst(g,vadd(o->body.pos,V3(0,.25f,0)),RGB(.86f,.73f,.49f),4);
        hit=true;
    }
    return hit;
}
