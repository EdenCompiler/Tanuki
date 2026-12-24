#ifndef TANUKI_COMBAT_H
#define TANUKI_COMBAT_H
#include "world.h"
#include "../Leaf/action.h"
#define CLAW_DURATION .36f
#define ROLL_DURATION .50f
#define CLAW_CONTACT .38f
#define CLAW_CANCEL .50f
#define ROLL_IFRAMES .33f
#define COMBAT_BUFFER .22f
float combat_slash_progress(const Game *g);
float combat_roll_progress(const Game *g);
float combat_action_yaw(const Game *g,float fallback);
bool combat_vulnerable(const Game *g);
bool combat_receive(Game *g,Creature *attacker,Vec3 source,float power);
bool combat_receive_source_projectile(Game *g,Vec3 source,float hearts);
typedef enum { WISH_NONE, WISH_DODGE, WISH_DRUM, WISH_CLAW, WISH_JUMP } CombatWish;
void combat_queue_input(Game *g, MoveInput input);
CombatWish combat_current_wish(Game *g);
bool combat_begin_wish(Game *g, CombatWish wish, Vec3 direction);
void combat_tick(Game *g);
bool combat_start_roll(Game *g,Vec3 direction);
bool combat_freeze(Game *g,float dt);
void combat_reset(Game *g);
enum {COMBAT_LABEL_BURN=34, COMBAT_LABEL_BLOCK=35, COMBAT_LABEL_WARD=36, COMBAT_LABEL_MIRROR=37};
void combat_status_event(Game *g,const Creature *foe,float amount,unsigned kind);
void combat_block_event(Game *g,const Creature *foe);
void combat_defence_event(Game *g,bool mirror);
void combat_damage_event(Game *g,const Creature *foe,float amount);
float combat_hit_flash(const Game *g,const Creature *foe);
void combat_spell_impact(Game *g,Vec3 point,Vec3 velocity,Element element,float power,bool surface);
void combat_ground_impact(Game *g,Vec3 point,float radius);
void combat_ink_impact(Game *g,Vec3 point,Vec3 velocity);
void combat_shell_effects(const Game *g,Mesh *m,bool low,bool reduced);
void combat_drum_impact(Game *g,bool hit);
void combat_effects(const Game *g,Mesh *m,Vec3 hand,bool hand_valid,bool reduced);
#endif
