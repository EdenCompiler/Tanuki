#ifndef LEAF_MODEL_H
#define LEAF_MODEL_H
#include "math.h"
#include <stddef.h>
typedef struct {
    Vec3 position, normal;
    Color color;
    /* Packed material: roughness, metalness, emissive intensity, smooth
       shading weight. All zero = the preexisting matte toon material. */
    uint8_t surface[4];
    /* Specular, sky reflection, fuzz, and transmission; normalized bytes. */
    uint8_t optics[4];
    /* Illustrated channels: blight immunity, displacement weight, bark or architecture pigment, foliage. */
    uint8_t art[4];
} Vertex;
typedef struct {
    Vertex *v;
    size_t count, capacity;
    bool failed;
} Mesh;
typedef struct {
    Vec3 origin;
    float yaw;
    float scale;
} ModelRoot;
void mesh_clear(Mesh *m);
void mesh_retain_color(Mesh *m,size_t first,float fraction);
void mesh_vertex_weight(Mesh *m,size_t first,float weight);
void mesh_plant_pigment(Mesh *m,size_t first,float bark,float foliage);
/* Pixel-scale brush patterns for a baked procedural architecture batch.
   Tag occupies the bark lane on nonplant mesh ranges; no new Vertex bytes. */
typedef enum {LEAF_PAINT_PLASTER=1,LEAF_PAINT_BRICK,LEAF_PAINT_CUTSTONE,
              LEAF_PAINT_TIMBER,LEAF_PAINT_SHINGLE,LEAF_PAINT_THATCH,LEAF_PAINT_EARTH,LEAF_PAINT_STONE,LEAF_PAINT_STRAW,LEAF_PAINT_SLATE,LEAF_PAINT_CLOTH,
              LEAF_PAINT_ROAD_STONE,LEAF_PAINT_ROAD_STRAW,LEAF_PAINT_BOARDWALK,LEAF_PAINT_TERRACOTTA,
              LEAF_PAINT_GLYPH_PAVING,LEAF_PAINT_FORGE_PAVING,LEAF_PAINT_FROST_PAVING,LEAF_PAINT_COBBLE} LeafPaintPattern;
void mesh_architecture_pigment(Mesh *m,size_t first,LeafPaintPattern pattern);
/* Source-authored matte illustration, separate from procedural bark/stone. */
void mesh_storybook_pigment(Mesh *m,size_t first,float retention);
void mesh_storybook_coat(Mesh *m,size_t first,float retention);
void mesh_free(Mesh *m);
Vertex *mesh_extend(Mesh *m,size_t count);
bool mesh_append_vertices(Mesh *m,const Vertex *vertices,size_t count);
void mesh_triangle(Mesh *m, Vertex a, Vertex b, Vertex c);
void mesh_flat(Mesh *m, Vec3 a, Vec3 b, Vec3 c, Color color);
void mesh_box(Mesh *m, Vec3 center, Vec3 half, float yaw, Color color);
/* Watertight chamfer: 44 triangles with continuous normals at the bevel. */
void mesh_beveled_box(Mesh *m, Vec3 center, Vec3 half, float bevel, float yaw, Color color);
void mesh_ellipsoid(Mesh *m, Vec3 center, Vec3 radii, float yaw, int sides, int rings, Color color);
void mesh_tube(Mesh *m, Vec3 a, Vec3 b, float ra, float rb, int sides, Color color);
void mesh_sweep(Mesh *m, const Vec3 *points, const float *radii, int count, int sides, Color color);
void mesh_ring(Mesh *m, Vec3 center, float radius, float thickness, int segments, Color color);
void mesh_roof(Mesh *m, Vec3 center, float halfx, float halfz, float rise, float yaw, Color color);
Vec3 model_point(ModelRoot root, Vec3 local);
void model_ellipsoid(Mesh *m, ModelRoot root, Vec3 local, Vec3 radii, int detail, Color color);
void model_bone(Mesh *m, ModelRoot root, Vec3 a, Vec3 b, float ra, float rb, Color color);
/* Native C model DSL: typed values, named functions, loops and reusable parts.
   No interpreter or asset runtime. Coordinates are local to model root. */
#define LEAF_MODEL(NAME) void NAME(Mesh *mesh, ModelRoot root, float time)
#define ELLIPSOID(P, R, D, C) model_ellipsoid(mesh, root, (P), (R), (D), (C))
#define BONE(A, B, RA, RB, C) model_bone(mesh, root, (A), (B), (RA), (RB), (C))
#define PART_BOX(P, H, C)                                                                          \
    mesh_box(mesh, model_point(root, (P)), vmul((H), root.scale), root.yaw, (C))
/* Two-link IK, returns knee/elbow on the bend plane. */
Vec3 leaf_ik(Vec3 hip, Vec3 end, float upper, float lower, Vec3 pole);
#endif
