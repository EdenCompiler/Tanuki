#ifndef LEAF_INDEXED_H
#define LEAF_INDEXED_H
#include "painting.h"
#include "geometry.h"
#include <stdio.h>

/* Authoring representation. The original streaming Vertex ABI stays intact.
   A seam (UV, normal, pigment or material change) is a distinct vertex. */
typedef struct {
    Vertex vertex;
    LeafUV uv;
    float tangent[4]; /* unit tangent and handedness */
} LeafIndexedVertex;
typedef struct {
    LeafIndexedVertex *vertices;
    uint32_t *indices;
    size_t vertex_count, index_count;
} LeafIndexedMesh;

void indexed_free(LeafIndexedMesh *mesh);
bool indexed_valid(const LeafIndexedMesh *mesh);
bool indexed_from_mesh(LeafIndexedMesh *out, const Mesh *src, const LeafUV *corner_uv,
                       LeafUVMode projection, Vec3 origin, Vec3 size);
bool indexed_to_mesh(Mesh *out, const LeafIndexedMesh *src);
bool indexed_tangents(LeafIndexedMesh *mesh);
/* Original Leaf parametric grid: explicit UVs, clipped finite-difference
   sampling and optional reversed winding. */
bool indexed_parametric(LeafIndexedMesh *out,ParametricFn surface,PaintFn paint,
                        void *user,unsigned nu,unsigned nv,bool flip);
bool indexed_merge(LeafIndexedMesh *out,const LeafIndexedMesh *const *parts,size_t count);
bool indexed_transform(LeafIndexedMesh *out,const LeafIndexedMesh *src,Mat4 matrix);
bool indexed_write_obj(const LeafIndexedMesh *src,FILE *out,const char *material_library);
#endif
