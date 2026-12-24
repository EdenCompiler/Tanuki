#ifndef TANUKI_REFUGEES_H
#define TANUKI_REFUGEES_H
#include "world.h"
/* Groups reserve real shelter, keep their current position when rerouting,
   and enter the destination census only when they physically arrive. */
void refugee_tick(Game *g);
void refugee_advance(Game *g,float dt);
int refugee_in_transit(const Game *g,int town,bool incoming);
int refugee_near(const Game *g,float reach);
bool refugee_aid(Game *g,int group);
const char *refugee_hint(const Game *g,int group);
bool refugee_valid(const RefugeeJourney *j);
void refugee_draw(Mesh *m,const Game *g,Vec3 focus,float range,bool low);
#endif
