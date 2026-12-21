#ifndef LEAF_SCULPT_H
#define LEAF_SCULPT_H
#include "indexed.h"
#include "deform.h"

/* UVs, pigment and packed materials survive sculpt operations. Outputs are
   replaced only on success, and may alias the input. */
typedef float (*LeafDisplacement)(Vec3 position,const void *user);
bool indexed_subdivide(LeafIndexedMesh *out,const LeafIndexedMesh *src,unsigned levels);
bool indexed_smooth_normals(LeafIndexedMesh *mesh,float weld);
bool indexed_flat_normals(LeafIndexedMesh *out,const LeafIndexedMesh *src);
bool indexed_deform(LeafIndexedMesh *out,const LeafIndexedMesh *src,MeshDeformer fn,const void *user);
bool indexed_displace(LeafIndexedMesh *out,const LeafIndexedMesh *src,LeafDisplacement fn,
                      const void *user,float amount,float weld);
#endif
