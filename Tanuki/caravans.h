#ifndef TANUKI_CARAVANS_H
#define TANUKI_CARAVANS_H
#include "world.h"
enum { CARAVAN_TRAVEL, CARAVAN_REPAIR, CARAVAN_AMBUSH };
void travel_plan(const Game *g,Vec3 start,Vec3 end,Vec3 route[25],float distance[25]);
Vec3 travel_point(const Game *g,const Vec3 route[25],const float distance[25],float progress);
void caravan_depart(Game *g,int slot);
void caravan_advance(Game *g,float dt);
void caravan_cancel(Game *g,int slot);
bool caravan_arrived(const Game *g,int slot);
int caravan_near(const Game *g,float reach);
const char *caravan_hint(const Game *g,int slot);
bool caravan_interact(Game *g,int slot);
void caravan_model(Mesh *m,const Game *g,int slot);
#endif
