#ifndef TANUKI_ROADS_H
#define TANUKI_ROADS_H
#include "world.h"
uint32_t civic_source_building_id(const Game *g,int slot);
void civic_roads_tick(Game *g);
void civic_roads_sync(Game *g);
bool civic_road_builder_is(const Game*,int town,uint32_t life_id);
bool civic_road_cold_worker_goal(const Game*,const ColdCitizen*,Vec3*);
bool civic_road_worker_goal(const Game *g,const Creature *c,Vec3 *goal);
float civic_road_rise(const Terrain *t,float x,float z);
float civic_road_width(const CivicRoad *r);
void civic_roads_model(Mesh *mesh,const Game *g,int town,Vec3 focus,float range,bool low);
bool civic_road_near(const Game *g,int town,Vec3 point,float distance);
#endif
