#ifndef TANUKI_RESOURCES_H
#define TANUKI_RESOURCES_H
#include "world.h"
#include "models.h"
enum { RESOURCE_TIMBER,RESOURCE_STONE };
void resources_init(Game *g);
void resources_town_tick(Game *g,int town);
float resources_food_capacity(const Game *g,int habitat);
bool resources_clearance(const Game *g,float x,float z,float radius);
bool resources_blocks(const Game *g,Vec3 p,float radius);
void resources_field(Game *g,const Field *field);
bool resources_interact(Game *g);
const char *resources_hint(const Game *g);
void resources_camera_occluders(const Game *g,Vec3 focus,SceneryOccluders *out);
void resources_draw(Mesh *m,const Game *g,Vec3 focus,float range,bool low);
bool resources_valid(const ResourcePatch *patch);
int resources_near(const Game *g,float range);
#endif
