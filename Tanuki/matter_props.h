#ifndef TANUKI_MATTER_PROPS_H
#define TANUKI_MATTER_PROPS_H
#include "world.h"
typedef struct {float radius,height,mass,friction,bounce;bool rolls;float displacement;} MatterShape;
const MatterShape *matter_shape(ObjectKind kind);
void matter_configure(WorldObject *object,ObjectKind kind,Vec3 position);
void matter_install_world(Game *g);
void matter_roll(Game *g,int index,Vec3 before);
bool matter_model(Mesh *mesh,const WorldObject *object,Quat orientation,float time);
void matter_effects(Mesh *mesh,const Game *g,Vec3 focus,bool low);
#endif
