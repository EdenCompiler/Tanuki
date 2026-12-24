#ifndef TANUKI_HUD_STATE_H
#define TANUKI_HUD_STATE_H
#include "world.h"

/* Source view units and mode policy, independent from the renderer
   and native combat's normalized HP representation. */
bool hud_living_world(const Game *game,bool classic_reference);
bool hud_has_goal(const Game *game,Vec3 *goal);
void hud_health(const Game *game,int *current,int *maximum);
void hud_life_clock(float seconds,int *day,int *hour,int *minute);
void hud_spell_label(const Game *game,int slot,char label[32]);
#endif
