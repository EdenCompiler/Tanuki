#ifndef TANUKI_MILITARY_H
#define TANUKI_MILITARY_H
#include "world.h"

/* Source civic guard registry is indexed by original town and soldier-index.
   Render actor slots are ephemeral; patrol, windup and recovery are not. */
void military_guard_capture(Game *g,const Creature *c);
void military_guard_restore(Game *g,Creature *c);
bool military_guard_striking(const Game *g,const Creature *c);
float military_guard_strike_progress(const Game *g,const Creature *c);
Vec3 military_post_goal(const Game *g,int town,int role);
void military_live_step(Game *g,float dt);
#endif
