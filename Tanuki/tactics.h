#ifndef TANUKI_TACTICS_H
#define TANUKI_TACTICS_H
#include "world.h"
enum { TACTIC_NONE,TACTIC_MELEE,TACTIC_RANGED };
/* Snapshot scheduler: two melee commitments, one ranged, independent bosses. */
void tactics_plan(Game *g);
bool tactics_permitted(const Game *g,const Creature *c);
void tactics_committed(Game *g,const Creature *c);
bool tactics_fire_lane(const Game *g,const Creature *c);
bool tactics_flank_goal(const Game *g,const Creature *c,Vec3 *goal);
#endif
