#ifndef TANUKI_PROJECTILE_TRACE_H
#define TANUKI_PROJECTILE_TRACE_H
#include "world.h"
/* Earliest swept contact; all kinds compete in normalized segment time. */
typedef enum { SHOT_NONE,SHOT_GROUND,SHOT_SCENERY,SHOT_BUILDING,SHOT_MONUMENT,
    SHOT_OBJECT,SHOT_FIELD,SHOT_CREATURE,SHOT_HERO,SHOT_CARAVAN } ShotKind;
typedef struct {ShotKind kind;int index;float t;Vec3 point;} ShotHit;
float source_circle_entry(Vec3 from,Vec3 to,Vec3 center,float radius);
ShotHit source_shot_trace(const Game *g,const Projectile *shot,Vec3 to);
float shot_cylinder_entry(Vec3 from,Vec3 to,Vec3 center,float radius,float bottom,float top);
ShotHit shot_trace(const Game *g,const Projectile *shot,Vec3 to);
#endif
