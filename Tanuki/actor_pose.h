#ifndef TANUKI_ACTOR_POSE_H
#define TANUKI_ACTOR_POSE_H
#include "world.h"
#include "../Leaf/motion.h"

/* Immutable output of the source foe-look adapter. No gameplay timer is
   changed by rendering. All state below is transient and excluded from saves. */
#define FOE_CHANNELS(X) \
 X(walk,0) X(crouch,0) X(lunge,0) X(recover,0) X(stun,0) X(flash,0) \
 X(dying,0) X(emerge,1) X(gape,0) X(guard,0) X(distance,0) X(clock,0)
LEAF_POSE_TYPE(FoePose,FOE_CHANNELS)

typedef struct {
    float last_time, born, hit_at, dead_at, attack_at, recover_total, last_recover;
    float speed, guard, last_hp;
    uint32_t seed;
    Species species;
    bool ready,alive,attacking,spawned;
} ActorMotion;

void actor_motion_observe(ActorMotion *state,const Creature *c,float now,bool new_spawn);
bool actor_motion_dying(const ActorMotion *state,const Creature *c,float now);
FoePose foe_pose_sample(const ActorMotion *state,const Creature *c,float now,float speed);
Vec3 foe_stride(FoePose pose,float stride,float offset,float lift,float reach);
void foe_root_deform(Mesh *mesh,size_t first,ModelRoot root,FoePose pose);
/* Render-only whole-rig correction. Never changes colliders or limb lengths. */
float actor_ground_pose(Mesh *mesh,size_t first,Vec3 root,HeightFn ground,const void *context);

typedef enum { RES_IDLE,RES_WALK,RES_WORK,RES_SOCIAL,RES_SPEAK,RES_REST } ResidentActivity;
#define RESIDENT_CHANNELS(X) \
 X(move,0) X(bob,0) X(lean,0) X(head_pitch,0) X(head_yaw,0) X(head_roll,0) \
 X(voice,0) X(gesture_l,0) X(gesture_r,0) X(tail,0) X(blink,0) X(work,0)
LEAF_POSE_TYPE(ResidentPose,RESIDENT_CHANNELS)
ResidentPose resident_pose(float clock,float distance,float moving,int job,ResidentActivity activity,float talk_age,unsigned seed);
#endif
