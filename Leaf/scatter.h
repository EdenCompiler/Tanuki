#ifndef LEAF_SCATTER_H
#define LEAF_SCATTER_H
#include "math.h"

/* Compact deterministic occupancy for a bounded patch. Each solid keeps
   a circle in its centre cell; query only the neighboring cells. */
enum { LEAF_SCATTER_SIDE=32, LEAF_SCATTER_MAX=768 };
typedef struct { float x,z,radius; uint16_t next; } LeafScatterCircle;
typedef struct {
    float min_x,min_z,cell;
    uint16_t head[LEAF_SCATTER_SIDE*LEAF_SCATTER_SIDE];
    LeafScatterCircle circle[LEAF_SCATTER_MAX];
    uint16_t count;
} LeafScatter;
void leaf_scatter_init(LeafScatter *grid,float min_x,float min_z,float cell);
bool leaf_scatter_clear(const LeafScatter *grid,float x,float z,float radius,float margin);
bool leaf_scatter_reserve(LeafScatter *grid,float x,float z,float radius,float margin);
#endif
