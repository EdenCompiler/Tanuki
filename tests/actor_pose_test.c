#include "../Tanuki/actor_pose.h"
#include "../Tanuki/bestiary.h"
#include "../Tanuki/community.h"
#include "../Tanuki/models.h"
#include <assert.h>
#include <stdio.h>
static bool near(float x,float y){return fabsf(x-y)<.003f;}
static float flat_floor(const void *unused,float x,float z){(void)unused;(void)x;(void)z;return 0;}
static float sloped_floor(const void *unused,float x,float z){(void)unused;(void)z;return .28f*x;}
int main(void){
    ActorMotion s={0};
    Creature c={.alive=true,.species=SHELL,.seed=123,.hp=90,.max_hp=90,.shield=true};
    actor_motion_observe(&s,&c,1,false);
    FoePose p=foe_pose_sample(&s,&c,1,0);assert(near(p.guard,1)&&near(p.emerge,1));
    c.attack_duration=.95f;c.attack=.475f;
    actor_motion_observe(&s,&c,1.5f,false);
    p=foe_pose_sample(&s,&c,1.5f,0);assert(near(p.crouch,.5f)&&near(p.lunge,0));
    c.attack=.01f;actor_motion_observe(&s,&c,1.96f,false);
    p=foe_pose_sample(&s,&c,1.96f,0);assert(p.lunge<.001f&&p.crouch>.9f);
    c.attack=-.125f;actor_motion_observe(&s,&c,2.10f,false);
    p=foe_pose_sample(&s,&c,2.10f,0);assert(p.lunge>.9f&&p.crouch<.1f);
    c.attack=0;c.recover=1.7f;c.shield=false;actor_motion_observe(&s,&c,2.23f,false);
    p=foe_pose_sample(&s,&c,2.23f,0);assert(near(p.lunge,1)&&near(p.recover,0));
    c.recover=1.4f;c.hp=80;actor_motion_observe(&s,&c,2.53f,false);
    p=foe_pose_sample(&s,&c,2.53f,0);assert(near(p.lunge,.5f)&&near(p.recover,.3f/1.7f)&&near(p.flash,1));
    actor_motion_observe(&s,&c,2.53f,false);assert(near(foe_pose_sample(&s,&c,2.53f,0).flash,1));
    c.recover=1.0f;actor_motion_observe(&s,&c,2.93f,false);
    p=foe_pose_sample(&s,&c,2.93f,0);assert(near(p.lunge,0)&&near(p.flash,0));
    c.hp=0;c.alive=false;actor_motion_observe(&s,&c,3,false);
    assert(actor_motion_dying(&s,&c,3.4f));p=foe_pose_sample(&s,&c,3.4f,0);assert(near(p.dying,.5f));
    assert(!actor_motion_dying(&s,&c,3.9f));
    c.seed=124;c.hp=90;c.alive=true;c.recover=0;
    actor_motion_observe(&s,&c,4,true);
    assert(near(foe_pose_sample(&s,&c,4,0).emerge,0));assert(near(foe_pose_sample(&s,&c,4.9f,0).emerge,1));
    assert(!actor_motion_dying(&s,&c,4.1f));
    /* Rewind must reset the identity/state instead of replaying stale events. */
    actor_motion_observe(&s,&c,1,false);assert(near(foe_pose_sample(&s,&c,1,0).emerge,1));
    Mesh m={0};ModelRoot root={V3(0,0,0),0,1};
    FoePose wind=FoePose_rest();wind.crouch=.8f;wind.clock=1;
    FoePose strike=FoePose_rest();strike.lunge=1;strike.clock=1;
    for(Species species=IMP;species<=DASH;species++){
        c.species=species;c.shield=false;
        beast_model_pose(&m,&c,root,wind,true);assert(m.count>500);
        Vec3 v=m.v[0].position;mesh_clear(&m);
        beast_model_pose(&m,&c,root,strike,true);assert(m.count>500);
        assert(vlen(vsub(v,m.v[0].position))>.01f);
        for(size_t i=0;i<m.count;i++)assert(isfinite(m.v[i].position.x)&&near(vlen(m.v[i].normal),1));
        mesh_clear(&m);
    }
    /* Source's post-model support pass grounds even a newly emerging imp.
       The root collider remains at zero and all assembled geometry moves
       together: a partial correction would detach the eyes/horns. */
    c.species=IMP;c.alive=true;
    FoePose birth=FoePose_rest();birth.emerge=.5f;birth.clock=2.7f;
    beast_model_pose(&m,&c,root,birth,true);
    float low=100,high=-100;
    for(size_t i=0;i<m.count;i++){low=fminf(low,m.v[i].position.y);high=fmaxf(high,m.v[i].position.y);}
    assert(low<-.3f);
    float shift=actor_ground_pose(&m,0,root.origin,flat_floor,NULL);
    assert(near(low+shift,.003f)&&shift>.3f&&root.origin.y==0);
    float new_low=100,new_high=-100;
    for(size_t i=0;i<m.count;i++){new_low=fminf(new_low,m.v[i].position.y);new_high=fmaxf(new_high,m.v[i].position.y);}
    assert(near(new_low,.003f)&&near(new_high-new_low,high-low));
    assert(actor_ground_pose(&m,0,root.origin,flat_floor,NULL)==0);
    mesh_clear(&m);
    beast_model_pose(&m,&c,root,wind,true);
    actor_ground_pose(&m,0,root.origin,sloped_floor,NULL);
    for(size_t i=0;i<m.count;i++)if(m.v[i].position.y<.65f)
        assert(m.v[i].position.y>=sloped_floor(NULL,m.v[i].position.x,m.v[i].position.z)-.003f);
    mesh_clear(&m);
    ResidentPose work=resident_pose(2,0,0,JOB_WORKSHOP,RES_WORK,0,1);
    ResidentPose garden=resident_pose(2,0,0,JOB_GARDEN,RES_WORK,0,1);
    ResidentPose talk=resident_pose(2,0,0,JOB_WORKSHOP,RES_SPEAK,.4f,1);
    assert(work.work==1&&garden.work==1&&garden.lean>work.lean);
    assert(!near(work.gesture_r,garden.gesture_r)&&talk.voice>0&&talk.gesture_l>.65f);
    Creature villager={.species=HUMAN,.sapient=true,.seed=37,.job=JOB_WORKSHOP};
    assert(model_resident_motion(&m,&villager,root,2,work,1));assert(m.count>500);
    Vec3 v=m.v[0].position;mesh_clear(&m);
    assert(model_resident_motion(&m,&villager,root,2,talk,1));assert(m.count>500);
    assert(vlen(vsub(v,m.v[0].position))>.001f);
    mesh_free(&m);
    puts("Source foe-look: windup, contact, recovery, hit-stop, recoil, emerge/death/reuse; occupational pose and real rig geometry passed.");
}
