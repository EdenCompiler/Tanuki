#ifndef LEAF_ACTION_H
#define LEAF_ACTION_H
#include "math.h"
/* Reusable pure animation/action-time primitives. The simulation and
   pose sampler consume one normalized timeline, independent of frame rate. */
typedef struct { float duration,contact,cancel; } LeafActionProfile;
static inline float leaf_action_progress(LeafActionProfile profile,float started,float now){
    return profile.duration>0?clampf((now-started)/profile.duration,0,1):1;
}
static inline bool leaf_action_contact(LeafActionProfile profile,float previous,float current){
    return profile.duration>0&&previous<profile.contact&&current>=profile.contact;
}
static inline float leaf_action_window(float p,float a,float b,float c,float d){
    return smoothstep(a,b,p)*(1-smoothstep(c,d,p));
}
#endif
