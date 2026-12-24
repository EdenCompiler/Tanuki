#ifndef LEAF_CATALOGUE_H
#define LEAF_CATALOGUE_H
#include "indexed.h"
#include "texture.h"

/* Named lazy mesh factories, equivalent to Lisp's keyed mesh catalogue.
   Each catalogue owns the generated data and borrows the factory context. */
typedef bool (*LeafMeshFactory)(LeafIndexedMesh *out,void *context);
typedef bool (*LeafMaterialFactory)(LeafMaterialMaps *out,void *context);
typedef struct LeafModelEntry LeafModelEntry;
typedef struct {
    LeafModelEntry *entries;
    size_t count,capacity;
} LeafModelCatalogue;
bool catalogue_register(LeafModelCatalogue *catalogue,const char *key,LeafMeshFactory mesh,
                        LeafMaterialFactory material,void *context);
/* Borrowed pointers remain valid until a new registration or destruction. */
const LeafIndexedMesh *catalogue_mesh(LeafModelCatalogue *catalogue,const char *key);
const LeafMaterialMaps *catalogue_material(LeafModelCatalogue *catalogue,const char *key);
void catalogue_destroy(LeafModelCatalogue *catalogue);
#endif
