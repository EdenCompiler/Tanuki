#ifndef LEAF_GEOMETRY_H
#define LEAF_GEOMETRY_H
#include "model.h"
#include "animation.h"
/* Pure procedural surfaces and paint callbacks. Geometry builds once, and
   instance transforms are cheap. All callbacks are ordinary typed C functions. */
typedef Vec3 (*ParametricFn)(float u, float v, void *user);
typedef Color (*PaintFn)(Vec3 p, Vec3 normal, float u, float v, void *user);
typedef float (*DistanceFn)(Vec3 p, void *user);
typedef struct {
    Vec3 min, max;
} Bounds;
bool mesh_parametric(Mesh *mesh, ParametricFn surface, PaintFn paint, void *user, int u_steps,
                     int v_steps);
bool mesh_isosurface(Mesh *mesh, DistanceFn field, PaintFn paint, void *user, Bounds bounds,
                     int resolution);
void mesh_append_pose(Mesh *dst, const Mesh *src, Transform transform, Color tint);
void mesh_sweep_painted(Mesh *mesh, const Vec3 *points, const Vec3 *radii, int count, int sides,
                        PaintFn paint, void *user);
void mesh_leaf(Mesh *mesh, ModelRoot root, float length, float width, float lift, Color c);
float sdf_ellipsoid(Vec3 p, Vec3 center, Vec3 radii);
float sdf_capsule(Vec3 p, Vec3 a, Vec3 b, float radius);
float sdf_box(Vec3 p, Vec3 center, Vec3 half);
float sdf_smooth_union(float a, float b, float blend);
float sdf_subtract(float a, float b, float blend);
static inline Color color_mix(Color a, Color b, float t) {
    return RGBA(lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t), lerpf(a.a, b.a, t));
}
#define LEAF_SURFACE(NAME) Vec3 NAME(float u, float v, void *user)
#define LEAF_PAINT(NAME) Color NAME(Vec3 p, Vec3 normal, float u, float v, void *user)
#define LEAF_SOLID(NAME) float NAME(Vec3 p, void *user)
#endif
