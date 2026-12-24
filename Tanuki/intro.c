#include "intro.h"
#include "hero_models.h"
#include "models.h"
#include "camera.h"
#include "climate.h"
#include "sculpts.h"
#include "community.h"
#include "village_plan.h"
#include "../Leaf/shapes.h"
#include "../Leaf/surface.h"
#include "../Leaf/geometry.h"
#include <stdlib.h>

static const float shot_end[] = {4.5f, 9.f, 15.f, 18.5f, 23.5f, 28.5f, INTRO_DURATION};
static IntroShot shot_at(float clock) {
    for (int i = 0; i < INTRO_HANDOFF; i++)
        if (clock < shot_end[i])
            return (IntroShot)i;
    return INTRO_HANDOFF;
}
float intro_advance(float clock, float dt, bool advance, bool skip) {
    if (skip)
        return INTRO_DURATION;
    clock = clampf(clock, 0, INTRO_DURATION);
    return advance ? shot_end[shot_at(clock)] : fminf(INTRO_DURATION, clock + fmaxf(0, dt));
}
static Vec3 ground(const Game *g, float x, float z, float y) {
    return V3(x, terrain_height(g->terrain, x, z) + y, z);
}
static float intro_village_yaw(void) {
    return atan2f(town_defs[0].pos.x, town_defs[0].pos.z);
}
static Vec3 village(const Game *g, float x, float z, float y) {
    Vec3 p = vadd(town_defs[0].pos, rotate_y(V3(1.5f * x, 0, 1.5f * (z - 15)), intro_village_yaw()));
    /* The authored ceremony predates living-world road construction.
       The original new-game retains Petalbrook's legacy roadbed during the
       cinematic; sample that immutable stage surface without editing terrain. */
    if(g->terrain->reference_grid){
        float crown=0;
        for(int i=0;i<VILLAGE_STREET_COUNT;i++){
            VillageStreet street=village_street(0,i);
            float f=village_segment_distance(p,street.a,street.b)/street.width;
            float rise=i==0?.18f:i==1?.19f:.15f;
            if(f<1)crown=fmaxf(crown,rise*(1-.30f*f*f)*(1-smoothstep(.78f,1,f)));
        }
        p.y=fmaxf(terrain_height(g->terrain,p.x,p.z),terrain_visual_height(g->terrain,p.x,p.z)+crown)+y;
        return p;
    }
    return ground(g, p.x, p.z, y);
}
static Vec3 end_point(const Game *g) {
    return ground(g, OPENING_X, OPENING_Z, 0);
}
static float end_yaw(void) {
    return atan2f(5.f-OPENING_X,3.f-OPENING_Z);
}
struct IntroHandoff intro_handoff(const Game *g){
    Vec3 p=end_point(g),focus=vadd(p,V3(0,1.5f,0));
    float yaw=end_yaw(),pitch=.38f;
    Vec3 eye=vadd(focus,rotate_y(V3(0,11*sinf(pitch),-11*cosf(pitch)),yaw));
    eye.y=fmaxf(eye.y,terrain_height(g->terrain,eye.x,eye.z)+.8f);
    return (struct IntroHandoff){eye,focus,yaw,pitch,.85f};
}
static Vec3 poko_point(const Game *g, IntroShot shot, float u) {
    Vec3 end = end_point(g);
    float rem = shot == INTRO_HANDOFF ? 1 - smoothstep(.17f, .79f, u) : 1;
    return ground(g, end.x - 1.65f * rem, end.z + rem, 0);
}
static Vec3 cho_point(const Game *g, const IntroFrame *f) {
    Vec3 p = poko_point(g, f->shot, f->progress);
    float near = f->shot == INTRO_WAKE ? smoothstep(.8f, 3.2f, f->age) : 1;
    float a = .8f + f->age * .65f;
    Vec3 c = vadd(p, V3(-lerpf(3.8f, .85f, near) + .12f * sinf(a),
                        lerpf(2.5f, 1.05f, near) + .09f * cosf(f->age * 2.3f),
                        -lerpf(1.8f, .55f, near) + .12f * cosf(a)));
    if (f->shot == INTRO_HANDOFF)
        c = vlerp(c,
                  vadd(p, V3(1.3f * cosf(f->time * 1.25f), 2.3f + .25f * sinf(f->time * 2.1f),
                             1.3f * sinf(f->time * 1.25f))),
                  smoothstep(.65f, 1, f->progress));
    return c;
}
IntroActor intro_hero(const Game *g,const IntroFrame *f){
    float t=f->time,u=f->progress,age=f->age;
    PokoPose idle=poko_locomotion((PokoPoseInput){.time=t}),pose=idle;
    PokoPose sit=poko_locomotion((PokoPoseInput){.time=t,.rest=1});
    float yaw=2.35f;
    if(f->shot==INTRO_WAKE){
        PokoPose sleep=idle;
        sleep.bob=-.07f;sleep.pitch=.11f;sleep.roll=.05f;sleep.head_pitch=.13f;sleep.head_yaw=.08f;
        sleep.blink=1;sleep.mouth=0;sleep.ear_back=.3f;sleep.knee_fl=.78f;sleep.knee_fr=.75f;
        sleep.knee_bl=1;sleep.knee_br=.95f;sleep.tail_curl=.75f;sleep.tail_pitch=0;sleep.tail_wag=.08f;sleep.glow=.10f;
        sit.blink=0;sit.head_yaw=-.22f;sit.ear_l=.18f;sit.head_pitch=.02f;
        pose=PokoPose_blend(sleep,sit,smoothstep(1.65f,4.7f,age));
    }else if(f->shot==INTRO_CHO){
        sit.head_yaw=.32f;sit.head_pitch=-.24f;sit.mouth=.07f;sit.ear_r=.25f;
        idle.head_yaw=-.06f;idle.mouth=.02f;
        pose=PokoPose_blend(sit,idle,smoothstep(3.3f,4.6f,age));
    }else if(f->shot==INTRO_HANDOFF){
        float moving=.8f*leaf_motion_window(u,.12f,.25f,.67f,.82f);
        float stride=1.93f*smoothstep(.17f,.79f,u);
        pose=poko_locomotion((PokoPoseInput){.time=t,.stride=stride,.speed=moving});
        yaw=lerpf(lerpf(2.35f,2.115f,smoothstep(.02f,.22f,u)),end_yaw(),smoothstep(.72f,.98f,u));
    }
    return (IntroActor){poko_point(g,f->shot,u),yaw,1,pose};
}
IntroActor intro_cho(const Game *g,const IntroFrame *f){
    Vec3 p=poko_point(g,f->shot,f->progress),c=cho_point(g,f);
    float scale=f->shot==INTRO_HANDOFF?lerpf(1.35f,2.4f,smoothstep(.65f,1,f->progress)):1.35f;
    return (IntroActor){.position=c,.yaw=atan2f(p.x-c.x,p.z-c.z),.scale=scale};
}
bool intro_hide_actor(const Game *g,const IntroFrame *f,const Creature *actor){
    if(!actor)return false;
    return (f->shot==INTRO_TRADE||f->shot==INTRO_THEFT)&&actor->sapient&&
        xzdist(actor->body.pos,village(g,0,0,0))<6.f;
}
bool intro_hide_object(const IntroFrame *f,const WorldObject *object){
    return object&&f->shot==INTRO_COURT&&object->kind==OBJECT_LANTERN&&object->shrine==1;
}
static const char *subtitle(IntroShot shot, float age) {
    switch (shot) {
    case INTRO_VALLEY:
        return age > 1.1f ? "Every spring, a single lantern lit the road between two villages."
                          : NULL;
    case INTRO_TRADE:
        return age < 2.4f ? "Petalbrook gave its light. Sunreed gave its grain."
                          : "Neither village walked the dark road alone.";
    case INTRO_THEFT:
        return age > 4.2f ? "Then something took the light." : NULL;
    case INTRO_COURT:
        return "The valley's words began to unravel.";
    case INTRO_WAKE:
        return age > 3.1f ? "Cho: Poko? Wake up." : NULL;
    case INTRO_CHO:
        return age < 2.7f ? "Cho: The lanterns have forgotten how to burn."
                          : "Cho: Bunbuku is waiting in the stone circle. Come on!";
    default:
        return NULL;
    }
}
void intro_frame(const Game *g, float clock, IntroFrame *f) {
    clock = clampf(clock, 0, INTRO_DURATION);
    IntroShot shot = shot_at(clock);
    float start = shot ? shot_end[shot - 1] : 0, end = shot_end[shot], age = clock - start,
          duration = end - start;
    float u = clampf(age / duration, 0, 1), ease = smoothstep(0, 1, u), light = .74f;
    *f = (IntroFrame){.shot = shot,
                      .time = clock,
                      .progress = u,
                      .age = age,
                      .light = light,
                      .haze = 1,
                      .fog = RGB(.59f, .58f, .67f),
                      .subtitle = subtitle(shot, age),
                      .location = shot == INTRO_VALLEY ? "MOONPETAL ORCHARD" : NULL};
    f->fade = fmaxf(1 - smoothstep(0, shot == INTRO_VALLEY ? .8f : .15f, age),
                    shot == INTRO_HANDOFF ? 0 : smoothstep(duration - .15f, duration, age));
    f->bars = shot == INTRO_HANDOFF ? 46 * (1 - smoothstep(.73f, 1, u)) : 46;
    f->title_alpha =
        shot == INTRO_HANDOFF ? smoothstep(0, .25f, u) * (1 - smoothstep(.64f, .94f, u)) : 0;
    switch (shot) {
    case INTRO_VALLEY:
        f->eye = village(g, lerpf(-28, -13, ease), lerpf(-18, -10, ease), lerpf(22, 13, ease));
        f->target = village(g, lerpf(4, 0, ease), 13, 2.5f);
        f->fov = .79f;
        break;
    case INTRO_TRADE:
        f->eye =
            village(g, lerpf(-1.5f, .7f, ease), lerpf(5.6f, 4.7f, ease), lerpf(2.4f, 1.8f, ease));
        f->target = village(g, 0, 0, 1.12f);
        f->fov = .65f;
        break;
    case INTRO_THEFT:
        f->eye =
            village(g, lerpf(3.1f, 2, ease), lerpf(5.1f, 4.6f, ease), lerpf(2.55f, 2.1f, ease));
        f->target = village(g, .35f, -.65f, 1.48f);
        f->fov = .76f;
        break;
    case INTRO_COURT:
        f->eye = ground(g, lerpf(-42, -24, ease), lerpf(25, 31, ease), lerpf(5, 4.1f, ease));
        f->target = ground(g, -30, 18, 1.1f);
        f->fov = .80f;
        break;
    case INTRO_WAKE:
    case INTRO_CHO: {
        bool wake = shot == INTRO_WAKE;
        Vec3 p = poko_point(g, shot, u);
        float angle = wake ? lerpf(2.12f, 2.42f, ease) : lerpf(2.42f, 2.60f, ease);
        float distance = wake ? lerpf(3.1f, 2.3f, ease) : lerpf(2.3f, 3.9f, ease);
        float y = wake ? lerpf(1.48f, 1.42f, ease) : lerpf(1.42f, 2, ease);
        f->eye = vadd(p, V3(distance * sinf(angle), y, distance * cosf(angle)));
        f->target = vadd(p, V3(0, .48f + (wake ? 0 : .38f * ease), 0));
        f->fov = .59f;
        break;
    }
    case INTRO_HANDOFF: {
        Vec3 p = poko_point(g, shot, u);
        float s=smoothstep(.08f,1,u), last=smoothstep(.90f,1,u);
        struct IntroHandoff live=intro_handoff(g);
        float yaw=lerpf(2.60f,live.yaw+LEAF_PI,s);
        float dist=lerpf(3.9f,11.f,s),pitch=lerpf(.26f,.38f,s);
        Vec3 focus=vadd(p,V3(0,lerpf(.86f,1.5f,s),0));
        Vec3 eye=vadd(focus,V3(dist*cosf(pitch)*sinf(yaw),dist*sinf(pitch),dist*cosf(pitch)*cosf(yaw)));
        eye.y=fmaxf(eye.y,terrain_height(g->terrain,eye.x,eye.z)+.25f);
        f->eye=vlerp(eye,live.eye,last);f->target=vlerp(focus,live.target,last);
        f->fov=lerpf(lerpf(.59f,.85f,s),live.fov,last);
        break;
    }
    }
    f->eye.y = fmaxf(f->eye.y, terrain_height(g->terrain, f->eye.x, f->eye.z) + .25f);
    LeafAtmosphere atmosphere=valley_atmosphere(f->target,0,(Weather){WEATHER_CLEAR,0},false);
    if(shot==INTRO_VALLEY||shot==INTRO_TRADE){
        atmosphere.sun_dir=vunit(V3(-.8f,.58f,.4f));
        atmosphere.sun=RGB(1.32f,1.03f,.75f);atmosphere.ambient=RGB(.56f,.52f,.57f);
        atmosphere.density=.004f;atmosphere.fog=RGB(.68f,.48f,.5f);
        atmosphere.horizon=RGB(.94f,.61f,.53f);atmosphere.zenith=RGB(.28f,.34f,.58f);atmosphere.stars=.08f;
    }else if(shot==INTRO_THEFT){
        float dark=smoothstep(0,.42f,u);
        atmosphere.sun=RGB(lerpf(1.18f,.54f,dark),lerpf(.85f,.43f,dark),lerpf(.68f,.84f,dark));
        atmosphere.ambient=RGB(.32f,.28f,.46f);atmosphere.fog=RGB(.20f,.13f,.29f);
        atmosphere.density=.004f+.005f*dark;atmosphere.horizon=RGB(.49f,.23f,.42f);
        atmosphere.zenith=RGB(.09f,.065f,.23f);atmosphere.stars=1;
    }else if(shot==INTRO_COURT){
        atmosphere.ambient=RGB(.33f,.34f,.50f);atmosphere.density=.0075f;
    }else{
        atmosphere.ambient=RGB(.51f,.48f,.55f);atmosphere.density=.0045f;
    }
    f->atmosphere=atmosphere;f->fog=atmosphere.fog;f->haze=atmosphere.density;
    f->light=clampf((atmosphere.sun.r+atmosphere.sun.g+atmosphere.sun.b)/3,0,1.5f);
    f->exposure=shot==INTRO_THEFT?.92f:1.08f;f->bloom=.43f;f->grain=.003f;
    f->vignette=.18f;f->saturation=shot==INTRO_THEFT?.82f:1.f;
}

static Quat iqmul(Quat a,Quat b){
    return (Quat){a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
        a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
static void intro_part(Mesh *m,ModelRoot r,const Mesh *shape,Vec3 p,Vec3 rot,Vec3 size,
                       Color color,const char *surface,float emission){
    if(!shape)return;
    Quat q=iqmul(quat_axis(V3(0,1,0),r.yaw+rot.y),iqmul(quat_axis(V3(1,0,0),rot.x),quat_axis(V3(0,0,1),rot.z)));
    size_t first=m->count;
    mesh_append_pose(m,shape,(Transform){model_point(r,p),vmul(size,r.scale),q},color);
    const LeafSurface *preset=leaf_surface_preset(surface);
    if(preset){LeafSurface mat=*preset;mat.emission=emission;mesh_surface_range(m,first,&mat,false);}
}
#define ZERO V3(0,0,0)
#define UNIT(K,P,R,S,C,M,E) intro_part(m,r,leaf_unit_mesh_cached(K),P,R,S,C,M,E)
#define SCULPT(K,P,R,S,C,M,E) intro_part(m,r,game_sculpt_mesh(K,leaf_unit_mesh_economy_enabled()),P,R,S,C,M,E)
static void pedestal(Mesh *m,ModelRoot r){
    SCULPT(SC_STONE_BASE,ZERO,ZERO,V3(.8f,.7f,.8f),RGB(.86f,.80f,.64f),"stone",0);
    UNIT("cylinder",V3(0,.15f,0),ZERO,V3(.16f,.70f,.16f),RGB(.43f,.29f,.19f),"timber",0);
    UNIT("frustum",V3(0,.90f,0),ZERO,V3(.48f,.14f,.48f),RGB(.67f,.39f,.32f),"glaze",0);
    SCULPT(SC_MOON_RELIEF,V3(0,.58f,.16f),ZERO,V3(.21f,.21f,.21f),RGB(1,.79f,.42f),"gold",0);
}
static void lamp_mesh(Mesh *m,ModelRoot r,float clock,float lit){
    UNIT("egg",ZERO,ZERO,V3(.39f,.43f,.39f),RGB(lerpf(.33f,1,lit),lerpf(.24f,.83f,lit),lerpf(.40f,.32f,lit)),"paper",lit*2);
    SCULPT(SC_LANTERN_CAGE,ZERO,ZERO,V3(1.17f,1.12f,1.17f),RGB(.63f,.39f,.16f),"timber",0);
    SCULPT(SC_LOTUS,V3(0,-.42f,0),ZERO,V3(1.12f,1.12f,1.12f),RGB(.96f,.51f,.56f),"glaze",0);
    SCULPT(SC_LANTERN_CAP,V3(0,.41f,0),ZERO,V3(1.13f,1.13f,1.13f),RGB(1,.76f,.30f),"gold",0);
    UNIT("torus",V3(0,.68f,0),V3(1.57f,0,0),V3(.105f,.048f,.105f),RGB(1,.77f,.35f),"gold",0);
    if(lit>.05f)UNIT("sphere",ZERO,ZERO,V3(.18f,.25f,.18f),RGB(1,.87f,.38f),"matte",lit*(2.2f+.3f*sinf(clock*8)));
}
static float rise_at(float age) {
    return smoothstep(.25f, 2.1f, age) * (1 - smoothstep(4.8f, 5.9f, age));
}
Vec3 intro_trade_lamp_position(const Game *g, const IntroFrame *f) {
    if (f->shot != INTRO_THEFT)
        return village(g, 0, 0, 1.43f);
    float take = smoothstep(2.35f, 3.85f, f->age), sink = smoothstep(4, 5.55f, f->age);
    return village(g, .78f * take, -.20f * take - 1.20f * sink, (1.43f + .38f * take) * (1 - sink));
}
static void ink_wraith(Mesh *m,ModelRoot r,float clock,float rise,float reach){
    Color dark=RGB(.085f,.035f,.15f),violet=RGB(.25f,.075f,.38f);
    float sway=.16f*sinf(clock*3.4f),rad=.1f+1.22f*rise,ring=.2f+1.25f*rise;
    Vec3 core=V3(sway,.12f+1.30f*rise,-.14f*rise),skull=V3(sway-.13f*rise,.18f+2.30f*rise,.40f*rise);
    UNIT("disc",V3(0,.018f,0),ZERO,V3(rad,1,rad),dark,"matte",0);
    UNIT("ring",V3(0,.04f,0),ZERO,V3(ring,1,ring),violet,"matte",.9f*rise);
    leaf_append_joint_limb(m,r,V3(0,.12f,0),core,.25f*rise,.29f*rise,false,dark);
    leaf_append_joint_limb(m,r,core,skull,.29f*rise,.34f*rise,false,dark);
    UNIT("egg",skull,V3(0,sway,0),vmul(V3(.49f,.28f,.34f),rise),dark,"matte",0);
    for(int side=-1;side<=1;side+=2){
        Vec3 horn=vadd(skull,rotate_y(vmul(V3(side*.31f,.22f,0),rise),sway));
        UNIT("ear",horn,V3(.3f,sway,-side*.4f),vmul(V3(.18f,.37f,.15f),rise),dark,"matte",0);
        Vec3 eye=vadd(skull,rotate_y(vmul(V3(side*.19f,.06f,.30f),rise),sway));
        UNIT("egg",eye,V3(0,sway+side*.20f,side*.25f),vmul(V3(.12f,.043f,.022f),rise),RGB(1,.44f,.83f),"matte",2.2f);
        Vec3 shoulder=V3(side*.25f*rise,.13f+1.30f*rise,0);
        Vec3 elbow=V3(side*(.55f*rise+.21f*reach),.15f+1.10f*rise,.58f*reach);
        Vec3 hand=V3(side*(.34f*rise+.06f*reach),.18f+1.47f*rise,1.65f*reach);
        leaf_append_joint_limb(m,r,shoulder,elbow,.13f*rise,.09f*rise,false,dark);
        leaf_append_joint_limb(m,r,elbow,hand,.09f*rise,.028f*rise,false,dark);
    }
}
#undef UNIT
#undef SCULPT
#undef ZERO
static unsigned court_lanterns(const Game *g,unsigned out[MAX_OBJECTS]){
    unsigned n=0;
    for(unsigned i=0;i<(unsigned)g->object_count;i++)if(g->objects[i].active&&g->objects[i].kind==OBJECT_LANTERN&&g->objects[i].shrine==1){
        unsigned j=n;
        while(j&&g->source_object_ids[out[j-1]]>g->source_object_ids[i]){out[j]=out[j-1];j--;}
        out[j]=i;n++;
    }
    return n;
}
void intro_models_split(const Game *g,const IntroFrame *f,Mesh *m,Mesh *glow) {
    float time = f->time;
    IntroShot shot = f->shot;
    if (shot == INTRO_TRADE || shot == INTRO_THEFT) {
        bool steal = shot == INTRO_THEFT;
        float rise = steal ? rise_at(f->age) : 0;
        float reach =
            steal ? smoothstep(1.25f, 3.1f, f->age) * (1 - smoothstep(4.1f, 5.8f, f->age)) : 0;
        float lit = steal ? 1 - smoothstep(2.85f, 4.3f, f->age) : 1;
        float yaw = intro_village_yaw(), walk = steal ? smoothstep(.6f, 2.7f, f->age) : 0;
        float stride = steal && f->age < 2.8f ? .8f : 0;
        pedestal(m, (ModelRoot){village(g, 0, 0, 0), yaw, 1});
        if (!steal || f->age < 5.45f)
            lamp_mesh(m, (ModelRoot){intro_trade_lamp_position(g, f), yaw + .14f * sinf(time), 1}, time, lit);
        if (rise > .015f)
            ink_wraith(m, (ModelRoot){village(g, .85f, -1.45f, 0), yaw, 1}, time, rise, reach);
        Creature fox=community_resident_profile(g,0,0),human=community_resident_profile(g,1,1);
        fox.species=FOX;human.species=HUMAN;
        ResidentActivity activity=steal?RES_WALK:RES_WORK;
        ResidentPose fp=resident_pose(time,time*stride,stride,fox.job,activity,0,fox.seed);
        ResidentPose hp=resident_pose(time,time*stride,stride,human.job,activity,0,human.seed);
        ModelRoot fr={village(g,-1.15f-2.4f*walk,.10f,0),yaw+lerpf(1.05f,-1.2f,walk),1};
        ModelRoot hr={village(g,1.15f+2.4f*walk,.10f,0),yaw+lerpf(-1.05f,1.2f,walk),1};
        if(!model_resident_motion(m,&fox,fr,time,fp,1))model_character(m,FOX,fr,time,stride,0,false,true);
        if(!model_resident_motion(m,&human,hr,time,hp,1))model_character(m,HUMAN,hr,time,stride,0,false,true);
    }else if(shot==INTRO_COURT){
        unsigned indices[MAX_OBJECTS],n=court_lanterns(g,indices);
        for(unsigned i=0;i<n;i++){
            const WorldObject *o=&g->objects[indices[i]];
            float lit=1-smoothstep(.3f+.62f*i,.9f+.62f*i,f->age);
            model_stone_lantern(m,(ModelRoot){o->body.pos,0,1},time,lit);
        }
    }else if(shot>=INTRO_WAKE){
        IntroActor actor=intro_hero(g,f),cho=intro_cho(g,f);
        float moving=shot==INTRO_HANDOFF?.8f*leaf_motion_window(f->progress,.12f,.25f,.67f,.82f):0;
        float stride=shot==INTRO_HANDOFF?1.93f*smoothstep(.17f,.79f,f->progress):0;
        HeroMotion motion={.speed=moving,.stride=stride,.has_stride=true,.scripted_pose=&actor.pose,.high_detail=true};
        ModelRoot root={actor.position,actor.yaw,actor.scale};
        if(g->hero.species==SERPENT)model_serpent_grounded(m,root,time,moving,0,0,0,false,g->hero.outfit,motion,NULL,NULL,false);
        else model_poko_motion(m,root,time,moving,0,0,0,false,g->hero.outfit,0,0,motion);
        model_cho_source(m,glow,(ModelRoot){cho.position,cho.yaw,cho.scale},time,shot==INTRO_CHO?1.3f:.65f);
    }
}
void intro_models(const Game *g,const IntroFrame *f,Mesh *m){
    intro_models_split(g,f,m,m);
}
size_t intro_lights(const Game *g,const IntroFrame *f,IntroLight *out,size_t capacity){
    if(!out||!capacity)return 0;
    if(f->shot==INTRO_TRADE||f->shot==INTRO_THEFT){
        float k=f->shot==INTRO_THEFT?1-smoothstep(2.4f,4.5f,f->age):1;
        out[0]=(IntroLight){intro_trade_lamp_position(g,f),RGB(1.4f*k,.9f*k,.3f*k),8};return 1;
    }
    if(f->shot==INTRO_COURT){
        unsigned indices[MAX_OBJECTS],n=court_lanterns(g,indices);
        if(n>capacity)n=(unsigned)capacity;
        for(unsigned i=0;i<n;i++){
            float k=1-smoothstep(.3f+.62f*i,.9f+.62f*i,f->age);
            Vec3 p=g->objects[indices[i]].body.pos;
            out[i]=(IntroLight){ground(g,p.x,p.z,1.55f),RGB(1.3f*k,.85f*k,.35f*k),7};
        }return n;
    }
    if(f->shot>=INTRO_WAKE){out[0]=(IntroLight){intro_cho(g,f).position,RGB(1.1f,.91f,.52f),5};return 1;}
    return 0;
}
size_t intro_emitters(const Game *g,const IntroFrame *f,LeafEmitter out[3]){
    bool spring=f->shot==INTRO_VALLEY||f->shot==INTRO_TRADE;
    out[0]=(LeafEmitter){.kind=spring?LEAF_PETAL:LEAF_STAR,.origin=vadd(f->target,V3(0,2.4f,0)),
        .count=45,.radius=13,.size=.08f,.speed=.4f,.gravity=-.24f,
        .from=RGBA(1,.72f,.73f,.90f),.to=RGBA(.93f,.66f,.85f,0),.seed=61};
    if(f->shot==INTRO_THEFT){
        float a=rise_at(f->age);if(a<=.02f)return 1;
        out[1]=(LeafEmitter){.kind=LEAF_GLYPH,.origin=village(g,0,-1.5f,.4f),.start=f->time-f->age,.duration=6,
            .count=98,.radius=.2f+a*2,.size=.12f,.speed=1,.gravity=-.4f,
            .from=RGBA(.66f,.2f,.9f,.9f),.to=RGBA(.1f,.02f,.2f,0),.seed=31};
        out[2]=(LeafEmitter){.kind=LEAF_SPARK,.origin=intro_trade_lamp_position(g,f),.start=f->time-f->age,.duration=6,
            .count=34,.radius=.6f,.size=.06f,.speed=1,.gravity=.2f,
            .from=RGBA(1,.72f,.22f,.9f),.to=RGBA(.35f,.06f,.4f,0),.seed=37};return 3;
    }
    if(f->shot==INTRO_COURT){
        out[1]=(LeafEmitter){.kind=LEAF_GLYPH,.origin=vadd(f->target,V3(0,1,0)),.count=42,.radius=7,.size=.13f,.speed=1.2f,.gravity=-.3f,
            .from=RGBA(.6f,.2f,.9f,.8f),.to=RGBA(.15f,.05f,.2f,0),.seed=42};return 2;
    }
    if(f->shot>=INTRO_WAKE){
        IntroFrame old=*f;old.progress=clampf(f->age/5,0,1);
        out[1]=(LeafEmitter){.kind=LEAF_SPARK,.origin=intro_cho(g,&old).position,.count=18,.radius=.6f,.size=.045f,.speed=.5f,.gravity=-.15f,
            .from=RGBA(1,.85f,.43f,.9f),.to=RGBA(1,.7f,.25f,0),.seed=7};return 2;
    }return 1;
}
static float intro_rand(float x){
    float f=sinf(x*127.1f)*43758.5453f;return f-floorf(f);
}
/* R39 shader equations for the two source kinds not present in the
   generic native emitter enum. Only their billboard shape is adapted. */
static void intro_special_particles(Mesh *m,LeafParticlePass *pass,const LeafEmitter *e,float time,bool firefly){
    for(unsigned i=0;i<e->count&&pass->remaining;i++){
        float x=intro_rand(i+e->seed),y=intro_rand(i*1.7f+e->seed+3.1f);
        float z=intro_rand(i*2.3f+e->seed+7.7f),w=intro_rand(i*3.1f+e->seed+11.3f);
        float age=time-e->start,alpha,scale=1;Vec3 p;
        if(firefly){
            float radius=e->radius*(.3f+.7f*w);
            p=vadd(e->origin,vmul(V3(sinf(time*(.2f+.3f*x)+6.28f*y),
                .4f*sinf(time*(.25f+.3f*y)+6.28f*z),
                cosf(time*(.22f+.3f*z)+6.28f*w)),radius));
            alpha=.15f+.85f*smoothstep(.2f,1,sinf(time*(1.2f+2*x)+6.28f*y));
        }else{
            float f=age/e->duration;if(f<0||f>=1)continue;
            p=vadd(e->origin,V3((y-.5f)*2*e->radius+.4f*sinf(age*.7f+6*w),
                f*e->speed,(z-.5f)*2*e->radius));
            alpha=.85f*sinf(3.14159f*f);scale=.7f+.6f*w;
        }
        Color c=RGBA(lerpf(e->from.r,e->to.r,z),lerpf(e->from.g,e->to.g,z),
            lerpf(e->from.b,e->to.b,z),lerpf(e->from.a,e->to.a,z)*alpha);
        LeafParticleSample sample={.position=p,.axis=V3(0,1,0),.color=c,.size=e->size*scale,.glyph=0};
        leaf_particle_paint(m,pass,firefly?LEAF_SPARK:LEAF_GLYPH,&sample);
    }
}
void intro_particles(const Game *g,const IntroFrame *f,Mesh *m){
    LeafEmitter emitters[3];size_t n=intro_emitters(g,f,emitters);
    Vec3 forward=vunit(vsub(f->target,f->eye)),right=vunit(vcross(forward,V3(0,1,0)));
    LeafParticlePass pass={.right=right,.up=vunit(vcross(right,forward)),.remaining=300,.low=false};
    for(size_t i=0;i<n;i++){
        if(i==0&&emitters[i].kind==LEAF_STAR)intro_special_particles(m,&pass,&emitters[i],f->time,true);
        else if(i==1&&f->shot==INTRO_THEFT)intro_special_particles(m,&pass,&emitters[i],f->time,false);
        else leaf_emitter_paint(m,&pass,&emitters[i],f->time);
    }
}
void intro_finish(Game *g) {
    g->hero.body.pos = end_point(g);
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.body.grounded = true;
    g->hero.yaw = end_yaw();
    g->hero_facing=end_yaw();g->hero_facing_ready=true;
    game_notice_for(g, "Find Bunbuku in the stone circle. WASD move / ENTER talk.",6.f);
}
