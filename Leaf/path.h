#ifndef LEAF_PATH_H
#define LEAF_PATH_H
#include "math.h"
typedef struct {
    Vec3 points[2048];
    float distances[2048];
    int count;
    float length;
} ArcPath;
Vec3 path_catmull(const Vec3 *points, int count, float t);
bool path_sample(ArcPath *path, const Vec3 *points, int count, int samples);
Vec3 path_at(const ArcPath *path, float distance, Vec3 *direction);
#endif
