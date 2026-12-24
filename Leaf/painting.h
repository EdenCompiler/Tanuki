#ifndef LEAF_PAINTING_H
#define LEAF_PAINTING_H
#include "model.h"

/* Pure, composable procedural paints. Child paints and ramp stops are borrowed;
   keep them alive while sampling. All coordinates are in mesh-local space. */
typedef enum { LEAF_PAINT_SOLID, LEAF_PAINT_GRADIENT, LEAF_PAINT_RAMP,
    LEAF_PAINT_SLOPE, LEAF_PAINT_NOISE, LEAF_PAINT_SPOTS, LEAF_PAINT_STRIPES,
    LEAF_PAINT_LAYER, LEAF_PAINT_MIX, LEAF_PAINT_MASK } LeafPaintKind;
typedef struct { float at; Color color; } LeafPaintStop;
typedef float (*LeafPaintField)(Vec3, Vec3, float, float, void *);
typedef struct LeafPaint {
    LeafPaintKind kind;
    Color a, b;
    Vec3 axis;
    float low, high, scale, softness, phase, duty;
    int octaves;
    uint32_t seed;
    const LeafPaintStop *stops;
    size_t stop_count;
    const struct LeafPaint *base, *layer;
    LeafPaintField field;
    void *user;
} LeafPaint;
typedef enum { LEAF_UV_PLANAR, LEAF_UV_BOX, LEAF_UV_CYLINDER,
    LEAF_UV_SPHERE } LeafUVMode;
typedef struct { float u, v; } LeafUV;
typedef enum { LEAF_PAINT_OVER, LEAF_PAINT_MULTIPLY } LeafPaintMode;

Color leaf_paint_sample(const LeafPaint *paint, Vec3 p, Vec3 normal, float u, float v);
Color leaf_paint_callback(Vec3 p, Vec3 normal, float u, float v, void *paint);
LeafUV leaf_uv_project(LeafUVMode mode, Vec3 p, Vec3 normal, Vec3 origin, Vec3 size);
bool mesh_paint_apply(Mesh *mesh, const LeafPaint *paint, LeafPaintMode mode,
                      LeafUVMode projection, Vec3 origin, Vec3 size);

/* Operations weld triangle-soup corners in an epsilon-sized quantized grid.
   Topology and packed materials are preserved; smoothing replaces normals. */
/* Offset each welded position along its averaged corner normal by a scalar
   field. Reject nonfinite field samples before changing the mesh. */
bool mesh_displace_welded(Mesh *mesh, float weld_epsilon, LeafPaintField field,
                         void *user, float amount);
bool mesh_smooth_welded(Mesh *mesh, float weld_epsilon);
bool mesh_relax_welded(Mesh *mesh, float weld_epsilon, unsigned iterations, float strength);
bool mesh_cavity_shade(Mesh *mesh, float weld_epsilon, float scale, float shadow, float highlight);
/* Local hemisphere visibility estimated from deterministically sampled tris.
   max_samples bounds both build time and per-corner work. */
bool mesh_bake_occlusion(Mesh *mesh, float radius, float strength, size_t max_samples);
#endif
