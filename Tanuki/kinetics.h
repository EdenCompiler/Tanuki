#ifndef TANUKI_KINETICS_H
#define TANUKI_KINETICS_H
#include "world.h"
bool kinetic_natural(const WorldObject *object);
Vec3 kinetic_axis(const Game *g,const Body *target,bool sideways);
float kinetic_read(const Game *g,const Body *body,bool side,bool vertical);
void kinetic_set(const Game *g,Body *body,float momentum,bool side,bool vertical);
void kinetic_buoyancy(Game *g,WorldObject *object,Vec3 *force,float dt);
void kinetic_water_contact(Game *g,WorldObject *object);
bool kinetic_damage_prop(Game *g,WorldObject *object,float damage);
bool kinetic_player_blow(Game *g,Vec3 facing,bool radial,float range,float impulse);
#endif
