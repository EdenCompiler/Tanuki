#ifndef LEAF_MESH_BANK_H
#define LEAF_MESH_BANK_H
#include "indexed.h"
#include <stdio.h>

/* R38 LMF4/5/6: opaque metadata, shared float/index buffers, exact keys.
   Files are parsed without evaluating their Lisp metadata. Decode is lazy;
   shared data is owned by the bank, callers own any converted mesh. */
typedef struct LeafMeshBank LeafMeshBank;
typedef struct {
    const uint32_t *vertex_words, *indices;
    size_t vertex_count, index_count;
} LeafBankView;
LeafMeshBank *leaf_bank_open(const char *path);
LeafMeshBank *leaf_bank_read_memory(const void *bytes,size_t size);
void leaf_bank_close(LeafMeshBank *bank);
unsigned leaf_bank_version(const LeafMeshBank *bank);
size_t leaf_bank_count(const LeafMeshBank *bank);
const char *leaf_bank_key(const LeafMeshBank *bank,size_t index);
bool leaf_bank_view(LeafMeshBank *bank,size_t index,LeafBankView *out);
bool leaf_bank_find(LeafMeshBank *bank,const char *key,LeafBankView *out);
bool leaf_bank_indexed(LeafMeshBank *bank,const char *key,LeafIndexedMesh *out);
bool leaf_bank_mesh(LeafMeshBank *bank,const char *key,Mesh *out);
/* Exact order-preserving v4/v5/v6 archive compiler; returns false on invalid input. */
bool leaf_bank_write(LeafMeshBank *bank,const char *path,unsigned version);
/* Optional stock runtime bank. Single render-owner initialization only.
   Missing entries retain the native C procedural recipes. */
bool leaf_reference_open(const char *path);
bool leaf_reference_open_memory(const void *bytes,size_t size);
void leaf_reference_close(void);
bool leaf_reference_mesh(const char *key,Mesh *out);
size_t leaf_reference_count(void);
#endif
