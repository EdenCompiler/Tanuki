#ifndef LEAF_PROFILE_H
#define LEAF_PROFILE_H
#include "indexed.h"
#include "foundry.h"
#include "organic.h"

/* Positive offset expands a simple CCW or CW contour. Rejects a collapsed
   or self-intersecting result instead of producing corrupt geometry. */
bool contour_offset(LeafContour *out,const LeafContour *src,float distance);
bool contour_mirror(LeafContour *out,const LeafContour *src,bool horizontal);
typedef float (*LeafProfileScale)(float u,void *user);
typedef struct {
    unsigned steps;
    float crease; /* radians */
    bool caps;
    LeafProfileScale scale;
    OrganicTwistFn twist;
} LeafSweepOptions;
bool profile_extrude(LeafIndexedMesh *out,const LeafContour *shape,float depth,
                     float bevel,unsigned bevel_steps,unsigned steps,float crease,
                     bool centered,Color color);
bool profile_sweep(LeafIndexedMesh *out,const LeafContour *shape,
                   OrganicPathFn path,LeafSweepOptions options,Color color,void *user);
#endif
