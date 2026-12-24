#ifndef TANUKI_OBJECTS_H
#define TANUKI_OBJECTS_H
#include "world.h"
void objects_init(Game *g);
bool objects_can_conjure(const Game *g);
void object_conjure_boulder(Game *g);
void objects_step(Game *g, float dt);
WorldObject *objects_nearest(Game *g, int type, float reach);
bool world_move_field(Game *g, Field *f, float dt);
bool object_shot_hit(Game *g, Projectile *p);
bool object_shot_apply(Game *g,Projectile *p,int index);
float object_forage_matter(Game *g, Field *field, Element element);
Element source_mix_element(Element existing,Element incoming);
Element object_mix_element(Element existing, Element incoming);
float matter_duration(Element element, float seconds);
void field_deposit_matter(Game *g, Field *field, Element element, float seconds);
void ground_matter_step(Game *g, float dt);
bool world_deposit_matter(Game *g, Vec3 point, Element element, bool apply);
float world_ground_traction(const Game *g, Vec3 point);
void world_apply_element(Game *g, Creature *c, Element element, float intensity);
void world_element_step(Game *g,Creature *c,float dt);
bool world_object_static_base(const WorldObject *o);
void model_world_object_base(Mesh *m,const WorldObject *o,Quat orientation);
void model_world_object_detail(Mesh *m,const WorldObject *o,float time);
void model_world_object_pose(Mesh *m,const WorldObject *o,Quat orientation,float time);
void model_world_object(Mesh *m, const WorldObject *o, float time);
#endif
