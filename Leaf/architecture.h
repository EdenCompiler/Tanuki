#ifndef LEAF_ARCHITECTURE_H
#define LEAF_ARCHITECTURE_H
#include "model.h"
typedef enum {
    ROOF_GABLE,
    ROOF_GAMBREL,
    ROOF_SWEPT,
    ROOF_BARREL,
    ROOF_SHED,
    ROOF_MONITOR,
    ROOF_HIP,
    ROOF_BELL,
    ROOF_LOTUS,
    ROOF_CAP,
    ROOF_PYRAMID
} RoofStyle;
void mesh_profile_roof(Mesh *m, ModelRoot root, float half_width, float half_depth, float rise,
                       RoofStyle style, Color color);
void mesh_masonry(Mesh *m, ModelRoot root, Vec3 center, float width, float height,
                  float brick_width, float brick_height, Color color, uint32_t seed);
void mesh_arch(Mesh *m, ModelRoot root, Vec3 base, float radius, float rise, float thickness,
               float depth, int segments, Color color);
void mesh_baluster(Mesh *m, ModelRoot root, Vec3 a, Vec3 b, float radius, Color color);
#endif
