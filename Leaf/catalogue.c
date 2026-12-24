#include "catalogue.h"
#include <stdlib.h>
#include <string.h>
struct LeafModelEntry {
    char key[64];
    LeafMeshFactory factory;
    LeafMaterialFactory material_factory;
    void *context;
    LeafIndexedMesh mesh;
    LeafMaterialMaps material;
    bool building_mesh,building_material;
};
static LeafModelEntry *find(LeafModelCatalogue *c,const char *key){
    if(!c||!key)return NULL;
    for(size_t i=0;i<c->count;i++)if(!strcmp(c->entries[i].key,key))return c->entries+i;
    return NULL;
}
bool catalogue_register(LeafModelCatalogue *c,const char *key,LeafMeshFactory mesh,
                        LeafMaterialFactory material,void *context){
    if(!c||!key||!*key||strlen(key)>=64||!mesh||c->count>=4096||find(c,key))return false;
    /* Factories cannot mutate their owning catalogue while a bake is active. */
    for(size_t i=0;i<c->count;i++)if(c->entries[i].building_mesh||c->entries[i].building_material)return false;
    if(c->count==c->capacity){
        size_t capacity=c->capacity?c->capacity*2:16;
        LeafModelEntry *p=realloc(c->entries,capacity*sizeof *p);if(!p)return false;
        c->entries=p;c->capacity=capacity;
    }
    LeafModelEntry *e=c->entries+c->count++;
    *e=(LeafModelEntry){.factory=mesh,.material_factory=material,.context=context};
    strcpy(e->key,key);return true;
}
const LeafIndexedMesh *catalogue_mesh(LeafModelCatalogue *c,const char *key){
    LeafModelEntry *e=find(c,key);if(!e||e->building_mesh)return NULL;
    if(e->mesh.vertex_count)return &e->mesh;
    e->building_mesh=true;LeafIndexedMesh m={0};
    bool ok=e->factory(&m,e->context)&&indexed_valid(&m);
    e->building_mesh=false;
    if(!ok){indexed_free(&m);return NULL;}
    e->mesh=m;return &e->mesh;
}
const LeafMaterialMaps *catalogue_material(LeafModelCatalogue *c,const char *key){
    LeafModelEntry *e=find(c,key);if(!e||!e->material_factory||e->building_material)return NULL;
    if(e->material.albedo)return &e->material;
    e->building_material=true;LeafMaterialMaps m={0};
    bool ok=e->material_factory(&m,e->context)&&m.albedo&&m.normal&&m.orm&&m.width&&m.height;
    e->building_material=false;
    if(!ok){leaf_material_free(&m);return NULL;}
    e->material=m;return &e->material;
}
void catalogue_destroy(LeafModelCatalogue *c){
    if(!c)return;
    for(size_t i=0;i<c->count;i++)if(c->entries[i].building_mesh||c->entries[i].building_material)return;
    for(size_t i=0;i<c->count;i++){
        indexed_free(&c->entries[i].mesh);leaf_material_free(&c->entries[i].material);
    }
    free(c->entries);*c=(LeafModelCatalogue){0};
}
