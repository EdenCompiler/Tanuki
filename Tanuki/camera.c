#include "camera.h"
#include "models.h"
#include "encounters.h"
#include <math.h>

static float follow(float old,float target,float speed,float dt) {
    return lerpf(old,target,-expm1f(-speed*fmaxf(0,dt)));
}
static float shortest(float a,float b) { return remainderf(b-a,LEAF_TAU); }

void camera_reset(CameraRig *rig,const Hero *hero) {
    *rig=(CameraRig){.focus=vadd(hero->body.pos,V3(0,1.5f,0)),.last_position=hero->body.pos,
                    .yaw=hero->yaw,.pitch=.38f,.landed=99,.sampled_yaw=hero->yaw,
                    .body_yaw=hero->yaw,.ready=true};
}

void camera_reset_game(CameraRig *rig,const Game *g){
    camera_reset(rig,&g->hero);
    if(trial_active(g))rig->pitch=trial_is_duel(g)?.42f:.40f;
}
/* Lisp start-rig: camera looks at (0, 2.5, 8), with yaw -.70 on the
   outward boom. Forward-bearing yaw differs by pi. */
void camera_opening(CameraRig *rig,const Hero *hero) {
    camera_reset(rig,hero);
    rig->focus.y=2.5f;
}

float camera_look(CameraRig *rig,float hero_aim,float turn,float tilt,float dt) {
    /* A load, train or cut scene can set game aim directly. Rotate along
       with that discontinuity without otherwise tying the tracking state to it. */
    rig->yaw+=shortest(rig->sampled_yaw,hero_aim)+turn;
    rig->sampled_yaw=hero_aim+turn;
    rig->pitch=clampf(rig->pitch+tilt,.08f,1.1f);
    return dt>0 ? turn/dt : 0;
}

static const Creature *camera_rival(const Game *g) {
    const Creature *best=NULL;
    float reach=26;
    for(int i=0;i<g->creature_count;++i) {
        const Creature *c=&g->creatures[i];
        if(!c->alive||!c->hostile) continue;
        if(c->species!=REDACTOR&&!trial_is_duel(g))continue;
        if(c->species!=REDACTOR&&(c->species<RIVAL_GAMA||c->species>RIVAL_DARUMA))continue;
        float d=xzdist(g->hero.body.pos,c->body.pos);
        if(d<reach) { reach=d;best=c; }
    }
    return best;
}

void camera_step(CameraRig *rig,const Game *g,float dt,bool casting,bool hard_landing,bool action_facing) {
    const Hero *h=&g->hero;
    if(!rig->ready||xzdist(rig->last_position,h->body.pos)>10 ||
       fabsf(rig->last_position.y-h->body.pos.y)>6) {
        camera_reset_game(rig,g);
    }
    rig->step_dt=dt;
    rig->landed=hard_landing?0:rig->landed+dt;
    rig->last_position=h->body.pos;
    rig->yaw+=shortest(rig->sampled_yaw,h->yaw);
    rig->sampled_yaw=h->yaw;
    rig->close=follow(rig->close,casting?1:0,4,dt);
    Vec3 move=V3(h->body.velocity.x,0,h->body.velocity.z);
    float speed=vlen(move);
    Vec3 target=h->body.pos;
    if(speed>.5f)
        target=vadd(target,vmul(move,fminf(.20f,2/speed)));
    const Creature *rival=camera_rival(g);
    if(rival) {
        Vec3 gap=vsub(rival->body.pos,h->body.pos);
        gap.y=0;
        float dist=vlen(gap);
        if(dist>.1f)
            target=vadd(vmul(vadd(target,h->body.pos),.5f),vmul(gap,fminf(4,.33f*dist)/dist));
        if(rival->species==REDACTOR)
            target.y+=1;
    }
    target.y+=lerpf(1.5f,2.3f,rig->close);
    rig->focus=V3(follow(rig->focus.x,target.x,8,dt),follow(rig->focus.y,target.y,6,dt),
                  follow(rig->focus.z,target.z,8,dt));

    /* Presentation follows footsteps, while gameplay attacks and casts use
       the camera bearing. Neither strafe nor backing up rotates the camera. */
    float facing=action_facing?h->yaw:speed>.45f?atan2f(move.x,move.z):rig->body_yaw;
    if(g->hero_facing_ready&&!casting)rig->body_yaw=g->hero_facing;
    else rig->body_yaw+=follow(0,shortest(rig->body_yaw,facing),action_facing?19:12,dt);
}

TanukiCamera camera_orbit(const CameraRig *rig,const Game *g,float shake) {
    float dist=lerpf(11,11.5f,rig->close);
    float pitch=lerpf(rig->pitch,.20f,.80f*rig->close);
    float dip=rig->landed<.7f?.30f*expf(-11*rig->landed)*smoothstep(0,.04f,rig->landed):0;
    Vec3 target=vadd(rig->focus,V3(0,-dip,0));
    Vec3 offset=rotate_y(V3(0,dist*sinf(pitch),-dist*cosf(pitch)),rig->yaw);
    Vec3 eye=vadd(target,vadd(offset,V3(.35f*shake*sinf(g->time*71),.25f*shake*sinf(g->time*97),0)));
    eye.y=fmaxf(eye.y,terrain_height(g->terrain,eye.x,eye.z)+.8f);
    float speed=hypotf(g->hero.body.velocity.x,g->hero.body.velocity.z)/6.5f;
    float lens=.85f+.07f*smoothstep(1.1f,1.9f,speed);
    const Creature *rival=camera_rival(g);
    if(rival&&rival->species==REDACTOR) {
        lens=1.04f;
        eye.y+=2.1f;
    }
    return (TanukiCamera){eye,target,lens};
}

static float axis_at(Vec3 p,int i) { return i==0?p.x:i==1?p.y:p.z; }

/* Parametric ray/rotated structure volume: the camera cannot enter through
   a diagonal when a modular lot has an oblique orientation. */
static float sight(const Game *g,Vec3 from,Vec3 to,float pad) {
    Vec3 arm=vsub(to,from);
    float end=1;
    RectXZ sweep={fminf(from.x,to.x)-pad,fminf(from.z,to.z)-pad,
                  fmaxf(from.x,to.x)+pad,fmaxf(from.z,to.z)+pad};
    uint32_t ids[MAX_BUILDINGS];
    size_t n=game_building_candidates(g,sweep,ids,MAX_BUILDINGS);
    for(size_t i=0;i<n;++i) {
        const Building *b=&g->buildings[ids[i]];
        if(!b->built||b->hp<=0||b->role==FARM)
            continue;
        Vec3 p=rotate_y(vsub(from,b->pos),-b->yaw), d=rotate_y(arm,-b->yaw);
        Vec3 lo=V3(-b->width*.5f-pad,-.20f,-b->length*.5f-pad),
             hi=V3(b->width*.5f+pad,b->height+2.2f,b->length*.5f+pad);
        float first=0,last=end;
        for(int axis=0;axis<3;axis++) {
            float q=axis_at(p,axis),v=axis_at(d,axis);
            if(fabsf(v)<.001f) {
                if(q<axis_at(lo,axis)||q>axis_at(hi,axis)) {first=1;last=0;break;}
                continue;
            }
            float u=(axis_at(lo,axis)-q)/v,w=(axis_at(hi,axis)-q)/v;
            first=fmaxf(first,fminf(u,w));last=fminf(last,fmaxf(u,w));
        }
        if(last>=first&&first>.002f) end=fminf(end,first);
    }
    for(int i=2;i<=18;i++) {
        float t=i/18.f;
        if(t>=end) break;
        Vec3 q=vadd(from,vmul(arm,t));
        if(q.y<terrain_height(g->terrain,q.x,q.z)+pad) {end=t;break;}
    }
    return end;
}

/* Separate canopy and trunk slabs avoid treating the entire tree as a
   solid rectangular wall. Clip against the first entered slab only. */
static float slab_hit(Vec3 from,Vec3 arm,Vec3 lo,Vec3 hi,float pad,float nearest){
    float first=0,last=nearest;
    for(int axis=0;axis<3;axis++){
        float p=axis_at(from,axis),d=axis_at(arm,axis);
        float a=axis_at(lo,axis)-pad,b=axis_at(hi,axis)+pad;
        if(fabsf(d)<.0001f){if(p<a||p>b)return nearest;continue;}
        float x=(a-p)/d,y=(b-p)/d;first=fmaxf(first,fminf(x,y));last=fminf(last,fmaxf(x,y));
    }
    return last>=first&&first>.001f?fminf(nearest,first):nearest;
}
static float scenery_sight(const SceneryOccluders *o,Vec3 from,Vec3 to,float pad){
    if(!o)return 1;
    Vec3 arm=vsub(to,from);float nearest=1;
    for(size_t k=0;k<o->count;k++){
        const SceneryOccluder *b=&o->boxes[k];
        nearest=slab_hit(from,arm,b->min,b->max,pad,nearest);
        if(b->has_base)nearest=slab_hit(from,arm,b->base_min,b->base_max,pad,nearest);
    }
    return nearest;
}
void camera_clear_scenery(const SceneryOccluders *o,TanukiCamera *view){
    if(!o||!view)return;
    Vec3 arm=vsub(view->eye,view->target);float len=vlen(arm);
    if(len<.001f)return;
    float nearest=scenery_sight(o,view->target,view->eye,.19f);
    if(nearest<1){
        float distance=fmaxf(.68f,nearest*len-.38f);
        view->eye=vadd(view->target,vmul(arm,distance/len));
    }
}
static float full_sight(const Game *g,const SceneryOccluders *a,const SceneryOccluders *b,Vec3 from,Vec3 to,float pad){
    return fminf(sight(g,from,to,pad),fminf(scenery_sight(a,from,to,pad),scenery_sight(b,from,to,pad)));
}
float camera_subject_visibility(const Game *g,const SceneryOccluders *a,const SceneryOccluders *b,Vec3 eye){
    const Hero *h=&g->hero;float high=h->species==SERPENT?1.40f:.78f;
    Vec3 upper=vadd(h->body.pos,V3(0,high,0)),lower=vadd(h->body.pos,V3(0,high*.46f,0));
    return .5f*((full_sight(g,a,b,upper,eye,.035f)>.995f)+(full_sight(g,a,b,lower,eye,.035f)>.995f));
}
static Vec3 shorten(const Game *g,const SceneryOccluders *a,const SceneryOccluders *b,Vec3 target,Vec3 eye){
    Vec3 arm=vsub(eye,target);float len=vlen(arm);
    if(len<.001f)return eye;
    float fraction=full_sight(g,a,b,target,eye,.19f);
    if(fraction<1)eye=vadd(target,vmul(arm,clampf(fraction-.38f/len,.65f/len,1)));
    eye.y=fmaxf(eye.y,terrain_height(g->terrain,eye.x,eye.z)+1.f);
    return eye;
}
void camera_clear_exploration(CameraRig *rig,const Game *g,const SceneryOccluders *ambient,const SceneryOccluders *dynamic,TanukiCamera *view){
    Vec3 arm=vsub(view->eye,view->target);float len=vlen(arm);
    if(len<.001f)return;
    Vec3 chosen=shorten(g,ambient,dynamic,view->target,view->eye);
    float vis=camera_subject_visibility(g,ambient,dynamic,chosen);
    float bestdist=vlen(vsub(chosen,view->target)),bestside=0;
    /* In the unobstructed case retain the original Lisp orbit exactly.
       A blocked subject or short boom triggers a bounded shoulder search. */
    if(vis<.99f||bestdist<len*.72f){
        float score=vis*12+bestdist-9*(1-smoothstep(1.2f,3.5f,bestdist));
        static const float offsets[]={.25f,-.25f,.48f,-.48f,.72f,-.72f,1.05f,-1.05f,1.35f,-1.35f,1.57f,-1.57f,2.05f,-2.05f,2.55f,-2.55f,3.14f};
        for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){
            float off=offsets[i];
            Vec3 candidate=shorten(g,ambient,dynamic,view->target,vadd(view->target,rotate_y(arm,off)));
            float d=vlen(vsub(candidate,view->target)),v=camera_subject_visibility(g,ambient,dynamic,candidate);
            /* Prefer visibility and sufficient framing over the exact orbit,
               with a small persistence bias to avoid alternating shoulders. */
            float s=12*v+d-1.6f*fabsf(off)-.30f*fabsf(off-rig->shoulder)-9*(1-smoothstep(1.2f,3.5f,d));
            if(s>score){score=s;chosen=candidate;bestdist=d;bestside=off;vis=v;}
            if(v>.99f&&d>len*.95f&&fabsf(off)<.5f)break;
        }
        /* A trunk may cut the lower sightline while leaving the boom free.
           Retreat toward the subject until both body samples can be seen. */
        if(vis<.99f){
            Vec3 ray=vsub(chosen,view->target);
            for(int k=1;k<=8;k++){
                float fraction=1-.105f*k;
                Vec3 candidate=shorten(g,ambient,dynamic,view->target,vadd(view->target,vmul(ray,fraction)));
                float v=camera_subject_visibility(g,ambient,dynamic,candidate);
                if(v>vis){chosen=candidate;bestdist=vlen(vsub(chosen,view->target));vis=v;}
                if(vis>.99f)break;
            }
        }
    }
    /* Contract immediately for safety, then ease back out instead of popping
       to eleven meters when the obstruction disappears. */
    float dt=rig->step_dt>0?rig->step_dt:1.f/60.f;
    if(bestside==0&&fabsf(rig->shoulder)>.02f&&vis>.99f&&bestdist>len*.9f){
        float off=follow(rig->shoulder,0,5,dt);
        Vec3 candidate=shorten(g,ambient,dynamic,view->target,vadd(view->target,rotate_y(arm,off)));
        if(camera_subject_visibility(g,ambient,dynamic,candidate)>.99f&&vlen(vsub(candidate,view->target))>len*.85f){
            chosen=candidate;bestside=off;bestdist=vlen(vsub(candidate,view->target));
        }
    }
    if(rig->obstruction_distance<=0||bestdist<rig->obstruction_distance)
        rig->obstruction_distance=bestdist;
    else rig->obstruction_distance=follow(rig->obstruction_distance,bestdist,5,dt);
    Vec3 dir=vunit(vsub(chosen,view->target));
    Vec3 eased=shorten(g,ambient,dynamic,view->target,vadd(view->target,vmul(dir,rig->obstruction_distance)));
    float eased_vis=camera_subject_visibility(g,ambient,dynamic,eased);
    if(eased_vis<vis){eased=chosen;rig->obstruction_distance=bestdist;eased_vis=vis;}
    view->eye=eased;rig->shoulder=bestside;rig->visible_fraction=eased_vis;
    float close=1-smoothstep(2.2f,6.5f,vlen(vsub(eased,view->target)));
    if(close>.001f){
        Vec3 anchor=vadd(g->hero.body.pos,V3(0,g->hero.species==SERPENT?1.1f:.62f,0));
        view->target=vlerp(view->target,anchor,close*.92f);
        view->fov=lerpf(view->fov,fmaxf(view->fov,1.02f),close);
    }
}
void camera_clear_boom(const Game *g,TanukiCamera *view) {
    Vec3 arm=vsub(view->eye,view->target);
    float distance=vlen(arm);
    if(distance<.001f) return;
    float part=sight(g,view->target,view->eye,.20f);
    if(part<1)
        view->eye=vadd(view->target,vmul(arm,fmaxf(.68f/distance,part-.38f/distance)));
    view->eye.y=fmaxf(view->eye.y,terrain_height(g->terrain,view->eye.x,view->eye.z)+.36f);
}

static bool social_prop_blocks(const Game *g,Vec3 target,Vec3 eye) {
    if(g->mode!=STORY&&g->mode!=SANDBOX) return false;
    for(int i=3;i<=14;++i)
        if(opening_prop_blocks(g->terrain,vadd(target,vmul(vsub(eye,target),i/15.f)),.10f)) return true;
    return false;
}

TanukiCamera camera_social(const Game *g,Vec3 player,Vec3 other,float other_height) {
    Vec3 across=vsub(other,player);
    across.y=0;
    float span=vlen(across);
    across=span<.25f?rotate_y(V3(0,0,1),g->hero.yaw):vmul(across,1/span);
    Vec3 right=V3(across.z,0,-across.x);
    Vec3 center=vadd(vmul(vadd(player,other),.5f),V3(0,.90f,0));
    Vec3 target=vadd(center,vadd(vmul(across,.12f),V3(0,-.62f+.18f*(other_height-1),0)));
    Vec3 a=vadd(player,V3(0,.79f,0)), b=vadd(other,V3(0,other_height*.82f,0));
    static const float offsets[][3]={{-3.6f,-.70f,1.35f},{3.6f,-.70f,1.35f},
        {3.1f,.55f,1.55f},{-3.1f,.55f,1.55f},{2.7f,-1.25f,2},{-2.7f,-1.25f,2},
        {2.1f,1.4f,2.3f},{-2.1f,1.4f,2.3f}};
    float best=-2;
    Vec3 eye=center;
    for(unsigned i=0;i<sizeof offsets/sizeof *offsets;++i) {
        const float *s=offsets[i];
        Vec3 p=vadd(center,vadd(vmul(right,s[0]*1.16f*fmaxf(1,span/4.1f)),vmul(across,s[1])));
        p.y=fmaxf(center.y+s[2],terrain_height(g->terrain,p.x,p.z)+1);
        float score=fminf(sight(g,a,p,.18f),sight(g,b,p,.18f));
        if(social_prop_blocks(g,a,p) || social_prop_blocks(g,b,p)) score-=.40f;
        if(social_prop_blocks(g,vadd(a,V3(0,-.49f,0)),p) ||
           social_prop_blocks(g,vadd(b,V3(0,-.49f,0)),p)) score-=.18f;
        if(score>best) {eye=p;best=score;}
        if(score>.99f) break;
    }
    return (TanukiCamera){eye,target,.92f};
}
