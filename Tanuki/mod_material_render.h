#ifndef TANUKI_MOD_MATERIAL_RENDER_H
#define TANUKI_MOD_MATERIAL_RENDER_H
#include "mod_material_ext.h"
#include "../Leaf-gl/renderer.h"
/* Returns false only when the binding is missing or geometry could not be copied.
   GPU compilation/upload failure retains the original CPU-painted material. */
bool mod_material_submit(const ModMaterialRegistry *,uint32_t active,Renderer *,const Mesh *,const char *qualified_id);
#endif
