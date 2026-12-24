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
bool source_physics_active(const Game *game);
bool source_ordinary_foe(const Game *game,const Creature *foe);
float source_world_entry(const Game *game,Vec3 from,Vec3 to,float radius);
DiscSweep source_world_sweep(const void *game,Vec3 from,Vec3 delta,float radius);
float source_world_height(const void *game,float x,float z);
void source_hero_add_momentum(Game *game,Vec3 impulse,float cap);
void source_foe_add_momentum(Game *game,Creature *foe,Vec3 impulse);
float source_kinetic_read(Game *game,const Body *body,bool vertical);
void source_kinetic_set(Game *game,Body *body,float momentum,bool vertical);
void source_kinetic_override(Game *game,Body *body,int field,float value,float seconds);
void source_foe_step(Game *game,Creature *foe,Vec3 motor,float dt);
void source_hero_contact_props(Game *game,Vec3 before);
void source_hero_clear_physics(Game *game);
#endif
