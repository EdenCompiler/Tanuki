#ifndef LEAF_DEFORM_H
#define LEAF_DEFORM_H

#include "geometry.h"

typedef Vec3 (*MeshDeformer)(Vec3 position, const void *data);
typedef float (*RadialField)(float angle, float y, void *user);
typedef struct {
    float angle, length;
} Bend;
typedef struct {
    float radians_per_unit;
} Twist;
typedef struct {
    float from, to, length;
} Taper;
typedef struct {
    Vec3 offsets[4][4][4];
} MeshLattice;

Vec3 deform_bend(Vec3 p, const void *data);
Vec3 deform_twist(Vec3 p, const void *data);
Vec3 deform_taper(Vec3 p, const void *data);
/* Deformers preserve orientation. For a reflection, use mesh_transform,
   which reverses winding and inverse-transposes normals. */
bool mesh_deform(Mesh *dst, const Mesh *src, MeshDeformer fn, const void *data);
bool mesh_transform(Mesh *dst, const Mesh *src, Mat4 matrix);
bool mesh_bounds(const Mesh *mesh, Bounds *bounds);
bool mesh_lattice(Mesh *dst, const Mesh *src, const MeshLattice *lattice);
bool mesh_radial_relief(Mesh *dst, const Mesh *src, RadialField fn, void *user, float amount);

typedef struct {
    const Mesh *base;
    size_t count;
    Vec3 *deltas;
} MorphTarget;
typedef struct {
    const MorphTarget *target;
    float weight;
} MorphWeight;

void morph_target_free(MorphTarget *target);
/* Bake against immutable, matching triangle-corner topology. Target material
   data is ignored. Initialize outputs to zero before the first call. */
bool morph_target_make(MorphTarget *out, const Mesh *base, const Mesh *target);
bool mesh_apply_morphs(Mesh *dst, const Mesh *base, const MorphWeight *weights, size_t count);

/* Procedural color layers: samples are model-local; incoming alpha is treated
   as coverage. Alpha of the mesh itself is preserved. */
bool mesh_paint_layer(Mesh *mesh, PaintFn paint, void *user);

/* Lathe around +Y from ordered profile points, as in Leaf R9. A repeated Y
   permits hard shoulders. End caps are optional and close nonzero end radii. */
typedef struct {
    float radius, y;
} LathePoint;
bool mesh_lathe(Mesh *dst, const LathePoint *profile, size_t count, unsigned sides, bool caps,
                PaintFn paint, void *user);

/* Closed relief pieces with carved/painted front, hard side and back seams.
   ReliefField uses local XY coordinates and outputs a signed Z displacement. */
typedef float (*ReliefField)(float x, float y, void *user);
float relief_stamp(float x, float y, float cx, float cy, float radius, float height);
float relief_stroke(float x, float y, const Vec3 *points, size_t count, float width, float height);
bool mesh_relief_panel(Mesh *out, float width, float height, float thickness, unsigned columns,
                       unsigned rows, ReliefField field, PaintFn paint, void *user);
bool mesh_relief_medallion(Mesh *out, float radius, float thickness, unsigned segments,
                           unsigned rings, ReliefField field, PaintFn paint, void *user);

#define LEAF_SKIN_INFLUENCES 4
typedef struct {
    Vec3 start, end;
} SkinBone;
typedef struct {
    uint16_t bones[LEAF_SKIN_INFLUENCES];
    float weights[LEAF_SKIN_INFLUENCES];
} SkinVertex;
typedef struct {
    const Mesh *base;
    SkinVertex *vertices;
    size_t count;
    unsigned bone_count;
} SkinBinding;
void skin_binding_free(SkinBinding *binding);
bool mesh_bind_skin(SkinBinding *out, const Mesh *base, const SkinBone *bones, unsigned bone_count,
                    unsigned influences, float falloff, float softness);
/* Matrices map bind coordinates to pose coordinates. Positive affine transforms
   are required; weights and matrices cannot alter material data or winding. */
bool mesh_pose_skin(Mesh *dst, const SkinBinding *binding, const Mat4 *matrices, unsigned count);

#endif
