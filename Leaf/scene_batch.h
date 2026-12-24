#ifndef LEAF_SCENE_BATCH_H
#define LEAF_SCENE_BATCH_H
#include "model.h"
/* Whole-object triangle ranges, never spatially cut a single tree/prop.
   Ranges are sorted by original vertex order and non-overlapping. */
typedef struct { size_t first,count;Vec3 center; } LeafSceneRange;
/* Copy the nearest eligible objects into near_mesh under a vertex budget,
   then compact the remaining input in-place. Failure leaves source intact. */
bool leaf_scene_partition(Mesh *source,Mesh *near_mesh,const LeafSceneRange *ranges,
                          size_t count,Vec3 focus,float radius,size_t budget);
#endif
