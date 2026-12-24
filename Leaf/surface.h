#ifndef LEAF_SURFACE_H
#define LEAF_SURFACE_H
#include "model.h"

/* Artist-facing surface recipes. At bake time the native GLES2 engine
   represents eight runtime terms in eight bytes per vertex and bakes
   the procedural pigment in local model coordinates. */
typedef enum {
    SURFACE_NONE,
    SURFACE_NOISE,
    SURFACE_STRIPES,
    SURFACE_SPOTS,
    SURFACE_SCALES,
    SURFACE_WOOD,
    SURFACE_WEAVE,
    SURFACE_BRICKS,
    SURFACE_MARBLE,
    SURFACE_FUR,
    SURFACE_CHECKER,
    SURFACE_GRAIN,
    SURFACE_HATCH,
    SURFACE_INLAY
} LeafPattern;
typedef struct {
    const char *name;
    float roughness, metalness, emission, smooth;
    LeafPattern pattern;
    float scale, amount;
    Color pattern_color;
    float specular, reflection, fuzz, translucency;
} LeafSurface;
const LeafSurface *leaf_surface_preset(const char *name);
size_t leaf_surface_count(void);
const LeafSurface *leaf_surface_at(size_t index);
float leaf_surface_pattern(const LeafSurface *surface, Vec3 local, Vec3 normal);
void mesh_surface_range(Mesh *mesh, size_t first, const LeafSurface *surface, bool paint);
#endif
