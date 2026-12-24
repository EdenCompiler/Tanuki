#ifndef TANUKI_POSES_H
#define TANUKI_POSES_H
#include "../Leaf/motion.h"
/* Native counterpart of the Lisp TPOSE.  All channels are floats,
   immutable by convention, and layer through the generated blend. */
#define POKO_CHANNELS(X) \
 X(bob,0) X(lunge,0) X(pitch,0) X(roll,0) X(twist,0) X(squash,1) X(spin,0) X(curl,0) \
 X(head_pitch,0) X(head_yaw,0) X(head_roll,0) X(blink,0) X(mouth,0) \
 X(ear_l,0) X(ear_r,0) X(ear_back,0) X(tail_pitch,.3f) X(tail_wag,.3f) X(tail_t,0) X(tail_curl,0) \
 X(hip_fl,0) X(hip_fr,0) X(hip_bl,0) X(hip_br,0) X(knee_fl,0) X(knee_fr,0) X(knee_bl,0) X(knee_br,0) \
 X(paw_in_l,0) X(paw_in_r,0) X(hand_contact,0) X(hand_tap_l,0) X(hand_tap_r,0) \
 X(belly,1) X(gourd,0) X(leaf_lift,0) X(leaf_tilt,0) X(leaf_spin,0) X(leaf_size,1) X(glow,.15f) X(flash,0)
LEAF_POSE_TYPE(PokoPose,POKO_CHANNELS)
typedef enum { POSE_NONE,POSE_CLAW,POSE_DRUM,POSE_ROLL,POSE_HURT } PokoAction;
typedef struct {
    float time,stride,speed,air,vy,landing,rest,glide,cast;
    float progress,turn,lean,talk_age;
    unsigned combo;
    PokoAction action;
    bool contact_gait,talking;
    float contact_phase,swim;
} PokoPoseInput;
PokoPose poko_locomotion(PokoPoseInput input);
PokoPose poko_action(PokoPose base,PokoAction action,float progress,unsigned combo);
PokoPose poko_pose(PokoPoseInput input);
/* R39 serpent source pose bank and fixed-length local joint solver. */
typedef enum { SERPENT_IDLE,SERPENT_SLITHER,SERPENT_CAST,SERPENT_STRIKE,SERPENT_COIL,SERPENT_ROLL,SERPENT_AIR,SERPENT_BANK_COUNT } SerpentBank;
typedef struct {SerpentBank bank;unsigned index,count;float phase;} SerpentFrame;
typedef struct {Vec3 shoulder,elbow,wrist;} SerpentArm;
typedef struct {Vec3 pelvis,chest,neck,tail;SerpentArm arms[2];} SerpentJoints;
SerpentFrame serpent_pose_frame(PokoPose pose,PokoPoseInput input,bool player,bool grounded);
SerpentJoints serpent_pose_joints(PokoPose pose,PokoPoseInput input,bool player);
float serpent_pose_tail_radius(float u);
Vec3 serpent_pose_tail_point(SerpentBank bank,float frame,float u);
/* R39 Poko's FK/IK solver consumes front-left, front-right, rear-left,
   rear-right contacts already converted to the model's local coordinates. */
typedef struct {Vec3 hip,knee,ankle;float pitch,yaw,roll;} PokoLegSolution;
void poko_source_leg_solutions(PokoPose pose,const Vec3 contacts[4],const float weights[4],PokoLegSolution out[4]);
/* R39 immutable foot contact update, independent of renderer and terrain
   representation. Contacts use the source order FL, FR, BL, BR. */
typedef struct {Vec3 point,origin;bool stance;} SourcePokoFoot;
typedef struct {
    SourcePokoFoot feet[4];float phase,turn,lean,last_step;
    unsigned serial;bool ready;
} SourcePokoContacts;
typedef struct {Vec3 pos,vel;float yaw;bool grounded;} SourcePokoBody;
typedef float (*PokoGroundFn)(const void *,float,float);
void poko_source_contact_update(SourcePokoContacts *state,SourcePokoBody old,SourcePokoBody next,
                               PokoGroundFn floor,const void *context,float time,float dt,bool waterwalk,bool free_walk);
#endif
