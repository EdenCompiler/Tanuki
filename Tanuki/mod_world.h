#ifndef TANUKI_MOD_WORLD_H
#define TANUKI_MOD_WORLD_H
#include "world.h"
#include "mod_world_state.h"
typedef enum { MOD_ENTITY_NONE,MOD_ENTITY_HERO,MOD_ENTITY_ACTOR,MOD_ENTITY_COLD,MOD_ENTITY_OBJECT,
    MOD_ENTITY_BUILDING,MOD_ENTITY_PROJECTILE,MOD_ENTITY_LOOT,MOD_ENTITY_REWARD,MOD_ENTITY_MONUMENT } ModEntityKind;
typedef struct {uint32_t id;ModEntityKind kind;Vec3 position;int subtype;float distance;} ModWorldEntity;
typedef struct {char op[24],target[64],arg[160];float value;Vec3 position;bool has_position;} ModWorldAction;
enum { MOD_WORLD_BATCH_LIMIT=24 };
bool mod_world_state_valid(const ModWorldState *state);
bool mod_world_entity(const Game*g,const char*target,ModWorldEntity*out);
unsigned mod_world_entities(const Game*g,ModEntityKind kind,Vec3 position,float range,ModWorldEntity*out,unsigned capacity);
typedef struct {float height,traction,pressure,humidity,temperature,wind;int region;unsigned dose_mask,weave_mask;} ModWorldPoint;
/* Pure native field/air/ground inspection. Geometry uses world-space points. */
bool mod_world_point(const Game*g,Vec3 p,ModWorldPoint*out);
bool mod_world_weave_vector(const Game*g,unsigned slot,Vec3 p,Vec3*out);
bool mod_world_query(const Game*g,const char*name_space,const char*target,const char*property,float*out);
bool mod_world_alias(Game*g,const char*name_space,const char*local,uint32_t id);
bool mod_world_flag(const Game*g,const char*name_space,const char*key,float*out);
bool mod_world_action(Game*g,const char*name_space,const char*op,const char*target,const char*arg,float value,Vec3 position);
bool mod_world_batch(Game*g,const char*name_space,const ModWorldAction*actions,unsigned count,Vec3 fallback_position);
#endif
