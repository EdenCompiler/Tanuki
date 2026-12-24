#ifndef LEAF_MESH_PACK_H
#define LEAF_MESH_PACK_H
#include "model.h"
/* Exact lossless complete-vertex welding. No quantization, no change in
   triangle order, normals/materials/paint seams remain distinct. */
typedef struct {
    Vertex *vertices;
    uint32_t *indices;
    size_t vertex_count,index_count;
} LeafPackedMesh;
bool leaf_mesh_pack(const Mesh *source,LeafPackedMesh *pack);
void leaf_mesh_pack_free(LeafPackedMesh *pack);
/* Attribute-aware visual LOD; source stays intact. Vertex deviation at most sqrt(3)*cell. */
bool leaf_mesh_cluster(const Mesh *source,float cell,Mesh *out);
/* Cacheable source visual reduction, not a physics or morph-target replacement. */
bool leaf_mesh_reduce_relative(const Mesh *source,float fraction,Mesh *out);
#endif
