#ifndef TANUKI_PROJECTILE_TRACE_H
#define TANUKI_PROJECTILE_TRACE_H
#include "world.h"
/* Earliest swept contact; all kinds compete in normalized segment time. */
typedef enum { SHOT_NONE,SHOT_GROUND,SHOT_SCENERY,SHOT_BUILDING,SHOT_MONUMENT,
    SHOT_OBJECT,SHOT_FIELD,SHOT_CREATURE,SHOT_HERO,SHOT_CARAVAN,SHOT_SOLDIER,SHOT_CIVIC_PLOT,SHOT_WELL } ShotKind;
typedef struct {ShotKind kind;int index;float t;Vec3 point;} ShotHit;
static inline bool source_civic_rules(const Game *g){return g&&g->terrain&&g->terrain->reference_grid&&(g->mode==STORY||g->mode==SANDBOX);}
float source_circle_entry(Vec3 from,Vec3 to,Vec3 center,float radius);
ShotHit source_civic_trace(const Game *g,Vec3 from,Vec3 to);
bool source_civic_damage(Game *g,ShotKind kind,int index,float amount);
bool source_civic_area(Game *g,Vec3 at,float radius,float amount,bool cone,float yaw);
void source_civic_field(Game *g,const Field *f,float amount);
ShotHit source_shot_trace(const Game *g,const Projectile *shot,Vec3 to);
float shot_cylinder_entry(Vec3 from,Vec3 to,Vec3 center,float radius,float bottom,float top);
ShotHit shot_trace(const Game *g,const Projectile *shot,Vec3 to);
#endif
