#ifndef TANUKI_WATER_MAGIC_H
#define TANUKI_WATER_MAGIC_H
#include "hydrology.h"
/* Finite magic doses may draw from a renewable physical water body; querying
   them never changes the game or its shared terrain during a spell preview. */
bool water_source_near(const Game *g,Vec3 origin,float reach,Vec3 *source);
float water_field_borrow(const Game *g,const Field *field);
float water_magic_height(const Terrain *t,float x,float z);
void water_field_react(Game *g,Field *field);
void water_magic_body(Game *g,Body *body,float dt);
void water_wet_creature(Game *g,Creature *creature);
bool water_ice_at(const Game *g,Vec3 point);
#endif
