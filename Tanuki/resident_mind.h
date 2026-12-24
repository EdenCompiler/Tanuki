#ifndef TANUKI_RESIDENT_MIND_H
#define TANUKI_RESIDENT_MIND_H
#include "world.h"
void resident_reference_minds_tick(Game *g);
void resident_mind_observe_activity(Game *g,Creature *c);
int resident_mind_activity(const Game *g,const Creature *c,const ResidentLife *l);
void resident_minds_tick(Game *g);
void resident_mind_threat(Game *g,Creature *c,Vec3 threat);
const Creature *resident_friend(const Game *g,const Creature *c);
unsigned resident_friend_count(const Game *g,const Creature *c);
unsigned resident_danger_count(const Game *g,const Creature *c);
bool resident_mind_fear(const Game *g,const Creature *c);
bool resident_mind_social(const Game *g,const Creature *c,float *yaw);
Vec3 resident_mind_goal(Game *g,Creature *c,Vec3 target,int activity);
bool resident_navigation_active(const Game *g,const Creature *c);
#endif
