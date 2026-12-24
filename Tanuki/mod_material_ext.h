#ifndef TANUKI_MOD_MATERIAL_EXT_H
#define TANUKI_MOD_MATERIAL_EXT_H
#include "../Leaf/surface.h"
#include "../Leaf/texture.h"
#include "../Leaf/shader.h"
#include "mod_content_ext.h"
#define MOD_MATERIAL_MAX 16
#define MOD_MATERIAL_FIELDS 12
#define MOD_MATERIAL_STOPS 8
#define MOD_MATERIAL_SHADER_SOURCE 2048
typedef enum { MOD_MATERIAL_OPAQUE,MOD_MATERIAL_ALPHA,MOD_MATERIAL_GLOW } ModMaterialBlend;
typedef struct {char id[32];TextureOp op;int a,b,c;float x,y,softness,variation;unsigned period,octaves,seed;} ModMaterialField;
typedef struct {
    char id[48];int owner;LeafSurface surface;
    float alpha,weight,repeat,normal_strength,occlusion;
    unsigned size;ModMaterialBlend blend;
    char effect[MOD_MATERIAL_SHADER_SOURCE],vertex[MOD_MATERIAL_SHADER_SOURCE],shader[MOD_MATERIAL_SHADER_SOURCE];
    int count,pigment,height,occlusion_field,roughness_field,metalness_field;
    ModMaterialField fields[MOD_MATERIAL_FIELDS];
    TextureStop stops[MOD_MATERIAL_STOPS];int stop_count;
} ModMaterial;
typedef struct {int count;ModMaterial items[MOD_MATERIAL_MAX];} ModMaterialRegistry;
bool mod_material_parse(ModMaterialRegistry *,const char *owner,int owner_index,ModExtParser *);
const ModMaterial *mod_material_find(const ModMaterialRegistry *,uint32_t active,const char *id);
bool mod_material_bake(const ModMaterial *,LeafMaterialMaps *);
void mod_material_paint(const ModMaterial *,Mesh *,size_t first,bool texture_fallback);
uint64_t mod_material_key(const ModMaterial *);
bool mod_material_validate_rigs(const ModMaterialRegistry *r,const ModContentExt *e,int owner,char error[160]);
#endif
