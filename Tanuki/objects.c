#include "resources.h"
#include "soundscape.h"
#include "elemental.h"
#include "chronicle.h"
#include "matter_props.h"
#include "room_doors.h"
#include "../Leaf/surface.h"
#include "objects.h"
#include "water_magic.h"
#include "kinetics.h"
#include "projectile_trace.h"
#include "dungeons.h"
#include "models.h"
#include "sculpts.h"
#include "../Leaf/architecture.h"
#include "../Leaf/shapes.h"
#include <stdio.h>
#include <string.h>
static void add(Game *g, ObjectKind type, float x, float z, bool mobile, float mass) {
    if (g->object_count >= MAX_OBJECTS)
        return;
    WorldObject *o = &g->objects[g->object_count++];
    *o = (WorldObject){.body = {.pos = V3(x, terrain_height(g->terrain, x, z), z),
                                .mass = mass,
                                .friction = mobile ? 1.3f : 9,
                                .radius = type == OBJECT_STONE ? .32f : .23f,
                                .gravity_scale = 1},
                       .kind = type,
                       .active = true,
                       .movable = mobile,
                       .integrity = 20};
    if (type == OBJECT_WATER) {
        o->element = WATER;
        o->element_time = 1e6f;
    }
    if (type == OBJECT_EMBER) {
        o->element = FIRE;
        o->element_time = 1e6f;
    }
}
void objects_init(Game *g) {
    if((!g->seed||g->terrain->reference_grid)&&(g->mode==STORY||g->mode==SANDBOX)){
        /* Canonical source world has no spellable lanterns in the opening
           garden: those eight lights are architecture, not game entities.
           The 22 authored withered trees are actual world-edit subjects. */
        static const float trees[][2]={{-16,-14},{2,-24},{26,-26},{44,6},{-44,34},{-52,-30},{8,40},{-10,48},
            {74,14},{62,-34},{-184,-60},{-166,-74},{-112,-22},{178,62},{140,24},{176,20},{-4,158},{-48,176},
            {-140,118},{-90,134},{88,-132},{140,-112}};
        for(unsigned i=0;i<sizeof trees/sizeof *trees;i++)add(g,OBJECT_WITHERED,trees[i][0],trees[i][1],false,20);
        return;
    }
    if(g->mode==STORY||g->mode==SANDBOX){
        /* The four entrance lamps are authored scenery AND spell targets,
           not a second randomly scattered set of duplicate stone lamps. */
        const float lamps[][2]={{-4,8},{4.8f,7.6f},{-7.5f,2},{9,-2}};
        for(int i=0;i<4;i++){add(g,OBJECT_LANTERN,lamps[i][0],lamps[i][1],false,5);g->objects[g->object_count-1].radiance=.65f;}
        /* Keep the interactive materials in two planting/working beds
           outside the clear path and teahouse rather than the plaza. */
        add(g,OBJECT_SPROUT,11.5f,2.5f,false,1);
        add(g,OBJECT_SPROUT,12.5f,3.6f,false,1);
        add(g,OBJECT_SPROUT,11.6f,4.8f,false,1);
        add(g,OBJECT_STONE,-8.5f,1.2f,true,2);
        add(g,OBJECT_STONE,-9.4f,2.2f,true,2.8f);
        add(g,OBJECT_LOG,-9.4f,3.5f,true,1.1f);
        add(g,OBJECT_WATER,0,28,false,100);
        add(g,OBJECT_EMBER,9.6f,3.4f,false,100);
    }else{
        add(g, OBJECT_LANTERN, -3, -7, false, 5);
        add(g, OBJECT_LANTERN, 3, -7, false, 5);
        add(g, OBJECT_LANTERN, -3, 4, false, 5);
        add(g, OBJECT_LANTERN, 3, 4, false, 5);
        add(g, OBJECT_SPROUT, -5, 4, false, 1);
        add(g, OBJECT_SPROUT, 5, 5, false, 1);
        add(g, OBJECT_SPROUT, -4, 9, false, 1);
        add(g, OBJECT_STONE, -6, -1, true, 2);
        add(g, OBJECT_STONE, 5, 9, true, 2.8f);
        add(g, OBJECT_LOG, 7, -4, true, 1.1f);
        add(g, OBJECT_WATER, 0, 28, false, 100);
        add(g, OBJECT_EMBER, -8, 9, false, 100);
    }
    for (int i = 0; i < TOWN_COUNT; i++) {
        Vec3 p = town_defs[i].pos;
        add(g, OBJECT_LANTERN, p.x + 3, p.z + 5, false, 5);
        add(g, OBJECT_SPROUT, p.x - 4, p.z + 5, false, 1);
        add(g, OBJECT_STONE, p.x + 7, p.z + 7, true, 2);
        add(g, OBJECT_LOG, p.x + 9, p.z - 4, true, 1);
    }
}
WorldObject *objects_nearest(Game *g, int type, float reach) {
    WorldObject *best = NULL;
    for (int k = 0; k < g->object_count; k++) {
        WorldObject *o = &g->objects[k];
        if (!o->active || (type >= 0 && o->kind != (ObjectKind)type) || (type == -2 && !o->movable))
            continue;
        float d = xzdist(g->hero.body.pos, o->body.pos);
        if (d < reach) {
            reach = d;
            best = o;
        }
    }
    return best;
}
Element object_mix_element(Element a, Element b) {
    if (b == NONE)
        return a;
    if (a == NONE || a == b)
        return b;
    if ((a == FIRE && (b == WATER || b == ICE || b == COLD)) ||
        (b == FIRE && (a == WATER || a == ICE || a == COLD)))
        return STEAM;
    if ((a == COLD && b == WATER) || (a == WATER && b == COLD))
        return ICE;
    if ((a == ICE && (b == WATER || b == COLD)) ||
        (b == ICE && (a == WATER || a == COLD)))
        return ICE;
    if ((a == WATER && b == CHARGE) || (a == CHARGE && b == WATER))
        return CONDUCTIVE;
    if ((a == CONDUCTIVE && (b == WATER || b == CHARGE)) ||
        (b == CONDUCTIVE && (a == WATER || a == CHARGE))) return CONDUCTIVE;
    return b;
}

Element source_mix_element(Element a,Element b){
    if((a==FIRE&&(b==WATER||b==ICE||b==COLD))||(b==FIRE&&(a==WATER||a==ICE||a==COLD)))return STEAM;
    if((a==WATER&&b==COLD)||(a==COLD&&b==WATER))return ICE;
    if((a==WATER&&b==CHARGE)||(a==CHARGE&&b==WATER))return CONDUCTIVE;
    if(a==ICE&&b==WATER)return ICE;
    return b;
}
float matter_duration(Element element,float seconds) {
    return element==STEAM?fminf(seconds,1.8f):seconds;
}
void field_deposit_matter(Game *g,Field *f,Element element,float seconds) {
    if(element==NONE||seconds<=0||!f->active)return;
    Element prior=f->element;
    f->element=source_physics_active(g)?source_mix_element(g->field_dose_time[f-g->fields]>0?f->element:NONE,element):object_mix_element(f->element,element);
    if(prior!=f->element)sound_emit(g,sound_element(f->element),f->pos,.68f,true);
    g->field_dose_time[f-g->fields]=matter_duration(f->element,fminf(f->life,fminf(f->atmospheric&&source_physics_active(g)?3.f:3.5f,seconds)));
}

bool world_deposit_matter(Game *g, Vec3 point, Element element, bool apply) {
    if (element == NONE)
        return false;
    if(source_physics_active(g)){
        if(!apply)return true;
        Dose next[6];float ticks[6];int count=0;Element prior=NONE;bool matched=false;
        for(int i=0;i<MAX_DOSES;i++){
            Dose *d=g->doses+i;if(d->life<=0)continue;
            if(!matched&&xzdist(point,d->pos)<1.7f){prior=d->element;matched=true;continue;}
            if(count<5){next[count]=*d;ticks[count++]=g->ground_dose_tick[i];}
        }
        if(!matched&&terrain_height(g->terrain,point.x,point.z)<.1f)prior=WATER;
        element=source_mix_element(prior,element);point.y=terrain_height(g->terrain,point.x,point.z);
        memset(g->doses,0,sizeof g->doses);memset(g->ground_dose_tick,0,sizeof g->ground_dose_tick);
        g->doses[0]=(Dose){point,element,matter_duration(element,4),1.5f};
        for(int i=0;i<count;i++){g->doses[i+1]=next[i];g->ground_dose_tick[i+1]=ticks[i];}
        sound_emit(g,sound_element(element),point,.68f,true);return true;
    }
    bool surface=point.y<=WATER_LEVEL+.075f&&water_sample(g->terrain,point.x,point.z).wet;
    if(surface)point.y=WATER_LEVEL;
    Dose *slot = NULL;
    for (int i = 0; i < MAX_DOSES; ++i) {
        Dose *d = &g->doses[i];
        if (d->life <= 0) {
            if (!slot)
                slot = d;
        } else if (xzdist(point, d->pos) < d->radius &&
                   fabsf(point.y - d->pos.y) < .65f) {
            if (apply) {
                d->element = object_mix_element(d->element, element);
                if(surface&&(d->element==FIRE||d->element==COLD||d->element==CHARGE))d->element=object_mix_element(WATER,d->element);
                d->life = matter_duration(d->element,4);
                sound_emit(g,sound_element(d->element),d->pos,.68f,true);
                g->ground_dose_tick[i]=0;
            }
            return true;
        }
    }
    if (!slot)
        return false;
    if (apply) {
        if(surface)element=object_mix_element(WATER,element);
        *slot = (Dose){point, element, matter_duration(element,4), 1.3f};
        sound_emit(g,sound_element(element),point,.68f,true);
        g->ground_dose_tick[slot-g->doses]=0;
    }
    return true;
}

float world_ground_traction(const Game *g, Vec3 point) {
    float factor = 1;
    if(source_physics_active(g)){
        const Dose *best=NULL;for(int i=0;i<MAX_DOSES;i++){const Dose *d=&g->doses[i];if(d->life>0&&xzdist(point,d->pos)<1.5f&&!best)best=d;}
        return !best?1:best->element==ICE?.3f:best->element==WATER?.65f:1;
    }
    for (int i = 0; i < MAX_DOSES; ++i) {
        const Dose *d = &g->doses[i];
        if (d->life > 0 && xzdist(point, d->pos) < d->radius &&
            fabsf(point.y - d->pos.y) < .55f) {
            if (d->element == ICE)
                return .3f;
            if (d->element == WATER || d->element==CONDUCTIVE)
                factor = .65f;
        }
    }
    return factor;
}

static void exchange_matter(WorldObject *a, WorldObject *b) {
    if (a->element == b->element || (a->element == NONE && b->element == NONE))
        return;
    /* Matter lives on one carrier until contact, not a fresh duration per hop. */
    if (a->element != NONE && b->element == NONE) {
        b->element = a->element;
        b->element_time = a->element_time;
        a->element = NONE;
        a->element_time = 0;
    } else if (b->element != NONE && a->element == NONE) {
        exchange_matter(b, a);
    } else {
        b->element = object_mix_element(a->element, b->element);
        b->element_time = matter_duration(b->element,fminf(a->element_time,3));
        a->element = NONE;
        a->element_time = 0;
    }
}

void world_apply_element(Game *g,Creature *c,Element e,float power){
    elemental_contact(g,c,e,power);
}
void world_element_step(Game *g,Creature *c,float dt){
    elemental_tick(g,c,dt);
}
bool object_shot_apply(Game *g,Projectile *p,int i){
    if(i<0||i>=g->object_count||!g->objects[i].active)return false;
    WorldObject *o=&g->objects[i];
    if (o->kind == OBJECT_INVENTION) {
        o->integrity = fmaxf(0, o->integrity - p->power);
        if (o->integrity <= 0) {
            o->active = false;
            game_history(g, "A civic invention was destroyed. The workshop must rebuild it.");
        }
    }
    if (o->kind == OBJECT_LANTERN && p->element == FIRE)
        o->radiance = 1;
    if (o->kind == OBJECT_SPROUT && p->element == WATER)
        o->growth = 1;
    if (o->movable) {
        if(source_physics_active(g)&&p->element!=NONE&&matter_shape(o->kind)&&!o->shrine){
            o->element=source_mix_element(o->element_time>0?o->element:NONE,p->element);
            o->element_time=matter_duration(o->element,5);return true;
        }
        if(kinetic_damage_prop(g,o,p->power*.45f))return true;
        o->body.velocity =
            vadd(o->body.velocity, vmul(p->vel, p->power * .06f / fmaxf(.2f, o->body.mass)));
        if(p->element!=NONE){
            o->element=object_mix_element(o->element,p->element);
            o->element_time=matter_duration(o->element,5);
        }
    }
    return true;
}
bool object_shot_hit(Game *g,Projectile *p){
    for(int i=0;i<g->object_count;i++){
        const WorldObject *o=&g->objects[i];
        if(o->active&&xzdist(p->pos,o->body.pos)<=o->body.radius+.3f&&fabsf(p->pos.y-o->body.pos.y)<=1.1f)
            return object_shot_apply(g,p,i);
    }
    return false;
}
float object_forage_matter(Game *g, Field *f, Element e) {
    for (int i = 0; i < g->object_count; i++) {
        WorldObject *o = &g->objects[i];
        if (o->active && o->element_time > 0 && o->element == e && field_contains_world(g,f,o->body.pos)) {
            float duration=o->element_time;
            if (o->movable) {
                o->element = NONE;
                o->element_time = 0;
            }
            return duration;
        }
    }
    return 0;
}
bool objects_can_conjure(const Game *g) {
    bool space = g->object_count < MAX_OBJECTS;
    for (int i = 0; i < g->object_count; ++i) {
        const WorldObject *o = &g->objects[i];
        if (o->active && o->kind == OBJECT_ARCANE_STONE)
            return false;
        if (!o->active && o->kind == OBJECT_ARCANE_STONE)
            space = true;
    }
    return space;
}

void object_conjure_boulder(Game *g) {
    if (!objects_can_conjure(g))
        return;
    WorldObject *slot = NULL;
    for (int i = 0; i < g->object_count; ++i)
        if (!g->objects[i].active && g->objects[i].kind == OBJECT_ARCANE_STONE) {
            slot = &g->objects[i];
            break;
        }
    if (!slot)
        slot = &g->objects[g->object_count++];
    Vec3 direction = V3(sinf(g->hero.yaw), 0, cosf(g->hero.yaw));
    bool source=source_physics_active(g);
    Vec3 pos = vadd(g->hero.body.pos, vadd(vmul(direction, source?1.7f:1.1f), V3(0, source?0:.6f, 0)));
    if(source)pos.y=terrain_height(g->terrain,pos.x,pos.z);
    *slot = (WorldObject){
        .body = {.pos = pos, .velocity = vadd(vmul(direction, source?17.f/1.6f:12), V3(0, source?3.2f:1.5f, 0)),
                 .mass = 1.6f, .friction = .50f, .radius = .68f, .gravity_scale = 1},
        .kind = OBJECT_ARCANE_STONE, .active = true, .movable = true, .lifetime = 8
    };
    g->source_object_ids[slot-g->objects]=source_entity_create(g);
    g->source_arcane_pending[slot-g->objects]=source;
    g->object_rotation[slot-g->objects]=(Quat){0,0,0,1};
    game_burst(g, pos, RGB(.67f, .48f, .97f), 10);
}

/* Buildings expose doorway gaps rather than filling their footprint. Substeps
   keep fast objects from crossing a thin slab between simulation ticks. */
static void object_walls(Game *g, Body *body, Vec3 before) {
    Vec3 end = body->pos;
    float r = body->radius, pad = r + .16f;
    RectXZ sweep = {fminf(before.x, end.x) - pad, fminf(before.z, end.z) - pad,
                    fmaxf(before.x, end.x) + pad, fmaxf(before.z, end.z) + pad};
    if (xzdist(before, end) < .0001f)
        return;
    uint32_t nearby[MAX_BUILDINGS];
    size_t count = game_building_candidates(g, sweep, nearby, MAX_BUILDINGS);
    int steps = (int)ceilf(xzdist(before, end) / fminf(.22f, pad));
    Vec3 safe = before;
    for (int i = 1; i <= steps; ++i) {
        Vec3 probe = vlerp(before, end, (float)i / (float)steps);
        bool blocked = body->mass>0&&terrain_height(g->terrain,probe.x,probe.z)-terrain_height(g->terrain,safe.x,safe.z)>.24f+fmaxf(0,safe.y-terrain_height(g->terrain,safe.x,safe.z));
        blocked|= ((g->mode == STORY || g->mode == SANDBOX) &&
                        probe.y < terrain_height(g->terrain, probe.x, probe.z) + 2 &&
                        opening_prop_blocks(g->terrain, probe, r));
        for (size_t j = 0; !blocked && j < count; ++j) {
            const Building *b = &g->buildings[nearby[j]];
            if (!b->built || b->hp <= 0 || b->role == FARM || probe.y > b->pos.y + b->height)
                continue;
            RoomPlan p=room_plan(b);Vec3 q=room_local(b,probe),prev=room_local(b,safe);
            if(q.y>p.deck+p.level+(p.upper?p.upper_height:0))continue;
            if(room_door_crossed(g,b,prev,q,r)){blocked=true;continue;}
            bool upper=p.upper&&q.y>=p.upper_floor-.02f;
            for(unsigned face=0;face<p.sides;face++){
                Vec3 a=room_corner(p,upper,face),c=room_corner(p,upper,(face+1)%p.sides);
                Vec3 d=vsub(c,a);float length=xzdist(a,c),along=vdot(vsub(q,a),d)/fmaxf(.001f,length);
                if(along<-pad||along>length+pad)continue;
                if(face==0&&!upper&&fabsf(q.x)<p.gap*.5f-r&&q.y<p.deck+p.door_height)continue;
                float a0=room_signed_edge(a,c,prev),a1=room_signed_edge(a,c,q);
                if((fabsf(a1)<pad&&fabsf(a1)<fabsf(a0))||a0*a1<0){blocked=true;break;}
            }

        }
        if (blocked) {
            body->pos.x = safe.x;
            body->pos.z = safe.z;
            body->velocity.x *= -.20f;body->velocity.z *= -.20f;
            break;
        }
        safe = probe;
    }
    dungeon_resolve_move(g, body, before);
}

bool world_move_field(Game *g, Field *f, float dt) {
    if(f->atmospheric){
        /* Wind drifts rather than acting like a launched solid projectile.
           Keep the source circle inside the native world's terrain bounds. */
        Vec3 p=vadd(f->pos,V3(.65f*dt*sinf(f->yaw),0,.65f*dt*cosf(f->yaw)));
        float radius=TERRAIN_SIZE*.5f-(source_physics_active(g)?18:20),d=hypotf(p.x,p.z);
        if(d>radius){p.x*=radius/d;p.z*=radius/d;}
        p.y=water_magic_height(g->terrain,p.x,p.z);f->pos=p;return true;
    }
    if (f->speed <= 0)
        return true;
    Vec3 before = f->pos;
    Vec3 velocity = V3(sinf(f->yaw) * f->speed, 0, cosf(f->yaw) * f->speed);
    Vec3 wanted = vadd(before, vmul(velocity, dt));
    if(source_physics_active(g)){
        if(terrain_height(g->terrain,wanted.x,wanted.z)<-1.2f||hypotf(wanted.x,wanted.z)>1781.7f)return false;
        if(source_world_entry(g,before,wanted,.16f)>=0)return false;
        f->pos=wanted;f->pos.y=terrain_height(g->terrain,wanted.x,wanted.z);return true;
    }
    Body center = {.pos = wanted, .velocity = velocity,
                   .radius = f->atmospheric?clampf(f->radius*.15f,.12f,.45f):.16f};
    object_walls(g, &center, before);
    if(!f->atmospheric&&(g->mode==STORY||g->mode==SANDBOX)){
        int n=(int)ceilf(xzdist(before,wanted)/.16f);for(int k=1;k<=n;k++){Vec3 p=vlerp(before,wanted,k/(float)n);p.y=water_magic_height(g->terrain,p.x,p.z);if(resources_blocks(g,p,.16f))return false;}
    }
    if (xzdist(center.pos, wanted) > .001f)
        return false;
    f->pos = center.pos;
    f->pos.y = water_magic_height(g->terrain,f->pos.x,f->pos.z);
    return true;
}

static void object_impact(Game *g, WorldObject *o, Vec3 before) {
    Body *b = &o->body;
    float speed = hypotf(b->velocity.x, b->velocity.z);
    if(source_physics_active(g)&&matter_shape(o->kind)&&!o->shrine){
        if(speed<=2.1f||b->pos.y-terrain_height(g->terrain,b->pos.x,b->pos.z)>1.7f||g->time<o->impact_ready)return;
        for(int k=0;k<g->creature_count;k++){
            Creature *c=&g->creatures[k];if(!c->alive||!c->hostile||c->soldier||c->gape>0||xzdist(b->pos,c->body.pos)>=b->radius+c->body.radius)continue;
            float power=o->kind==OBJECT_ARCANE_STONE?12:4;
            game_damage_status_limit(g,c,power,DAMAGE_GUARD,power);
            if(c->alive&&o->element!=NONE)elemental_field_contact(g,c,o->element,4);
            b->velocity.x=b->velocity.z=0;o->impact_ready=g->time+.8f;
            game_burst(g,vadd(b->pos,V3(0,.5f,0)),RGB(.7f,.6f,.46f),7);return;
        }
        return;
    }

    if (speed < 2.8f || g->time < o->impact_ready || o->shrine)
        return;
    Creature *best = NULL;
    float first = 2;
    for (int i = 0; i < g->creature_count; ++i) {
        Creature *c = &g->creatures[i];
        if (!c->alive || !c->hostile)
            continue;
        float hit = sweep_circle(before, b->pos, b->radius + c->body.radius, c->body.pos);
        if (hit >= 0 && hit < first && fabsf(lerpf(before.y, b->pos.y, hit) - c->body.pos.y) < 1) {
            best = c;
            first = hit;
        }
    }
    if (best) {
        bool arcane = o->kind == OBJECT_ARCANE_STONE;
        float power = clampf(speed * sqrtf(b->mass) * (arcane ? .8f : .45f), 2, arcane ? 18 : 9);
        best->body.velocity = vadd(best->body.velocity, vmul(b->velocity, .22f));
        if (o->element != NONE)
            world_apply_element(g, best, o->element, power);
        game_damage(g, best, power);
        b->velocity = vmul(b->velocity, .45f);
        o->impact_ready = g->time + .38f;
    }
}

void objects_step(Game *g, float dt) {
    for (int i = 0; i < g->object_count; i++) {
        WorldObject *o = &g->objects[i];
        if (!o->active)
            continue;
        if (!o->movable)
            continue;
        if (o->kind == OBJECT_ARCANE_STONE && (o->lifetime -= dt) <= 0) {
            o->active = false;
            game_burst(g, o->body.pos, RGB(.67f, .48f, .97f), 8);
            continue;
        }
        bool source=source_physics_active(g)&&matter_shape(o->kind)&&o->kind!=OBJECT_LOG&&!o->shrine;
        if(source&&g->source_arcane_pending[i]){
            g->source_arcane_pending[i]=0;
            DiscSweep test=source_world_sweep(g,o->body.pos,V3(0,0,0),o->body.radius);
            if(xzdist(test.pos,o->body.pos)>.1f||terrain_height(g->terrain,o->body.pos.x,o->body.pos.z)<-1.2f){o->active=false;continue;}
        }
        Vec3 force = V3(0, 0, 0);
        for (int k = 0; k < MAX_FIELDS; k++) {
            Field *f = &g->fields[k];
            if (field_contains_world(g,f,o->body.pos)) {
                force = vadd(force, field_vector_world(g,f,o->body.pos));
                if (!source && !f->atmospheric && o->element_time > 0 && o->element!=NONE && f->element != o->element) {
                    field_deposit_matter(g,f,o->element,o->element_time);
                    o->element = NONE;
                    o->element_time = 0;
                }
            }
        }
        if (o->element_time > 0) {
            o->element_time -= dt;
            if (o->element_time <= 0)
                o->element = NONE;
        }
        Vec3 before = o->body.pos;
        if(source){
            /* Field impulses have already been applied in source clock order. */
            const MatterShape *material=matter_shape(o->kind);
            float relative=o->body.pos.y-terrain_height(g->terrain,o->body.pos.x,o->body.pos.z);
            float grip=(o->element==ICE?.25f:o->element==WATER?.55f:1)*world_ground_traction(g,before);
            bool active=xzdist(g->hero.body.pos,before)<38||fabsf(o->body.velocity.x)+fabsf(o->body.velocity.z)>1e-6f||relative>.02f||fabsf(o->body.velocity.y)>.001f;
            if(active){
                body_source_prop_step(&o->body,source_world_height,source_world_sweep,g,dt,(SourcePropSpec){18,material->bounce,grip,-1.2f,1782});
                matter_roll(g,i,before);object_impact(g,o,before);
            }else body_source_expire(&o->body,dt,true);
            continue;
        }
        kinetic_buoyancy(g,o,&force,dt);float fall=o->body.velocity.y;
        o->body.velocity.x = clampf(o->body.velocity.x, -36, 36);
        o->body.velocity.z = clampf(o->body.velocity.z, -36, 36);
        float grip = o->element == ICE ? .25f : o->element==WATER||o->element==CONDUCTIVE ? .55f : 1;
        if (o->body.grounded)
            grip = fminf(grip, world_ground_traction(g, before));
        const MatterShape *material=matter_shape(o->kind);
        if(material&&!o->shrine){
            float cap=o->kind==OBJECT_ARCANE_STONE?22.f:10.f;
            body_prop_step(&o->body,force,terrain_height,g->terrain,dt,grip,(PropPhysics){18.f*g->gravity,material->bounce,cap});
        }else body_step_traction(&o->body, force, terrain_height, g->terrain, dt, grip);
        object_walls(g, &o->body, before);
        chronicle_resolve(g,&o->body,before);
        matter_roll(g,i,before);
        object_impact(g, o, before);
        if((o->body.grounded||o->body.velocity.y>0)&&fall<-3.5f&&kinetic_damage_prop(g,o,.30f*o->body.mass*fall*fall))continue;
        kinetic_water_contact(g,o);
        if (xzdist(o->body.pos, g->hero.body.pos) < o->body.radius + g->hero.body.radius &&
            o->body.pos.y < g->hero.body.pos.y + 1) {
            body_contact(&o->body, &g->hero.body, false, 0);
        }
    }
    for (int i = 0; i < g->object_count; ++i) {
        WorldObject *a = &g->objects[i];
        if (!a->active || !a->movable)
            continue;
        if(source_physics_active(g)&&matter_shape(a->kind)&&a->kind!=OBJECT_LOG&&!a->shrine){
            if(xzdist(g->hero.body.pos,a->body.pos)>=40)continue;
            for(int j=i+1;j<g->object_count;j++){
                WorldObject *b=&g->objects[j];
                if(!b->active||!b->movable||b->shrine||b->kind==OBJECT_LOG||!matter_shape(b->kind)||xzdist(a->body.pos,b->body.pos)>=2)continue;
                float impulse=body_source_pair(&a->body,&b->body,source_world_height,source_world_sweep,g,a->kind==OBJECT_ARCANE_STONE?22:10,b->kind==OBJECT_ARCANE_STONE?22:10);
                if(impulse>.001f){
                    WorldObject *from=a,*to=b;
                    if(from->element_time<=0&&to->element_time>0){from=b;to=a;}
                    if(from->element_time>0&&from->element!=NONE&&(to->element_time<=0||to->element!=from->element)){
                        to->element=source_mix_element(to->element_time>0?to->element:NONE,from->element);
                        to->element_time=matter_duration(to->element,fminf(from->element_time,3));
                        from->element=NONE;from->element_time=0;
                    }
                }
            }
            continue;
        }
        for (int j = 0; j < g->object_count; ++j) {
            WorldObject *b = &g->objects[j];
            if (i == j || !b->active || (b->movable && j < i) || b->kind == OBJECT_WATER ||
                b->kind == OBJECT_EMBER || b->shrine ||
                fabsf(a->body.pos.y - b->body.pos.y) > .55f)
                continue;
            float impact = body_contact(&a->body, &b->body, !b->movable, .16f);
            if (impact > .25f && b->movable)exchange_matter(a, b);
            if(impact>3){float energy=.20f*fminf(a->body.mass,b->body.mass)*impact*impact;
                kinetic_damage_prop(g,b,energy);if(kinetic_damage_prop(g,a,energy))break;}

        }
    }
}
/* Original sprout-model node recipes. Reusing the engine's rounded
   joint limbs makes growing stems connect without a tube discontinuity. */
static void sprout_part(Mesh *m,ModelRoot r,const char *asset,Vec3 offset,Vec3 turn,
                        Vec3 size,Color c,float emission,float retention){
    const Mesh *src=leaf_unit_mesh_cached(asset);if(!src)return;
    size_t first=m->count;
    Quat q=quat_compose(quat_axis(V3(0,1,0),r.yaw+turn.y),
                quat_compose(quat_axis(V3(1,0,0),turn.x),quat_axis(V3(0,0,1),turn.z)));
    mesh_append_pose(m,src,(Transform){model_point(r,offset),vmul(size,r.scale),q},c);
    LeafSurface mat=*leaf_surface_preset("leaf");mat.emission=emission;
    mesh_surface_range(m,first,&mat,false);mesh_retain_color(m,first,retention);
}
static void source_sprout(Mesh *m,Vec3 p,float bloom){
    float h=.50f+.9f*bloom,lean=.07f*bloom;ModelRoot r={p,0,1};
    size_t first=m->count;
    Vec3 a=V3(0,0,0),b=V3(0,.5f*h,.4f*lean),c=V3(0,h,lean);
    leaf_append_joint_limb(m,r,a,b,.065f,.052f,true,RGB(.35f,.6f,.35f));
    leaf_append_joint_limb(m,r,b,c,.052f,.045f,true,RGB(.35f,.6f,.35f));
    mesh_surface_range(m,first,leaf_surface_preset("leaf"),false);
    sprout_part(m,r,"leaf",V3(.15f,.3f*h,0),V3(0,0,.45f),V3(.14f,.05f,.1f),RGB(.38f,.66f,.38f),0,0);
    sprout_part(m,r,"leaf",V3(-.15f,.42f*h,0),V3(0,LEAF_PI,-.45f),V3(.14f,.05f,.1f),RGB(.38f,.66f,.38f),0,0);
    float bud=.075f+.06f*bloom;
    sprout_part(m,r,"drop",V3(0,h+.02f,lean),V3(0,0,0),V3(bud,bud,bud),RGB(.50f,.55f,.50f),0,bloom);
    if(bloom>.02f){
        const Vec3 points[]={V3(.18f,h+.06f,lean),V3(-.18f,h+.06f,lean),
                            V3(0,h+.06f,lean+.18f),V3(0,h+.06f,lean-.18f)};
        const float yaw[]={LEAF_PI,0,-LEAF_PI/2,LEAF_PI/2},roll[]={.6f,-.6f,0,0};
        for(int i=0;i<4;i++)sprout_part(m,r,"leaf",points[i],V3(0,yaw[i],roll[i]*bloom),
                            V3(.16f,.05f,.11f),i<2?RGB(242/255.f,160/255.f,192/255.f):RGB(248/255.f,200/255.f,160/255.f),.8f*bloom,1);
    }
}
/* The source withered tree is an authored chain, which grows blossom
 * crowns when the spell changes its bloom value. */
static Vec3 tree_twist(Vec3 origin,float yaw,float roll,Vec3 v){
    Vec3 p=V3(cosf(roll)*v.x-sinf(roll)*v.y,sinf(roll)*v.x+cosf(roll)*v.y,v.z);
    return vadd(origin,rotate_y(p,yaw));
}
static void source_withered_base(Mesh *m,ModelRoot r,float bloom){
    Color bark=color_mix(RGB(.30f,.27f,.30f),RGB(.42f,.28f,.22f),bloom);
    Vec3 root=V3(0,.1f,0),waist=vadd(root,V3(0,1.45f,0));
    size_t first=m->count;
    leaf_append_joint_limb(m,r,root,waist,.38f,.27f,true,bark);
    const float y[]={2,2.5f,1.4f},yaw[]={0,2.4f,4.4f},roll[]={-.9f,.8f,.7f},len[]={1.7f,1.5f,1.2f},bend[]={1.1f,-1,0},tip[]={1,.9f,0},radius[]={.15f,.12f,.11f},mid[]={.09f,.08f,.03f};
    for(int i=0;i<3;i++){
        Vec3 a=V3(0,y[i],0),b=tree_twist(a,yaw[i],roll[i],V3(0,len[i],0));
        leaf_append_joint_limb(m,r,a,b,radius[i],mid[i],true,bark);
        if(tip[i]>0)leaf_append_joint_limb(m,r,b,tree_twist(b,yaw[i],roll[i]+bend[i],V3(0,tip[i],0)),mid[i],.035f,true,bark);
    }
    mesh_surface_range(m,first,leaf_surface_preset("wood"),false);mesh_retain_color(m,first,bloom);
    if(bloom>.02f){
        const Vec3 at[]={V3(1.1f,2.6f+.4f*bloom,0),V3(.6f,3.1f+.4f*bloom,.6f),V3(0,3.3f+.4f*bloom,-.2f),V3(-.7f,2.3f+.3f*bloom,-.6f)};
        const Vec3 size[]={V3(.95f,.75f,.95f),V3(.85f,.7f,.85f),V3(1.1f,.85f,1.1f),V3(.7f,.55f,.7f)};
        const Color c[]={RGB(.914f,.545f,.694f),RGB(.949f,.655f,.765f),RGB(.914f,.545f,.694f),RGB(.972f,.757f,.839f)};
        for(int i=0;i<4;i++)sprout_part(m,r,"sphere",at[i],V3(0,0,0),vmul(size[i],bloom),c[i],.25f*bloom,1);
    }
}
static void source_withered_sway(Mesh *m,ModelRoot r,float time,float bloom){
    float sway=.02f*sinf(time*1.3f);Vec3 waist=V3(0,1.55f,0),crown=tree_twist(waist,0,sway,V3(0,1.4f+.3f*bloom,0));
    Color bark=color_mix(RGB(.30f,.27f,.30f),RGB(.42f,.28f,.22f),bloom);
    size_t first=m->count;leaf_append_joint_limb(m,r,waist,crown,.27f,.15f,true,bark);
    mesh_surface_range(m,first,leaf_surface_preset("wood"),false);mesh_retain_color(m,first,bloom);
}
static void source_withered(Mesh *m,ModelRoot r,float time,float bloom){source_withered_base(m,r,bloom);source_withered_sway(m,r,time,bloom);}
bool world_object_static_base(const WorldObject *o){
    if(!o->active||o->kind==OBJECT_LANTERN||o->movable)return false;
    switch(o->kind){
        case OBJECT_WITHERED:case OBJECT_SPROUT:case OBJECT_STONE:case OBJECT_LOG:case OBJECT_INVENTION:return true;
        case OBJECT_CRATE:case OBJECT_BARREL:case OBJECT_POT:return !o->movable;
        default:return false;
    }
}
void model_world_object_base(Mesh *m,const WorldObject *o,Quat orientation){
    if(o->kind==OBJECT_WITHERED)source_withered_base(m,(ModelRoot){o->body.pos,0,1},clampf(o->growth,0,1));
    else if(o->kind==OBJECT_STONE&&o->shrine)model_puzzle_stone_base(m,(ModelRoot){o->body.pos,0,1});
    else model_world_object_pose(m,o,orientation,0);
}
void model_world_object_detail(Mesh *m,const WorldObject *o,float time){
    if(o->kind==OBJECT_WITHERED)source_withered_sway(m,(ModelRoot){o->body.pos,0,1},time,clampf(o->growth,0,1));
    else if(o->kind==OBJECT_STONE&&o->shrine)model_puzzle_stone_glow(m,(ModelRoot){o->body.pos,0,1},time);
}
void model_world_object_pose(Mesh *m,const WorldObject *o,Quat orientation,float time) {
    if (!o->active)
        return;
    if(!(o->kind==OBJECT_STONE&&o->shrine)&&matter_model(m,o,orientation,time))return;
    Vec3 p = o->body.pos;
    Color wood = RGB(.32f, .22f, .14f), stone = RGB(.52f, .54f, .48f),
          green = RGB(.30f, .68f, .29f);
    switch (o->kind) {
    case OBJECT_LANTERN:
        model_stone_lantern(m,(ModelRoot){p,0,1},time,o->radiance);
        break;
    case OBJECT_WITHERED:
        source_withered(m,(ModelRoot){p,0,1},time,clampf(o->growth,0,1));
        break;
    case OBJECT_SPROUT:
        source_sprout(m,p,clampf(o->growth,0,1));
        break;
    case OBJECT_INVENTION:
        if(o->integrity<=0){for(int k=0;k<5;k++)mesh_box(m,vadd(p,V3(k*.3f-.6f,.12f,.2f*sinf(k))),V3(.28f,.12f,.16f),k*.8f,RGB(.40f,.32f,.25f));break;}
        mesh_box(m, vadd(p, V3(0,.17f,0)), V3(.78f,.17f,.64f), 0, RGB(.29f,.21f,.16f));
        mesh_box(m, vadd(p, V3(0,.40f,0)), V3(.72f,.08f,.58f), 0, RGB(.58f,.39f,.24f));
        for (int j = -1; j <= 1; ++j) {
            Color trim = o->role % 2 ? RGB(.73f,.54f,.31f) : RGB(.46f,.66f,.36f);
            mesh_tube(m, vadd(p,V3(.35f*j,.48f,0)), vadd(p,V3(.35f*j,.93f,0)),
                      .14f,.10f,8,trim);
            mesh_ellipsoid(m,vadd(p,V3(.35f*j,.94f,0)), V3(.135f,.13f,.135f),
                           0, 8, 4, RGB(.96f,.67f,.29f));
        }
        break;
    case OBJECT_CRATE:case OBJECT_BARREL:case OBJECT_POT:break;
    case OBJECT_ARCANE_STONE:
        mesh_ellipsoid(m, vadd(p, V3(0, .35f, 0)), V3(.48f, .40f, .42f), time, 12, 7,
                       RGB(.45f, .30f, .64f));
        mesh_ring(m, vadd(p, V3(0, .32f + .06f * sinf(time * 8), 0)), .49f, .025f, 16,
                  RGB(.82f, .63f, 1));
        break;
    case OBJECT_STONE:
        if(o->shrine){model_puzzle_stone(m,(ModelRoot){p,0,1},time);break;}
        mesh_ellipsoid(m, vadd(p, V3(0, .20f, 0)), V3(.32f, .24f, .26f), 0, 16, 8,
                       o->element == FIRE ? RGB(.72f, .37f, .19f) : stone);
        break;
    case OBJECT_LOG:
        mesh_tube(m, vadd(p, V3(-.4f, .16f, 0)), vadd(p, V3(.4f, .16f, 0)), .18f, .17f, 14, wood);
        break;
    case OBJECT_WATER:
        if(o->shrine){model_moon_pool(m,(ModelRoot){V3(p.x,WATER_LEVEL,p.z),0,1},time);break;}
        mesh_ring(m, vadd(p, V3(0, .03f, 0)), 1.5f, .04f, 40, RGB(.35f, .69f, .85f));
        break;
    case OBJECT_EMBER: {
        for (int i = 0; i < 8; i++) {
            float a = i * LEAF_TAU / 8;
            mesh_ellipsoid(m, vadd(p, V3(.27f * cosf(a), .13f, .27f * sinf(a))),
                           V3(.18f, .12f, .15f), a, 10, 5, stone);
        }
        size_t ember_start=m->count;
        for (int i = 0; i < 3; i++)
            mesh_ellipsoid(m, vadd(p, V3(.07f * sinf(time * 8 + i), .15f + i * .11f, 0)),
                           V3(.12f - i * .025f, .16f, .11f), 0, 10, 5,
                           RGB(1, .42f + .13f * i, .1f));
        mesh_surface_range(m,ember_start,leaf_surface_preset("glow"),false);
        break;
    }
    }
}

void model_world_object(Mesh *m,const WorldObject *o,float time){model_world_object_pose(m,o,(Quat){0,0,0,1},time);}

/* Ground deposits are sparse finite carriers. Moving air can consume a patch;
   a bare solid picks up one remaining dose, without regenerating its timer.
   Ground contact is rate-limited independently of the fixed simulation step. */
void ground_matter_step(Game *g,float dt) {
    if(source_physics_active(g)){
        for(int i=0;i<MAX_DOSES;i++){
            Dose *d=g->doses+i;if(d->life<=0)continue;
            d->life=fmaxf(0,d->life-dt);if(d->life<=0)continue;
            bool consumed=false;
            for(int j=0;j<MAX_FIELDS;j++){Field *f=g->fields+j;
                if(f->active&&f->atmospheric&&f->life>dt&&xzdist(d->pos,f->pos)<.72f*f->radius){
                    field_deposit_matter(g,f,d->element,d->life+dt);d->life=0;consumed=true;break;}}
            if(consumed)continue;
            g->ground_dose_tick[i]-=dt;if(g->ground_dose_tick[i]>0)continue;
            g->ground_dose_tick[i]=1.25f;
            for(int j=0;j<g->creature_count;j++){Creature *c=g->creatures+j;
                if(source_ordinary_foe(g,c)&&xzdist(c->body.pos,d->pos)<1.5f)
                    elemental_field_contact(g,c,d->element,4);}
            for(int j=0;j<g->object_count;j++){WorldObject *o=g->objects+j;
                if(o->active&&o->movable&&!o->shrine&&matter_shape(o->kind)&&o->element_time<=0&&
                   xzdist(o->body.pos,d->pos)<1.5f&&o->body.pos.y-terrain_height(g->terrain,o->body.pos.x,o->body.pos.z)<.3f){
                    o->element=d->element;o->element_time=d->life+dt;}}
        }return;
    }
    for(int i=0;i<MAX_DOSES;i++){
        Dose *d=&g->doses[i];
        if(d->life<=0){g->ground_dose_tick[i]=0;continue;}
        d->life=fmaxf(0,d->life-dt);
        if(d->life<=0)continue;
        g->ground_dose_tick[i]-=dt;
        if(g->ground_dose_tick[i]>0)continue;
        g->ground_dose_tick[i]=1.25f;
        for(int j=0;j<g->creature_count;j++){
            Creature *c=&g->creatures[j];
            if(!c->alive||!c->hostile||xzdist(c->body.pos,d->pos)>=d->radius||
               fabsf(c->body.pos.y-d->pos.y)>.55f)continue;
            world_apply_element(g,c,d->element,1);
            if(d->element==FIRE||d->element==STEAM||d->element==CHARGE||d->element==CONDUCTIVE)
                game_damage(g,c,1);
        }
        for(int j=0;j<g->object_count;j++){
            WorldObject *o=&g->objects[j];
            if(!o->active||!o->movable||o->shrine||o->element_time>0||
               xzdist(o->body.pos,d->pos)>=d->radius||fabsf(o->body.pos.y-d->pos.y)>.3f)continue;
            o->element=d->element;o->element_time=d->life;d->life=0;break;
        }
    }
}
