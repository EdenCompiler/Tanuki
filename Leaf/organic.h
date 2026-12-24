#ifndef LEAF_ORGANIC_H
#define LEAF_ORGANIC_H
#include "deform.h"
/* Closed continuous organic surfaces, based on Leaf Lisp's geo-loft,
   geo-anatomy-loft, geo-flex-sweep, geo-morph-loft and geo-sculpted-profile.
   Outputs must be zero-initialized; replaced only on success. Ordered rings
   wind positively around the path; caps require convex planar end rings. */
typedef struct { float height, half_width, half_depth, center_x, center_z; } AnatomyStation;
bool mesh_anatomy_loft(Mesh *out, const AnatomyStation *stations, size_t count,
                       unsigned segments, unsigned steps, PaintFn paint, void *user);
bool mesh_morph_loft(Mesh *out, const Vec3 *rings, size_t ring_count,
                     unsigned segments, unsigned samples, bool caps, PaintFn paint, void *user);
typedef Vec3 (*OrganicPathFn)(float u, void *user);
typedef Vec3 (*OrganicSectionFn)(float u, float angle, void *user); /* x,y in moving frame; z ignored */
typedef float (*OrganicTwistFn)(float u, void *user);
bool mesh_flex_sweep(Mesh *out, OrganicPathFn path, OrganicSectionFn section,
                     OrganicTwistFn twist, unsigned steps, unsigned segments,
                     bool caps, bool arc_length, PaintFn paint, void *user);
typedef struct { float minimum_distance; const char *key; } MeshLodLevel;
const char *mesh_lod_key(float distance, const MeshLodLevel *levels, size_t count);
bool mesh_sculpted_profile(Mesh *out, const LathePoint *profile, size_t count,
                           unsigned segments, unsigned samples, float depth,
                           unsigned folds,float fold_depth,float twist,float lean,
                           PaintFn paint,void *user);
/* Revolve a closed radial cross-section with an inward return for true vessel cavities. */
bool mesh_revolve_profile(Mesh *out,const LathePoint *profile,size_t count,unsigned sides,
                          bool smooth,PaintFn paint,void *user);
#endif
