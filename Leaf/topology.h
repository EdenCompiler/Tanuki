#ifndef LEAF_TOPOLOGY_H
#define LEAF_TOPOLOGY_H

#include "model.h"
#include <stdio.h>

typedef struct {
    size_t vertices, welded_vertices, triangles, faces, edges, boundary_edges;
    size_t nonmanifold_edges, inconsistent_edges, degenerate_triangles, duplicate_triangles;
    size_t components;
    int64_t euler;
    double signed_volume;
    bool watertight;
} MeshTopology;

/* These asset-baking routines weld positions geometrically, but preserve
   per-corner paint and normals. Destinations must be initialized Mesh values;
   they are replaced on success, untouched on failure, and may alias src. */
bool mesh_topology(const Mesh *src, float epsilon, MeshTopology *result);
bool mesh_clean(Mesh *dst, const Mesh *src, float epsilon, bool snap_positions);
bool mesh_crease_normals(Mesh *dst, const Mesh *src, float epsilon, float angle);
bool mesh_loop_subdivide(Mesh *dst, const Mesh *src, float epsilon, float angle,
                         unsigned iterations);
bool mesh_write_obj(const Mesh *src, FILE *stream);

#endif
