#ifndef TANUKI_FOE_AI_H
#define TANUKI_FOE_AI_H
#include "bestiary.h"
enum { FOE_IDLE, FOE_MOVE, FOE_ROLL, FOE_CLAW, FOE_WARD, FOE_CAST, FOE_HURT };
enum { FOE_IGNORED, FOE_MISS, FOE_HIT, FOE_NEUTRAL };
const FoeMind *foe_ai_memory(const Game *g,const Creature *c);
void foe_ai_observe(Game *g,Creature *c,bool visible);
float foe_ai_attack_value(const Game *g,const Creature *c,AttackKind attack);
float foe_ai_bias(const Game *g,const Creature *c,AttackKind attack);
float foe_ai_habit(const Game *g,const Creature *c,int action);
void foe_ai_feedback(Game *g,Creature *c,AttackKind attack,int result);
bool foe_ai_reposition(Game *g,Creature *c,AttackKind next,bool eligible);
int foe_ai_outcome(const Game *g,bool hit);
uint32_t foe_ai_volley_begin(Game *g,Creature *c,AttackKind attack);
void foe_ai_tag_shot(Game *g,int slot,Creature *c,uint32_t token);
void foe_ai_shot_done(Game *g,int slot,int result);
void foe_ai_volley_end(Game *g,Creature *c,uint32_t token);
#endif
