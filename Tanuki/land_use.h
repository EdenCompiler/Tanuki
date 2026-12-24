#ifndef TANUKI_LAND_USE_H
#define TANUKI_LAND_USE_H
#include "world.h"
/* Derived physical clearances, independent of camera and render quality. */
void land_use_sync(Game *g);
bool land_use_clearance(const Terrain *t,float x,float z,float radius);
bool land_use_scar(Game *g,Vec3 point,float radius);
void land_use_field(Game *g,const Field *field);
#endif
