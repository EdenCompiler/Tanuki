#ifndef LEAF_SHOWCASE_H
#define LEAF_SHOWCASE_H
#include "model.h"
#include "indexed.h"
#include "texture.h"
/* Code-only example assets shared by the Workshop and the offline OBJ
   exporter. Each is generated from the same public Leaf modelling API. */
int leaf_showcase_count(void);
const char *leaf_showcase_name(int index);
bool leaf_showcase(Mesh *out,int index);
/* Explicitly UV-authored models and their procedural material maps. */
bool leaf_showcase_indexed(LeafIndexedMesh *out,int index);
bool leaf_showcase_maps(LeafMaterialMaps *out,int index);
#endif
