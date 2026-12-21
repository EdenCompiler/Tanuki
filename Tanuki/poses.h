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
#endif
