#ifndef TANUKI_MOD_COMBAT_EXT_H
#define TANUKI_MOD_COMBAT_EXT_H
#include "world.h"
#include "mod_content_ext.h"
#include "mod_combat_state.h"
#define MOD_COMBAT_ATTACKS 32
#define MOD_COMBAT_FOES 16
#define MOD_COMBAT_MOVES 12
#define MOD_COMBAT_RULES 16
#define MOD_COMBAT_ACTS 10
#define MOD_COMBAT_EXPR 32
/* Prefix numeric expressions are verified and compiled into bounded RPN. */
typedef enum { MC_CONST, MC_DIST, MC_HP, MC_TIME, MC_AGE, MC_PROGRESS, MC_COUNT, MC_REG, MC_DAMAGE, MC_DT,
    MC_ADD, MC_SUB, MC_MUL, MC_DIV, MC_MIN, MC_MAX, MC_LT, MC_LE, MC_GT, MC_GE, MC_EQ, MC_NE, MC_AND, MC_OR, MC_NOT, MC_ABS, MC_SIN, MC_COS } ModCombatOp;
typedef struct {float value;uint8_t op,index;} ModCombatInstruction;
typedef struct {uint8_t count;ModCombatInstruction code[MOD_COMBAT_EXPR];} ModCombatExpr;
typedef enum { MC_AT_SELF, MC_AT_PLAYER, MC_AT_MARK, MC_AT_ALONG, MC_AT_BEHIND } ModCombatTarget;
typedef enum { MC_WARNING_CIRCLE,MC_WARNING_LINE,MC_WARNING_RING } ModCombatWarning;
typedef enum { MC_HIT, MC_WALK, MC_LEAP, MC_TELEPORT, MC_SHOT, MC_BURST, MC_STATE_SET, MC_STATE_ADD, MC_HEAL, MC_PUSH } ModCombatActionKind;
typedef struct {uint8_t kind,target,index,element; ModCombatExpr a,b,c;} ModCombatAction;
typedef struct {uint8_t count;ModCombatAction actions[MOD_COMBAT_ACTS];} ModCombatActions;
typedef struct {char id[48];int owner;uint32_t key;float near,far,windup,strike,recover,track,radius,length;uint8_t aim,shape;ModCombatActions release,act,land;} ModCombatAttack;
typedef struct {char move[48];ModCombatExpr condition,score;} ModCombatRule;
typedef struct {char id[48],actor[48],name[64],epithet[64],taunt[128],defeat[128];int owner;uint32_t actor_key;float hp,speed,keep,radius,damage,aggro,gap;float init[MOD_COMBAT_REGS];uint8_t nmoves,nrules;bool duelist;char moves[MOD_COMBAT_MOVES][48];ModCombatRule rules[MOD_COMBAT_RULES];} ModCombatFoe;
typedef struct {int attack_count,foe_count;ModCombatAttack attacks[MOD_COMBAT_ATTACKS];ModCombatFoe foes[MOD_COMBAT_FOES];} ModCombatRegistry;
bool mod_combat_keyword(const char *);
bool mod_combat_parse(ModCombatRegistry*,const char *mod,int owner,const char *keyword,ModExtParser*);
bool mod_combat_validate(const ModCombatRegistry*,int owner,char error[160]);
void mod_combat_activate(const ModCombatRegistry*,uint32_t active);
void mod_combat_init_actor(Game*,Creature*);
bool mod_combat_bound(const Creature*);
void mod_combat_on_hurt(Game*,Creature*,float dealt,bool continuous);
void mod_combat_on_death(Game*,Creature*);
bool mod_combat_projectile(const Game*,int index);
bool mod_combat_step(Game*,Creature*,float dt);
bool mod_combat_warning(const Game*,const Creature*,Mesh*);
const ModCombatActorState *mod_combat_actor_state(const Game*,const Creature*);
#endif
