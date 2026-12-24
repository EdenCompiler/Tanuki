#ifndef TANUKI_RIVALS_H
#define TANUKI_RIVALS_H
#include "bestiary.h"
/* Authored rival timing and range from the original rivals.lisp. */
typedef struct {float near,far,windup,strike,recover,track; } RivalMove;
bool rival_species(Species s);
RivalMove rival_move(AttackKind k);
float rival_lunge(Species s);
float rival_keep(Species s);
Color rival_hue(Species s);
Vec3 rival_rain_spot(const Creature *c,unsigned pillar);
Vec3 rival_ring_clamp(Vec3 p,float margin);
bool rival_kinematic(const Game *g,const Creature *c);
void rival_model_pose(Mesh *mesh,const Creature *c,ModelRoot root,FoePose pose,bool lite);
void rival_tell_mesh(Mesh *mesh,const Game *g,const Creature *c,FoePose pose);
void rival_strike_visual(Mesh *m,const Game *g,const Creature *c);
#endif
