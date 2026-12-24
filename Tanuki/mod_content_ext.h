#ifndef TANUKI_MOD_CONTENT_EXT_H
#define TANUKI_MOD_CONTENT_EXT_H
#include "../Leaf/model.h"
#define MOD_EXT_RIGS 16
#define MOD_EXT_PARTS 32
#define MOD_EXT_PLACEMENTS 64
#define MOD_EXT_TRANSLATIONS 128
#define MOD_EXT_DATA 128
#define MOD_EXT_MESHES 16
#define MOD_EXT_PROFILE 16
/* Plain value records are copied with the transactional ModC registry. */
typedef struct { char id[48], name[40], mesh[48], surface[40], material[48]; int parent; Vec3 at, rot, scale, bob, swing; float frequency, phase, glow, glow_swing; Color tint; } ModExtPart;
typedef struct { char id[48]; int owner, count; ModExtPart parts[MOD_EXT_PARTS]; } ModExtRig;
typedef struct { char id[48], rig[48], actor[48]; int owner; Vec3 at; float yaw, scale; } ModExtPlacement;
typedef struct { int owner; char locale[12], source[256], value[256]; } ModExtTranslation;
typedef enum { MOD_EXT_NUMBER, MOD_EXT_STRING, MOD_EXT_BOOL, MOD_EXT_VECTOR } ModExtDataKind;
typedef struct { int owner; char id[48]; ModExtDataKind kind; float number; Vec3 vector; char string[128]; } ModExtData;
typedef struct { char id[48]; int owner, count, sides; bool caps; float radius[MOD_EXT_PROFILE], y[MOD_EXT_PROFILE]; } ModExtMesh;
typedef struct { int rig_count, placement_count, translation_count, data_count, mesh_count; ModExtRig rigs[MOD_EXT_RIGS]; ModExtPlacement placements[MOD_EXT_PLACEMENTS]; ModExtTranslation translations[MOD_EXT_TRANSLATIONS]; ModExtData data[MOD_EXT_DATA]; ModExtMesh meshes[MOD_EXT_MESHES]; } ModContentExt;
typedef struct { void *state; const char *token; const bool *quoted; void (*next)(void *); bool (*fail)(void *,const char *); } ModExtParser;
bool mod_ext_keyword(const char *keyword);
bool mod_ext_parse(ModContentExt *,const char *mod_id,int owner,const char *keyword,ModExtParser *);
bool mod_ext_validate(const ModContentExt *,int owner,char error[160]);
const char *mod_ext_translate(const ModContentExt *,uint32_t active,const char *locale,const char *source);
const ModExtData *mod_ext_data(const ModContentExt *,uint32_t active,const char *id);
const ModExtRig *mod_ext_rig(const ModContentExt *,uint32_t active,const char *id);
/* Returns true when a custom model was emitted. Actor overrides take a qualified actor id. */
bool mod_ext_render_actor(const ModContentExt *,uint32_t active,const char *actor,Mesh *,ModelRoot,float time);
bool mod_ext_render_actor_key(const ModContentExt *,uint32_t active,uint32_t actor,Mesh *,ModelRoot,float time);
void mod_ext_render_placements(const ModContentExt *,uint32_t active,Mesh *,Vec3 viewer,float time,float (*height)(const void *,float,float),const void *context);
typedef bool (*ModExtMaterialSubmit)(void *context,const Mesh *mesh,const char *qualified_material);
bool mod_ext_render_actor_key_materials(const ModContentExt *,uint32_t active,uint32_t actor,Mesh *,ModelRoot,float time,ModExtMaterialSubmit,void *);
void mod_ext_render_placements_materials(const ModContentExt *,uint32_t active,Mesh *,Vec3 viewer,float time,float (*height)(const void *,float,float),const void *height_context,ModExtMaterialSubmit,void *);
void mod_ext_pose(const ModExtRig *,ModelRoot,float time,Mat4 out[MOD_EXT_PARTS]);
void mod_ext_cache_clear(void);
#endif
