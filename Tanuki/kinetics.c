#include "village_plan.h"
#include "kinetics.h"
#include "matter_props.h"
#include "water_magic.h"
#include "objects.h"
#include "magic.h"
#include <string.h>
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
        Vec3 d=vsub(o->body.pos,g->hero.body.pos);
        bool source=source_physics_active(g);
        if(!source&&fabsf(d.y)>1.3f)continue;
        d.y=0;float r=vlen(d);
        if(source){
            /* A combo finisher is not the belly drum; caller sets the
               source drum radius explicitly. */
            bool drum=radial&&range>=4.5f;
            if(r>=(drum?4.6f:2.6f)||(!drum&&r>.05f&&vdot(d,forward)<cosf(1.1f)*r))continue;
            Vec3 axis=r>.0001f?vunit(d):V3(0,0,0);
            body_source_push(&o->body,vmul(axis,drum?8.f:4.f),o->kind==OBJECT_ARCANE_STONE?22:10);
        }else{
            if(r>range+o->body.radius||(!radial&&r>.05f&&vdot(d,forward)<.27f*r))continue;
            Vec3 axis=r>.05f?vunit(d):forward;
            o->body.velocity=vadd(o->body.velocity,vmul(axis,impulse/fmaxf(.2f,o->body.mass)));
        }
        game_burst(g,vadd(o->body.pos,V3(0,.25f,0)),RGB(.86f,.73f,.49f),4);
        hit=true;
    }
    return hit;
}

#include "reference_scenery.h"
#include "dungeons.h"
#include "landmarks.h"
#include "room_doors.h"
#include "projectile_trace.h"
bool source_physics_active(const Game *g){return g&&g->terrain&&g->terrain->reference_grid&&g->mode==STORY;}
bool source_ordinary_foe(const Game *g,const Creature *c){
    return c&&c->alive&&c->hostile&&!c->soldier&&!c->boss_anchored&&c->gape<=0&&!source_foe_poise(g,c)&&
        c->species!=REDACTOR&&c->species!=OPEN_PARENTHESIS&&c->species!=KAKKO_BODY&&source_foe_dying_age(g,c)<0;
}
float source_world_height(const void *ctx,float x,float z){return terrain_height(((const Game*)ctx)->terrain,x,z);}
/* The live civic geometry is reconstructed only in the query's vicinity.
   Static scenery already excludes cleared building footprints. */
#define SOURCE_LOCAL_CIRCLES 16384
static size_t source_dynamic_circles(const Game *g,Vec3 from,Vec3 to,float radius,float *packed){
    size_t n=dungeon_source_gate_circles(g,packed,64);
    float x0=fminf(from.x,to.x)-radius-2,x1=fmaxf(from.x,to.x)+radius+2;
    float z0=fminf(from.z,to.z)-radius-2,z1=fmaxf(from.z,to.z)+radius+2;
    #define ADD_CIRCLE(X,Z,R) do{float cx=(X),cz=(Z),cr=(R);if(n<SOURCE_LOCAL_CIRCLES&&cx+cr>=x0&&cx-cr<=x1&&cz+cr>=z0&&cz-cr<=z1){packed[3*n]=cx;packed[3*n+1]=cz;packed[3*n+2]=cr;n++;}}while(0)
    for(int i=0;i<g->building_count;i++){
        const Building *b=g->buildings+i;if(!room_door_valid(b)||!room_is_source(b))continue;
        float extent=hypotf(b->width,b->length)+2;
        if(b->pos.x+extent<x0||b->pos.x-extent>x1||b->pos.z+extent<z0||b->pos.z-extent>z1)continue;
        RoomCircle circles[512];size_t k=room_source_wall_circles(b,0,circles,512);
        for(size_t j=0;j<k&&j<512;j++)ADD_CIRCLE(circles[j].x,circles[j].z,circles[j].r);
        const RoomDoorState *d=g->room_doors+i;
        bool open=d->initialized&&d->seed==b->seed&&d->target_open;
        if(!open){RoomCircle door[5];k=room_source_door_circles(b,door);
            for(size_t j=0;j<k;j++)ADD_CIRCLE(door[j].x,door[j].z,door[j].r);}
    }
    for(int i=0;i<TOWN_COUNT;i++){const HistoryMonument *m=g->chronicle.monuments+i;
        if(m->placed&&m->hp>0)ADD_CIRCLE(m->pos.x,m->pos.z,.70f);}
    for(int i=0;i<g->object_count;i++){const WorldObject *o=g->objects+i;
        if(o->active&&o->kind==OBJECT_INVENTION&&o->integrity>0)ADD_CIRCLE(o->body.pos.x,o->body.pos.z,.90f);}
    size_t count;const SourceCivicPlot *plots=civic_source_plots(&count);
    for(size_t i=0;i<count;i++){const SourceCivicPlot *q=plots+i;
        if(q->role<CIVIC_PLOT_STALL||q->role>CIVIC_PLOT_GATE||
           q->x+6<x0||q->x-6>x1||q->z+6<z0||q->z-6>z1||!civic_source_plot_intact(g,q))continue;
        if(q->role==CIVIC_PLOT_STALL)ADD_CIRCLE(q->x,q->z,1.45f);
        else if(q->role==CIVIC_PLOT_GATE){for(int sign=-1;sign<=1;sign+=2)ADD_CIRCLE(q->x+sign*4*cosf(q->yaw),q->z-sign*4*sinf(q->yaw),.82f);}
        else ADD_CIRCLE(q->x-1.1f*sinf(q->yaw),q->z-1.1f*cosf(q->yaw),.37f);
    }
    for(int i=0;i<TOWN_COUNT;i++)if(g->source_well_damage[i]<10){Vec3 w=village_world(i,7,0);ADD_CIRCLE(w.x,w.z,1.7f);}
    #undef ADD_CIRCLE
    return n;
}
DiscSweep source_world_sweep(const void *ctx,Vec3 from,Vec3 delta,float radius){
    const Game *g=ctx;float packed[SOURCE_LOCAL_CIRCLES*3];
    size_t n=source_dynamic_circles(g,from,vadd(from,delta),radius,packed);
    return reference_scenery_sweep(g->terrain,from,delta,radius,packed,n);
}
float source_world_entry(const Game *g,Vec3 from,Vec3 to,float radius){
    float packed[SOURCE_LOCAL_CIRCLES*3];size_t n=source_dynamic_circles(g,from,to,radius,packed);
    float best=reference_scenery_entry(g->terrain,from,to,radius);
    for(size_t i=0;i<n;i++){float u=source_circle_entry(from,to,V3(packed[3*i],0,packed[3*i+1]),packed[3*i+2]+radius);
        if(u>=0&&(best<0||u<best))best=u;}
    return best;
}
static Vec3 *source_momentum(Game *g,const Body *b){
    if(b==&g->hero.body)return &g->source_hero_momentum;
    for(int j=0;j<g->creature_count;j++)if(b==&g->creatures[j].body){
        if(g->source_kinetic_foe[j].seed!=g->creatures[j].seed){
            memset(&g->source_kinetic_foe[j],0,sizeof g->source_kinetic_foe[j]);g->source_kinetic_foe[j].seed=g->creatures[j].seed;
        }
        return &g->source_kinetic_foe[j].momentum;
    }
    return NULL;
}
static void momentum_add(Vec3 *p,Vec3 impulse,float cap){
    p->x+=impulse.x;p->z+=impulse.z;p->y=0;
    float d=sqrtf(p->x*p->x+p->z*p->z);if(d>cap){p->x*=cap/d;p->z*=cap/d;}
}
void source_hero_add_momentum(Game *g,Vec3 impulse,float cap){momentum_add(&g->source_hero_momentum,impulse,cap);}
void source_foe_add_momentum(Game *g,Creature *c,Vec3 impulse){
    if(!source_ordinary_foe(g,c))return;
    int j=(int)(c-g->creatures);if(j<0||j>=MAX_CREATURES)return;
    if(g->source_kinetic_foe[j].seed!=c->seed){
        memset(&g->source_kinetic_foe[j],0,sizeof g->source_kinetic_foe[j]);g->source_kinetic_foe[j].seed=c->seed;
    }
    momentum_add(&g->source_kinetic_foe[j].momentum,impulse,10);
}
float source_kinetic_read(Game *g,const Body *b,bool vertical){
    if(vertical)return b->mass*b->velocity.y;
    Vec3 *p=source_momentum(g,b);return p?vdot(*p,kinetic_axis(g,b,false)):kinetic_read(g,b,false,false);
}
void source_kinetic_set(Game *g,Body *b,float momentum,bool vertical){
    if(vertical){b->velocity.y=clampf(momentum/fmaxf(.05f,b->mass),0,7);if(momentum>0)b->grounded=false;return;}
    Vec3 axis=kinetic_axis(g,b,false),*p=source_momentum(g,b);
    if(p)*p=vmul(axis,momentum);
    else {b->velocity.x=axis.x*momentum/fmaxf(.05f,b->mass);b->velocity.z=axis.z*momentum/fmaxf(.05f,b->mass);}
}
void source_kinetic_override(Game *g,Body *b,int field,float value,float seconds){
    body_source_override(b,field,value,seconds,source_momentum(g,b)==NULL);
}
void source_hero_clear_physics(Game *g){
    g->source_hero_momentum=g->source_hero_drift=V3(0,0,0);g->hero_drive=(BodyDrive){0};
    Body *b=&g->hero.body;
    if(b->mass_time>0)b->mass=b->base_mass;
    if(b->friction_time>0)b->friction=b->base_friction;
    b->gravity_scale=1;b->gravity_time=b->mass_time=b->friction_time=0;
}
static Vec3 source_foe_resolve(Game *g,Vec3 pos,float radius){
    pos=source_world_sweep(g,pos,V3(0,0,0),radius).pos;
    return leaf_clamp_world_circle(pos,1782);
}
typedef struct {Game *g;Creature *foe;} SourceFoeContext;
static float foe_ground(const void *ctx,float x,float z){return source_world_height(((const SourceFoeContext*)ctx)->g,x,z);}
static Vec3 foe_resolve(const void *ctx,Vec3 p,float radius){
    const SourceFoeContext *c=ctx;p=source_foe_resolve(c->g,p,radius);
    if(c->foe->shrine>=32&&c->foe->shrine<32+INK_RING_COUNT){
        const InkRingDef *ring=ink_rings+(c->foe->shrine-32);Vec3 q=V3(p.x-ring->x,0,p.z-ring->z);
        q=leaf_clamp_world_circle(q,fmaxf(.5f,ring->radius-radius));p.x=ring->x+q.x;p.z=ring->z+q.z;
    }
    return p;
}
static bool foe_crag(const void *ctx,float x,float z){
    (void)ctx;static const int sites[]={1,4,5};
    for(unsigned j=0;j<sizeof sites/sizeof *sites;j++){const TravelCache *cache=magic_travel_caches+sites[j];float dx=x-cache->x,dz=z-cache->z;if(dx*dx+dz*dz<81)return true;}
    return false;
}
void source_foe_step(Game *g,Creature *c,Vec3 motor,float dt){
    int index=(int)(c-g->creatures);if(index<0||index>=MAX_CREATURES)return;
    if(g->source_kinetic_foe[index].seed!=c->seed){memset(&g->source_kinetic_foe[index],0,sizeof g->source_kinetic_foe[index]);g->source_kinetic_foe[index].seed=c->seed;}
    Vec3 *p=&g->source_kinetic_foe[index].momentum;
    body_source_expire(&c->body,dt,false);
    bool active=c->body.mass_time>0||c->body.friction_time>0||c->body.gravity_time>0||vdot(*p,*p)>.000001f;
    float m=c->body.mass_time>0?c->body.mass/fmaxf(.05f,c->body.base_mass):1;
    float f=c->body.friction_time>0?c->body.friction/fmaxf(.05f,c->body.base_friction):1;
    Vec3 old=g->source_kinetic_foe[index].driving?g->source_kinetic_foe[index].drive:motor;
    SourceFoeContext ctx={g,c};
    SourceFoeMotion move=body_source_foe_motion(c->body.pos,old,motor,p,m,f,dt,c->body.radius,active,foe_ground,foe_resolve,foe_crag,&ctx);
    c->body.pos=move.pos;c->body.grounded=true;c->body.velocity=move.velocity;
    g->source_kinetic_foe[index].driving=active;g->source_kinetic_foe[index].drive=move.drive;
}
void source_hero_contact_props(Game *g,Vec3 before){
    Body *hero=&g->hero.body;Vec3 p=hero->pos;bool hit=false;
    for(int j=0;j<g->object_count;j++){
        WorldObject *o=&g->objects[j];const MatterShape *s=matter_shape(o->kind);
        if(!o->active||!o->movable||o->shrine||!s||o->kind==OBJECT_LOG)continue;
        Vec3 b=o->body.pos;float d=xzdist(p,b),r=.5f+s->radius;
        if(d>=r||p.y>=b.y+s->height||p.y+.7f<b.y)continue;
        Vec3 direction=d>.0001f?V3((b.x-p.x)/d,0,(b.z-p.z)/d):V3(0,0,0);
        float toward=fmaxf(0,vdot(direction,hero->velocity));
        if(toward>.2f)body_source_push(&o->body,vmul(direction,fminf(.65f,.085f*toward*hero->mass)),o->kind==OBJECT_ARCANE_STONE?22:10);
        if(d<.05f){p.x=before.x;p.z=before.z;}else{p.x=b.x-direction.x*(r+.015f);p.z=b.z-direction.z*(r+.015f);}
        p=source_foe_resolve(g,p,.5f);
        if(terrain_height(g->terrain,p.x,p.z)<-1.2f){p.x=before.x;p.z=before.z;}
        hit=true;
    }
    if(hit){p.y=fmaxf(p.y,terrain_height(g->terrain,p.x,p.z));hero->pos=p;hero->velocity.x=hero->velocity.z=0;g->source_hero_drift=V3(0,0,0);g->hero_drive.ready=false;}
}
