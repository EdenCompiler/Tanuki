#ifndef LEAF_ANIMATION_H
#define LEAF_ANIMATION_H
#include "math.h"
#define LEAF_MAX_BONES 64
#define LEAF_MAX_KEYS 256
typedef struct {
    Vec3 translation, scale;
    Quat rotation;
} Transform;
typedef struct {
    int parent;
    Transform rest;
    char name[24];
} Bone;
typedef struct {
    Bone bones[LEAF_MAX_BONES];
    int count;
} Skeleton;
typedef struct {
    Transform local[LEAF_MAX_BONES];
    Mat4 world[LEAF_MAX_BONES];
    int count;
} Pose;
typedef struct {
    float time;
    uint8_t bone;
    Transform transform;
} Keyframe;
typedef struct {
    Keyframe keys[LEAF_MAX_KEYS];
    int count;
    float duration;
    bool loop;
} Clip;
Quat quat_axis(Vec3 axis, float radians);
Quat quat_mix(Quat a, Quat b, float weight);
Quat quat_compose(Quat parent,Quat child);
Mat4 transform_matrix(Transform t);
bool skeleton_add(Skeleton *s, const char *name, int parent, Transform rest);
void pose_rest(const Skeleton *s, Pose *p);
void pose_sample(const Skeleton *s, const Clip *clip, float time, Pose *pose);
void pose_blend(const Skeleton *s, Pose *a, const Pose *b, float amount, const float *mask);
void pose_evaluate(const Skeleton *s, Pose *p);
bool clip_key(Clip *c, uint8_t bone, float time, Transform t);
#define LEAF_CLIP(NAME) void NAME(Clip *clip)
#define KEY(B, T, P, Q, S) clip_key(clip, (B), (T), (Transform){(P), (S), (Q)})
/* The procedural locomotion DSL shares phase, swing, and contact functions
   across rigs; model functions consume poses rather than independent limbs. */
typedef struct {
    float phase, swing, lift, bob;
} Gait;
Gait gait_sample(float time, float gait, float offset);
#endif
