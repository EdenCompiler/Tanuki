#include "actor_pose.h"
#include <string.h>
#include "rivals.h"
#include "community.h"
#define SAT(X) clampf((X),0,1)
static float progress(float age,float duration){return SAT(age/fmaxf(.05f,duration));}

void actor_motion_observe(ActorMotion *s,const Creature *c,float now,bool new_spawn){
    if(!s->ready||s->seed!=c->seed||s->species!=c->species||now<s->last_time||
       (!s->alive&&c->alive)){
        *s=(ActorMotion){.ready=true,.seed=c->seed,.species=c->species,.alive=c->alive,
            .last_time=now,.born=now,.hit_at=-1000,.dead_at=-1000,.last_hp=c->hp,
            .guard=c->shield?1:0,.speed=SAT(hypotf(c->body.velocity.x,c->body.velocity.z)/3),
            .attacking=c->attack>0,.attack_at=now-(c->attack>0?c->attack_duration-c->attack:0),
            .recover_total=c->recover,.last_recover=c->recover,.spawned=new_spawn&&c->alive};
        return;
    }
    float dt=fmaxf(0,now-s->last_time);
    if(c->hp<s->last_hp-.025f)s->hit_at=now;
    if(s->alive&&!c->alive&&c->hp<=0)s->dead_at=now;
    if(c->attack>0&&!s->attacking)s->attack_at=now;
    if(c->recover>0&&(s->last_recover<=0||c->recover>s->last_recover+.02f))s->recover_total=c->recover;
    float blend=1-expf(-12*dt);
    s->speed=lerpf(s->speed,SAT(hypotf(c->body.velocity.x,c->body.velocity.z)/3),blend);
    s->guard=lerpf(s->guard,c->shield?1:0,1-expf(-22*dt));
    s->attacking=c->attack>0;s->last_recover=c->recover;s->last_hp=c->hp;s->alive=c->alive;s->last_time=now;
}
bool actor_motion_dying(const ActorMotion *s,const Creature *c,float now){
    return s&&s->ready&&s->seed==c->seed&&s->species==c->species&&!c->alive&&c->hp<=0&&
        now>=s->dead_at&&now-s->dead_at<.8f;
}
FoePose foe_pose_sample(const ActorMotion *s,const Creature *c,float now,float speed){
    FoePose p=FoePose_rest();
    bool tracked=s&&s->ready&&s->seed==c->seed&&s->species==c->species;
    p.clock=now;p.distance=c->phase*.25f;
    p.walk=tracked?s->speed:SAT(speed);
    p.flash=tracked?SAT(1-(now-s->hit_at)/.25f):0;
    p.emerge=tracked&&s->spawned?smoothstep(0,.9f,now-s->born):1;
    p.dying=actor_motion_dying(s,c,now)?progress(now-s->dead_at,.8f):0;
    p.stun=c->rooting>0?1:0;
    p.gape=c->gape>0?smoothstep(0,.6f,fmaxf(0,9-c->gape)):0;
    p.guard=tracked?s->guard:(c->shield?1:0);
    if(c->attack>0){
        float x=progress(c->attack_duration-c->attack,c->attack_duration);
        p.crouch=smoothstep(0,1,x);
        /* C commits damage at the warning endpoint. The source strike is
           represented by a short contact ramp ending at that exact frame. */
        if(beast_source_move(c->species).strike<=0){
            p.lunge=smoothstep(.88f,1,x);
            p.crouch*=1-p.lunge;
        }
        p.walk*=1-p.crouch;
    } else if(c->attack<0&&beast_source_move(c->species).strike>0){
        float t=clampf(1+c->attack/beast_source_move(c->species).strike,0,1);
        p.crouch=1-smoothstep(0,.50f,t);
        p.lunge=smoothstep(.02f,.55f,t);p.walk=0;
    } else if(c->attack<0&&rival_species(c->species)){
        float t=1+c->attack/rival_move((AttackKind)c->attack_kind).strike;
        p.lunge=smoothstep(0,.2f,t)*(1-smoothstep(.75f,1,t));p.walk=0;
    } else if(c->recover>0) {
        float total=tracked&&s->recover_total>0?s->recover_total:
                    (c->species==SHELL?1.3f:c->species==SPITTER?1.2f:c->species==IMP?.9f:c->species==DASH?1.1f:.82f);
        total=fmaxf(total,c->recover);
        float age=total-c->recover;
        p.recover=progress(age,total);
        p.lunge=tracked?1-smoothstep(0,1,progress(age,fminf(.6f,total))):SAT(c->recover/.42f);
        p.walk*=1-.75f*p.lunge;
    }
    if(p.stun>0){p.walk*=.1f;p.lunge*=.2f;}
    if(p.dying>0){p.walk=p.lunge=p.crouch=0;p.guard=0;}
    return p;
}
Vec3 foe_stride(FoePose p,float stride,float offset,float lift,float reach){
    return leaf_stride_target(p.distance/fmaxf(.01f,stride)+offset,.62f,reach,lift,p.walk);
}
void foe_root_deform(Mesh *m,size_t first,ModelRoot r,FoePose p){
    float life=lerpf(.25f,1,p.emerge)*(1-.96f*p.dying);
    float recoil=.11f*p.flash;
    float breath=.018f*sinf(2.7f*p.clock)*(1-p.lunge);
    float sx=life*(1+.35f*recoil+breath),sy=life*(1-recoil-.6f*breath);
    /* Prevent a falling head from detaching from the anchored Kakko body:
       caller skips the anchored parts. Transform the entire assembled rig. */
    float sink=-1.1f*(1-p.emerge)-.3f*p.dying;
    for(size_t k=first;k<m->count;k++){
        Vertex *v=&m->v[k];
        Vec3 a=rotate_y(vsub(v->position,r.origin),-r.yaw);
        a=V3(a.x*sx,a.y*sy+sink*r.scale,a.z*sx-.6f*recoil*r.scale);
        v->position=vadd(r.origin,rotate_y(a,r.yaw));
        Vec3 n=rotate_y(v->normal,-r.yaw);
        v->normal=vunit(rotate_y(V3(n.x/sx,n.y/sy,n.z/sx),r.yaw));
    }
}
float actor_ground_pose(Mesh *m,size_t first,Vec3 root,HeightFn ground,const void *context){
    if(!m||!ground||first>=m->count)return 0;
    /* The Lisp view rejects tall parts and tests actual lower-body vertices.
       The C rig is baked into one range; reject high vertices instead. */
    float floor=ground(context,root.x,root.z),depth=0;
    /* Cache exactly equal terrain queries from triangle-expanded meshes.
       No positional rounding or approximate ground sampling. */
    enum {N=4096};struct {uint32_t x,z;float h;bool valid;} samples[N]={0};
    for(size_t i=first;i<m->count;i++){
        Vec3 p=m->v[i].position;
        if(p.y>floor+.65f)continue;
        uint32_t x,z;memcpy(&x,&p.x,4);memcpy(&z,&p.z,4);
        unsigned k=((x*UINT32_C(0x9e3779b1))^(z*UINT32_C(0x85ebca6b)))>>20;
        float h;
        if(samples[k].valid&&samples[k].x==x&&samples[k].z==z)h=samples[k].h;
        else{h=ground(context,p.x,p.z);samples[k].x=x;samples[k].z=z;samples[k].h=h;samples[k].valid=true;}
        depth=fmaxf(depth,h-p.y);
    }
    if(depth<=.003f)return 0;
    float shift=depth+.003f;
    for(size_t i=first;i<m->count;i++)m->v[i].position.y+=shift;
    return shift;
}
ResidentPose resident_pose(float t,float distance,float moving,int job,ResidentActivity activity,float age,unsigned seed){
    ResidentPose p=ResidentPose_rest();
    p.move=SAT(moving);
    float step=sinf(distance*LEAF_TAU/1.57f);
    p.bob=.04f*fabsf(step)*p.move+.009f*sinf(t*2);
    p.lean=.05f*p.move;
    p.head_yaw=.06f*sinf(t*1.5f);
    p.head_roll=.045f*sinf(t*2.2f+.8f);
    p.blink=leaf_motion_blip(t,3.8f,.18f,(float)(seed%17));
    p.tail=.25f*sinf(t*4.2f);
    if(activity==RES_WORK){
        p.work=1-p.move;
        float wave=sinf(t*(job==JOB_WORKSHOP?3.5f:job==JOB_GARDEN?2.2f:1.6f));
        switch(job){
        case JOB_WORKSHOP:p.gesture_r=p.work*(.55f+.38f*wave);p.gesture_l=.32f*p.work;p.lean+=.16f*p.work;break;
        case JOB_GARDEN:p.gesture_r=p.gesture_l=p.work*(.56f+.25f*wave);p.lean+=.28f*p.work;break;
        case JOB_MARKET:p.gesture_r=.5f*p.work;p.gesture_l=.2f*p.work*(1+wave);break;
        case JOB_WELL:p.gesture_r=p.gesture_l=.48f*p.work*(1+.4f*wave);p.lean+=.12f*p.work;break;
        case JOB_HALL:p.gesture_r=.36f*p.work*(1+.25f*wave);p.head_pitch=.13f*p.work;break;
        default:p.head_yaw=.30f*sinf(t*.85f)*p.work;break;
        }
        p.head_pitch+=.14f*sinf(t*2.8f)*p.work;
    } else if(activity==RES_SPEAK||activity==RES_SOCIAL){
        float g=leaf_motion_window(age,0,.20f,.85f,1.35f);
        float nod=leaf_motion_window(age,.10f,.32f,.47f,.82f);
        float speaking=activity==RES_SPEAK?1:0;
        p.voice=speaking*(.3f+.7f*fabsf(sinf(t*12)));
        p.gesture_l=.65f*g+.15f*p.voice;p.gesture_r=.35f*p.voice*(1+.3f*sinf(t*3.9f));
        p.head_pitch=.34f*nod-.08f+.06f*sinf(t*2.8f);
        p.head_yaw*=.2f;p.tail=.53f*sinf(t*4.2f);
    } else if(activity==RES_REST) {
        p.head_pitch=.09f;p.lean=.06f;p.bob-=.05f*(1-p.move);
    }
    return p;
}
