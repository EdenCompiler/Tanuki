#ifndef LEAF_PRECISION_H
#define LEAF_PRECISION_H
#include "indexed.h"

/* Leaf 0.6 precision geometry, ported from the supplied precision.lisp.
   Output objects must be zero-initialized; failure leaves them unchanged.
   These are visual modelling tools, not machining specifications. */
typedef struct { float radius,z; } LeafAnnularRing;
typedef float (*LeafRadialScale)(unsigned ring,float angle,void *user);
typedef struct { float radius,root_ratio,bore,thickness,bevel; unsigned teeth; } LeafGearSpec;
typedef struct { float radius,height,depth,taper; unsigned flutes,steps,segments; } LeafFlutedSpec;
typedef struct { float width,height,brick_width,brick_height,depth,mortar,bevel; uint32_t seed; } LeafMasonrySpec;
/* Closed clockwise polygon in radius/Z space. Axis is +Z, UV seams and
   flat face creases are retained, and the inner bore remains open. */
bool precision_annular(LeafIndexedMesh *out,const LeafAnnularRing *profile,size_t count,
                       unsigned segments,LeafRadialScale scale,void *user,Color color);
bool precision_gear(LeafIndexedMesh *out,LeafGearSpec spec,Color color);
bool precision_fluted(LeafIndexedMesh *out,LeafFlutedSpec spec,Color color);
bool precision_masonry_panel(LeafIndexedMesh *out,LeafMasonrySpec spec,Color color);
/* Direct static-batch path: no temporary indexed asset per brick. */
bool precision_masonry_emit(Mesh *out,ModelRoot root,Vec3 center,LeafMasonrySpec spec,
                            Color color,bool detailed);
/* Cached source-profile reusable parts with a transform per instance. */
bool precision_gear_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float pitch,float yaw,
                         float roll,bool low,Color color);
bool precision_tire_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float yaw,float roll,bool low,Color color);
bool precision_column_part(Mesh *out,ModelRoot root,Vec3 at,float radius,float height,
                           bool low,Color color);
void precision_release_cache(void);
#endif
