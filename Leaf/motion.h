#ifndef LEAF_MOTION_H
#define LEAF_MOTION_H
#include "animation.h"

/* A borrowed, immutable track. The caller owns its sorted key storage.
   No allocations or string lookups on the sample path. */
typedef enum { LEAF_SCALAR, LEAF_VECTOR, LEAF_ROTATION } LeafTrackKind;
typedef union { float scalar; Vec3 vector; Quat rotation; } LeafMotionValue;
typedef struct { float time; LeafMotionValue value; } LeafMotionKey;
typedef struct {
    const LeafMotionKey *keys;
    unsigned count;
    LeafTrackKind kind;
    bool loop, smooth;
} LeafMotionTrack;
bool leaf_track_valid(const LeafMotionTrack *track);
LeafMotionValue leaf_track_sample(const LeafMotionTrack *track,float seconds);

#define LEAF_SCALAR_KEY(T,V) { (T), {.scalar=(V)} }
#define LEAF_VECTOR_KEY(T,X,Y,Z) { (T), {.vector={(X),(Y),(Z)}} }
#define LEAF_ROTATION_KEY(T,X,Y,Z,W) { (T), {.rotation={(X),(Y),(Z),(W)}} }

/* The same X-macro declares defaults and makes every channel blendable. */
#define LEAF_POSE_FIELD(NAME,DEFAULT) float NAME;
#define LEAF_POSE_DEFAULT(NAME,DEFAULT) .NAME=(DEFAULT),
#define LEAF_POSE_BLEND(NAME,DEFAULT) a.NAME=lerpf(a.NAME,b.NAME,w);
#define LEAF_POSE_TYPE(TYPE,CHANNELS) \
    typedef struct { CHANNELS(LEAF_POSE_FIELD) } TYPE; \
    static inline TYPE TYPE##_rest(void) { return (TYPE){CHANNELS(LEAF_POSE_DEFAULT)}; } \
    static inline TYPE TYPE##_blend(TYPE a,TYPE b,float w) { \
        w=clampf(w,0,1); CHANNELS(LEAF_POSE_BLEND) return a; }

/* Bind sparse scalar-independent channels to an existing Leaf skeleton.
   Missing channels inherit rest, two clips can be blended with bone masks. */
typedef enum { LEAF_TRANSLATE, LEAF_SCALE, LEAF_ROTATE } LeafRigProperty;
typedef struct { uint8_t bone; LeafRigProperty property; LeafMotionTrack track; } LeafRigChannel;
typedef struct { const LeafRigChannel *channels; unsigned count; } LeafRigClip;
bool leaf_rig_clip_valid(const Skeleton *rig,const LeafRigClip *clip);
void leaf_rig_sample(const Skeleton *rig,const LeafRigClip *clip,float seconds,Pose *out);
void leaf_rig_crossfade(const Skeleton *rig,const LeafRigClip *from,float from_time,
                        const LeafRigClip *to,float to_time,float weight,const float *mask,Pose *out);
float leaf_motion_window(float x,float rise_start,float rise_end,float fall_start,float fall_end);
float leaf_motion_blip(float time,float period,float width,float seed);
float leaf_secondary_wave(float clock,float amplitude,float frequency,float lag);
typedef struct { bool stance; float progress; } LeafContactPhase;
LeafContactPhase leaf_contact_phase(float phase,float duty);
Vec3 leaf_stride_target(float phase,float duty,float stride,float lift,float amount);
typedef struct { Vec3 knee,ankle; bool clamped; } LeafTwoBone;
LeafTwoBone leaf_solve_two_bone(Vec3 hip,Vec3 target,Vec3 pole,float upper,float lower);
/* Reusable staged prop/ritual animation. Preparation is normalized against
   the actual action's duration; release is a visual decay only. */
typedef struct {float reveal,focus,glow,shuttle,shed,release,opacity;} LeafRitualPose;
LeafRitualPose leaf_ritual_pose(float clock,bool preparing,float remaining,float duration,
                                bool casting,float release_alpha);
#endif
